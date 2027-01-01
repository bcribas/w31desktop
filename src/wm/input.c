// Ponteiro, teclado, atalhos e operacoes interativas.
#include <errno.h>
#include <linux/input-event-codes.h>
#include <sys/mman.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>
#include "wm.h"
#include "keys.h"

enum { M_SHIFT = KM_SHIFT, M_CTRL = KM_CTRL, M_ALT = KM_ALT, M_SUPER = KM_SUPER };

static struct wl_pointer *ptr;
static struct wl_keyboard *kbd;
static struct wp_cursor_shape_device_v1 *shape;
static struct river_xkb_bindings_seat_v1 *xseat;
static struct river_layer_shell_seat_v1 *lseat;

// ---- acoes

struct bind {
	struct combo c;
	char *action, *arg;
	bool armed, made;
	struct river_xkb_binding_v1 *k;
	struct river_pointer_binding_v1 *p;
	struct wl_list link;
};
static struct wl_list binds;
static uint32_t cur_mods; // modificadores do atalho em execucao

static int desk_arg(const char *a) {
	if (!strcmp(a, "next")) return wm.cur + 1;
	if (!strcmp(a, "prev")) return wm.cur - 1;
	if (!strcmp(a, "last")) return wm.last;
	if (!strcmp(a, "new")) return wm.ndesk - 1;
	return atoi(a) - 1;
}
static void a_exec(const char *a) { if (*a) spawn(a); }
static void a_terminal(const char *a) { spawn(conf.terminal ? conf.terminal : "ptyxis --new-window || foot || xterm"); }
static void a_close(const char *a) { if (wm.focus) win_close(wm.focus); }
static void a_min(const char *a) { if (wm.focus) win_minimize(wm.focus); }
static void a_max(const char *a) { if (wm.focus) win_maximize(wm.focus, true); }
static void a_togglemax(const char *a) { if (wm.focus) win_maximize(wm.focus, !wm.focus->max); }
static void a_restore(const char *a) { if (wm.focus) win_restore(wm.focus); }
static void a_full(const char *a) { if (wm.focus) win_fullscreen(wm.focus, !wm.focus->full, NULL); }
static void a_menu(const char *a) { if (wm.focus) menu_window(wm.focus); }
static void a_rootmenu(const char *a) { menu_root(wm.ptr_x, wm.ptr_y); }
static void a_move(const char *a) { if (wm.focus) kbop_begin(OP_MOVE, wm.focus); }
static void a_size(const char *a) { if (wm.focus) kbop_begin(OP_RESIZE, wm.focus); }
static void a_switch(const char *a) {
	if (!strcmp(a, "cancel")) { if (switch_active()) switch_end(false); else switch_next(); return; }
	switch_step(strstr(a, "back") ? -1 : 1, strstr(a, "all"), cur_mods);
}
static void a_tasks(const char *a) { tasks_toggle(); }
static void a_overview(const char *a) { overview_toggle(); }
static int insert_arg(const char *a) { // "insert": logo depois do atual; "insert 2": o novo passa a ser o 2, e o que era 2 vira 3. -1: nao e' isso
	if (strncmp(a, "insert", 6)) return -1;
	int n = a[6] == ' ' ? atoi(a + 7) - 1 : wm.cur + 1;
	return n < 0 ? 0 : n;
}
static bool vain(int p, struct win *w) { return desk_only(wm.cur, w) && (p == wm.cur || p == wm.cur + 1); } // o desktop atual sumiria por ficar vazio: daria no mesmo lugar
static void a_desk(const char *a) {
	int p = insert_arg(a);
	if (p < 0) { desk_go(desk_arg(a)); return; }
	if (vain(p, NULL)) { osd_desk(); return; }
	if ((p = desk_insert(p)) >= 0) desk_go(p);
}
static void a_send(const char *a) {
	struct win *w = wm.focus;
	if (!w) return;
	int d = insert_arg(a);
	if (d >= 0 && w->desk == wm.cur && vain(d, w)) { osd_desk(); return; }
	d = d >= 0 ? desk_insert(d) : desk_arg(a);
	if (d < 0) return;
	desk_send(w, d);
	desk_go(w->desk);
	win_focus(w);
}
static void a_sticky(const char *a) { if (wm.focus) desk_send(wm.focus, wm.focus->desk == STICKY ? wm.cur : STICKY); }
static void a_tile(const char *a) {
	static const char *const side[] = { "left", "right", "top", "bottom", "top-left", "top-right", "bottom-left", "bottom-right" };
	for (int i = 0; i < 8; i++) if (wm.focus && !strcmp(a, side[i])) win_tile(wm.focus, i ? i : -1);
}
static void a_snap(const char *a) {
	if (wm.focus) win_snap(wm.focus, !strcmp(a, "left") ? -1 : !strcmp(a, "right"), !strcmp(a, "up") ? -1 : !strcmp(a, "down"));
}
static void a_zoom(const char *a) { // in, out, reset ou o numero
	double z = strcmp(a, "reset") ? g_ascii_strtod(a, NULL) : 1, m = zoom_limit();
	if (!strcmp(a, "in")) { z = g_zoom; for (int i = ZOOM_N - 1; i >= 0; i--) if (zoom_steps[i] > g_zoom) z = zoom_steps[i]; if (z > m) return; }
	if (!strcmp(a, "out")) { z = 1; for (int i = 0; i < ZOOM_N; i++) if (zoom_steps[i] < g_zoom) z = zoom_steps[i]; }
	if (z >= 1 && z <= 4 && z != g_zoom) zoom_save(z);
}
static void a_arrange(const char *a) {
	static const char *const how[] = { "tile", "cascade", "columns", "rows", "main", "undo" };
	for (int i = 0; i < 6; i++) if (!strcmp(a, how[i])) windows_arrange(i);
}
static void a_monitor(const char *a) { if (wm.focus) win_monitor(wm.focus, a); }
static void a_layout(const char *a) { keymap_layout(a); }
static void a_reload(const char *a) { wm.reload = true; }
static void a_lower(const char *a) { if (wm.focus) win_lower(wm.focus); }
static void a_showdesk(const char *a) { // esconde tudo; de novo, traz de volta o que escondeu
	struct win *w, *all[256];
	int n = 0;
	bool open = false;
	wl_list_for_each(w, &wm.wins, link) open |= w->desk == wm.cur && !w->parent && !w->min && !w->bar;
	wl_list_for_each(w, &wm.wins, link) if (w->desk == wm.cur && !w->parent && !w->bar && n < 256) all[n++] = w;
	for (int i = 0; i < n; i++) {
		if (open) { all[i]->swept = !all[i]->min; if (!all[i]->min) win_minimize(all[i]); }
		else if (all[i]->swept) win_restore(all[i]);
	}
}
static void a_restoreall(const char *a) {
	struct win *w, *all[256], *f = wm.focus;
	int n = 0;
	wl_list_for_each(w, &wm.wins, link) if (w->desk == wm.cur && w->min && n < 256) all[n++] = w;
	for (int i = 0; i < n; i++) win_restore(all[i]);
	if (f && !f->min) win_focus(f);
}
static void a_icons(const char *a) { icons_arrange(wm.cur); }
static void a_restart(const char *a) { wm_restart(); }
static void a_quit(const char *a) { if (!strcmp(a, "now")) { snd_play("exit"); river_window_manager_v1_exit_session(wm.mgr); } else confirm_exit(); }
static void a_power(const char *a) { ipc_say(wm.locked ? "power 1\n" : "power 0\n"); }
static void media(const char *what, const char *how, const char *cmd) { // quem muda, mostra e toca e' a barra; sem ela, muda do mesmo jeito
	char *l = fmt("%s %s\n", what, how);
	if (!ipc_say(l) && cmd) spawn(cmd);
	free(l);
}
static void a_volume(const char *a) {
	media("volume", a, !strcmp(a, "up") ? "wpctl set-volume -l 1.0 @DEFAULT_AUDIO_SINK@ 5%+" : !strcmp(a, "down") ? "wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-"
		: !strcmp(a, "mute") ? "wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle" : !strcmp(a, "mic") ? "wpctl set-mute @DEFAULT_AUDIO_SOURCE@ toggle" : NULL);
}
static void a_bright(const char *a) { media("brightness", a, !strcmp(a, "up") ? "brightnessctl -c backlight set 5%+" : !strcmp(a, "down") ? "brightnessctl -c backlight set 5%-" : NULL); }
static void a_flash(const char *a) { // "flash": todos os monitores; "flash x y l a": so ali
	struct rect r = outputs_bbox();
	if (*a && (sscanf(a, "%d %d %d %d", &r.x, &r.y, &r.w, &r.h) != 4 || r.w < 1 || r.h < 1)) return;
	flash(r);
}
static void a_ptr_move(const char *a) { op_begin(OP_MOVE, NULL, 0); }
static void a_ptr_size(const char *a) { op_begin(OP_RESIZE, NULL, 0); }
static void a_barkeys(const char *a) { wm.bar_keys = *a == '1'; wm.refocus = true; dirty(); }
static void a_progman(const char *a) { // traz o Program Manager; se ja esta ativo, minimiza
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) if (w->app && !strcmp(w->app, "w31-progman") && !w->parent) {
		if (w == wm.focus && !w->min) win_minimize(w);
		else win_focus(w);
		return;
	}
	spawn("w31-progman --session");
}
static void a_screen(const char *a) { screen_dark(!strcmp(a, "off")); } // w31-idle avisa que apagou a tela; w31-lock --wake, que e' para acender
static void a_none(const char *a) {}

