#include <errno.h>
#include <fcntl.h>
#include <linux/input-event-codes.h>
#include <locale.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <sys/inotify.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <glib.h>
#include "ui.h"
#include "xdg-shell-client-protocol.h"
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include "cursor-shape-v1-client-protocol.h"

static struct wl_display *dpy;
static struct wl_compositor *comp;
static struct xdg_wm_base *base;
static struct wl_seat *seat;
static struct wl_data_device_manager *ddm;
static struct wl_data_device *dd;
static struct wp_cursor_shape_manager_v1 *shapes;
static struct wp_cursor_shape_device_v1 *shape;
struct zwlr_layer_shell_v1 *ui_layer_shell;
static struct wl_list wins = { &wins, &wins };
static const char *appid;
static bool quit;
int ui_mods;
static uint32_t press_serial, enter_serial;

static void menu_key(uint32_t sym);
static void menu_end(int id);
static struct { struct uiwin *w; struct mitem *it; int n, sel; bool armed; menu_cb cb; void *d; } mn;

// ---- desenho e ciclo de vida

static void frame_done(void *d, struct wl_callback *cb, uint32_t t) { ((struct uiwin *)d)->frame = NULL; wl_callback_destroy(cb); }
static const struct wl_callback_listener frame_l = { frame_done };
static void paint_cb(cairo_t *c, double w, double h, void *d) { struct uiwin *u = d; u->op->draw(u, c); }
static void paint(struct uiwin *u) {
	u->dirty = false;
	scaler_draw(&u->sc, u->s, u->pw, u->ph, paint_cb, u);
	u->frame = wl_surface_frame(u->s);
	wl_callback_add_listener(u->frame, &frame_l, u);
	wl_surface_commit(u->s);
}
void ui_dirty(struct uiwin *u) { if (u) u->dirty = true; }

static void size_set(struct uiwin *u, int w, int h) {
	if (w == u->pw && h == u->ph) return;
	u->pw = w; u->ph = h;
	u->w = w / g_zoom; u->h = h / g_zoom;
	if (u->op->resized) u->op->resized(u);
}
static void xs_conf(void *d, struct xdg_surface *x, uint32_t serial) {
	struct uiwin *u = d;
	xdg_surface_ack_configure(x, serial);
	u->mapped = u->dirty = true;
}
static const struct xdg_surface_listener xs_l = { xs_conf };
static void top_conf(void *d, struct xdg_toplevel *t, int32_t w, int32_t h, struct wl_array *st) {
	struct uiwin *u = d;
	if (w > 0 && h > 0 && !u->fixed) size_set(u, w, h); // as de tamanho fixo mandam no proprio tamanho
	u->active = false;
	uint32_t *s;
	wl_array_for_each(s, st) if (*s == XDG_TOPLEVEL_STATE_ACTIVATED) u->active = true;
}
static void top_close(void *d, struct xdg_toplevel *t) { struct uiwin *u = d; if (u->op->close) u->op->close(u); else ui_close(u); }
static void top_bounds(void *d, struct xdg_toplevel *t, int32_t w, int32_t h) {}
static void top_caps(void *d, struct xdg_toplevel *t, struct wl_array *a) {}
static const struct xdg_toplevel_listener top_l = { top_conf, top_close, top_bounds, top_caps };

static void looks(void *d);
static void dens_changed(void *d) { ((struct uiwin *)d)->dirty = true; ui_timer(1, looks, NULL); }
static struct uiwin *win_alloc(const struct uiops *op, void *data, int w, int h) {
	struct uiwin *u = calloc(1, sizeof *u);
	u->op = op;
	u->data = data;
	u->w = u->lw = w; u->h = u->lh = h;
	u->pw = zi(w); u->ph = zi(h);
	u->s = wl_compositor_create_surface(comp);
	wl_surface_set_user_data(u->s, u);
	scaler_init(&u->sc, u->s, dens_changed, u);
	wl_list_insert(&wins, &u->link);
	return u;
}
struct uiwin *ui_open(const struct uiops *op, void *data, const char *title, int w, int h, struct uiwin *parent, bool fixed) {
	struct uiwin *u = win_alloc(op, data, w, h);
	u->xs = xdg_wm_base_get_xdg_surface(base, u->s);
	xdg_surface_add_listener(u->xs, &xs_l, u);
	u->top = xdg_surface_get_toplevel(u->xs);
	xdg_toplevel_add_listener(u->top, &top_l, u);
	xdg_toplevel_set_app_id(u->top, appid);
	xdg_toplevel_set_title(u->top, title);
	if (parent && parent->top) xdg_toplevel_set_parent(u->top, parent->top);
	if ((u->fixed = fixed)) {
		xdg_toplevel_set_min_size(u->top, u->pw, u->ph);
		xdg_toplevel_set_max_size(u->top, u->pw, u->ph);
	}
	wl_surface_commit(u->s);
	return u;
}
void ui_through(struct uiwin *u) { struct wl_region *r = wl_compositor_create_region(comp); wl_surface_set_input_region(u->s, r); wl_region_destroy(r); }
void ui_title(struct uiwin *u, const char *t) { xdg_toplevel_set_title(u->top, t); }
void ui_minimize(struct uiwin *u) { if (u->top) xdg_toplevel_set_minimized(u->top); }

static struct uiwin *pfocus, *kfocus;
static struct uiwin *click_win, *drop_w;
static struct { struct uiwin *w, *parent; double x, y; } pg;       // popup aberto que fecha ao clicar fora
static struct { uint32_t serial; struct uiwin *parent; double x, y; } shut; // o ultimo fechado por um clique nosso
static struct { struct offer *f; struct uiwin *w; double x, y; } drp; // soltura a espera dos dados
int ui_line = 3;
// So marca: a memoria e liberada no laco principal, fora de qualquer callback.
void ui_close(struct uiwin *u) {
	if (!u || u->dead) return;
	u->dead = true;
	if (pfocus == u) pfocus = NULL;
	if (kfocus == u) kfocus = NULL;
	if (click_win == u) click_win = NULL;
	if (drop_w == u) drop_w = NULL;
	if (pg.w == u) pg.w = NULL;
	if (pg.parent == u) pg.parent = NULL;
	if (shut.parent == u) shut.parent = NULL;
	if (drp.w == u) drp.w = NULL;
	wl_surface_set_user_data(u->s, NULL);
	if (u->frame) wl_callback_destroy(u->frame);
	if (u->pop) xdg_popup_destroy(u->pop);
	if (u->top) xdg_toplevel_destroy(u->top);
	if (u->xs) xdg_surface_destroy(u->xs);
	if (u->layer) zwlr_layer_surface_v1_destroy(u->layer);
	scaler_done(&u->sc);
	wl_surface_destroy(u->s);
}

