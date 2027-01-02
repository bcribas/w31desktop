#include <errno.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <unistd.h>
#include "wm.h"
#include "ext-idle-notify-v1-client-protocol.h"
#include "river-input-management-v1-client-protocol.h"
#include "river-libinput-config-v1-client-protocol.h"
#include "river-xkb-config-v1-client-protocol.h"
#include "wlr-layer-shell-unstable-v1-client-protocol.h"

struct wm wm;
struct conf conf;
static char **g_argv;

// Pede uma sequencia manage ao river (sem repetir enquanto uma ja esta a caminho).
void dirty(void) {
	if (wm.in_manage || wm.dirty_sent || !wm.mgr) return;
	wm.dirty_sent = true;
	river_window_manager_v1_manage_dirty(wm.mgr);
}

// ---- superficies proprias

static void surf_dens(void *d) { // foi para um monitor com outra escala
	struct surf *s = d;
	icons_reload();
	if (s->fn) surf_paint(s, s->fn, s->fd);
	if (s->hit.kind == H_OVERVIEW) overview_dens();
}
struct surf *surf_new(enum hit_kind k, void *data, int x, int y, int w, int h) {
	struct surf *s = calloc(1, sizeof *s);
	s->hit = (struct hit){ k, data, 0 };
	s->s = wl_compositor_create_surface(wm.comp);
	wl_surface_set_user_data(s->s, &s->hit);
	s->sh = river_window_manager_v1_get_shell_surface(wm.mgr, s->s);
	s->node = river_shell_surface_v1_get_node(s->sh);
	s->x = x; s->y = y; s->w = w; s->h = h;
	s->moved = true;
	scaler_init(&s->sc, s->s, surf_dens, s);
	wl_list_insert(wm.surfs.prev, &s->link);
	wm.restack = true;
	dirty();
	return s;
}

// O river 0.5 guarda um ponteiro para a superficie focada e nao o limpa quando ela morre; uma nova
// superficie no mesmo endereco pareceria ja focada. Por isso a destruicao espera o foco sair (reap).
static struct wl_list dead;
void surf_free(struct surf **sp) {
	struct surf *s = *sp;
	if (!s) return;
	*sp = NULL;
	if (wm.grab == s) { wm.grab = NULL; wm.refocus = true; }
	input_forget_surf(s);
	wl_surface_set_user_data(s->s, NULL);
	s->fn = NULL;
	s->moved = false;
	wl_list_remove(&s->link);
	wl_list_insert(&dead, &s->link);
	dirty();
}
static void reap(void) {
	struct surf *s, *t;
	wl_list_for_each_safe(s, t, &dead, link) {
		if (!s->moved) continue; // moved: ja passou por uma sequencia manage depois de morrer
		river_node_v1_destroy(s->node);
		river_shell_surface_v1_destroy(s->sh);
		scaler_done(&s->sc);
		wl_surface_destroy(s->s);
		wl_list_remove(&s->link);
		free(s);
	}
}

void surf_move(struct surf *s, int x, int y) {
	if (s->x == x && s->y == y) return;
	s->x = x; s->y = y;
	s->moved = true;
	dirty();
}

void surf_deaf(struct surf *s) {
	struct wl_region *r = wl_compositor_create_region(wm.comp);
	wl_surface_set_input_region(s->s, r);
	wl_region_destroy(r);
}

void surf_paint(struct surf *s, draw_fn fn, void *data) {
	s->fn = fn; s->fd = data;
	scaler_draw(&s->sc, s->s, s->w, s->h, fn, data);
	wl_surface_commit(s->s);
}

// ---- saidas (monitores)