static const struct { const char *name; void (*fn)(const char *); } actions[] = {
	{ "exec", a_exec }, { "terminal", a_terminal }, { "close", a_close }, { "minimize", a_min }, { "maximize", a_max },
	{ "toggle-maximize", a_togglemax }, { "restore", a_restore }, { "fullscreen", a_full }, { "menu", a_menu },
	{ "root-menu", a_rootmenu }, { "move", a_move }, { "size", a_size }, { "switch", a_switch }, { "tasks", a_tasks },
	{ "overview", a_overview }, { "desktop", a_desk }, { "send", a_send }, { "all-desktops", a_sticky }, { "tile", a_tile }, { "snap", a_snap }, { "zoom", a_zoom },
	{ "arrange", a_arrange }, { "restore-all", a_restoreall }, { "monitor", a_monitor }, { "layout", a_layout }, { "reload", a_reload },
	{ "lower", a_lower }, { "show-desktop", a_showdesk }, { "restart", a_restart }, { "quit", a_quit }, { "power", a_power },
	{ "volume", a_volume }, { "brightness", a_bright }, { "flash", a_flash }, { "screen", a_screen },
	{ "pointer-move", a_ptr_move }, { "pointer-size", a_ptr_size }, { "arrange-icons", a_icons }, { "progman", a_progman }, { "bar-keys", a_barkeys }, { "none", a_none },
};
bool action_run(const char *name, const char *arg) {
	for (size_t i = 0; i < sizeof actions / sizeof *actions; i++)
		if (!strcmp(actions[i].name, name)) { actions[i].fn(arg ? arg : ""); return true; }
	return false;
}

// ---- configuracao

static void bind_add(const char *combo, const char *what) {
	struct combo n;
	if (!combo_parse(combo, &n)) { fprintf(stderr, "atalho invalido: %s\n", combo); return; }
	struct bind *b;
	bool found = false;
	wl_list_for_each(b, &binds, link) if (combo_eq(&b->c, &n)) { found = true; break; }
	if (!found) {
		b = calloc(1, sizeof *b);
		b->c = n;
		wl_list_insert(binds.prev, &b->link);
	}
	char *w = strdup(key_action(what)), *sp = strchr(w, ' ');
	if (sp) *sp++ = 0;
	setstr(&b->action, w);
	setstr(&b->arg, sp ? sp : "");
	free(w);
}