void ui_move(struct uiwin *u) { if (u->top) xdg_toplevel_move(u->top, seat, press_serial); }
void ui_resize(struct uiwin *u, int w, int h) {
	if (u->lw == w && u->lh == h && u->pw == zi(w) && u->ph == zi(h)) return;
	u->lw = w; u->lh = h;
	size_set(u, zi(w), zi(h));
	u->w = w; u->h = h;
	if (u->top) { xdg_toplevel_set_min_size(u->top, u->pw, u->ph); xdg_toplevel_set_max_size(u->top, u->pw, u->ph); }
	if (u->layer) zwlr_layer_surface_v1_set_size(u->layer, u->pw, u->ph);
	u->dirty = true;
}
static void (*hook)(void);
void ui_hook(void (*cb)(void)) { hook = cb; }

// ---- layer-shell (avisos)
static void ly_conf(void *d, struct zwlr_layer_surface_v1 *l, uint32_t serial, uint32_t w, uint32_t h) {
	struct uiwin *u = d;
	zwlr_layer_surface_v1_ack_configure(l, serial);
	if (w && h) size_set(u, w, h);
	u->mapped = u->dirty = true;
}
static void ly_closed(void *d, struct zwlr_layer_surface_v1 *l) { struct uiwin *u = d; if (u->op->close) u->op->close(u); else ui_close(u); }
static const struct zwlr_layer_surface_v1_listener ly_l = { ly_conf, ly_closed };
static uint32_t outs[16]; // os monitores que o river ja pos em uso
static int nouts;
static void (*out_cb)(void);
void ui_on_output(void (*cb)(void)) { out_cb = cb; }
struct uiwin *ui_layer(const struct uiops *op, void *data, const char *ns, int w, int h, uint32_t anchor, int mt, int mr, int mb, int ml) {
	if (!ui_layer_shell || !nouts) return NULL; // sem monitor, o river poderia po-la num que ja se foi, e cair
	struct uiwin *u = win_alloc(op, data, w, h);
	u->layer = zwlr_layer_shell_v1_get_layer_surface(ui_layer_shell, u->s, NULL, anchor & LY_OVER ? ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY : ZWLR_LAYER_SHELL_V1_LAYER_TOP, ns);
	zwlr_layer_surface_v1_add_listener(u->layer, &ly_l, u);
	zwlr_layer_surface_v1_set_size(u->layer, u->pw, u->ph);
	zwlr_layer_surface_v1_set_anchor(u->layer, anchor & 15);
	zwlr_layer_surface_v1_set_margin(u->layer, mt, mr, mb, ml);
	wl_surface_commit(u->s);
	return u;
}

void ui_layer_margin(struct uiwin *u, int mt, int mr, int mb, int ml) { zwlr_layer_surface_v1_set_margin(u->layer, mt, mr, mb, ml); u->dirty = true; }

// ---- ponteiro

static double px, py;
static uint32_t cur_shape;
void ui_cursor(uint32_t s) {
	if (!shape || s == cur_shape) return;
	cur_shape = s;
	wp_cursor_shape_device_v1_set_shape(shape, enter_serial, s);
}
static void p_enter(void *d, struct wl_pointer *p, uint32_t ser, struct wl_surface *s, wl_fixed_t x, wl_fixed_t y) {
	pfocus = s ? wl_surface_get_user_data(s) : NULL;
	enter_serial = ser;
	cur_shape = 0;
	ui_cursor(WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT);
	px = wl_fixed_to_double(x) / g_zoom; py = wl_fixed_to_double(y) / g_zoom;
	if (pfocus && pfocus->op->motion) pfocus->op->motion(pfocus, px, py);
}
static void p_leave(void *d, struct wl_pointer *p, uint32_t ser, struct wl_surface *s) {
	struct uiwin *u = pfocus;
	pfocus = NULL;
	if (u && u->op->motion) u->op->motion(u, -1, -1);
}
static void p_motion(void *d, struct wl_pointer *p, uint32_t t, wl_fixed_t x, wl_fixed_t y) {
	px = wl_fixed_to_double(x) / g_zoom; py = wl_fixed_to_double(y) / g_zoom;
	if (pfocus && pfocus->op->motion) pfocus->op->motion(pfocus, px, py);
}
static void p_button(void *d, struct wl_pointer *p, uint32_t ser, uint32_t t, uint32_t b, uint32_t st) {
	static uint32_t lt, lb;
	static double lx, ly;
	bool down = st == WL_POINTER_BUTTON_STATE_PRESSED, dbl = false;
	if (down) press_serial = ser;
	if (down && pg.w && pfocus != pg.w) { // fora do popup, mas numa janela nossa: destes cliques o compositor nao avisa
		struct uiwin *u = pg.w;
		shut.serial = ser; shut.parent = pg.parent; shut.x = pg.x; shut.y = pg.y;
		if (u == mn.w) menu_end(MENU_NONE); else if (u->op->close) u->op->close(u); else ui_close(u);
	}
	if (!pfocus) return;
	if (down) {
		dbl = click_win == pfocus && lb == b && t - lt < (uint32_t)g_dbl && px - lx < 5 && lx - px < 5 && py - ly < 5 && ly - py < 5;
		click_win = dbl ? NULL : pfocus;
		lt = t; lb = b; lx = px; ly = py;
	}
	int n = b == BTN_LEFT ? 1 : b == BTN_MIDDLE ? 2 : b == BTN_RIGHT ? 3 : 0;
	if (n && pfocus->op->button) pfocus->op->button(pfocus, px, py, n, down, dbl);
}
static void p_axis(void *d, struct wl_pointer *p, uint32_t t, uint32_t a, wl_fixed_t v) {
	static double acc;
	static uint32_t last;
	if (a != WL_POINTER_AXIS_VERTICAL_SCROLL || !pfocus || !pfocus->op->wheel) return;
	double dv = wl_fixed_to_double(v);
	if (t - last > 300 || (acc > 0) != (dv > 0)) acc = 0;
	last = t;
	acc += dv;
	if (acc > -10 && acc < 10) return;
	int dir = acc > 0 ? 1 : -1;
	acc = 0;
	pfocus->op->wheel(pfocus, px, py, dir);
}
static const struct wl_pointer_listener ptr_l = { .enter = p_enter, .leave = p_leave, .motion = p_motion, .button = p_button, .axis = p_axis };