struct output *output_at(int x, int y) {
	struct output *o, *best = NULL;
	long bd = 0;
	wl_list_for_each(o, &wm.outputs, link) {
		long dx = x < o->r.x ? o->r.x - x : x >= o->r.x + o->r.w ? x - o->r.x - o->r.w + 1 : 0;
		long dy = y < o->r.y ? o->r.y - y : y >= o->r.y + o->r.h ? y - o->r.y - o->r.h + 1 : 0;
		long d = dx * dx + dy * dy;
		if (!best || d < bd) { best = o; bd = d; }
	}
	return best;
}
void output_snap(struct output *o, int *x, int *y) { // em 150% so as coordenadas pares caem num pixel inteiro; nas outras o compositor borraria tudo
	double k = o && o->bg ? o->bg->sc.k : 1;
	int s = 1;
	while (s < 8 && fabs(s * k - round(s * k)) > .001) s++;
	if (s == 1 || s == 8) return;
	*x -= ((*x - o->r.x) % s + s) % s;
	*y -= ((*y - o->r.y) % s + s) % s;
}
struct output *output_cur(void) { return output_at(wm.ptr_x, wm.ptr_y); }

struct rect outputs_bbox(void) {
	struct rect b = { 0, 0, 0, 0 };
	struct output *o;
	bool first = true;
	wl_list_for_each(o, &wm.outputs, link) {
		if (first) { b = o->r; first = false; continue; }
		int x2 = b.x + b.w, y2 = b.y + b.h;
		if (o->r.x + o->r.w > x2) x2 = o->r.x + o->r.w;
		if (o->r.y + o->r.h > y2) y2 = o->r.y + o->r.h;
		if (o->r.x < b.x) b.x = o->r.x;
		if (o->r.y < b.y) b.y = o->r.y;
		b.w = x2 - b.x; b.h = y2 - b.y;
	}
	return b;
}

static void out_removed(void *d, struct river_output_v1 *o) { ((struct output *)d)->removed = true; }
// So aqui o monitor novo ja existe para os outros programas. Pedir o arranjo guardado antes disto era uma corrida: enquanto o papel de parede
// dele e' desenhado, o wlr-randr ainda responde que nao ha monitor nenhum, e a tela ficava no modo de fabrica (59 Hz em vez de 100).
static void out_wl(void *d, struct river_output_v1 *o, uint32_t n) { ((struct output *)d)->wl = n; wm.outs_new = true; }
static void displays_restore(void) { // monitor novo, um que dormiu e voltou, ou a sessao comecando
	wm.outs_new = false;
	char *p = config_path("displays.ini");
	if (p && access(p, R_OK) == 0) spawn("exec w31-control --displays");
	free(p);
}
static void out_pos(void *d, struct river_output_v1 *r, int32_t x, int32_t y) {
	struct output *o = d;
	o->r.x = x; o->r.y = y;
	wm.outs_changed = true;
	if (!o->has_area) { o->area.x = x; o->area.y = y; }
	o->bgdirty = true;
}
static void out_dim(void *d, struct river_output_v1 *r, int32_t w, int32_t h) {
	struct output *o = d;
	o->r.w = w; o->r.h = h;
	wm.outs_changed = true;
	if (!o->has_area) { o->area.w = w; o->area.h = h; }
	o->bgdirty = true;
}
static const struct river_output_v1_listener out_l = { .removed = out_removed, .wl_output = out_wl, .position = out_pos, .dimensions = out_dim };

static void ls_area(void *d, struct river_layer_shell_output_v1 *l, int32_t x, int32_t y, int32_t w, int32_t h) {
	struct output *o = d;
	o->area = (struct rect){ x, y, w, h };
	o->has_area = true;
	struct win *v; // janelas maximizadas acompanham a area util
	wl_list_for_each(v, &wm.wins, link) if (v->max && output_at(v->x + v->w / 2, v->y + v->h / 2) == o) v->do_max = true;
}
static const struct river_layer_shell_output_v1_listener lso_l = { ls_area };

