// Quem esta passando um video ou uma apresentacao pede que a tela nao apague: org.freedesktop.ScreenSaver (Firefox, Chrome, VLC, e os que
// falam com o portal), ou a trava "idle" do systemd (systemd-inhibit). Enquanto houver um pedido, a barra segura um inibidor do Wayland: o
// compositor para de contar o tempo ocioso, e nem o protetor, nem o bloqueio, nem a suspensao por tempo entram. Programas que falam
// direto com o Wayland (mpv) nem passam por aqui. Aqui tambem se sabe quando a pessoa se afastou: os avisos nao vencem sem ela.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bar.h"
#include "idle-inhibit-unstable-v1-client-protocol.h"
#include "ext-idle-notify-v1-client-protocol.h"

#define S_NAME "org.freedesktop.ScreenSaver"
struct ask { uint32_t id; sd_bus_track *who; struct ask *next; };
static struct ask *asks;
static bool systemd, locked;
static uint32_t next_id = 1;
static struct zwp_idle_inhibit_manager_v1 *mgr;
static struct zwp_idle_inhibitor_v1 *hold;
static struct ext_idle_notifier_v1 *notifier;
static struct ext_idle_notification_v1 *away;
static struct wl_seat *seat;
static struct wl_registry *reg;
static int away_ms;

static void update(void) {
	bool on = (asks || systemd) && !locked;
	if (!mgr || !bar || on == (hold != NULL)) return;
	if (on) hold = zwp_idle_inhibit_manager_v1_create_inhibitor(mgr, bar->s);
	else { zwp_idle_inhibitor_v1_destroy(hold); hold = NULL; }
}
void idle_systemd(bool on) { systemd = on; update(); }
void idle_locked(bool on) { locked = on; update(); }
static void drop(struct ask *a) {
	for (struct ask **p = &asks; *p; p = &(*p)->next) if (*p == a) { *p = a->next; break; }
	sd_bus_track_unref(a->who);
	free(a);
	update();
}
static int gone(sd_bus_track *t, void *a) { drop(a); return 0; } // o programa fechou, ou caiu, sem desfazer o pedido
static int m_inhibit(sd_bus_message *m, void *d, sd_bus_error *e) {
	const char *app, *why;
	int r = sd_bus_message_read(m, "ss", &app, &why);
	if (r < 0) return r;
	struct ask *a = calloc(1, sizeof *a);
	if ((r = sd_bus_track_new(bus, &a->who, gone, a)) < 0 || (r = sd_bus_track_add_sender(a->who, m)) < 0) { sd_bus_track_unref(a->who); free(a); return r; }
	a->id = next_id++;
	if (!next_id) next_id = 1;
	a->next = asks;
	asks = a;
	update();
	return sd_bus_reply_method_return(m, "u", a->id);
}
static int m_uninhibit(sd_bus_message *m, void *d, sd_bus_error *e) {
	uint32_t id;
	int r = sd_bus_message_read(m, "u", &id);
	if (r < 0) return r;
	for (struct ask *a = asks; a; a = a->next) if (a->id == id && sd_bus_track_count_sender(a->who, m) > 0) { drop(a); break; } // so quem pediu desfaz
	return sd_bus_reply_method_return(m, "");
}
static int m_lock(sd_bus_message *m, void *d, sd_bus_error *e) { spawn("exec w31-lock"); return sd_bus_reply_method_return(m, ""); }
static const sd_bus_vtable vt[] = {
	SD_BUS_VTABLE_START(0),
	SD_BUS_METHOD("Inhibit", "ss", "u", m_inhibit, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("UnInhibit", "u", "", m_uninhibit, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("Lock", "", "", m_lock, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_VTABLE_END
};

static void a_idled(void *d, struct ext_idle_notification_v1 *n) { notify_away(away_ms); }
static void a_resumed(void *d, struct ext_idle_notification_v1 *n) { notify_away(-1); }
static const struct ext_idle_notification_v1_listener al = { a_idled, a_resumed };
void idle_away(int ms) { // avisa a lista de avisos depois de ms sem teclado nem mouse
	if (ms == away_ms && away) return;
	away_ms = ms;
	if (!notifier || !seat || ms <= 0) return;
	if (away) ext_idle_notification_v1_destroy(away);
	away = ext_idle_notifier_v1_get_idle_notification(notifier, ms, seat);
	ext_idle_notification_v1_add_listener(away, &al, NULL);
}

static void on_global(void *d, struct wl_registry *r, uint32_t n, const char *i, uint32_t v) {
	if (!strcmp(i, zwp_idle_inhibit_manager_v1_interface.name)) { mgr = wl_registry_bind(r, n, &zwp_idle_inhibit_manager_v1_interface, 1); update(); }
	else if (!strcmp(i, ext_idle_notifier_v1_interface.name)) notifier = wl_registry_bind(r, n, &ext_idle_notifier_v1_interface, 1);
	else if (!strcmp(i, "wl_seat") && !seat) seat = wl_registry_bind(r, n, &wl_seat_interface, 1);
	else return;
	if (notifier && seat && !away) idle_away(away_ms);
}
static void on_gone(void *d, struct wl_registry *r, uint32_t n) {}
static const struct wl_registry_listener rl = { on_global, on_gone };
void idle_init(void) {
	reg = wl_display_get_registry(ui_display());
	wl_registry_add_listener(reg, &rl, NULL);
	sd_bus_add_object_vtable(bus, NULL, "/org/freedesktop/ScreenSaver", S_NAME, vt, NULL);
	sd_bus_add_object_vtable(bus, NULL, "/ScreenSaver", S_NAME, vt, NULL); // onde o Firefox e o Chrome procuram
	int r = sd_bus_request_name(bus, S_NAME, SD_BUS_NAME_REPLACE_EXISTING | SD_BUS_NAME_QUEUE);
	if (r < 0) fprintf(stderr, "w31-bar: ScreenSaver: %s\n", strerror(-r));
}