// ---- teclado

static struct xkb_context *xctx;
static struct xkb_state *xst;
static struct xkb_compose_state *xcomp;
static int rep_rate = 25, rep_delay = 400;
static uint32_t rep_key, rep_at;

static bool (*key_hook)(uint32_t, uint32_t, bool);
void ui_key_hook(bool (*cb)(uint32_t, uint32_t, bool)) { key_hook = cb; }
static bool hooked(uint32_t key, bool down) {
	if (!key_hook || !xst) return false;
	const xkb_keysym_t *s;
	int n = xkb_keymap_key_get_syms_by_level(xkb_state_get_keymap(xst), key + 8, xkb_state_key_get_layout(xst, key + 8), 0, &s);
	return n > 0 && key_hook(s[0], ui_mods, down);
}
static void key_do(uint32_t key) {
	if (!xst) return;
	uint32_t sym = xkb_state_key_get_one_sym(xst, key + 8);
	char utf[16] = "";
	xkb_state_key_get_utf8(xst, key + 8, utf, sizeof utf);
	if (xcomp && xkb_compose_state_feed(xcomp, sym) == XKB_COMPOSE_FEED_ACCEPTED) {
		enum xkb_compose_status cs = xkb_compose_state_get_status(xcomp);
		if (cs == XKB_COMPOSE_COMPOSING) return;
		if (cs == XKB_COMPOSE_COMPOSED) { xkb_compose_state_get_utf8(xcomp, utf, sizeof utf); sym = xkb_compose_state_get_one_sym(xcomp); }
		if (cs != XKB_COMPOSE_NOTHING) xkb_compose_state_reset(xcomp);
		if (cs == XKB_COMPOSE_CANCELLED) return;
	}
	if ((unsigned char)utf[0] < 32 || utf[0] == 127 || ui_mods & (UM_CTRL | UM_ALT | UM_SUPER)) utf[0] = 0;
	if (ui_menu_open()) menu_key(sym);
	else if (kfocus && kfocus->op->key) kfocus->op->key(kfocus, sym, ui_mods, utf);
}
static void kb_map(void *d, struct wl_keyboard *k, uint32_t f, int32_t fd, uint32_t size) {
	char *s = f == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 ? mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0) : MAP_FAILED;
	close(fd);
	if (s == MAP_FAILED) return;
	if (!xctx) {
		xctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
		const char *loc = getenv("LC_ALL") ?: getenv("LC_CTYPE") ?: getenv("LANG") ?: "C";
		struct xkb_compose_table *t = xkb_compose_table_new_from_locale(xctx, loc, XKB_COMPOSE_COMPILE_NO_FLAGS);
		if (t) { xcomp = xkb_compose_state_new(t, XKB_COMPOSE_STATE_NO_FLAGS); xkb_compose_table_unref(t); }
	}
	struct xkb_keymap *m = xkb_keymap_new_from_string(xctx, s, XKB_KEYMAP_FORMAT_TEXT_V1, 0);
	xkb_state_unref(xst);
	xst = m ? xkb_state_new(m) : NULL;
	xkb_keymap_unref(m);
	munmap(s, size);
}
void ui_app_id(const char *id) { appid = id; }
static void (*focus_cb)(struct uiwin *u);
void ui_on_focus(void (*cb)(struct uiwin *u)) { focus_cb = cb; }
static void kb_enter(void *d, struct wl_keyboard *k, uint32_t s, struct wl_surface *f, struct wl_array *a) {
	kfocus = f ? wl_surface_get_user_data(f) : NULL;
	if (kfocus && focus_cb) focus_cb(kfocus);
}
static void kb_leave(void *d, struct wl_keyboard *k, uint32_t s, struct wl_surface *f) { kfocus = NULL; rep_at = 0; }
static void kb_key(void *d, struct wl_keyboard *k, uint32_t s, uint32_t t, uint32_t key, uint32_t st) {
	if (st != WL_KEYBOARD_KEY_STATE_PRESSED) { if (key == rep_key) rep_at = 0; hooked(key, false); return; }
	press_serial = s;
	if (hooked(key, true)) return;
	if (rep_rate > 0 && xst && xkb_keymap_key_repeats(xkb_state_get_keymap(xst), key + 8)) { rep_key = key; rep_at = now_ms() + rep_delay; }
	key_do(key);
}
static void kb_mods(void *d, struct wl_keyboard *k, uint32_t s, uint32_t dep, uint32_t lat, uint32_t loc, uint32_t g) {
	if (!xst) return;
	xkb_state_update_mask(xst, dep, lat, loc, 0, 0, g);
	static const char *const n[] = { XKB_MOD_NAME_SHIFT, XKB_MOD_NAME_CTRL, XKB_MOD_NAME_ALT, XKB_MOD_NAME_LOGO };
	ui_mods = 0;
	for (int i = 0; i < 4; i++) if (xkb_state_mod_name_is_active(xst, n[i], XKB_STATE_MODS_EFFECTIVE) > 0) ui_mods |= 1 << i;
}
static void kb_rep(void *d, struct wl_keyboard *k, int32_t r, int32_t dl) { rep_rate = r; rep_delay = dl; }
static const struct wl_keyboard_listener kb_l = { kb_map, kb_enter, kb_leave, kb_key, kb_mods, kb_rep };