static cairo_surface_t *wp;
static bool wp_tried;
void wallpaper_forget(void) {
	if (wp) cairo_surface_destroy(wp);
	wp = NULL;
	wp_tried = false;
}
static void draw_bg(cairo_t *c, double w, double h, void *mini) {
	d_rect(c, conf.desktop, 0, 0, w, h);
	cairo_matrix_t m;
	cairo_get_matrix(c, &m);
	cairo_identity_matrix(c); // em pixels da tela: o padrao e a imagem lado a lado so crescem de um em um
	const double k = mini ? m.xx : m.xx < 1.5 ? 1 : (int)(m.xx + .49);
	w *= m.xx; h *= m.yy;
	if (conf.has_pattern) { // 8x8, na cor do texto das janelas
		cairo_surface_t *p = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 8, 8);
		cairo_t *pc = cairo_create(p);
		for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) if (conf.pattern[y] >> (7 - x) & 1) d_rect(pc, COL(WINDOWTEXT), x, y, 1, 1);
		cairo_destroy(pc);
		cairo_save(c);
		cairo_scale(c, k, k);
		cairo_set_source_surface(c, p, 0, 0);
		cairo_pattern_set_extend(cairo_get_source(c), CAIRO_EXTEND_REPEAT);
		cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_NEAREST);
		cairo_paint(c);
		cairo_restore(c);
		cairo_surface_destroy(p);
	}
	if (!wp_tried && conf.wallpaper) {
		wp = cairo_image_surface_create_from_png(conf.wallpaper);
		if (cairo_surface_status(wp)) { fprintf(stderr, "papel de parede: %s nao abriu\n", conf.wallpaper); cairo_surface_destroy(wp); wp = NULL; }
	}
	wp_tried = true;
	if (!wp) return;
	int iw = cairo_image_surface_get_width(wp), ih = cairo_image_surface_get_height(wp);
	double sx = k, sy = k;
	if (conf.wallpaper_mode >= WP_FILL) {
		sx = w / iw; sy = h / ih;
		if (conf.wallpaper_mode == WP_FILL) sx = sy = sx > sy ? sx : sy;
		if (conf.wallpaper_mode == WP_FIT) sx = sy = sx < sy ? sx : sy;
	}
	cairo_save(c);
	if (conf.wallpaper_mode != WP_TILE) cairo_translate(c, (int)((w - iw * sx) / 2), (int)((h - ih * sy) / 2));
	cairo_scale(c, sx, sy);
	cairo_set_source_surface(c, wp, 0, 0);
	if (conf.wallpaper_mode == WP_TILE) cairo_pattern_set_extend(cairo_get_source(c), CAIRO_EXTEND_REPEAT);
	cairo_pattern_set_filter(cairo_get_source(c), sx == 1 && sy == 1 ? CAIRO_FILTER_NEAREST : CAIRO_FILTER_GOOD);
	cairo_paint(c);
	cairo_restore(c);
}

void bg_paint(cairo_t *c, double w, double h) { draw_bg(c, w, h, c); }
static void output_render(struct output *o) {
	if (!o->bgdirty || !o->r.w) return;
	o->bgdirty = false;
	surf_free(&o->bg);
	o->bg = surf_new(H_BG, o, o->r.x, o->r.y, o->r.w, o->r.h);
	surf_paint(o->bg, draw_bg, NULL);
}

// ---- desktops virtuais dinamicos: sempre ha um vazio no fim, e os vazios do meio somem

static void desks_normalize(void) {
	if (overview_active() && wm.op.type) return;
	bool used[MAXDESK + 1] = { 0 };
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) {
		if (w->desk >= MAXDESK) w->desk = MAXDESK - 1;
		if (w->desk >= wm.ndesk) wm.ndesk = w->desk + 1;
		if (w->desk >= 0) used[w->desk] = true;
	}
	int before = wm.ndesk;
	for (int d = wm.ndesk - 2; d >= 0; d--) {
		if (used[d] || d == wm.cur) continue;
		anim_desk_gone(d);
		wl_list_for_each(w, &wm.wins, link) if (w->desk > d) w->desk--;
		if (wm.cur > d) wm.cur--;
		if (wm.last > d) wm.last--;
		memmove(used + d, used + d + 1, (MAXDESK - d) * sizeof *used);
		wm.ndesk--;
	}
	if (used[wm.ndesk - 1] && wm.ndesk < MAXDESK) wm.ndesk++;
	while (wm.ndesk > 1 && !used[wm.ndesk - 1] && !used[wm.ndesk - 2] && wm.cur < wm.ndesk - 1) wm.ndesk--;
	if (before != wm.ndesk) { wm.changed = true; overview_dirty(); }
}