static void conf_cb(const char *sec, const char *k, const char *v) {
	if (!strcmp(sec, "keys")) { bind_add(k, v); return; }
	if (!strcmp(sec, "menu")) { menu_add_root(k, v); return; }
	if (!strcmp(sec, "input")) { devices_conf(k, v); return; }
	if (!strcmp(k, "desktop")) conf.desktop = strtoul(*v == '#' ? v + 1 : v, NULL, 16);
	else if (!strcmp(k, "wallpaper")) setstr(&conf.wallpaper, *v ? v : NULL);
	else if (!strcmp(k, "wallpaper-mode")) {
		static const char *const m[] = { "tile", "center", "fill", "fit", "stretch" };
		for (int i = 0; i < 5; i++) if (!strcmp(v, m[i])) conf.wallpaper_mode = i;
	}
	else if (!strcmp(k, "wallpaper-source")) ; // de onde veio a imagem: so interessa ao Painel de Controle
	else if (!strcmp(k, "pattern")) { // 8 linhas de 8 pontos, como no 3.1: "170 85 170 85 170 85 170 85"
		int p[8];
		conf.has_pattern = sscanf(v, "%d %d %d %d %d %d %d %d", p, p + 1, p + 2, p + 3, p + 4, p + 5, p + 6, p + 7) == 8;
		for (int i = 0; i < 8 && conf.has_pattern; i++) conf.pattern[i] = p[i];
	}
	else if (!strcmp(k, "terminal")) setstr(&conf.terminal, v);
	else if (!strcmp(k, "font")) g_font = strdup(v);
	else if (!strcmp(k, "zoom")) conf.zoom = zoom_parse(v);
	else if (!strcmp(k, "smooth-fonts")) g_smooth = atoi(v);
	else if (!strcmp(k, "animation")) conf.anim = !strcmp(v, "off") ? 0 : !strcmp(v, "fast") ? 130 : !strcmp(v, "slow") ? 400 : atoi(v) > 0 ? atoi(v) < 5000 ? atoi(v) : 5000 : 220;
	else if (!strcmp(k, "overview-fps")) conf.fps = atoi(v) < 1 ? 1 : atoi(v) > 60 ? 60 : atoi(v);
	else fprintf(stderr, "wm.ini: chave desconhecida: %s\n", k);
}

void conf_load(void) {
	static const struct conf zero;
	free(conf.wallpaper); free(conf.terminal);
	conf = zero;
	colors_load();
	conf.desktop = COL(DESKTOP);
	conf.fps = 12;
	conf.anim = 220;
	conf.gestures = true;
	g_smooth = true;
	g_font = "Liberation Sans";
	wl_list_init(&binds);
	menu_clear_root();
	devices_reset();
	devices_env();
	for (int i = 0; i < key_ndefaults; i++) bind_add(key_defaults[i][0], key_defaults[i][1]);
	char *p = config_path("wm.ini");
	if (!ini_read(p, conf_cb)) ini_read(W31_DATADIR "/wm.ini", conf_cb);
	free(p);
}
static void cursor_apply(void) {
	const char *t = devices_cursor(false), *z = devices_cursor(true);
	static bool was;
	if (!wm.seat || river_seat_v1_get_version(wm.seat) < 2 || (!t && !z && !was && !getenv("XCURSOR_SIZE"))) return;
	was = true;
	if (!t) t = getenv("XCURSOR_THEME");
	if (!z) z = getenv("XCURSOR_SIZE");
	river_seat_v1_set_xcursor_theme(wm.seat, t && *t ? t : "default", z && atoi(z) > 0 ? atoi(z) : 24);
}
void conf_reload(void) { // relê wm.ini e colors.ini com tudo aberto
	struct bind *b, *t;
	wl_list_for_each_safe(b, t, &binds, link) {
		if (b->k) river_xkb_binding_v1_destroy(b->k);
		if (b->p) river_pointer_binding_v1_destroy(b->p);
		free(b->action); free(b->arg);
		wl_list_remove(&b->link);
		free(b);
	}
	menu_close();
	icons_reload();
	conf_load();
	double z = conf.zoom ? conf.zoom : 1;
	if (z != g_zoom) zoom_apply(z);
	devices_apply();
	gest_conf();
	keymap_apply();
	cursor_apply();
	wallpaper_forget();
	overview_bg();
	struct output *o;
	wl_list_for_each(o, &wm.outputs, link) o->bgdirty = true;
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) { w->drawn.w = -1; icon_paint(w); }
	overview_dirty();
	dirty();
}

// ---- disparo dos atalhos

static void bind_fire(struct bind *b) {
	// Bloqueado: so teclas de midia e o proprio bloqueio. Se o swaylock cair, a tela fica preta e trancada; Super+L chama outro.
	bool media = b->c.sym >= XKB_KEY_XF86MonBrightnessUp && b->c.sym <= 0x1008FFFF, lock = b->arg && !strcmp(b->arg, "w31-lock");
	if (wm.locked && !media && !lock) return;
	struct bind *o;
	wl_list_for_each(o, &binds, link) o->armed = false; // Super+algo nao conta como toque
	cur_mods = b->c.mods;
	action_run(b->action, b->arg);
	cur_mods = 0;
}
static void k_pressed(void *d, struct river_xkb_binding_v1 *k) {
	struct bind *b = d;
	if (b->c.tap) b->armed = true;
	else bind_fire(b);
}
static void k_released(void *d, struct river_xkb_binding_v1 *k) {
	struct bind *b = d;
	if (b->c.tap && b->armed && !switch_active()) bind_fire(b);
	b->armed = false;
}
static void k_stop(void *d, struct river_xkb_binding_v1 *k) { ((struct bind *)d)->armed = false; }
static const struct river_xkb_binding_v1_listener k_l = { k_pressed, k_released, k_stop };
static void pb_pressed(void *d, struct river_pointer_binding_v1 *p) { bind_fire(d); }
static void pb_released(void *d, struct river_pointer_binding_v1 *p) {}
static const struct river_pointer_binding_v1_listener pb_l = { pb_pressed, pb_released };

static void xs_ate(void *d, struct river_xkb_bindings_seat_v1 *s) {}
static void xs_mods(void *d, struct river_xkb_bindings_seat_v1 *s, uint32_t old, uint32_t now) { switch_mods(now); }
static const struct river_xkb_bindings_seat_v1_listener xs_l = { xs_ate, xs_mods };

// ---- operacoes interativas

