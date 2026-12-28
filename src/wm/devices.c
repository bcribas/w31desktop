// Teclado, mouse e touchpad: repeticao de teclas, aceleracao, toque para clicar.
// Os valores vem do GNOME (a sessao exporta W31_INPUT) e do [input] do wm.ini, que tem a ultima palavra.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wm.h"
#include "river-input-management-v1-client-protocol.h"
#include "river-libinput-config-v1-client-protocol.h"

struct kind { double speed; int accel, natural, left, middle, scroll, click, dwt, drag, off; }; // -1: o padrao do dispositivo
static const struct kind mouse0 = { 0, -1, 0, -1, -1, -1, -1, -1, -1, -1 }, pad0 = { 0, -1, 1, -1, -1, -1, -1, -1, -1, -1 };
static struct kind mouse, pad;
static int rep_delay, rep_rate, tap;
static char *cursor[2]; // tema, tamanho

void devices_reset(void) {
	mouse = mouse0; pad = pad0;
	rep_delay = 500; rep_rate = 30; tap = 1; g_dbl = 500;
	setstr(&cursor[0], NULL); setstr(&cursor[1], NULL);
	keymap_reset();
}
bool devices_pad_off(void) { return pad.off > 0; }
const char *devices_cursor(bool size) { return cursor[size]; }

void devices_conf(const char *k, const char *v) {
	struct kind *t = !strncmp(k, "touchpad-", 9) ? &pad : &mouse;
	const char *n = strchr(k, '-');
	bool on = !strcmp(v, "1") || !strcmp(v, "true") || !strcmp(v, "yes");
	if (keymap_conf(k, v)) return;
	if (!strcmp(k, "repeat-delay")) rep_delay = atoi(v) < 0 ? 0 : atoi(v);
	else if (!strcmp(k, "repeat-rate")) rep_rate = atoi(v) < 0 ? 0 : atoi(v);
	else if (!strcmp(k, "cursor-theme")) setstr(&cursor[0], *v ? v : NULL);
	else if (!strcmp(k, "cursor-size")) setstr(&cursor[1], atoi(v) > 0 ? v : NULL);
	else if (!strcmp(k, "touchpad-tap")) tap = on;
	else if (!strcmp(k, "touchpad-gestures")) conf.gestures = on;
	else if (!strcmp(k, "double-click")) { if (atoi(v) >= 100) g_dbl = atoi(v); }
	else if (strncmp(k, "mouse-", 6) && strncmp(k, "touchpad-", 9)) fprintf(stderr, "wm.ini: chave desconhecida em [input]: %s\n", k);
	else if (!strcmp(n, "-speed")) { t->speed = atof(v); t->speed = t->speed < -1 ? -1 : t->speed > 1 ? 1 : t->speed; }
	else if (!strcmp(n, "-accel")) t->accel = !strcmp(v, "flat") ? RIVER_LIBINPUT_DEVICE_V1_ACCEL_PROFILE_FLAT : !strcmp(v, "adaptive") ? RIVER_LIBINPUT_DEVICE_V1_ACCEL_PROFILE_ADAPTIVE : -1;
	else if (!strcmp(n, "-natural-scroll")) t->natural = on;
	else if (!strcmp(n, "-left-handed")) t->left = on;
	else if (!strcmp(n, "-middle-emulation")) t->middle = on;
	else if (!strcmp(n, "-disable-while-typing")) t->dwt = on;
	else if (!strcmp(n, "-tap-drag")) t->drag = on;
	else if (!strcmp(n, "-off")) t->off = on;
	else if (!strcmp(n, "-scroll")) t->scroll = !strcmp(v, "edge") ? RIVER_LIBINPUT_DEVICE_V1_SCROLL_METHOD_EDGE : !strcmp(v, "two-finger") ? RIVER_LIBINPUT_DEVICE_V1_SCROLL_METHOD_TWO_FINGER : -1;
	else if (!strcmp(n, "-click")) t->click = !strcmp(v, "areas") ? RIVER_LIBINPUT_DEVICE_V1_CLICK_METHOD_BUTTON_AREAS : !strcmp(v, "fingers") ? RIVER_LIBINPUT_DEVICE_V1_CLICK_METHOD_CLICKFINGER : -1;
	else fprintf(stderr, "wm.ini: chave desconhecida em [input]: %s\n", k);
}
void devices_env(void) { // W31_INPUT="repeat-delay=500;repeat-rate=33;..."
	char *s = strdup(getenv("W31_INPUT") ?: ""), *sv, *v;
	for (char *p = strtok_r(s, ";", &sv); p; p = strtok_r(NULL, ";", &sv)) if ((v = strchr(p, '='))) { *v++ = 0; devices_conf(p, v); }
	free(s);
}

