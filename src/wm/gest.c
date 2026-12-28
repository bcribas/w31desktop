// Gestos no touchpad: tres ou quatro dedos para os lados trocam de desktop, para cima abrem a tela de desktops.
// O river entrega os gestos so ao programa sob o ponteiro, entao o window manager le o touchpad por conta propria (sem tira-lo de ninguem).
// Quem deixa e' a regra 70-w31-touchpad.rules, que da acesso so a touchpads e so a quem esta sentado no computador.
#include <errno.h>
#include <fcntl.h>
#include <libinput.h>
#include <libudev.h>
#include <math.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include "wm.h"

enum { SPAN = 400, START = 14, UP = 100, SEL = 110 }; // na unidade da libinput, uns 10 por milimetro: um desktop inteiro, decidir a direcao, abrir a tela, andar na tela
static struct udev *udev;
static struct udev_monitor *mon;
static struct libinput *li;
static struct { char *node; struct libinput_device *d; } pads[8];
static uint32_t retry_at;
static bool reading;
static struct { bool on, done; int axis, sel; double x, y, v; uint32_t t; } g;
static int retries;

static int op(const char *path, int flags, void *d) { int f = open(path, flags | O_CLOEXEC); return f < 0 ? -errno : f; }
static void cl(int fd, void *d) { close(fd); }
static const struct libinput_interface li_if = { op, cl };

static bool wanted(void) { return conf.gestures && !devices_pad_off(); }
static void scan(void) {
	if (!wanted()) { retry_at = 0; return; }
	struct udev_enumerate *e = udev_enumerate_new(udev);
	udev_enumerate_add_match_subsystem(e, "input");
	udev_enumerate_add_match_property(e, "ID_INPUT_TOUCHPAD", "1");
	udev_enumerate_scan_devices(e);
	struct udev_list_entry *l;
	bool denied = false;
	udev_list_entry_foreach(l, udev_enumerate_get_list_entry(e)) {
		struct udev_device *u = udev_device_new_from_syspath(udev, udev_list_entry_get_name(l));
		const char *n = u ? udev_device_get_devnode(u) : NULL;
		int slot = -1;
		for (int i = 0; n && i < 8; i++) if (!pads[i].node) { if (slot < 0) slot = i; } else if (!strcmp(pads[i].node, n)) { slot = -1; break; }
		if (n && strstr(n, "/event") && slot >= 0) {
			if (access(n, R_OK | W_OK)) denied = true;
			else if ((pads[slot].d = libinput_path_add_device(li, n))) { libinput_device_ref(pads[slot].d); pads[slot].node = strdup(n); }
		}
		if (u) udev_device_unref(u);
	}
	udev_enumerate_unref(e);
	retry_at = denied && retries++ < 10 ? now_ms() + 3000 : 0; // recem-ligado: a permissao pode chegar um instante depois
	static bool told;
	if (denied && retries >= 10 && !told) { told = true; fprintf(stderr, "w31-wm: sem permissao para ler o touchpad: gestos desligados\n"); }
}
void gest_conf(void) { // com os gestos ou o touchpad desligados, nem abre o touchpad: cada toque nele acordaria o window manager
	if (!li || wanted() == reading) return;
	reading = wanted();
	if (reading) { retries = 0; scan(); return; }
	if (g.on) { g.on = false; anim_hand_end(false); }
	for (int i = 0; i < 8; i++) if (pads[i].node) {
		libinput_path_remove_device(pads[i].d);
		libinput_device_unref(pads[i].d);
		free(pads[i].node);
		pads[i].node = NULL; pads[i].d = NULL;
	}
}
void gest_init(void) {
	if (!(udev = udev_new()) || !(li = libinput_path_create_context(&li_if, NULL))) return;
	libinput_log_set_priority(li, LIBINPUT_LOG_PRIORITY_ERROR);
	if ((mon = udev_monitor_new_from_netlink(udev, "udev"))) { udev_monitor_filter_add_match_subsystem_devtype(mon, "input", NULL); udev_monitor_enable_receiving(mon); }
	reading = wanted();
	scan();
}