static struct win *hovered;
void op_begin(enum op_type t, struct win *w, int edges) {
	if (wm.op.type) return;
	if (!w) w = hovered;
	if (!w || w->full || ((w->max || w->min) && t != OP_ICON)) return;
	if (w->bar && t != OP_MOVE) return;
	if (t == OP_RESIZE && !edges) { // Super+botao direito: canto mais proximo
		edges = (wm.ptr_x < w->x + w->w / 2 ? 4 : 8) | (wm.ptr_y < w->y + w->h / 2 ? 1 : 2);
	}
	if (t != OP_ICON) win_focus(w);
	anim_stop();
	wm.op.type = t;
	wm.op.w = w;
	wm.op.edges = edges;
	wm.op.started = wm.op.release = false;
	wm.op.sx = t == OP_ICON ? w->ix : w->x;
	wm.op.sy = t == OP_ICON ? w->iy : w->y;
	wm.op.sw = w->w; wm.op.sh = w->h;
	wm.op.dx = wm.op.dy = 0;
	wm.op.on = NULL;
	wm.op.in = wm.op.side = 0;
	wm.op.back = w->tile ? w->saved : (struct rect){ w->x, w->y, w->w, w->h };
	dirty();
}

static void draw_none(cairo_t *c, double w, double h, void *d) {}
void kbop_begin(enum op_type t, struct win *w) {
	if (w->max || w->full || w->min) return;
	win_focus(w);
	if (!wm.kbd) {
		struct output *o = output_cur();
		if (!o) return;
		wm.kbd = surf_new(H_KBD, NULL, o->r.x, o->r.y, 1, 1);
		surf_paint(wm.kbd, draw_none, NULL); // 1 pixel transparente
	}
	wm.kbop.type = t;
	wm.kbop.w = w;
	wm.kbop.orig = (struct rect){ w->x, w->y, w->w, w->h };
	w->tile = 0;
	wm.grab = wm.kbd;
	wm.refocus = true;
	dirty();
}
static void kbop_end(bool keep) {
	struct win *w = wm.kbop.w;
	if (w && !keep) { w->x = wm.kbop.orig.x; w->y = wm.kbop.orig.y; win_resize(w, wm.kbop.orig.w, wm.kbop.orig.h); }
	wm.kbop.type = OP_NONE;
	wm.kbop.w = NULL;
	if (wm.grab && wm.grab == wm.kbd) wm.grab = NULL;
	wm.refocus = wm.changed = true;
	dirty();
}
static void kbop_key(uint32_t sym, uint32_t mods) {
	struct win *w = wm.kbop.w;
	int k = mods & M_CTRL ? 1 : 10;
	int dx = sym == XKB_KEY_Left ? -k : sym == XKB_KEY_Right ? k : 0, dy = sym == XKB_KEY_Up ? -k : sym == XKB_KEY_Down ? k : 0;
	if (sym == XKB_KEY_Return || sym == XKB_KEY_KP_Enter) { kbop_end(true); return; }
	if (sym == XKB_KEY_Escape) { kbop_end(false); return; }
	if (!w || (!dx && !dy)) return;
	if (wm.kbop.type == OP_MOVE) { w->x += dx; w->y += dy; win_clamp(w); dirty(); }
	else win_resize(w, (w->do_propose ? w->pw : w->w) + dx, (w->do_propose ? w->ph : w->h) + dy);
}

// Arrastando uma janela ate a borda da tela: a moldura para ali e so passa se a mao insistir. E com o ponteiro encostado na propria borda, uma
// moldura mostra a metade ou o canto em que a janela encaixa se for solta. Onde ha outro monitor do lado nada disso vale: ela segue para ele.
enum { HOLD = 24, E_LEFT = 1, E_RIGHT = 2, E_TOP = 4, E_BOTTOM = 8 };
static int open_edges(const struct output *o) { // os lados deste monitor, na altura do ponteiro, em que a tela continua
	const struct output *v;
	int e = 0;
	const int x = wm.ptr_x, y = wm.ptr_y;
	wl_list_for_each(v, &wm.outputs, link) {
		if (v == o) continue;
		const bool rows = y >= v->r.y && y < v->r.y + v->r.h, cols = x >= v->r.x && x < v->r.x + v->r.w;
		if (rows && v->r.x + v->r.w == o->r.x) e |= E_LEFT;
		if (rows && v->r.x == o->r.x + o->r.w) e |= E_RIGHT;
		if (cols && v->r.y + v->r.h == o->r.y) e |= E_TOP;
		if (cols && v->r.y == o->r.y + o->r.h) e |= E_BOTTOM;
	}
	return e;
}
static int edges_in(struct win *w, const struct rect *a, int x, int y, int *over) { // lados que uma janela em x, y nao passa; over: quanto passa dos outros
	int b, t, e = 0;
	frame_size(w, &b, &t);
	over[0] = a->x - (x - b);
	over[1] = x + w->w + b - (a->x + a->w);
	over[2] = a->y - (y - b - t);
	over[3] = y + w->h + b - (a->y + a->h);
	for (int i = 0; i < 4; i++) if (over[i] <= 0) e |= 1 << i;
	return e;
}
static void edge_hold(struct win *w, int *x, int *y) {
	struct output *o = output_cur();
	if (!o || w->bar) return;
	int over[4];
	if (wm.op.on != o) { // comecando, ou chegando a outro monitor: o que ja estava para fora de um lado nao resiste nele
		wm.op.in = wm.op.on ? 0 : edges_in(w, &o->area, wm.op.sx, wm.op.sy, over);
		wm.op.on = o;
	}
	wm.op.in |= edges_in(w, &o->area, *x, *y, over);
	const int closed = wm.op.in & ~open_edges(o), hold = zi(HOLD);
	for (int i = 0; i < 4; i++) {
		if (over[i] <= 0 || !(closed & 1 << i)) continue;
		const int back = over[i] < hold || i == 2 ? over[i] : hold; // por cima nao passa nunca: a barra de titulo sumiria
		if (i < 2) *x += i ? -back : back;
		else *y += i == 3 ? -back : back;
	}
}
static int drag_side(struct win *w) { // onde ela encaixa se for solta agora
	struct output *o = output_cur();
	if (!o || !win_can_max(w) || (abs(wm.op.dx) < 8 && abs(wm.op.dy) < 8)) return 0;
	const int x = wm.ptr_x - o->r.x, y = wm.ptr_y - o->r.y, W = o->r.w, H = o->r.h, near = (W < H ? W : H) / 6; // perto do canto
	const int at = ((x <= 0 ? E_LEFT : 0) | (x >= W - 1 ? E_RIGHT : 0) | (y <= 0 ? E_TOP : 0) | (y >= H - 1 ? E_BOTTOM : 0)) & ~open_edges(o);
	if (!at) return 0;
	const bool side = at & (E_LEFT | E_RIGHT), pole = at & (E_TOP | E_BOTTOM);
	const bool l = at & E_LEFT || (pole && x < near), r = at & E_RIGHT || (pole && x >= W - near);
	const bool u = at & E_TOP || (side && y < near), d = at & E_BOTTOM || (side && y >= H - near);
	return l ? (u ? 4 : d ? 6 : -1) : r ? (u ? 5 : d ? 7 : 1) : u ? 2 : 3;
}