// ---- repeticao de teclas

struct dev { struct river_input_device_v1 *i; bool kbd, virt; struct dev *next; };
static struct dev *devs;
bool device_virtual(struct river_input_device_v1 *i) { struct dev *v = river_input_device_v1_get_user_data(i); return v && v->virt; }
static void dev_removed(void *d, struct river_input_device_v1 *i) {
	for (struct dev **p = &devs; *p; p = &(*p)->next) if (*p == d) { *p = (*p)->next; break; }
	free(d);
	river_input_device_v1_destroy(i);
}
static void dev_type(void *d, struct river_input_device_v1 *i, uint32_t t) {
	((struct dev *)d)->kbd = t == RIVER_INPUT_DEVICE_V1_TYPE_KEYBOARD;
	if (((struct dev *)d)->kbd) river_input_device_v1_set_repeat_info(i, rep_rate, rep_delay);
}
static void dev_name(void *d, struct river_input_device_v1 *i, const char *n) { ((struct dev *)d)->virt = n && strstr(n, "virtual_keyboard"); }
static const struct river_input_device_v1_listener dev_l = { .removed = dev_removed, .type = dev_type, .name = dev_name };
static void mgr_finished(void *d, struct river_input_manager_v1 *m) { river_input_manager_v1_destroy(m); }
static void mgr_device(void *d, struct river_input_manager_v1 *m, struct river_input_device_v1 *i) {
	struct dev *v = calloc(1, sizeof *v);
	*v = (struct dev){ .i = i, .next = devs };
	devs = v;
	river_input_device_v1_add_listener(i, &dev_l, v);
}
static const struct river_input_manager_v1_listener mgr_l = { .finished = mgr_finished, .input_device = mgr_device };
void devices_input(struct river_input_manager_v1 *m) { river_input_manager_v1_add_listener(m, &mgr_l, NULL); }

// ---- libinput

static void r_done(void *d, struct river_libinput_result_v1 *r) {} // evento destrutor: a libwayland ja libera
static const struct river_libinput_result_v1_listener res_l = { .success = r_done, .unsupported = r_done, .invalid = r_done };
static void quiet(struct river_libinput_result_v1 *r) { river_libinput_result_v1_add_listener(r, &res_l, NULL); }