static void seat_caps(void *d, struct wl_seat *s, uint32_t c) {
	static struct wl_pointer *p;
	static struct wl_keyboard *k;
	if (!(c & WL_SEAT_CAPABILITY_POINTER) && p) { // o unico mouse dormiu ou foi tirado: este wl_pointer nao volta a vida com ele, e' preciso pedir outro
		p_leave(NULL, p, 0, NULL);
		if (shape) wp_cursor_shape_device_v1_destroy(shape);
		wl_pointer_release(p);
		shape = NULL;
		p = NULL;
	}
	if (!(c & WL_SEAT_CAPABILITY_KEYBOARD) && k) { kb_leave(NULL, k, 0, NULL); wl_keyboard_release(k); k = NULL; }
	if (c & WL_SEAT_CAPABILITY_POINTER && !p) {
		p = wl_seat_get_pointer(s);
		wl_pointer_add_listener(p, &ptr_l, NULL);
		if (shapes) shape = wp_cursor_shape_manager_v1_get_pointer(shapes, p);
	}
	if (c & WL_SEAT_CAPABILITY_KEYBOARD && !k) wl_keyboard_add_listener(k = wl_seat_get_keyboard(s), &kb_l, NULL);
}
static void seat_name(void *d, struct wl_seat *s, const char *n) {}
static const struct wl_seat_listener seat_l = { seat_caps, seat_name };

// ---- area de transferencia e arrastar

struct offer { struct wl_data_offer *o; char *mime[48]; int n; uint32_t src, act; };
static struct offer *sel_of, *dnd_of;
static uint32_t dnd_serial;
static double dnd_x, dnd_y;

static void of_mime(void *d, struct wl_data_offer *o, const char *m) { struct offer *f = d; if (f->n < 48) f->mime[f->n++] = strdup(m); }
static void of_src(void *d, struct wl_data_offer *o, uint32_t a) { ((struct offer *)d)->src = a; }
static void of_act(void *d, struct wl_data_offer *o, uint32_t a) { ((struct offer *)d)->act = a; }
static const struct wl_data_offer_listener of_l = { of_mime, of_src, of_act };
static void offer_free(struct offer **f) {
	if (!*f) return;
	wl_data_offer_destroy((*f)->o);
	for (int i = 0; i < (*f)->n; i++) free((*f)->mime[i]);
	free(*f);
	*f = NULL;
}
static bool offer_has(struct offer *f, const char *mime) {
	for (int i = 0; f && i < f->n; i++) if (!strcmp(f->mime[i], mime)) return true;
	return false;
}

struct rd { char *buf; size_t n; void (*cb)(const char *, void *); void *d; };
static void rd_read(int fd, void *data) {
	struct rd *r = data;
	char b[65536];
	ssize_t k = read(fd, b, sizeof b);
	if (k > 0 && r->n < 64 << 20) {
		r->buf = realloc(r->buf, r->n + k + 1);
		memcpy(r->buf + r->n, b, k);
		r->buf[r->n += k] = 0;
		return;
	}
	if (k < 0 && errno == EAGAIN) return;
	ui_fd(fd, NULL, NULL);
	close(fd);
	r->cb(r->buf, r->d); // NULL: nada veio
	free(r->buf);
	free(r);
}
static bool offer_read(struct offer *f, const char *mime, void (*cb)(const char *, void *), void *d) {
	int p[2];
	if (!offer_has(f, mime) || pipe2(p, O_CLOEXEC | O_NONBLOCK) < 0) return false;
	wl_data_offer_receive(f->o, mime, p[1]);
	wl_display_flush(dpy);
	close(p[1]);
	struct rd *r = calloc(1, sizeof *r);
	r->cb = cb;
	r->d = d;
	ui_fd(p[0], rd_read, r);
	return true;
}
bool ui_clip_has(const char *mime) { return offer_has(sel_of, mime); }
void ui_paste_as(const char *mime, void (*cb)(const char *, void *), void *d) { offer_read(sel_of, mime, cb, d); }
static struct { void (*cb)(const char *, void *); void *d; } pst;
static void pasted(const char *s, void *d) { void (*cb)(const char *, void *) = pst.cb; pst.cb = NULL; if (s && cb) cb(s, pst.d); }
void ui_paste(void (*cb)(const char *, void *), void *d) {
	if (pst.cb) return;
	pst.cb = cb; pst.d = d;
	if (!offer_read(sel_of, "text/plain;charset=utf-8", pasted, NULL)) pst.cb = NULL;
}

// recebendo
static void dnd_over(void) {
	if (!dnd_of || !drop_w) return;
	uint32_t a = 0, src = dnd_of->src ? dnd_of->src : DA_COPY;
	if (drop_w->op->drag_over && offer_has(dnd_of, "text/uri-list")) a = drop_w->op->drag_over(drop_w, dnd_x, dnd_y, src);
	wl_data_offer_accept(dnd_of->o, dnd_serial, a ? "text/uri-list" : NULL);
	if (wl_data_offer_get_version(dnd_of->o) >= 3) wl_data_offer_set_actions(dnd_of->o, a, a);
	else dnd_of->act = a;
}
static void dd_offer(void *d, struct wl_data_device *v, struct wl_data_offer *o) {
	struct offer *f = calloc(1, sizeof *f);
	f->o = o;
	wl_data_offer_add_listener(o, &of_l, f);
}
static void dd_enter(void *d, struct wl_data_device *v, uint32_t s, struct wl_surface *f, wl_fixed_t x, wl_fixed_t y, struct wl_data_offer *o) {
	offer_free(&dnd_of);
	dnd_of = o ? wl_data_offer_get_user_data(o) : NULL;
	dnd_serial = s;
	drop_w = f ? wl_surface_get_user_data(f) : NULL;
	dnd_x = wl_fixed_to_double(x) / g_zoom; dnd_y = wl_fixed_to_double(y) / g_zoom;
	dnd_over();
}
static void dnd_out(void) { if (drop_w && drop_w->op->drag_over) drop_w->op->drag_over(drop_w, -1, -1, 0); }
static void dd_leave(void *d, struct wl_data_device *v) {
	dnd_out();
	drop_w = NULL;
	offer_free(&dnd_of);
}
static void dd_motion(void *d, struct wl_data_device *v, uint32_t t, wl_fixed_t x, wl_fixed_t y) {
	dnd_x = wl_fixed_to_double(x) / g_zoom; dnd_y = wl_fixed_to_double(y) / g_zoom;
	dnd_over();
}
static void dropped(const char *s, void *d) {
	uint32_t a = drp.f->act;
	if (s && a && drp.w && drp.w->op->dropped) drp.w->op->dropped(drp.w, drp.x, drp.y, a, s);
	if (wl_data_offer_get_version(drp.f->o) >= 3) wl_data_offer_finish(drp.f->o);
	offer_free(&drp.f);
}
static void dd_drop(void *d, struct wl_data_device *v) {
	dnd_out();
	if (!dnd_of || drp.f) return;
	drp.f = dnd_of;
	drp.w = drop_w;
	drp.x = dnd_x; drp.y = dnd_y;
	dnd_of = NULL;
	if (!drp.f->act || !offer_read(drp.f, "text/uri-list", dropped, NULL)) offer_free(&drp.f);
}
static void dd_sel(void *d, struct wl_data_device *v, struct wl_data_offer *o) {
	offer_free(&sel_of);
	sel_of = o ? wl_data_offer_get_user_data(o) : NULL;
}
static const struct wl_data_device_listener dd_l = { dd_offer, dd_enter, dd_leave, dd_motion, dd_drop, dd_sel };