void desk_go(int d) {
	if (d < 0) d = 0;
	if (d >= wm.ndesk) d = wm.ndesk - 1;
	if (d == wm.cur) return;
	wm.restack = true;
	anim_desk(wm.cur, d);
	wm.last = wm.cur;
	wm.cur = d;
	menu_close();
	wm.focus = win_top();
	wm.refocus = wm.changed = true;
	if (!overview_active()) osd_desk();
	overview_dirty();
	dirty();
}

bool desk_only(int d, struct win *w) {
	struct win *v;
	wl_list_for_each(v, &wm.wins, link) if (v->desk == d && !v->bar && !v->closed && v != w && !(w && v->parent == w)) return false;
	return true;
}
int desk_insert(int p) {
	if (p < 0) p = 0;
	if (p >= wm.ndesk - 1 && desk_only(wm.ndesk - 1, NULL)) return wm.ndesk - 1; // no fim ja ha um vazio
	if (wm.ndesk >= MAXDESK) return -1;
	if (p > wm.ndesk) p = wm.ndesk;
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) if (w->desk >= p) w->desk++;
	if (wm.cur >= p) wm.cur++;
	if (wm.last >= p) wm.last++;
	wm.ndesk++;
	anim_desk_new(p);
	wm.changed = true;
	overview_dirty();
	dirty();
	return p;
}

void desk_send(struct win *w, int d) {
	if (!w || d < STICKY || d >= MAXDESK) return;
	if (d >= wm.ndesk) d = wm.ndesk - 1;
	w->desk = d;
	if (w->min) w->iplaced = false;
	struct win *c; // dialogos acompanham a janela dona
	wl_list_for_each(c, &wm.wins, link) if (c->parent == w && c != w) c->desk = d;
	wm.changed = wm.restack = true;
	overview_dirty();
	dirty();
}

// ---- a tela apagada

// Muitos monitores se desconectam ao dormir e voltam logo em seguida. Para o river o que volta e' um monitor novo, e ele o acende: a tela apagada
// por inatividade ficava acesa o resto da noite. Apagar de novo nao serve, porque o sinal que chega por um instante ja o acorda, e tudo recomeca.
// Mas a saida nova so e' ligada depois do nosso render_finish: com a tela apagada, ele fica para quando alguem voltar.
static struct ext_idle_notifier_v1 *idler;
static struct ext_idle_notification_v1 *back;
static struct wl_seat *seat;
static struct river_window_manager_v1 *held;