static void op_manage(void) {
	struct win *w = wm.op.w;
	if (!wm.op.type || !wm.seat) return;
	if (!wm.op.started) {
		river_seat_v1_op_start_pointer(wm.seat);
		if (wm.op.type == OP_RESIZE) { w->tile = 0; river_window_v1_inform_resize_start(w->obj); }
		wm.op.started = true;
		return;
	}
	if (wm.op.type == OP_RESIZE && w) {
		int e = wm.op.edges;
		win_resize(w, wm.op.sw + (e & 8 ? wm.op.dx : e & 4 ? -wm.op.dx : 0), wm.op.sh + (e & 2 ? wm.op.dy : e & 1 ? -wm.op.dy : 0));
		w->do_propose = false;
		river_window_v1_propose_dimensions(w->obj, w->pw, w->ph);
	}
	if (!wm.op.release) return;
	river_seat_v1_op_end(wm.seat);
	if (w && wm.op.type == OP_RESIZE) river_window_v1_inform_resize_end(w->obj);
	bool click = abs(wm.op.dx) < 3 && abs(wm.op.dy) < 3;
	enum op_type t = wm.op.type;
	const int side = w && t == OP_MOVE && wm.op.side ? drag_side(w) : 0;
	outline((struct rect){ 0 });
	wm.op.type = OP_NONE;
	wm.op.w = NULL;
	wm.changed = true;
	if (w && w->bar) bar_save(w);
	if (side) {
		win_tile_on(w, output_cur(), side);
		if (wm.op.back.w > 0) w->saved = wm.op.back;
		win_manage(w); // a vez dela nesta sequencia ja passou
	}
	if (t == OP_ICON && w && click && ptr) menu_window(w); // clique simples no icone abre o menu, como no original
}

void input_render(void) {
	struct win *w = wm.op.w;
	if (!wm.op.started || !w) return;
	int nx = wm.op.sx + wm.op.dx, ny = wm.op.sy + wm.op.dy;
	switch (wm.op.type) {
	case OP_MOVE:
		if (w->tile && (abs(wm.op.dx) > 8 || abs(wm.op.dy) > 8)) { // desencosta mantendo o ponteiro na barra
			w->tile = 0;
			if (w->saved.w > 0) {
				double f = (double)(wm.ptr_x - w->x) / (w->w ? w->w : 1);
				wm.op.sx = wm.ptr_x - (int)(f * w->saved.w) - wm.op.dx;
				nx = wm.op.sx + wm.op.dx;
				win_resize(w, w->saved.w, w->saved.h);
			}
		}
		if (w->tile) break;
		edge_hold(w, &nx, &ny);
		w->x = nx; w->y = ny;
		win_clamp(w);
		int side = drag_side(w);
		if (side == wm.op.side) break;
		wm.op.side = side;
		outline(side ? tile_rect(output_cur(), side) : (struct rect){ 0 });
		break;
	case OP_RESIZE:
		w->x = wm.op.edges & 4 ? wm.op.sx + wm.op.sw - w->w : wm.op.sx;
		w->y = wm.op.edges & 1 ? wm.op.sy + wm.op.sh - w->h : wm.op.sy;
		break;
	case OP_ICON:
		if (abs(wm.op.dx) < 3 && abs(wm.op.dy) < 3) break;
		w->ix = nx; w->iy = ny;
		if (w->icon) surf_move(w->icon, nx, ny);
		break;
	default: break;
	}
}

// ---- foco

void focus_manage(void) {
	static struct win *sent_w;
	static struct surf *sent_s;
	if (!wm.seat || wm.layer_grab) return;
	if (!wm.focus || !win_visible(wm.focus)) wm.focus = win_top();
	struct win *w = wm.grab ? NULL : wm.focus, *b;
	if (wm.bar_keys && !wm.grab) {
		bool any = false;
		wl_list_for_each(b, &wm.wins, link) if (b->bar && !b->closed) { w = b; any = true; break; }
		if (!any) wm.bar_keys = false; // a barra caiu com o menu aberto
	}
	if (!wm.refocus && w == sent_w && wm.grab == sent_s) return;
	wm.refocus = false;
	if (wm.grab) river_seat_v1_focus_shell_surface(wm.seat, wm.grab->sh);
	else if (w) river_seat_v1_focus_window(wm.seat, w->obj);
	else river_seat_v1_clear_focus(wm.seat);
	sent_w = w;
	sent_s = wm.grab;
}

void input_manage(void) {
	struct bind *b;
	static bool off;
	if (off != wm.inhibit) { // o Painel de Controle esta capturando uma combinacao
		off = wm.inhibit;
		wl_list_for_each(b, &binds, link) if (b->k) { if (off) river_xkb_binding_v1_disable(b->k); else river_xkb_binding_v1_enable(b->k); }
	}
	if (wm.seat && !off) wl_list_for_each(b, &binds, link) {
		if (b->made) continue;
		b->made = true;
		if (!strcmp(b->action, "none")) continue; // desligado: a tecla vai para o programa
		if (b->c.button) {
			static const uint32_t code[] = { BTN_LEFT, BTN_MIDDLE, BTN_RIGHT };
			b->p = river_seat_v1_get_pointer_binding(wm.seat, code[b->c.button - 1], b->c.mods);
			river_pointer_binding_v1_add_listener(b->p, &pb_l, b);
			river_pointer_binding_v1_enable(b->p);
		} else {
			b->k = river_xkb_bindings_v1_get_xkb_binding(wm.xkb, wm.seat, b->c.sym, b->c.mods);
			river_xkb_binding_v1_add_listener(b->k, &k_l, b);
			river_xkb_binding_v1_enable(b->k);
		}
	}
	op_manage();
}