// oferecendo
struct src { struct wl_data_source *s; char *mime[8], *data[8]; int n; uint32_t act; struct wl_surface *icon; void (*done)(uint32_t, void *); void *d; };
static struct src *cur_drag;
struct wjob { int fd; char *s; };
static void *wjob_run(void *p) { // quem le pode ser esta mesma janela: escrever aqui dentro travaria os dois lados
	struct wjob *j = p;
	for (size_t o = 0, n = strlen(j->s); o < n;) { ssize_t k = write(j->fd, j->s + o, n - o); if (k <= 0) break; o += k; }
	close(j->fd);
	free(j->s);
	free(j);
	return NULL;
}
static void src_free(struct src *s) {
	wl_data_source_destroy(s->s);
	if (s->icon) wl_surface_destroy(s->icon);
	for (int i = 0; i < s->n; i++) { free(s->mime[i]); free(s->data[i]); }
	if (cur_drag == s) cur_drag = NULL;
	free(s);
}
static void so_target(void *d, struct wl_data_source *s, const char *m) {}
static void so_send(void *d, struct wl_data_source *s, const char *m, int32_t fd) {
	struct src *r = d;
	for (int i = 0; i < r->n; i++) if (!strcmp(r->mime[i], m)) {
		struct wjob *j = malloc(sizeof *j);
		pthread_t t;
		*j = (struct wjob){ fd, strdup(r->data[i]) };
		if (!pthread_create(&t, NULL, wjob_run, j)) { pthread_detach(t); return; }
		free(j->s); free(j);
		break;
	}
	close(fd);
}
static void src_end(struct src *r, uint32_t act) {
	void (*done)(uint32_t, void *) = r->done;
	void *d = r->d;
	src_free(r);
	if (done) done(act, d);
}
static void so_cancel(void *d, struct wl_data_source *s) { src_end(d, 0); }
static void so_dropped(void *d, struct wl_data_source *s) {}
static void so_fin(void *d, struct wl_data_source *s) { src_end(d, ((struct src *)d)->act ? ((struct src *)d)->act : DA_COPY); }
static void so_act(void *d, struct wl_data_source *s, uint32_t a) { ((struct src *)d)->act = a; }
static const struct wl_data_source_listener so_l = { so_target, so_send, so_cancel, so_dropped, so_fin, so_act };
static struct src *src_new(const struct clip *c, int n) {
	struct src *s = calloc(1, sizeof *s);
	s->s = wl_data_device_manager_create_data_source(ddm);
	wl_data_source_add_listener(s->s, &so_l, s);
	for (int i = 0; i < n && i < 8; i++) { s->mime[i] = strdup(c[i].mime); s->data[i] = strdup(c[i].data); s->n++; wl_data_source_offer(s->s, c[i].mime); }
	return s;
}
void ui_copy(const struct clip *c, int n) { if (ddm && dd) wl_data_device_set_selection(dd, src_new(c, n)->s, press_serial); }
bool ui_drag(struct uiwin *from, const struct clip *c, int n, uint32_t actions, draw_fn icon, int iw, int ih, void (*done)(uint32_t, void *), void *d) {
	if (!ddm || !dd || cur_drag) return false;
	struct src *s = cur_drag = src_new(c, n);
	s->done = done;
	s->d = d;
	if (wl_data_source_get_version(s->s) >= 3) wl_data_source_set_actions(s->s, actions);
	s->icon = wl_compositor_create_surface(comp);
	wl_data_device_start_drag(dd, s->s, from->s, s->icon, press_serial);
	surface_draw(s->icon, zi(iw), zi(ih), 1, icon, d);
	wl_surface_commit(s->icon);
	return true;
}

// ---- configuracao mudada por outro programa (Painel de Controle)