// Enquanto seguramos, o river nao tem como contar que esse monitor tambem se foi (uns caem de novo minutos depois), e o deixa morto na lista dele.
// Uma janela de camada que chegasse sem dizer o monitor (um aviso) ia parar ali, e o river abortava: a sessao inteira caia. Mas as que ja estavam
// num monitor que some ele fecha na hora: uma nossa em cada monitor no escuro, vazia e que nunca aparece, serve de canario.
static struct zwlr_layer_shell_v1 *layers;
static void let_go(void) { if (held) river_window_manager_v1_render_finish(held); held = NULL; }
static void canary_free(struct output *o) {
	if (!o->canary) return;
	zwlr_layer_surface_v1_destroy(o->canary);
	wl_surface_destroy(o->canary_s);
	o->canary = NULL;
}
static void canary_conf(void *d, struct zwlr_layer_surface_v1 *l, uint32_t serial, uint32_t w, uint32_t h) {}
static void canary_dead(void *d, struct zwlr_layer_surface_v1 *l) {
	struct output *o = d;
	canary_free(o);
	o->lost = true; // se ainda nao seguravamos, nao ha mais por que comecar
	wl_list_for_each(o, &wm.outputs, link) if (o->canary) return; // ha outro no escuro, e soltar agora o acenderia
	let_go(); // nao acende nada: o monitor ja nao existe. Na sequencia seguinte o river o tira da lista, e a que trouxer um novo e' segurada de novo
}
static const struct zwlr_layer_surface_v1_listener canary_l = { canary_conf, canary_dead };
static void canary_manage(void) { // o monitor padrao das janelas de camada so pode ser dito dentro de uma sequencia manage
	struct output *o, *lit = NULL;
	bool any = false;
	wl_list_for_each(o, &wm.outputs, link) if (o->wl) { canary_free(o); if (!lit) lit = o; }
	if (!wm.dark || !layers) return;
	wl_list_for_each(o, &wm.outputs, link) {
		if (o->wl || o->canary || o->lost || !o->ls) continue;
		river_layer_shell_output_v1_set_default(o->ls); // ainda sem wl_output: o unico jeito de o dizer
		o->canary_s = wl_compositor_create_surface(wm.comp);
		o->canary = zwlr_layer_shell_v1_get_layer_surface(layers, o->canary_s, NULL, ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND, "w31-canary");
		zwlr_layer_surface_v1_add_listener(o->canary, &canary_l, o);
		any = true;
	}
	if (any && lit) river_layer_shell_output_v1_set_default(lit->ls);
}

void screen_dark(bool on) {
	struct output *o;
	wm.dark = on;
	if (on) return;
	if (back) ext_idle_notification_v1_destroy(back);
	back = NULL;
	wl_list_for_each(o, &wm.outputs, link) canary_free(o);
	let_go();
}
static void back_idled(void *d, struct ext_idle_notification_v1 *n) {}
static void back_resumed(void *d, struct ext_idle_notification_v1 *n) { screen_dark(false); }
static const struct ext_idle_notification_v1_listener back_l = { back_idled, back_resumed };
static bool hold_dark(struct river_window_manager_v1 *m) {
	struct output *o;
	bool fresh = false;
	wl_list_for_each(o, &wm.outputs, link) fresh |= !o->wl && !o->removed && !o->lost; // ainda sem wl_output: o river nao a ligou
	if (!wm.dark || !fresh || !idler || !seat) return false;
	held = m;
	if (back) return true; // ja esperava: o monitor caiu e voltou mais uma vez
	// tecla ou mouse soltam daqui mesmo, sem depender do swayidle: uma falha aqui seria uma tela preta para sempre
	back = ext_idle_notifier_v1_get_version(idler) >= 2 ? ext_idle_notifier_v1_get_input_idle_notification(idler, 0, seat) : ext_idle_notifier_v1_get_idle_notification(idler, 0, seat);
	ext_idle_notification_v1_add_listener(back, &back_l, NULL);
	return true;
}

// ---- sequencias do river

// Primeira vez neste computador: num monitor de pontos muito pequenos, tudo ja comeca maior. O escolhido fica em wm.ini.
struct wlout { uint32_t name; int mw, mh, tr; bool panel; };
static struct wlout wlo[16];
static void zoom_first(void) {
	struct output *o;
	double z = 0;
	wl_list_for_each(o, &wm.outputs, link) for (int i = 0; i < 16; i++) if (wlo[i].name && wlo[i].name == o->wl) {
		double v = zoom_for(o->r.w, wlo[i].tr & 1 ? wlo[i].mh : wlo[i].mw);
		if (!z || wlo[i].panel) z = v; // a tela do proprio laptop decide
	}
	if (!z) return;
	if (z > zoom_limit()) z = zoom_limit();
	conf.zoom = z;
	if (z != g_zoom) zoom_save(z);
}