// O river conta o que cada aparelho aceita ao aparecer; guardado, da para reaplicar quando a configuracao muda.
struct lid { struct river_libinput_device_v1 *i; bool touch, natural, left, middle, dwt, applied; uint32_t accel, scroll, click, events; struct lid *next; };
static struct lid *lids;
static struct kind *kind_of(struct lid *l) { return l->touch ? &pad : &mouse; }
static void ap_tap(struct lid *l) {
	if (!l->touch) return;
	quiet(river_libinput_device_v1_set_tap(l->i, tap));
	if (pad.drag >= 0) quiet(river_libinput_device_v1_set_drag(l->i, pad.drag));
}
static void ap_accel(struct lid *l) {
	struct kind *k = kind_of(l);
	if (!l->accel) return;
	if (k->accel >= 0) quiet(river_libinput_device_v1_set_accel_profile(l->i, k->accel));
	else if (l->applied && l->accel & RIVER_LIBINPUT_DEVICE_V1_ACCEL_PROFILES_ADAPTIVE) quiet(river_libinput_device_v1_set_accel_profile(l->i, RIVER_LIBINPUT_DEVICE_V1_ACCEL_PROFILE_ADAPTIVE));
	struct wl_array a = { .size = sizeof k->speed, .alloc = sizeof k->speed, .data = &k->speed };
	quiet(river_libinput_device_v1_set_accel_speed(l->i, &a));
}
static void ap_natural(struct lid *l) { if (l->natural) quiet(river_libinput_device_v1_set_natural_scroll(l->i, kind_of(l)->natural)); }
// "-1" so vira o padrao de fabrica depois de o Painel de Controle ter mexido (applied)
static int val(struct lid *l, int v, int dflt) { return v >= 0 ? v : l->applied ? dflt : -1; }
static void ap_left(struct lid *l) { int v = val(l, kind_of(l)->left, 0); if (l->left && v >= 0) quiet(river_libinput_device_v1_set_left_handed(l->i, v)); }
static void ap_middle(struct lid *l) { int v = val(l, kind_of(l)->middle, 0); if (l->middle && v >= 0) quiet(river_libinput_device_v1_set_middle_emulation(l->i, v)); }
static void ap_dwt(struct lid *l) { int v = val(l, kind_of(l)->dwt, 1); if (l->dwt && v >= 0) quiet(river_libinput_device_v1_set_dwt(l->i, v)); }
static void ap_scroll(struct lid *l) { int v = kind_of(l)->scroll; if (v >= 0 && l->scroll & v) quiet(river_libinput_device_v1_set_scroll_method(l->i, v)); }
static void ap_click(struct lid *l) { int v = kind_of(l)->click; if (v >= 0 && l->click & v) quiet(river_libinput_device_v1_set_click_method(l->i, v)); }
static void ap_events(struct lid *l) { int v = val(l, kind_of(l)->off, 0); if (l->touch && v >= 0 && l->events & 1) quiet(river_libinput_device_v1_set_send_events(l->i, v)); }
void devices_apply(void) {
	for (struct dev *v = devs; v; v = v->next) if (v->kbd) river_input_device_v1_set_repeat_info(v->i, rep_rate, rep_delay);
	for (struct lid *l = lids; l; l = l->next) {
		l->applied = true;
		ap_tap(l); ap_accel(l); ap_natural(l); ap_left(l); ap_middle(l); ap_dwt(l); ap_scroll(l); ap_click(l); ap_events(l);
	}
}
static void li_removed(void *d, struct river_libinput_device_v1 *i) {
	for (struct lid **p = &lids; *p; p = &(*p)->next) if (*p == d) { *p = (*p)->next; break; }
	free(d);
	river_libinput_device_v1_destroy(i);
}
#define SUPPORT(name, field, type) static void li_##name(void *d, struct river_libinput_device_v1 *i, type v) { ((struct lid *)d)->field = v; ap_##name(d); }
static void li_tap(void *d, struct river_libinput_device_v1 *i, int32_t fingers) { ((struct lid *)d)->touch = fingers > 0; ap_tap(d); } // vem cedo: distingue touchpad de mouse
SUPPORT(accel, accel, uint32_t)
SUPPORT(natural, natural, int32_t)
SUPPORT(left, left, int32_t)
SUPPORT(middle, middle, int32_t)
SUPPORT(dwt, dwt, int32_t)
SUPPORT(scroll, scroll, uint32_t)
SUPPORT(click, click, uint32_t)
static void li_events(void *d, struct river_libinput_device_v1 *i, uint32_t v) { ((struct lid *)d)->events = v; } // antes do tap: aplicado no fim
static void nop() {}
static struct river_libinput_device_v1_listener li_l;
static void cfg_finished(void *d, struct river_libinput_config_v1 *c) { river_libinput_config_v1_destroy(c); }
static void cfg_device(void *d, struct river_libinput_config_v1 *c, struct river_libinput_device_v1 *i) {
	struct lid *l = calloc(1, sizeof *l);
	l->i = i;
	l->next = lids;
	lids = l;
	river_libinput_device_v1_add_listener(i, &li_l, l);
}
static const struct river_libinput_config_v1_listener cfg_l = { .finished = cfg_finished, .libinput_device = cfg_device };
void devices_libinput(struct river_libinput_config_v1 *c) {
	void (**f)(void) = (void *)&li_l; // eventos que nao interessam
	for (size_t i = 0; i < sizeof li_l / sizeof *f; i++) f[i] = (void (*)(void))nop;
	li_l.removed = li_removed;
	li_l.send_events_support = li_events;
	li_l.tap_support = li_tap;
	li_l.accel_profiles_support = li_accel;
	li_l.natural_scroll_support = li_natural;
	li_l.left_handed_support = li_left;
	li_l.middle_emulation_support = li_middle;
	li_l.dwt_support = li_dwt;
	li_l.scroll_method_support = li_scroll;
	li_l.click_method_support = li_click;
	river_libinput_config_v1_add_listener(c, &cfg_l, NULL);
}