static void (*conf_hook)(const char *);
static double want_zoom = 1;
struct wl_display *ui_display(void) { return dpy; }
void ui_on_config(void (*cb)(const char *)) { conf_hook = cb; }
static void font_cb(const char *sec, const char *k, const char *v) {
	if (!*sec && !strcmp(k, "font")) g_font = strdup(v);
	if (!*sec && !strcmp(k, "smooth-fonts")) g_smooth = atoi(v);
	if (!*sec && !strcmp(k, "zoom")) want_zoom = zoom_parse(v);
	if (!strcmp(sec, "input") && !strcmp(k, "double-click") && atoi(v) >= 100) g_dbl = atoi(v);
}
static void looks(void *d) { // outro tamanho ou outra escala: os icones guardados sao do tamanho errado
	struct uiwin *u;
	icons_reload();
	wl_list_for_each(u, &wins, link) u->dirty = true;
	if (conf_hook) conf_hook("icons.ini");
}
static void zoom_set(double z) { // com tudo aberto; as janelas que se redimensionam, quem ajusta e' o window manager
	if (z == g_zoom) return;
	struct uiwin *u, *v[64];
	int n = 0;
	ui_menu_close();
	wl_list_for_each(u, &wins, link) if (!u->dead && n < 64) v[n++] = u;
	for (int i = 0; i < n; i++) if (v[i]->pop && !v[i]->dead) { if (v[i]->op->close) v[i]->op->close(v[i]); else ui_close(v[i]); }
	g_zoom = z;
	for (int i = 0; i < n; i++) if (!v[i]->dead) {
		if (v[i]->fixed || v[i]->layer) ui_resize(v[i], v[i]->lw, v[i]->lh);
		else { v[i]->w = v[i]->pw / z; v[i]->h = v[i]->ph / z; if (v[i]->op->resized) v[i]->op->resized(v[i]); }
	}
	looks(NULL);
}
static void conf_file(const char *f) {
	if (!strcmp(f, "colors.ini")) colors_load();
	else if (!strcmp(f, "icons.ini")) icons_reload();
	else if (!strcmp(f, "wm.ini")) { char *p = config_path("wm.ini"); g_font = "Liberation Sans"; g_dbl = 500; g_smooth = true; want_zoom = 1; ini_read(p, font_cb); free(p); zoom_set(want_zoom); }
	else if (!conf_hook) return;
	struct uiwin *u;
	wl_list_for_each(u, &wins, link) u->dirty = true;
	if (conf_hook) conf_hook(f);
}
static int conf_fd = -1;
static bool conf_add(void) {
	char *p = config_path("");
	bool ok = inotify_add_watch(conf_fd, p, IN_CLOSE_WRITE | IN_MOVED_TO | IN_DELETE | IN_DELETE_SELF | IN_MOVE_SELF) >= 0;
	free(p);
	return ok;
}
static void conf_again(void *d) { // a pasta inteira foi trocada (backup restaurado, por exemplo): espera a nova e rele tudo. Nao a cria, para nao atrapalhar quem esta trocando
	static const char *const all[] = { "colors.ini", "icons.ini", "wm.ini", "bar.ini", "power.ini", "saver.ini", "sounds.ini", "fileman.ini", "night.ini" };
	if (!conf_add()) { ui_timer(1000, conf_again, NULL); return; }
	for (size_t i = 0; i < sizeof all / sizeof *all; i++) conf_file(all[i]);
}
static void conf_read(int fd, void *d) {
	char b[4096] __attribute__((aligned(8)));
	ssize_t n = read(fd, b, sizeof b);
	for (char *p = b; n > 0 && p < b + n;) {
		struct inotify_event *e = (void *)p;
		p += sizeof *e + e->len;
		if (e->mask & IN_MOVE_SELF) inotify_rm_watch(fd, e->wd);
		if (e->mask & (IN_MOVE_SELF | IN_DELETE_SELF)) ui_timer(300, conf_again, NULL);
		if (e->len) conf_file(e->name);
	}
}
static void conf_watch(void) {
	char *p = config_path("");
	mkdir(p, 0700);
	free(p);
	conf_fd = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
	if (conf_fd >= 0 && conf_add()) ui_fd(conf_fd, conf_read, NULL);
}

// ---- inicio e laco principal

static void base_ping(void *d, struct xdg_wm_base *b, uint32_t s) { xdg_wm_base_pong(b, s); }
static const struct xdg_wm_base_listener base_l = { base_ping };
static void on_global(void *d, struct wl_registry *r, uint32_t n, const char *i, uint32_t v) {
#define G(var, iface, want) if (!strcmp(i, iface.name)) var = wl_registry_bind(r, n, &iface, v < want ? v : want)
	G(comp, wl_compositor_interface, 4);
	G(g_shm, wl_shm_interface, 1);
	G(base, xdg_wm_base_interface, 5);
	G(ddm, wl_data_device_manager_interface, 3);
	G(shapes, wp_cursor_shape_manager_v1_interface, 1);
	G(ui_layer_shell, zwlr_layer_shell_v1_interface, 1);
	if (!strcmp(i, "wl_output") && nouts < 16) { outs[nouts++] = n; if (out_cb) out_cb(); }
	scale_global(r, n, i);
	if (!strcmp(i, "wl_seat") && !seat) seat = wl_registry_bind(r, n, &wl_seat_interface, v < 4 ? v : 4);
}
static void on_global_rm(void *d, struct wl_registry *r, uint32_t n) { for (int k = 0; k < nouts; k++) if (outs[k] == n) outs[k--] = outs[--nouts]; }
static const struct wl_registry_listener reg_l = { on_global, on_global_rm };

bool ui_init(const char *id) {
	appid = id;
	setlocale(LC_ALL, ""); setlocale(LC_NUMERIC, "C"); // datas e ordem alfabetica do usuario; numeros dos .ini e dos comandos sempre com ponto
	signal(SIGCHLD, SIG_IGN);
	signal(SIGPIPE, SIG_IGN);
	util_init();
	colors_load();
	char *p = config_path("wm.ini");
	if (!ini_read(p, font_cb)) ini_read(W31_DATADIR "/wm.ini", font_cb);
	free(p);
	g_zoom = want_zoom;
	if (!(dpy = wl_display_connect(NULL))) { fprintf(stderr, "%s: sem servidor Wayland\n", id); return false; }
	wl_registry_add_listener(wl_display_get_registry(dpy), &reg_l, NULL);
	wl_display_roundtrip(dpy);
	if (!comp || !g_shm || !base || !seat) { fprintf(stderr, "%s: compositor sem xdg-shell\n", id); return false; }
	xdg_wm_base_add_listener(base, &base_l, NULL);
	if (ddm) wl_data_device_add_listener(dd = wl_data_device_manager_get_data_device(ddm, seat), &dd_l, NULL);
	wl_seat_add_listener(seat, &seat_l, NULL);
	conf_watch();
	return true;
}