static void on_manage(void *d, struct river_window_manager_v1 *m) {
	wm.in_manage = true;
	wm.dirty_sent = false;
	struct output *o, *ot;
	wl_list_for_each_safe(o, ot, &wm.outputs, link) {
		if (!o->removed) continue;
		wm.outs_changed = true;
		surf_free(&o->bg);
		canary_free(o);
		if (o->ls) river_layer_shell_output_v1_destroy(o->ls);
		river_output_v1_destroy(o->obj);
		wl_list_remove(&o->link);
		free(o);
		struct win *w;
		wl_list_for_each(w, &wm.wins, link) { if (w->max) w->do_max = true; w->iplaced = false; }
	}
	struct win *w, *wt;
	wl_list_for_each_safe(w, wt, &wm.wins, link) if (w->closed) win_destroy(w);
	struct win *all[512]; // copia: win_manage pode reordenar a lista
	int n = 0;
	wl_list_for_each(w, &wm.wins, link) if (n < 512) all[n++] = w;
	for (int i = 0; i < n; i++) win_manage(all[i]);
	if (wm.outs_changed && !wl_list_empty(&wm.outputs)) {
		wm.outs_changed = false;
		outputs_changed();
	}
	if (!conf.zoom) zoom_first();
	wm.ready = true;
	desks_normalize();
	input_manage();
	switch_manage();
	focus_manage();
	struct surf *s;
	wl_list_for_each(s, &dead, link) s->moved = true;
	canary_manage();
	wm.in_manage = false;
	river_window_manager_v1_manage_finish(m);
}

static void on_render(void *d, struct river_window_manager_v1 *m) {
	reap();
	anim_begin();
	input_render();
	struct output *o;
	wl_list_for_each(o, &wm.outputs, link) output_render(o);
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) win_render(w);
	struct surf *s;
	wl_list_for_each(s, &wm.surfs, link) if (s->moved) {
		int x = s->x, y = s->y;
		s->moved = false;
		output_snap(output_at(x, y), &x, &y);
		river_node_v1_set_position(s->node, x, y);
	}
	if (wm.restack) {
		wm.restack = false;
		for (enum hit_kind k = H_BG; k <= H_MENU; k++) {
			if (k == H_PART) { // a barra fica acima das janelas, menos de uma em tela cheia no topo
				struct win *top = win_top();
				bool full = top && top->full;
				if (full) wl_list_for_each(w, &wm.wins, link) if (w->bar) river_node_v1_place_top(w->node);
				wl_list_for_each(w, &wm.wins, link) if (!w->bar) river_node_v1_place_top(w->node);
				if (!full) wl_list_for_each(w, &wm.wins, link) if (w->bar) river_node_v1_place_top(w->node);
			}
			else wl_list_for_each(s, &wm.surfs, link) if (s->hit.kind == k) river_node_v1_place_top(s->node);
		}
	}
	if (!hold_dark(m)) river_window_manager_v1_render_finish(m);
}

static void on_unavailable(void *d, struct river_window_manager_v1 *m) {
	// ao reiniciar, o river pode ainda nao ter percebido que o WM anterior saiu
	static const char *env = "W31_RETRY";
	int n = getenv(env) ? atoi(getenv(env)) : 0;
	if (n >= 10) { fprintf(stderr, "w31-wm: ja existe outro window manager\n"); exit(1); }
	char *v = fmt("%d", n + 1);
	setenv(env, v, 1);
	usleep(200000);
	execvp(g_argv[0], g_argv);
	exit(1);
}
static void on_finished(void *d, struct river_window_manager_v1 *m) { exit(0); }
static void on_locked(void *d, struct river_window_manager_v1 *m) { wm.locked = true; ipc_say("locked 1\n"); anim_stop(); menu_close(); overview_close(); tasks_close(); }
static void on_unlocked(void *d, struct river_window_manager_v1 *m) { wm.locked = false; ipc_say("locked 0\n"); wm.refocus = true; }
static void on_window(void *d, struct river_window_manager_v1 *m, struct river_window_v1 *w) { win_new(w); }
static void on_output(void *d, struct river_window_manager_v1 *m, struct river_output_v1 *r) {
	struct output *o = calloc(1, sizeof *o);
	o->obj = r;
	river_output_v1_add_listener(r, &out_l, o);
	if (wm.ls) {
		o->ls = river_layer_shell_v1_get_output(wm.ls, r);
		river_layer_shell_output_v1_add_listener(o->ls, &lso_l, o);
	}
	wl_list_insert(wm.outputs.prev, &o->link);
}
static void on_seat(void *d, struct river_window_manager_v1 *m, struct river_seat_v1 *s) { input_seat(s); }
static const struct river_window_manager_v1_listener mgr_l = {
	.unavailable = on_unavailable, .finished = on_finished, .manage_start = on_manage, .render_start = on_render,
	.session_locked = on_locked, .session_unlocked = on_unlocked, .window = on_window, .output = on_output, .seat = on_seat,
};