// Usado pelo alternador para vigiar a soltura do Alt/Super.
void switch_watch(uint32_t mods) { if (xseat) river_xkb_bindings_seat_v1_modifiers_watch(xseat, mods); }

// ---- river_seat

static void s_removed(void *d, struct river_seat_v1 *s) {}
static void s_wl(void *d, struct river_seat_v1 *s, uint32_t n) {}
static void s_enter(void *d, struct river_seat_v1 *s, struct river_window_v1 *w) { hovered = river_window_v1_get_user_data(w); }
static void s_leave(void *d, struct river_seat_v1 *s) { hovered = NULL; }
static struct hit *under; // superficie nossa sob o ponteiro
static void s_interact(void *d, struct river_seat_v1 *s, struct river_window_v1 *rw) {
	struct win *w = river_window_v1_get_user_data(rw);
	if (under) return; // moldura: tratado no clique
	menu_close();
	tasks_close();
	if (wm.kbop.type) kbop_end(true);
	if (w && (w->bar || w->min)) return; // min: pegou a janela a caminho do icone
	if (w && w != wm.focus) win_focus(w);
	else if (w) win_raise(w);
}
static void s_shell(void *d, struct river_seat_v1 *s, struct river_shell_surface_v1 *x) {}
static void s_delta(void *d, struct river_seat_v1 *s, int32_t x, int32_t y) { wm.op.dx = x; wm.op.dy = y; }
static void s_release(void *d, struct river_seat_v1 *s) { wm.op.release = true; }
static void s_pos(void *d, struct river_seat_v1 *s, int32_t x, int32_t y) { wm.ptr_x = x; wm.ptr_y = y; }
static const struct river_seat_v1_listener seat_l = {
	.removed = s_removed, .wl_seat = s_wl, .pointer_enter = s_enter, .pointer_leave = s_leave, .window_interaction = s_interact,
	.shell_surface_interaction = s_shell, .op_delta = s_delta, .op_release = s_release, .pointer_position = s_pos,
};

static void l_excl(void *d, struct river_layer_shell_seat_v1 *s) { wm.layer_grab = true; menu_close(); tasks_close(); overview_close(); }
static void l_nonexcl(void *d, struct river_layer_shell_seat_v1 *s) { wm.layer_grab = true; menu_close(); }
static void l_none(void *d, struct river_layer_shell_seat_v1 *s) { wm.layer_grab = false; wm.refocus = true; }
static const struct river_layer_shell_seat_v1_listener ls_l = { l_excl, l_nonexcl, l_none };

void input_seat(struct river_seat_v1 *s) {
	if (wm.seat) return;
	wm.seat = s;
	river_seat_v1_add_listener(s, &seat_l, NULL);
	cursor_apply();
	xseat = river_xkb_bindings_v1_get_seat(wm.xkb, s);
	river_xkb_bindings_seat_v1_add_listener(xseat, &xs_l, NULL);
	if (wm.ls) {
		lseat = river_layer_shell_v1_get_seat(wm.ls, s);
		river_layer_shell_seat_v1_add_listener(lseat, &ls_l, NULL);
	}
}

// ---- wl_pointer sobre as nossas superficies

static double px, py; // relativo a superficie
static uint32_t serial, last_t;
static void *last_what;
static int last_zone;
static struct { struct win *w; uint32_t t; int x, y; } box; // ultimo clique na caixa de controle: o segundo vale mesmo que a mao tenha saido um pouco dela

static bool part_pos(struct hit *h, double *fx, double *fy, double *W, double *H) {
	struct win *w = h->data;
	int b, t;
	frame_size(w, &b, &t);
	double z = g_zoom;
	*W = (w->vw + 2 * b) / z;
	*H = (w->vh + 2 * b + t) / z;
	*fx = (px + (h->part == P_RIGHT ? w->vw + b : 0)) / z;
	*fy = (py + (h->part == P_LEFT || h->part == P_RIGHT ? b + t : h->part == P_BOTTOM ? w->vh + b + t : 0)) / z;
	return true;
}
static int zone_now(void) {
	double fx, fy, W, H;
	if (!under || under->kind != H_PART) return Z_NONE;
	part_pos(under, &fx, &fy, &W, &H);
	return frame_zone(W, H, fx, fy, win_flags(under->data));
}

static void set_shape(int zone) {
	static const uint32_t byedge[16] = {
		[1] = WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_N_RESIZE, [2] = WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_S_RESIZE,
		[4] = WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_W_RESIZE, [8] = WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_E_RESIZE,
		[5] = WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NW_RESIZE, [9] = WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_NE_RESIZE,
		[6] = WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_SW_RESIZE, [10] = WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_SE_RESIZE,
	};
	static uint32_t cur;
	uint32_t s = zone & Z_EDGE ? byedge[zone & 15] : 0;
	if (!s) s = WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT;
	static uint32_t cser;
	if (!shape || (s == cur && cser == serial)) return;
	wp_cursor_shape_device_v1_set_shape(shape, serial, s);
	cur = s;
	cser = serial;
}

static void p_enter(void *d, struct wl_pointer *p, uint32_t ser, struct wl_surface *s, wl_fixed_t x, wl_fixed_t y) {
	under = s ? wl_surface_get_user_data(s) : NULL;
	serial = ser;
	px = wl_fixed_to_double(x); py = wl_fixed_to_double(y);
	set_shape(zone_now());
}
static void unpress(void) {
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) if (w->pressed) { w->pressed = 0; dirty(); }
}
static void p_leave(void *d, struct wl_pointer *p, uint32_t ser, struct wl_surface *s) {
	under = NULL;
	unpress();
}
static void p_motion(void *d, struct wl_pointer *p, uint32_t t, wl_fixed_t x, wl_fixed_t y) {
	px = wl_fixed_to_double(x); py = wl_fixed_to_double(y);
	if (!under) return;
	double z = g_zoom;
	if (under->kind == H_PART) {
		int k = zone_now();
		set_shape(k);
	} else if (under->kind == H_MENU) menu_motion((struct surf *)under, px / z, py / z);
	else if (under->kind == H_OVERVIEW) overview_motion(px, py);
}