enum { NFD = 64, NTM = 32, NGP = 64 };
static struct { int fd; void (*cb)(int, void *); void *d; } fds[NFD];
void ui_fd(int fd, void (*cb)(int, void *), void *d) {
	int free_i = -1;
	for (int i = 0; i < NFD; i++) {
		if (fds[i].cb && fds[i].fd == fd) { fds[i].cb = cb; fds[i].d = d; return; }
		if (!fds[i].cb && free_i < 0) free_i = i;
	}
	if (cb && free_i >= 0) { fds[free_i].fd = fd; fds[free_i].cb = cb; fds[free_i].d = d; }
}
static struct { uint32_t at; void (*cb)(void *); void *d; } timers[NTM];
void ui_timer(int ms, void (*cb)(void *), void *d) {
	int k = -1;
	for (int i = 0; i < NTM; i++) if (timers[i].cb == cb) k = i;
	for (int i = 0; i < NTM && k < 0 && ms >= 0; i++) if (!timers[i].cb) k = i;
	if (k < 0) return;
	timers[k].cb = ms < 0 ? NULL : cb;
	timers[k].d = d;
	timers[k].at = now_ms() + ms;
}
void ui_quit(void) { quit = true; }
bool ui_fitting(void) {
	static int on = -1;
	if (on < 0) { const char *f = getenv("W31_FITS"); on = f && *f; }
	return on;
}
void ui_misfit(const char *t, ...) {
	FILE *f = ui_fitting() ? fopen(getenv("W31_FITS"), "a") : NULL;
	if (!f) return;
	va_list a;
	va_start(a, t);
	vfprintf(f, t, a);
	va_end(a);
	fputc('\n', f);
	fclose(f);
}

void ui_run(void) {
	GMainContext *gc = g_main_context_default(); // GIO e comandos externos vivem no mesmo laco
	g_main_context_acquire(gc);
	while (!quit) {
		struct uiwin *u, *t;
		bool any = false;
		wl_list_for_each_safe(u, t, &wins, link) {
			if (u->dead) { wl_list_remove(&u->link); free(u); continue; }
			any = true;
			if (u->mapped && u->dirty && !u->frame) paint(u);
		}
		if (!any) break;
		if (hook) hook();
		while (wl_display_prepare_read(dpy)) wl_display_dispatch_pending(dpy);
		if (wl_display_flush(dpy) < 0 && errno != EAGAIN) { wl_display_cancel_read(dpy); break; }
		uint32_t now = now_ms();
		int to = -1;
		for (int i = -1; i < NTM; i++) { // -1: repeticao de tecla
			uint32_t at = i < 0 ? rep_at : timers[i].at;
			if (i < 0 ? !rep_at : !timers[i].cb) continue;
			int left = (int)(at - now) < 0 ? 0 : (int)(at - now);
			if (to < 0 || left < to) to = left;
		}
		struct pollfd p[1 + NFD + NGP] = { { wl_display_get_fd(dpy), POLLIN, 0 } };
		int n = 1, prio, gto;
		g_main_context_prepare(gc, &prio);
		for (int i = 0; i < NFD; i++) if (fds[i].cb) p[n++] = (struct pollfd){ fds[i].fd, POLLIN, 0 };
		GPollFD *gp = (GPollFD *)(p + n); // mesmo formato de struct pollfd
		int gn = g_main_context_query(gc, prio, &gto, gp, NGP);
		if (gn > NGP) gn = NGP;
		if (gto >= 0 && (to < 0 || gto < to)) to = gto;
		int r = poll(p, n + gn, to);
		if (r > 0 && p[0].revents) { if (wl_display_read_events(dpy) < 0) break; }
		else wl_display_cancel_read(dpy);
		if (wl_display_dispatch_pending(dpy) < 0) break;
		for (int k = 1; r > 0 && k < n; k++) if (p[k].revents)
			for (int i = 0; i < NFD; i++) if (fds[i].cb && fds[i].fd == p[k].fd) { fds[i].cb(fds[i].fd, fds[i].d); break; }
		if (g_main_context_check(gc, prio, gp, gn)) g_main_context_dispatch(gc);
		now = now_ms();
		for (int i = 0; i < NTM; i++) if (timers[i].cb && (int)(timers[i].at - now) <= 0) {
			void (*cb)(void *) = timers[i].cb;
			timers[i].cb = NULL;
			cb(timers[i].d);
		}
		if (rep_at && (int)(rep_at - now) <= 0) { rep_at = now + 1000 / (rep_rate > 0 ? rep_rate : 25); key_do(rep_key); }
	}
	if (wl_display_get_error(dpy) == EPROTO) fprintf(stderr, "%s: erro de protocolo\n", appid);
	wl_display_flush(dpy);
}

// ---- menus (xdg_popup)

enum { MI_H = 19, MI_SEP = 7 };
bool ui_menu_open(void) { return mn.w != NULL; }
static int mi_h(int i) { return mn.it[i].label ? MI_H : MI_SEP; }