static void wo_geom(void *d, struct wl_output *w, int32_t x, int32_t y, int32_t mw, int32_t mh, int32_t sub, const char *mk, const char *md, int32_t tr) { struct wlout *o = d; o->mw = mw; o->mh = mh; o->tr = tr; }
static void wo_mode(void *d, struct wl_output *w, uint32_t f, int32_t a, int32_t b, int32_t r) { if (f & WL_OUTPUT_MODE_CURRENT && r > wm.hz) wm.hz = r; }
static void wo_done(void *d, struct wl_output *w) {}
static void wo_scale(void *d, struct wl_output *w, int32_t f) {}
static void wo_name(void *d, struct wl_output *w, const char *n) { ((struct wlout *)d)->panel = !strncmp(n, "eDP", 3) || !strncmp(n, "LVDS", 4) || !strncmp(n, "DSI", 3); }
static void wo_desc(void *d, struct wl_output *w, const char *n) {}
static const struct wl_output_listener wo_l = { wo_geom, wo_mode, wo_done, wo_scale, wo_name, wo_desc };

static void on_global(void *d, struct wl_registry *r, uint32_t n, const char *i, uint32_t v) {
	scale_global(r, n, i);
	if (!strcmp(i, "wl_output")) for (int k = 0; k < 16; k++) if (!wlo[k].name) { wlo[k].name = n; wl_output_add_listener(wl_registry_bind(r, n, &wl_output_interface, v < 4 ? v : 4), &wo_l, &wlo[k]); break; }
#define G(var, iface, want) if (!strcmp(i, iface.name)) var = wl_registry_bind(r, n, &iface, v < want ? v : want)
	G(wm.comp, wl_compositor_interface, 4);
	G(g_shm, wl_shm_interface, 1);
	G(wm.mgr, river_window_manager_v1_interface, 4);
	G(wm.xkb, river_xkb_bindings_v1_interface, 3);
	G(wm.ls, river_layer_shell_v1_interface, 1);
	G(wm.ftl, ext_foreign_toplevel_list_v1_interface, 1);
	if (!strcmp(i, ext_foreign_toplevel_list_v1_interface.name)) overview_init();
	G(wm.ccm, ext_image_copy_capture_manager_v1_interface, 1);
	G(wm.csm, ext_foreign_toplevel_image_capture_source_manager_v1_interface, 1);
	G(wm.shapes, wp_cursor_shape_manager_v1_interface, 1);
	G(idler, ext_idle_notifier_v1_interface, 2);
	G(layers, zwlr_layer_shell_v1_interface, 1);
	if (!strcmp(i, river_input_manager_v1_interface.name)) devices_input(wl_registry_bind(r, n, &river_input_manager_v1_interface, 1));
	if (!strcmp(i, river_libinput_config_v1_interface.name)) devices_libinput(wl_registry_bind(r, n, &river_libinput_config_v1_interface, 1));
	if (!strcmp(i, river_xkb_config_v1_interface.name)) keymap_init(wl_registry_bind(r, n, &river_xkb_config_v1_interface, 1));
	static bool got_seat;
	if (!strcmp(i, "wl_seat") && !got_seat) { got_seat = true; input_init(seat = wl_registry_bind(r, n, &wl_seat_interface, v < 4 ? v : 4)); }
}
static void on_global_rm(void *d, struct wl_registry *r, uint32_t n) { for (int k = 0; k < 16; k++) if (wlo[k].name == n) wlo[k] = (struct wlout){ 0 }; }
static const struct wl_registry_listener reg_l = { on_global, on_global_rm };