static bool ours(void) { // noutro terminal virtual (outra sessao) o touchpad nao e' nosso
	const char *vt = getenv("XDG_VTNR");
	char b[32] = "";
	int f = vt && *vt ? open("/sys/class/tty/tty0/active", O_RDONLY | O_CLOEXEC) : -1;
	if (f < 0) return true;
	ssize_t n = read(f, b, sizeof b - 1);
	close(f);
	return n < 4 || atoi(b + 3) == atoi(vt);
}
static void swipe(struct libinput_event_gesture *e, enum libinput_event_type type) {
	uint32_t t = libinput_event_gesture_get_time(e);
	if (type == LIBINPUT_EVENT_GESTURE_SWIPE_BEGIN) {
		g = (typeof(g)){ .on = libinput_event_gesture_get_finger_count(e) >= 3 && conf.gestures && !devices_pad_off() && !wm.locked && !wm.op.type && ours(), .t = t };
		return;
	}
	if (g.on && (wm.locked || wm.op.type)) { g.on = false; anim_hand_end(false); } // bloqueou, ou comecou a arrastar uma janela, no meio do gesto
	if (!g.on) return;
	if (type == LIBINPUT_EVENT_GESTURE_SWIPE_UPDATE) {
		double dx = libinput_event_gesture_get_dx_unaccelerated(e), dy = libinput_event_gesture_get_dy_unaccelerated(e), dt = t - g.t;
		g.x += dx; g.y += dy; g.t = t;
		if (dt > 0) g.v = g.v * .6 + dx / dt * .4;
		if (!g.axis && hypot(g.x, g.y) > START) g.axis = fabs(g.x) > fabs(g.y) ? 1 : 2;
		if (g.axis == 2 && !g.done && fabs(g.y) > UP) {
			g.done = true;
			if ((g.y < 0) != overview_active()) overview_toggle();
		}
		if (g.axis != 1) return;
		if (overview_active()) { // na tela de desktops: escolhe
			int n = (int)(g.x / SEL);
			for (; g.sel < n; g.sel++) overview_key(XKB_KEY_Left);
			for (; g.sel > n; g.sel--) overview_key(XKB_KEY_Right);
			g.done = true;
		} else if (anim_ms() && !g.done) anim_hand(-g.x / SPAN);
		return;
	}
	g.on = false; // os dedos sairam
	if (g.axis != 1 || g.done) { anim_hand_end(false); return; }
	double go = -g.x / SPAN;
	if (t - g.t > 80) g.v = 0; // parou antes de soltar
	bool yes = !libinput_event_gesture_get_cancelled(e) && (fabs(go) > .35 || (fabs(go) > .06 && fabs(g.v) > .5 && (g.v < 0) == (go > 0))); // longe, ou curto e rapido
	if (anim_ms()) anim_hand_end(yes);
	else if (yes) desk_go(wm.cur + (go > 0 ? 1 : -1));
}

int gest_poll(struct pollfd *p) {
	int n = 0;
	if (li) p[n++] = (struct pollfd){ libinput_get_fd(li), POLLIN, 0 };
	if (li && mon) p[n++] = (struct pollfd){ udev_monitor_get_fd(mon), POLLIN, 0 };
	return n;
}
int gest_timeout(void) { return !retry_at ? -1 : (int)(retry_at - now_ms()) < 0 ? 0 : (int)(retry_at - now_ms()); }
void gest_handle(struct pollfd *p, int n) {
	if (n > 0 && p[0].revents) {
		libinput_dispatch(li);
		for (struct libinput_event *e; (e = libinput_get_event(li)); libinput_event_destroy(e)) {
			enum libinput_event_type t = libinput_event_get_type(e);
			if (t == LIBINPUT_EVENT_GESTURE_SWIPE_BEGIN || t == LIBINPUT_EVENT_GESTURE_SWIPE_UPDATE || t == LIBINPUT_EVENT_GESTURE_SWIPE_END) swipe(libinput_event_get_gesture_event(e), t);
			else if (t == LIBINPUT_EVENT_DEVICE_REMOVED)
				for (int i = 0; i < 8; i++) if (pads[i].node && pads[i].d == libinput_event_get_device(e)) { libinput_device_unref(pads[i].d); free(pads[i].node); pads[i].node = NULL; pads[i].d = NULL; }
		}
	}
	if (n > 1 && p[1].revents) {
		struct udev_device *u = udev_monitor_receive_device(mon);
		const char *a = u ? udev_device_get_action(u) : NULL, *is = u ? udev_device_get_property_value(u, "ID_INPUT_TOUCHPAD") : NULL;
		if (a && strcmp(a, "remove") && is && *is == '1') { retries = 0; retry_at = now_ms() + 300; }
		if (u) udev_device_unref(u);
	}
	if (retry_at && (int)(now_ms() - retry_at) >= 0) scan();
}