static void where(int *x, int *y) { // o ponteiro, em coordenadas da tela
	*x = wm.ptr_x; *y = wm.ptr_y;
	if (under->kind == H_PART) {
		struct win *w = under->data;
		int b, t;
		frame_size(w, &b, &t);
		*x = w->x - b + (int)px + (under->part == P_RIGHT ? w->w + b : 0);
		*y = w->y - b - t + (int)py + (under->part == P_LEFT || under->part == P_RIGHT ? b + t : under->part == P_BOTTOM ? w->h + b + t : 0);
	} else if (under->kind != H_ICON) { struct surf *s = under->kind == H_BG ? ((struct output *)under->data)->bg : (struct surf *)under; if (s) { *x = s->x + (int)px; *y = s->y + (int)py; } }
}
static bool box_twice(uint32_t t, int zone) { // o segundo toque de um duplo clique na caixa de controle?
	int x, y, near = zi(10);
	struct win *w = box.w;
	where(&x, &y);
	box.w = NULL;
	bool ours = under->kind == H_PART ? under->data == w : under->kind == H_MENU && menu_is_open(w); // pode ter escorregado para a borda, o titulo ou o menu que abriu
	if (w && ours && t - box.t < (uint32_t)g_dbl && abs(x - box.x) <= near && abs(y - box.y) <= near) { menu_close(); win_close(w); return true; }
	if (under->kind == H_PART && zone == Z_MENU) { box.w = under->data; box.t = t; box.x = x; box.y = y; }
	return false;
}

static void press_frame(struct win *w, uint32_t button, uint32_t t, bool dbl, int zone) {
	if (menu_is_open(w) && zone == Z_MENU) { menu_close(); return; }
	menu_close();
	tasks_close();
	win_focus(w);
	if (button == BTN_RIGHT) { menu_window(w); return; }
	if (button == BTN_MIDDLE) { win_lower(w); return; }
	if (button != BTN_LEFT) return;
	if (zone == Z_MENU) menu_window(w);
	else if (zone == Z_MIN || zone == Z_MAX) { w->pressed = zone; dirty(); }
	else if (zone == Z_TITLE) {
		if (dbl && win_can_max(w)) win_maximize(w, !w->max);
		else op_begin(OP_MOVE, w, 0);
	} else if (zone & Z_EDGE) op_begin(OP_RESIZE, w, zone & 15);
}

static bool eat;
static void p_button(void *d, struct wl_pointer *p, uint32_t ser, uint32_t t, uint32_t button, uint32_t state) {
	bool down = state == WL_POINTER_BUTTON_STATE_PRESSED, skip = eat && !down;
	eat = false; // a soltura pode nem ter chegado aqui: a janela fechou antes dela
	if (!down && wm.op.type) { // solto antes de o river iniciar a operacao: op_release nunca viria
		if (!wm.op.started) {
			struct win *w = wm.op.w;
			bool icon = wm.op.type == OP_ICON;
			wm.op.type = OP_NONE;
			wm.op.w = NULL;
			if (icon && w) menu_window(w);
		} else { wm.op.release = true; dirty(); }
		return;
	}
	if (!under) return;
	if (under->kind == H_PART && ((struct win *)under->data)->min) return; // a caminho do icone
	int zone = zone_now();
	if (down && button == BTN_LEFT && box_twice(t, zone)) { eat = true; return; }
	if (skip) return; // a soltura desse clique nao escolhe nada no menu
	void *what = under->kind == H_PART || under->kind == H_ICON ? under->data : (void *)under;
	bool dbl = false;
	if (down) {
		dbl = button == BTN_LEFT && last_what == what && last_zone == zone && t - last_t < (uint32_t)g_dbl;
		last_what = dbl ? NULL : what;
		last_zone = zone;
		last_t = t;
	}
	if (wm.kbop.type && down) kbop_end(true);
	double z = g_zoom;
	struct win *w = under->data;
	switch (under->kind) {
	case H_PART:
		if (down) press_frame(w, button, t, dbl, zone);
		else if (w->pressed) {
			int was = w->pressed;
			unpress();
			if (was == zone && zone == Z_MIN) win_minimize(w);
			if (was == zone && zone == Z_MAX) win_maximize(w, !w->max);
		}
		break;
	case H_ICON:
		if (!down) break;
		menu_close();
		tasks_close();
		if (dbl) win_restore(w);
		else if (button == BTN_RIGHT) menu_window(w);
		else if (button == BTN_LEFT) op_begin(OP_ICON, w, 0);
		break;
	case H_BG:
		if (!down) break;
		menu_close();
		tasks_close();
		struct output *o = under->data;
		if (button == BTN_RIGHT) menu_root(o->r.x + (int)px, o->r.y + (int)py);
		else if (dbl) tasks_toggle(); // duplo clique no fundo: lista de tarefas
		break;
	case H_MENU: menu_click((struct surf *)under, px / z, py / z, down); break;
	case H_TASKS: tasks_click(px / z, py / z, down, dbl); break;
	case H_OVERVIEW: if (button == BTN_LEFT) overview_button(px, py, down); break;
	default: break;
	}
}
static void p_axis(void *d, struct wl_pointer *p, uint32_t t, uint32_t a, wl_fixed_t v) {
	static uint32_t last;
	if (!under || a != WL_POINTER_AXIS_VERTICAL_SCROLL || t - last < 60) return;
	last = t;
	int dir = v > 0 ? 1 : -1;
	if (under->kind == H_TASKS) tasks_wheel(dir);
	else if (under->kind == H_BG || under->kind == H_ICON || under->kind == H_OVERVIEW) desk_go(wm.cur + dir);
}
static const struct wl_pointer_listener ptr_l = { .enter = p_enter, .leave = p_leave, .motion = p_motion, .button = p_button, .axis = p_axis };