static void menu_end(int id) {
	menu_cb cb = mn.cb;
	void *d = mn.d;
	ui_menu_close();
	if (cb) cb(id, d);
}
void ui_menu_close(void) {
	if (!mn.w) return;
	ui_close(mn.w);
	mn.w = NULL;
	mn.cb = NULL;
	for (int i = 0; i < mn.n; i++) { free((char *)mn.it[i].label); free((char *)mn.it[i].accel); }
	free(mn.it);
	mn.it = NULL;
	mn.n = 0;
}
static void menu_draw(struct uiwin *u, cairo_t *c) {
	d_rect(c, COL(MENU), 0, 0, u->w, u->h);
	d_box(c, COL(FRAME), 0, 0, u->w, u->h);
	int y = 1;
	for (int i = 0; i < mn.n; y += mi_h(i++)) {
		struct mitem *m = &mn.it[i];
		if (!m->label) { d_hline(c, COL(FRAME), 1, y + MI_SEP / 2, u->w - 2); continue; }
		bool sel = i == mn.sel, off = m->flags & MF_OFF;
		if (sel) d_rect(c, COL(HILITE), 1, y, u->w - 2, MI_H);
		uint32_t fg = off ? (sel ? COL(FACE) : COL(GRAYTEXT)) : sel ? COL(HILITETEXT) : COL(MENUTEXT);
		d_rgb(c, fg);
		d_text(c, m->label, FT_BOLD | FT_MNEM, 19, y, u->w - 24, MI_H, AL_LEFT);
		if (m->accel) d_text(c, m->accel, FT_BOLD, 19, y, u->w - 19 - 14, MI_H, AL_RIGHT);
		if (m->flags & MF_CHECK) for (int k = 0; k < 7; k++) d_rect(c, fg, 6 + k, y + 9 + (k < 3 ? k : 4 - k), 1, 2);
	}
}
static int menu_at(double x, double y) {
	if (x < 0 || x >= mn.w->w) return -1;
	double yy = 1;
	for (int i = 0; i < mn.n; yy += mi_h(i++)) if (y >= yy && y < yy + mi_h(i)) return mn.it[i].label ? i : -1;
	return -1;
}
static void menu_motion(struct uiwin *u, double x, double y) {
	int i = menu_at(x, y);
	if (i >= 0) mn.armed = true;
	if (i != mn.sel) { mn.sel = i; ui_dirty(u); }
}
static void menu_button(struct uiwin *u, double x, double y, int b, bool down, bool dbl) {
	int i = menu_at(x, y);
	if (down) { mn.armed = true; return; }
	if (!mn.armed || i < 0) return; // soltar logo apos abrir nao escolhe nada
	if (!(mn.it[i].flags & MF_OFF)) menu_end(mn.it[i].id);
}
static void menu_key(uint32_t sym) {
	int d = sym == XKB_KEY_Down ? 1 : sym == XKB_KEY_Up ? -1 : 0;
	if (d && mn.n) {
		int i = mn.sel < 0 ? (d > 0 ? -1 : mn.n) : mn.sel;
		do i = (i + d + mn.n) % mn.n; while (!mn.it[i].label);
		mn.sel = i;
		ui_dirty(mn.w);
	} else if (sym == XKB_KEY_Escape) menu_end(MENU_NONE);
	else if (sym == XKB_KEY_Left) menu_end(MENU_LEFT);
	else if (sym == XKB_KEY_Right) menu_end(MENU_RIGHT);
	else if (sym == XKB_KEY_Return || sym == XKB_KEY_KP_Enter) {
		if (mn.sel >= 0 && !(mn.it[mn.sel].flags & MF_OFF)) menu_end(mn.it[mn.sel].id);
	} else if (sym > 32 && sym < 127) {
		for (int i = 0; i < mn.n; i++) if (mnemonic(mn.it[i].label) == (char)(sym >= 'A' && sym <= 'Z' ? sym + 32 : sym)) {
			if (!(mn.it[i].flags & MF_OFF)) menu_end(mn.it[i].id);
			return;
		}
	}
}
static const struct uiops menu_ops = { .draw = menu_draw, .motion = menu_motion, .button = menu_button };
static void pop_conf(void *d, struct xdg_popup *p, int32_t x, int32_t y, int32_t w, int32_t h) {}
static void pop_done(void *d, struct xdg_popup *p) { struct uiwin *u = d; if (mn.w == u) menu_end(MENU_NONE); else if (u->op->close) u->op->close(u); else ui_close(u); }
static void pop_repos(void *d, struct xdg_popup *p, uint32_t t) {}
static const struct xdg_popup_listener pop_l = { pop_conf, pop_done, pop_repos };

void ui_reopen(void) { shut.parent = NULL; }
bool ui_shut(struct uiwin *parent, double x, double y) { return shut.parent == parent && shut.serial == press_serial && shut.x == x && shut.y == y; }
struct uiwin *ui_popup(struct uiwin *parent, const struct uiops *op, void *data, double x, double y, int w, int h, bool above, bool grab) {
	if (grab && ui_shut(parent, x, y)) return NULL;
	struct uiwin *u = win_alloc(op, data, w, h);
	u->xs = xdg_wm_base_get_xdg_surface(base, u->s);
	xdg_surface_add_listener(u->xs, &xs_l, u);
	struct xdg_positioner *p = xdg_wm_base_create_positioner(base);
	xdg_positioner_set_size(p, u->pw, u->ph);
	// a ancora cobre a altura da barra, para o menu virar para cima quando ela esta embaixo
	bool bar = y >= parent->h - 1;
	xdg_positioner_set_anchor_rect(p, zi(x), bar ? 0 : zi(y), 1, bar ? parent->ph : 1);
	xdg_positioner_set_anchor(p, above ? XDG_POSITIONER_ANCHOR_TOP_LEFT : bar ? XDG_POSITIONER_ANCHOR_BOTTOM_LEFT : XDG_POSITIONER_ANCHOR_TOP_LEFT);
	xdg_positioner_set_gravity(p, above ? XDG_POSITIONER_GRAVITY_TOP_RIGHT : XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT);
	xdg_positioner_set_constraint_adjustment(p, XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_X | XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_FLIP_Y | XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_Y);
	u->pop = xdg_surface_get_popup(u->xs, parent->xs, p);
	if (parent->layer) zwlr_layer_surface_v1_get_popup(parent->layer, u->pop);
	xdg_popup_add_listener(u->pop, &pop_l, u);
	xdg_positioner_destroy(p);
	if (grab) { xdg_popup_grab(u->pop, seat, press_serial); pg.w = u; pg.parent = parent; pg.x = x; pg.y = y; }
	wl_surface_commit(u->s);
	return u;
}

void ui_menu(struct uiwin *parent, double x, double y, const struct mitem *it, int n, menu_cb cb, void *d) {
	ui_menu_close();
	if (ui_shut(parent, x, y)) return;
	int lw = 0, aw = 0, h = 2, t;
	mn.it = calloc(n, sizeof *it);
	mn.n = n;
	for (int i = 0; i < n; i++) {
		mn.it[i] = it[i];
		mn.it[i].label = it[i].label ? strdup(it[i].label) : NULL;
		mn.it[i].accel = it[i].accel ? strdup(it[i].accel) : NULL;
		h += mi_h(i);
		if (it[i].label) { d_text_size(it[i].label, FT_BOLD | FT_MNEM, 0, &t, NULL); if (t > lw) lw = t; }
		if (it[i].accel) { d_text_size(it[i].accel, FT_BOLD, 0, &t, NULL); if (t > aw) aw = t; }
	}
	for (int i = 0; i < n && ui_fitting(); i++) for (int j = 0; j < i; j++) if (mnemonic(it[i].label) && mnemonic(it[i].label) == mnemonic(it[j].label)) ui_misfit("menu: a letra %c em '%s' e '%s'", mnemonic(it[i].label), it[j].label, it[i].label);
	mn.sel = -1;
	mn.armed = false;
	mn.cb = cb;
	mn.d = d;
	mn.w = ui_popup(parent, &menu_ops, NULL, x, y, 19 + lw + (aw ? aw + 20 : 0) + 18, h, false, true);
}