void wm_restart(void) {
	state_save();
	wl_display_disconnect(wm.dpy);
	unsetenv("W31_RETRY");
	execvp(g_argv[0], g_argv);
	exit(1);
}

static int min_timeout(int a, int b) { return a < 0 ? b : b < 0 ? a : a < b ? a : b; }

int main(int argc, char **argv) {
	g_argv = argv;
	setvbuf(stderr, NULL, _IOLBF, 0);
	signal(SIGCHLD, SIG_IGN);
	signal(SIGPIPE, SIG_IGN);
	util_init();
	wl_list_init(&wm.outputs);
	wl_list_init(&wm.wins);
	wl_list_init(&wm.surfs);
	wl_list_init(&dead);
	wm.ndesk = 1;
	conf_load();
	g_zoom = conf.zoom ? conf.zoom : 1;
	if (!(wm.dpy = wl_display_connect(NULL))) { fprintf(stderr, "w31-wm: sem servidor Wayland\n"); return 1; }
	wl_registry_add_listener(wl_display_get_registry(wm.dpy), &reg_l, NULL);
	wl_display_roundtrip(wm.dpy);
	if (!wm.mgr || !wm.xkb || river_xkb_bindings_v1_get_version(wm.xkb) < 3 || river_window_manager_v1_get_version(wm.mgr) < 4) {
		fprintf(stderr, "w31-wm: precisa do river 0.5 ou mais novo\n");
		return 1;
	}
	ipc_init();
	river_window_manager_v1_add_listener(wm.mgr, &mgr_l, NULL);
	wl_display_roundtrip(wm.dpy); // se ja houver outro no lugar, para em on_unavailable
	ipc_listen();
	gest_init();

	for (;;) {
		while (wl_display_prepare_read(wm.dpy)) wl_display_dispatch_pending(wm.dpy);
		if (wl_display_flush(wm.dpy) < 0 && errno != EAGAIN) { wl_display_cancel_read(wm.dpy); break; }
		struct pollfd p[32] = { { wl_display_get_fd(wm.dpy), POLLIN, 0 } };
		int n = 1 + ipc_poll(p + 1, 29), ng = gest_poll(p + n);
		int to = min_timeout(min_timeout(input_timeout(), gest_timeout()), min_timeout(min_timeout(popups_timeout(), overview_timeout()), held ? -1 : anim_timeout())); // segurando um quadro, a animacao nao anda
		int r = poll(p, n + ng, to);
		if (r > 0 && p[0].revents) { if (wl_display_read_events(wm.dpy) < 0) break; }
		else wl_display_cancel_read(wm.dpy);
		if (wl_display_dispatch_pending(wm.dpy) < 0) break;
		if (r > 0) ipc_handle(p + 1, n - 1);
		gest_handle(p + n, r > 0 ? ng : 0);
		if (wm.reload) { wm.reload = false; conf_reload(); }
		if (wm.outs_new) displays_restore();
		input_tick();
		popups_tick();
		overview_tick();
		if (!held) anim_tick();
		if (wm.changed && !wm.op.type) { wm.changed = false; state_save(); ipc_changed(); tasks_refresh(); }
	}
	int e = wl_display_get_error(wm.dpy);
	if (e == EPROTO) {
		const struct wl_interface *i = NULL;
		uint32_t id, code = wl_display_get_protocol_error(wm.dpy, &i, &id);
		fprintf(stderr, "w31-wm: erro de protocolo %u em %s\n", code, i ? i->name : "?");
	}
	return e ? 2 : 0; // 0: o river encerrou
}