// ---- wl_keyboard enquanto uma superficie nossa tem o foco

static struct xkb_context *xctx;
static struct xkb_keymap *xmap;
static struct xkb_state *xst;
static int rep_rate = 25, rep_delay = 400;
static uint32_t rep_key, rep_at;

static void key_do(uint32_t key) {
	uint32_t sym = xst ? xkb_state_key_get_one_sym(xst, key + 8) : 0, m = 0;
	if (xst && xkb_state_mod_name_is_active(xst, XKB_MOD_NAME_CTRL, XKB_STATE_MODS_EFFECTIVE) > 0) m |= M_CTRL;
	if (xst && xkb_state_mod_name_is_active(xst, XKB_MOD_NAME_SHIFT, XKB_STATE_MODS_EFFECTIVE) > 0) m |= M_SHIFT;
	if (sym == XKB_KEY_Tab && m & M_SHIFT) sym = XKB_KEY_ISO_Left_Tab;
	if (!wm.grab) return;
	switch (wm.grab->hit.kind) {
	case H_MENU: menu_key(sym); break;
	case H_TASKS: tasks_key(sym); break;
	case H_OVERVIEW: overview_key(sym); break;
	case H_KBD: kbop_key(sym, m); break;
	default: break;
	}
}
static void kb_map(void *d, struct wl_keyboard *k, uint32_t f, int32_t fd, uint32_t size) {
	char *s = f == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 ? mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0) : MAP_FAILED;
	close(fd);
	if (s == MAP_FAILED) return;
	if (!xctx) xctx = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
	xkb_state_unref(xst);
	xkb_keymap_unref(xmap);
	xmap = xkb_keymap_new_from_string(xctx, s, XKB_KEYMAP_FORMAT_TEXT_V1, 0);
	xst = xmap ? xkb_state_new(xmap) : NULL;
	munmap(s, size);
}
static void kb_enter(void *d, struct wl_keyboard *k, uint32_t s, struct wl_surface *f, struct wl_array *a) {}
static void kb_leave(void *d, struct wl_keyboard *k, uint32_t s, struct wl_surface *f) { rep_at = 0; }
static void kb_key(void *d, struct wl_keyboard *k, uint32_t s, uint32_t t, uint32_t key, uint32_t st) {
	if (st != WL_KEYBOARD_KEY_STATE_PRESSED) { if (key == rep_key) rep_at = 0; return; }
	if (rep_rate > 0 && xmap && xkb_keymap_key_repeats(xmap, key + 8)) { rep_key = key; rep_at = now_ms() + rep_delay; }
	key_do(key);
}
static void kb_mods(void *d, struct wl_keyboard *k, uint32_t s, uint32_t dep, uint32_t lat, uint32_t loc, uint32_t g) { if (xst) xkb_state_update_mask(xst, dep, lat, loc, 0, 0, g); }
static void kb_rep(void *d, struct wl_keyboard *k, int32_t r, int32_t dl) { rep_rate = r; rep_delay = dl; }
static const struct wl_keyboard_listener kb_l = { kb_map, kb_enter, kb_leave, kb_key, kb_mods, kb_rep };

int input_timeout(void) {
	if (!rep_at) return -1;
	int d = (int)(rep_at - now_ms());
	return d < 0 ? 0 : d;
}
void input_tick(void) {
	if (!rep_at || (int)(rep_at - now_ms()) > 0) return;
	if (!wm.grab) { rep_at = 0; return; }
	rep_at = now_ms() + 1000 / (rep_rate > 0 ? rep_rate : 25);
	key_do(rep_key);
}

static void op_drop(void) { // quem arrastava sumiu: a soltura nunca vai chegar, e uma operacao aberta impediria todas as outras
	if (!wm.op.type) return;
	wm.op.side = 0;
	if (wm.op.started) wm.op.release = true;
	else { wm.op.type = OP_NONE; wm.op.w = NULL; }
	dirty();
}
static void seat_caps(void *d, struct wl_seat *s, uint32_t c) {
	// O unico mouse dormiu (Bluetooth) ou saiu da tomada: o wl_pointer dele morreu para sempre. Quando voltar, e' preciso pedir outro.
	if (!(c & WL_SEAT_CAPABILITY_POINTER) && ptr) {
		under = NULL;
		unpress();
		op_drop();
		if (shape) wp_cursor_shape_device_v1_destroy(shape);
		wl_pointer_release(ptr);
		shape = NULL;
		ptr = NULL;
	}
	if (!(c & WL_SEAT_CAPABILITY_KEYBOARD) && kbd) { rep_at = 0; wl_keyboard_release(kbd); kbd = NULL; }
	if (c & WL_SEAT_CAPABILITY_POINTER && !ptr) {
		ptr = wl_seat_get_pointer(s);
		wl_pointer_add_listener(ptr, &ptr_l, NULL);
		if (wm.shapes) shape = wp_cursor_shape_manager_v1_get_pointer(wm.shapes, ptr);
	}
	if (c & WL_SEAT_CAPABILITY_KEYBOARD && !kbd) {
		kbd = wl_seat_get_keyboard(s);
		wl_keyboard_add_listener(kbd, &kb_l, NULL);
	}
}
static void seat_name(void *d, struct wl_seat *s, const char *n) {}
static const struct wl_seat_listener ws_l = { seat_caps, seat_name };
void input_init(struct wl_seat *s) { wl_seat_add_listener(s, &ws_l, NULL); }

void input_forget(struct win *w) {
	if (hovered == w) hovered = NULL;
	if (last_what == w) last_what = NULL;
	if (box.w == w) box.w = NULL;
	if (under && under->kind == H_PART && under->data == w) under = NULL;
	if (wm.op.w == w) { // a operacao termina na mesma sequencia manage
		if (wm.op.started && wm.seat) river_seat_v1_op_end(wm.seat);
		outline((struct rect){ 0 });
		wm.op.type = OP_NONE;
		wm.op.w = NULL;
	}
	if (wm.kbop.w == w) { wm.kbop.w = NULL; kbop_end(true); }
}
void input_forget_surf(struct surf *s) {
	if (under == &s->hit) under = NULL;
	if (last_what == (void *)&s->hit) last_what = NULL;
}
