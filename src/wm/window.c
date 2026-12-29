#include <math.h>
#include "wm.h"

// ---- estado

static bool minimized(struct win *w) { // ela ou a dona
	int guard = 0;
	for (struct win *p = w; p && guard < 8; p = p->parent, guard++) if (p->min) return true;
	return false;
}
bool win_visible(struct win *w) { return (w->desk == STICKY || w->desk == wm.cur) && !minimized(w); }

static bool fixed_size(struct win *w) { return w->maxw > 0 && w->maxh > 0 && w->minw == w->maxw && w->minh == w->maxh; }
// dialogo solto dos nossos programas (Executar, Compartilhar...)
static bool center_alone(struct win *w, const struct rect *a);
static bool icon_free(struct win *w, int x, int y);
static void icon_place(struct win *w);
static bool own_dialog(struct win *w) { return !w->parent && !w->bar && w->app && !strncmp(w->app, "w31-", 4) && fixed_size(w); }
bool win_can_max(struct win *w) { return !w->bar && !w->parent && !fixed_size(w); }

int win_flags(struct win *w) {
	int f = w == wm.focus ? FR_ACTIVE : 0;
	if (w->max) f |= FR_MAXIMIZED;
	if (fixed_size(w)) f |= FR_FIXED;
	if (w->parent || own_dialog(w)) return f | (fixed_size(w) ? FR_DIALOG : 0);
	f |= FR_HASMIN;
	return win_can_max(w) ? f | FR_HASMAX : f;
}

void frame_size(struct win *w, int *b, int *t) {
	*b = w->max ? 0 : zi(FR_B);
	*t = zi(FR_T);
}

struct rect win_frame(struct win *w) {
	int b, t;
	frame_size(w, &b, &t);
	return (struct rect){ w->x - b, w->y - b - t, w->w + 2 * b, w->h + 2 * b + t };
}

const char *win_name(struct win *w) {
	if (w->title && *w->title) return w->title;
	const struct app *a = app_find(w->app);
	return a && a->name ? a->name : w->app && *w->app ? w->app : _("Untitled", "Sem título");
}

struct win *win_top(void) {
	struct win *w, *sticky = NULL;
	wl_list_for_each_reverse(w, &wm.wins, link) {
		if (!win_visible(w) || !w->w || w->bar) continue;
		if (w->desk != STICKY) return w;
		if (!sticky) sticky = w;
	}
	return sticky;
}

// Move a janela e seus dialogos para o topo, mantendo a ordem relativa entre eles.
static bool descends(struct win *w, struct win *root) {
	for (int i = 0; w && i < 8; i++, w = w->parent) if (w == root) return true;
	return false;
}
static void raise_tree(struct win *root) {
	struct wl_list tmp;
	wl_list_init(&tmp);
	struct win *w, *t;
	wl_list_for_each_safe(w, t, &wm.wins, link) if (w != root && descends(w, root)) {
		wl_list_remove(&w->link);
		wl_list_insert(tmp.prev, &w->link);
	}
	wl_list_remove(&root->link);
	wl_list_insert(wm.wins.prev, &root->link);
	wl_list_insert_list(wm.wins.prev, &tmp);
}
void win_raise(struct win *w) {
	struct win *root = w;
	for (int i = 0; root->parent && i < 8; i++) root = root->parent;
	raise_tree(root);
	if (root != w) raise_tree(w);
	wm.restack = true;
	dirty();
}
void win_lower(struct win *w) {
	wl_list_remove(&w->link);
	wl_list_insert(&wm.wins, &w->link);
	if (wm.focus == w) wm.focus = win_top();
	wm.restack = wm.refocus = wm.changed = true;
	dirty();
}

void win_focus(struct win *w) {
	if (!w || w->bar) return;
	for (struct win *p = w; p; p = p->parent) if (p->min) { anim_icon(p); p->min = false; surf_free(&p->icon); }
	if (w->desk != STICKY && w->desk != wm.cur) desk_go(w->desk);
	if (wm.focus != w) wm.changed = true;
	wm.focus = w;
	wm.refocus = true;
	win_raise(w);
}

// ---- operacoes: mudam o estado e deixam pendencias para a sequencia manage

void win_resize(struct win *w, int cw, int ch) {
	if (w->minw && cw < w->minw) cw = w->minw;
	if (w->minh && ch < w->minh) ch = w->minh;
	if (w->maxw && cw > w->maxw) cw = w->maxw;
	if (w->maxh && ch > w->maxh) ch = w->maxh;
	int floor_w = zi(4 * FR_S);
	w->pw = cw < floor_w ? floor_w : cw;
	w->ph = ch < 1 ? 1 : ch;
	w->do_propose = true;
	dirty();
}

void win_minimize(struct win *w) {
	if (w->min || w->bar) return;
	if (w->parent) { win_minimize(w->parent); return; }
	if (w->w && (!w->iplaced || !icon_free(w, w->ix, w->iy))) icon_place(w); // volta ao lugar de antes, se ninguem o ocupou
	anim_icon(w);
	w->min = true;
	if (wm.focus && !win_visible(wm.focus)) wm.focus = win_top();
	wm.refocus = wm.changed = true;
	overview_dirty();
	dirty();
}

static void save_rect(struct win *w) { if (!w->max && !w->tile && !w->full) w->saved = (struct rect){ w->x, w->y, w->w, w->h }; }
static void load_rect(struct win *w) {
	w->x = w->saved.x; w->y = w->saved.y;
	if (w->saved.w > 0) win_resize(w, w->saved.w, w->saved.h);
	else { w->pw = w->ph = 0; w->do_propose = true; }
	dirty();
}

void win_maximize(struct win *w, bool on) {
	if (w->max == on || (on && !win_can_max(w))) return;
	anim_win(w);
	if (on) save_rect(w);
	w->max = on;
	w->tile = 0;
	w->do_max = true;
	if (!on) load_rect(w);
	wm.changed = true;
	dirty();
}

void win_restore(struct win *w) {
	if (w->min) { win_focus(w); return; }
	if (w->full) win_fullscreen(w, false, NULL);
	else if (w->max) win_maximize(w, false);
	else if (w->tile) { anim_win(w); w->tile = 0; load_rect(w); }
	wm.changed = true;
}

void win_fullscreen(struct win *w, bool on, struct river_output_v1 *o) {
	if (w->bar || w->full == on) return;
	if (on) save_rect(w);
	w->full = on;
	wm.restack = true;
	w->full_on = o;
	w->do_full = true;
	if (!on) { if (w->max) w->do_max = true; else load_rect(w); }
	wm.changed = true;
	dirty();
}

struct rect tile_rect(const struct output *o, int side) {
	const struct rect *a = &o->area;
	int hw = a->w / 2, hh = a->h / 2;
	bool right = side == 1 || side == 5 || side == 7, left = side == -1 || side == 4 || side == 6;
	bool top = side == 2 || side == 4 || side == 5, bottom = side == 3 || side == 6 || side == 7;
	return (struct rect){ a->x + (right ? hw : 0), a->y + (bottom ? hh : 0), right ? a->w - hw : left ? hw : a->w, bottom ? a->h - hh : top ? hh : a->h };
}
void win_tile(struct win *w, int side) { win_tile_on(w, NULL, side); }
void win_tile_on(struct win *w, struct output *o, int side) {
	if (!win_can_max(w)) return;
	anim_win(w);
	if (w->full) win_fullscreen(w, false, NULL);
	save_rect(w);
	if (w->max) { w->max = false; w->do_max = true; }
	if (!o && !(o = output_at(w->x + w->w / 2, w->y + w->h / 2))) return;
	const int b = zi(FR_B), t = zi(FR_T);
	const struct rect r = tile_rect(o, side);
	w->tile = side;
	w->x = r.x + b;
	w->y = r.y + b + t;
	win_resize(w, r.w - 2 * b, r.h - 2 * b - t);
	wm.changed = true;
}

void win_snap(struct win *w, int dx, int dy) { // Super+setas: anda entre as metades, os cantos e a tela toda
	const int s = w->max || w->full ? 0 : w->tile;
	const int h = s == -1 || s == 4 || s == 6 ? -1 : s == 1 || s == 5 || s == 7 ? 1 : 0, v = s == 2 || s == 4 || s == 5 ? -1 : s == 3 || s == 6 || s == 7 ? 1 : 0;
	if (dy < 0 && (!s || v < 0)) { win_maximize(w, true); return; }
	if (dy > 0 && (!s || v > 0)) { win_restore(w); return; }
	int nh = dx ? dx : h, nv = dx ? (dx == h ? 0 : v) : v + dy; // de novo para o mesmo lado: o canto vira a metade inteira
	if (!dx && !h) nv = 0;
	if (!nh && !nv) { win_restore(w); return; }
	win_tile(w, nh < 0 ? (nv < 0 ? 4 : nv > 0 ? 6 : -1) : nh > 0 ? (nv < 0 ? 5 : nv > 0 ? 7 : 1) : nv < 0 ? 2 : 3);
}

void win_close(struct win *w) { w->do_close = true; dirty(); }

// Barra: inteira dentro do monitor, grudando nas bordas.
static void bar_clamp(struct win *w) {
	struct output *o = output_at(w->x + w->w / 2, w->y + w->h / 2);
	if (!o || !w->w) return;
	int r = o->area.x + o->area.w - w->w, b = o->area.y + o->area.h - w->h;
	if (w->x < o->area.x + 10) w->x = o->area.x;
	else if (w->x > r - 10) w->x = r;
	if (w->y < o->area.y + 10) w->y = o->area.y;
	else if (w->y > b - 10) w->y = b;
}
static void bar_place(struct win *w) {
	char *p = config_path("bar.pos");
	FILE *f = fopen(p, "re");
	struct output *o = output_cur();
	if (!f || fscanf(f, "%d %d", &w->x, &w->y) != 2) {
		// na barra de titulo de uma janela maximizada, ao lado dos botoes, como a do Office
		w->x = o ? o->area.x + o->area.w - w->w - zi(2 * (FR_S + 1)) : 0;
		w->y = o ? o->area.y : 0;
	} else if (w->x < 0) w->x += outputs_bbox().w - w->w; // negativo: distancia da borda direita
	if (f) fclose(f);
	free(p);
	bar_clamp(w);
}
void bar_save(struct win *w) {
	char *p = config_path("bar.pos");
	FILE *f = fopen(p, "we");
	int W = outputs_bbox().w;
	if (f) { fprintf(f, "%d %d\n", w->x + w->w / 2 > W / 2 ? w->x + w->w - W - 1 : w->x, w->y); fclose(f); }
	free(p);
}

// A barra de titulo nunca pode ficar inalcancavel.
void win_clamp(struct win *w) {
	if (w->bar) { bar_clamp(w); return; }
	int b, t;
	frame_size(w, &b, &t);
	struct output *o = output_at(w->x + w->w / 2, w->y - t / 2);
	if (!o || w->max || w->full) return;
	int keep = zi(3 * FR_S);
	if (w->y < o->area.y + t) w->y = o->area.y + t;
	if (w->y > o->area.y + o->area.h) w->y = o->area.y + o->area.h;
	struct rect bb = outputs_bbox();
	if (w->x + w->w < bb.x + keep) w->x = bb.x + keep - w->w;
	if (w->x > bb.x + bb.w - keep) w->x = bb.x + bb.w - keep;
}

static bool center_alone(struct win *w, const struct rect *a) { // perguntas soltas (senha, Executar, Compartilhar...): no meio da tela
	if (w->parent || !fixed_size(w) || w->w >= a->w / 2 || w->h >= a->h / 2) return false;
	w->x = a->x + (a->w - w->w) / 2;
	w->y = a->y + (a->h - w->h) / 2;
	return true;
}
void outputs_changed(void) {
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) if (w->placed && w->w) { if (w->bar) bar_place(w); else win_clamp(w); }
}

static void fit_area(struct win *w, const struct rect *a, int cw, int ch) { // cabe inteira na area util
	int b, t;
	frame_size(w, &b, &t);
	if (w->x + cw + b > a->x + a->w) w->x = a->x + a->w - cw - b;
	if (w->y + ch + b > a->y + a->h) w->y = a->y + a->h - ch - b;
	if (w->x < a->x + b) w->x = a->x + b;
	if (w->y < a->y + b + t) w->y = a->y + b + t;
}
double zoom_limit(void) {
	struct output *o;
	double m = 1, z;
	wl_list_for_each(o, &wm.outputs, link) if ((z = zoom_max(o->r.w, o->r.h)) > m) m = z;
	return m;
}
void zoom_save(double z) {
	char *v = fmt("%g", z);
	conf.zoom = z;
	ini_set("wm.ini", "", "zoom", v); // os programas acompanham o arquivo
	free(v);
	zoom_apply(z);
}
void zoom_apply(double z) {
	const double k = z / g_zoom;
	const int ob = zi(FR_B), ot = zi(FR_T);
	menu_close();
	tasks_close();
	overview_close();
	g_zoom = z;
	icons_reload();
	const int b = zi(FR_B), t = zi(FR_T);
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) {
		bool own = w->app && !strncmp(w->app, "w31-", 4), fixed = fixed_size(w);
		w->drawn.w = -1;
		w->iplaced = false;
		surf_free(&w->icon);
		if (w->bar) continue; // a barra muda de tamanho sozinha, e segue presa ao lado em que esta
		if (own && !fixed) { w->saved.w = (int)(w->saved.w * k); w->saved.h = (int)(w->saved.h * k); }
		if (w->max) { w->do_max = true; continue; }
		if (w->full || !w->w) continue;
		if (w->tile) { win_tile(w, w->tile); continue; }
		w->x += b - ob; // o canto de cima da moldura fica onde estava
		w->y += b + t - ob - ot;
		if (own && fixed) { w->refit = now_ms() + 3000; continue; }
		struct output *o = output_at(w->x + w->w / 2, w->y + w->h / 2);
		if (!o) continue;
		int mw = o->area.w - 2 * b, mh = o->area.h - 2 * b - t, nw = own ? (int)(w->w * k) : w->w, nh = own ? (int)(w->h * k) : w->h;
		if (nw > mw) nw = mw;
		if (nh > mh) nh = mh;
		if (own) fit_area(w, &o->area, nw, nh);
		if (nw != w->w || nh != w->h) win_resize(w, nw, nh);
	}
	wm.restack = wm.changed = true;
	dirty();
}
static void place_new(struct win *w) {
	static int step;
	struct output *o = output_cur();
	if (!o) return;
	int b, t;
	frame_size(w, &b, &t);
	const struct rect *a = &o->area;
	int mw = a->w - 2 * b, mh = a->h - 2 * b - t;
	int cw = w->w > mw ? mw : w->w, ch = w->h > mh ? mh : w->h;
	if (w->parent && w->parent->w) {
		w->x = w->parent->x + (w->parent->w - cw) / 2;
		w->y = w->parent->y + (w->parent->h - ch) / 2;
	} else if (!center_alone(w, a)) {
		w->cascaded = now_ms();
		int d = zi(FR_B + FR_T), n = step++ % 10;
		w->x = a->x + b + n * d;
		w->y = a->y + b + t + n * d;
	}
	fit_area(w, a, cw, ch);
	w->cx = w->x; w->cy = w->y;
	if (cw != w->w || ch != w->h) win_resize(w, cw, ch);
}

static int by_x(const void *a, const void *b) { const struct win *v = *(void *const *)a, *w = *(void *const *)b; return v->x != w->x ? v->x - w->x : v->y - w->y; }
static int by_y(const void *a, const void *b) { const struct win *v = *(void *const *)a, *w = *(void *const *)b; return v->y != w->y ? v->y - w->y : v->x - w->x; }
void windows_arrange(enum arrange how) {
	struct output *o = output_cur();
	if (!o) return;
	struct win *v[256], *w;
	int n = 0;
	wl_list_for_each(w, &wm.wins, link) {
		if (n >= 256 || (w->desk != wm.cur && w->desk != STICKY) || w->min || w->parent || w->bar) continue; // tudo que esta a vista, tambem o Program Manager e as janelas de tamanho fixo
		if (how == AR_UNDO ? w->undo.r.w <= 0 : output_at(w->x + w->w / 2, w->y + w->h / 2) != o) continue;
		v[n++] = w;
	}
	if (!n) return;
	if (how == AR_UNDO) {
		for (int i = 0; i < n; i++) {
			w = v[i];
			anim_win(w);
			if (w->full) win_fullscreen(w, false, NULL);
			if (w->max != w->undo.max) { w->max = w->undo.max; w->do_max = true; }
			w->tile = w->undo.tile;
			w->saved = w->undo.saved;
			w->x = w->undo.r.x; w->y = w->undo.r.y;
			win_resize(w, w->undo.r.w, w->undo.r.h);
			w->undo.r.w = 0;
		}
		wm.changed = true;
		return;
	}
	struct win *st[256]; // na ordem em que estao empilhadas
	memcpy(st, v, n * sizeof *v);
	// colunas e linhas seguem a posicao na tela: repetir o atalho nao embaralha
	if (how == AR_COLUMNS) qsort(v, n, sizeof *v, by_x);
	if (how == AR_ROWS) qsort(v, n, sizeof *v, by_y);
	if (how == AR_MAIN) { // a ativa ocupa o lado esquerdo; as outras se empilham a direita
		struct win *f = wm.focus && wm.focus->parent ? wm.focus->parent : wm.focus;
		int k = n - 1;
		for (int i = 0; i < n; i++) if (v[i] == f) k = i;
		f = v[k];
		v[k] = v[0];
		v[0] = f;
		qsort(v + 1, n - 1, sizeof *v, by_y);
	}
	int b = zi(FR_B), t = zi(FR_T), cols = how == AR_COLUMNS ? n : how == AR_ROWS ? 1 : (int)ceil(sqrt(n)), rows = (n + cols - 1) / cols;
	const struct rect *a = &o->area;
	for (int i = 0; i < n; i++) {
		w = v[i];
		anim_win(w);
		w->undo.r = (struct rect){ w->x, w->y, w->w, w->h };
		w->undo.saved = w->saved; w->undo.max = w->max; w->undo.tile = w->tile;
		if (w->full) win_fullscreen(w, false, NULL);
		if (w->max) { w->max = false; w->do_max = true; }
		w->tile = 0;
		struct rect r;
		if (how == AR_CASCADE) {
			int k = i % 10 * (b + t);
			r = (struct rect){ a->x + k, a->y + k, a->w * 2 / 3, a->h * 2 / 3 };
		} else if (how == AR_MAIN && n > 1) {
			int big = a->w * 3 / 5, k = i - 1, m = n - 1;
			r = i ? (struct rect){ a->x + big, a->y + k * a->h / m, a->w - big, (k + 1) * a->h / m - k * a->h / m } : (struct rect){ a->x, a->y, big, a->h };
		} else {
			int row = i / cols, in = row == rows - 1 ? n - row * cols : cols, col = i % cols;
			int x = col * a->w / in, y = row * a->h / rows;
			r = (struct rect){ a->x + x, a->y + y, (col + 1) * a->w / in - x, (row + 1) * a->h / rows - y };
		}
		w->x = r.x + b;
		w->y = r.y + b + t;
		if (!fixed_size(w)) win_resize(w, r.w - 2 * b, r.h - 2 * b - t);
		else if (how != AR_CASCADE) { w->x = r.x + (r.w - w->w) / 2; w->y = r.y + (r.h - w->h - t) / 2 + t; } // no meio do seu lugar
		fit_area(w, a, fixed_size(w) ? w->w : w->pw, fixed_size(w) ? w->h : w->ph); // as que nao encolhem tanto continuam inteiras na tela
	}
	// a frente das que ficaram de fora (o Program Manager, que esta em todos os desktops, taparia as arranjadas)
	struct win *f = wm.focus;
	while (f && f->parent) f = f->parent;
	bool in = false;
	for (int k = 0; k < 2; k++) for (int i = 0; i < n; i++) if (fixed_size(st[i]) == k) { win_raise(st[i]); in |= st[i] == f; } // as de tamanho fixo podem passar do seu lugar: por cima
	if (!in) win_focus(st[n - 1]);
	wm.changed = true;
}
void win_monitor(struct win *w, const char *dir) {
	if (w->parent) w = w->parent;
	struct output *from = output_at(w->x + w->w / 2, w->y + w->h / 2), *o, *to = NULL;
	if (!from) return;
	int cx = from->r.x + from->r.w / 2, cy = from->r.y + from->r.h / 2, best = 0;
	bool hor = *dir == 'l' || *dir == 'r', neg = *dir == 'l' || *dir == 'u';
	wl_list_for_each(o, &wm.outputs, link) { // o vizinho mais proximo naquela direcao
		int dx = o->r.x + o->r.w / 2 - cx, dy = o->r.y + o->r.h / 2 - cy, d = hor ? dx : dy, side = hor ? dy : dx;
		if (neg) d = -d;
		if (o == from || d <= 0 || abs(side) > d) continue;
		if (!to || d < best) { to = o; best = d; }
	}
	if (!to) return;
	int ox = w->x, oy = w->y;
	bool max = w->max, full = w->full;
	int tile = w->tile;
	if (full) win_fullscreen(w, false, NULL);
	if (max) win_maximize(w, false);
	w->x = to->area.x + (w->x - from->area.x) * to->area.w / from->area.w;
	w->y = to->area.y + (w->y - from->area.y) * to->area.h / from->area.h;
	win_clamp(w);
	if (max) win_maximize(w, true);
	if (tile) { w->tile = 0; win_tile(w, tile); }
	if (full) win_fullscreen(w, true, to->obj);
	struct win *c;
	wl_list_for_each(c, &wm.wins, link) if (c->parent == w) { c->x += w->x - ox; c->y += w->y - oy; win_clamp(c); }
	wm.changed = true;
	dirty();
}

// ---- icones de minimizados

enum { IW = 76, IH = 66 };
static void draw_icon(cairo_t *c, double W, double H, void *data) {
	struct win *w = data;
	d_icon(c, icon_for_app(w->app), (IW - 32) / 2, 2, 32);
	bool sel = menu_is_open(w);
	int tw, th;
	d_text_size(win_name(w), FT_SMALL | FT_WRAP2, IW - 4, &tw, &th);
	uint32_t bg = conf.desktop;
	bool dark = (bg >> 16 & 255) * 3 + (bg >> 8 & 255) * 6 + (bg & 255) < 1280;
	if (sel || conf.wallpaper) d_rect(c, sel ? COL(TITLE) : bg, (int)((IW - tw) / 2) - 2, 37, tw + 4, th + 1);
	d_rgb(c, sel ? COL(TITLETEXT) : dark ? C_WHITE : C_BLACK);
	d_text(c, win_name(w), FT_SMALL | FT_WRAP2, 2, 37, IW - 4, th, AL_CENTER);
}
void icon_paint(struct win *w) { if (w->icon) surf_paint(w->icon, draw_icon, w); }

struct rect icon_rect(struct win *w) { return (struct rect){ w->ix, w->iy, zi(IW), zi(IH) }; }
static bool icon_free(struct win *w, int x, int y) { // nenhum outro icone ali: do mesmo desktop, ou dos que estao em todos (o Gerenciador de Programas)
	struct win *v;
	wl_list_for_each(v, &wm.wins, link)
		if (v != w && v->min && v->iplaced && (v->desk == w->desk || v->desk == STICKY || w->desk == STICKY) && abs(v->ix - x) < zi(IW) && abs(v->iy - y) < zi(IH)) return false;
	return true;
}
static void icon_place(struct win *w) {
	struct output *o = output_at(w->x + w->w / 2, w->y + w->h / 2);
	if (!o) return;
	int iw = zi(IW), ih = zi(IH), cols = o->area.w / iw;
	if (cols < 1) cols = 1;
	for (int i = 0; i < 400; i++) { // primeira vaga, de baixo para cima
		int x = o->area.x + i % cols * iw, y = o->area.y + o->area.h - (i / cols + 1) * ih;
		if (icon_free(w, x, y)) { w->ix = x; w->iy = y; w->iplaced = true; return; }
	}
}
void icons_arrange(int desk) {
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) if (w->min && w->desk == desk) w->iplaced = false;
	wl_list_for_each(w, &wm.wins, link) if (w->min && w->desk == desk) {
		icon_place(w);
		if (w->icon) surf_move(w->icon, w->ix, w->iy);
	}
	dirty();
}

// ---- eventos do river

static void e_closed(void *d, struct river_window_v1 *o) { ((struct win *)d)->closed = true; }
static bool just_cascaded(struct win *w) { return w->cascaded && now_ms() - w->cascaded < 3000 && w->x == w->cx && w->y == w->cy && !w->max && !w->min; } // abriu ha pouco e ninguem mexeu nela
static void e_hint(void *d, struct river_window_v1 *o, int32_t a, int32_t b, int32_t c, int32_t e) {
	struct win *w = d;
	w->minw = a; w->minh = b; w->maxw = c; w->maxh = e;
	struct output *out = output_at(w->x + w->w / 2, w->y + w->h / 2);
	if (just_cascaded(w) && out && w->w && center_alone(w, &out->area)) w->cascaded = 0; // o GTK 3 so avisa depois de abrir
}
static void e_dim(void *d, struct river_window_v1 *o, int32_t a, int32_t b) {
	struct win *w = d;
	if (w->w != a || w->h != b) overview_dirty();
	if (w->bar && w->placed && w->w && w->x + w->w / 2 > outputs_bbox().w / 2) w->x += w->w - a; // cresce para a esquerda
	if (w->w && (w->w != a || w->h != b) && !w->bar && w->app && !strncmp(w->app, "w31-", 4) && fixed_size(w)) { // caixa de dialogo nossa mudou de tamanho: continua inteira na tela
		struct output *o = output_at(w->x + w->w / 2, w->y + w->h / 2);
		if (w->refit && (int32_t)(w->refit - now_ms()) > 0) { w->x += (w->w - a) / 2; w->y += (w->h - b) / 2; }
		w->refit = 0;
		if (o) fit_area(w, &o->area, a, b);
	}
	if (!w->w) wm.changed = true;
	w->w = a; w->h = b;
}
static void e_app(void *d, struct river_window_v1 *o, const char *s) { setstr(&((struct win *)d)->app, s); }
static void e_title(void *d, struct river_window_v1 *o, const char *s) {
	struct win *w = d;
	setstr(&w->title, s);
	if (w->icon) icon_paint(w);
	wm.changed = true;
}
static void e_parent(void *d, struct river_window_v1 *o, struct river_window_v1 *p) {
	struct win *w = d, *q = p ? river_window_v1_get_user_data(p) : NULL;
	for (struct win *a = q; a; a = a->parent) if (a == w) return; // sem ciclos
	w->parent = q;
	if (q) { w->desk = q->desk; if (wm.focus == q || w->fresh) win_raise(w); }
	if (q && just_cascaded(w)) { w->cascaded = 0; w->placed = false; } // a mae so chegou depois de abrir (portal): posiciona de novo, sobre ela
}
static void e_deco(void *d, struct river_window_v1 *o, uint32_t h) {}
static void e_move(void *d, struct river_window_v1 *o, struct river_seat_v1 *s) { op_begin(OP_MOVE, d, 0); }
static void e_resize(void *d, struct river_window_v1 *o, struct river_seat_v1 *s, uint32_t e) { op_begin(OP_RESIZE, d, e); }
static void e_menu(void *d, struct river_window_v1 *o, int32_t x, int32_t y) { menu_window(d); }
static void e_max(void *d, struct river_window_v1 *o) { win_maximize(d, true); }
static void e_unmax(void *d, struct river_window_v1 *o) { win_maximize(d, false); }
static void e_full(void *d, struct river_window_v1 *o, struct river_output_v1 *p) { win_fullscreen(d, true, p); }
static void e_unfull(void *d, struct river_window_v1 *o) { win_fullscreen(d, false, NULL); }
static void e_min(void *d, struct river_window_v1 *o) { win_minimize(d); }
static void e_pid(void *d, struct river_window_v1 *o, int32_t p) {}
static void e_pres(void *d, struct river_window_v1 *o, uint32_t p) {}
static void e_ident(void *d, struct river_window_v1 *o, const char *s) { setstr(&((struct win *)d)->ident, s); }
static const struct river_window_v1_listener win_l = {
	.closed = e_closed, .dimensions_hint = e_hint, .dimensions = e_dim, .app_id = e_app, .title = e_title, .parent = e_parent,
	.decoration_hint = e_deco, .pointer_move_requested = e_move, .pointer_resize_requested = e_resize,
	.show_window_menu_requested = e_menu, .maximize_requested = e_max, .unmaximize_requested = e_unmax,
	.fullscreen_requested = e_full, .exit_fullscreen_requested = e_unfull, .minimize_requested = e_min,
	.unreliable_pid = e_pid, .presentation_hint = e_pres, .identifier = e_ident,
};

static void part_dens(void *d) { ((struct win *)d)->drawn.w = -1; dirty(); } // outro monitor, outra escala: refaz a moldura
struct win *win_new(struct river_window_v1 *obj) {
	struct win *w = calloc(1, sizeof *w);
	w->obj = obj;
	w->node = river_window_v1_get_node(obj);
	w->fresh = true;
	w->desk = wm.cur;
	for (int i = 0; i < P_N; i++) {
		struct part *p = &w->part[i];
		p->hit = (struct hit){ H_PART, w, i };
		p->s = wl_compositor_create_surface(wm.comp);
		wl_surface_set_user_data(p->s, &p->hit);
		scaler_init(&p->sc, p->s, part_dens, w);
		p->deco = river_window_v1_get_decoration_below(obj, p->s);
	}
	river_window_v1_add_listener(obj, &win_l, w);
	wl_list_insert(wm.wins.prev, &w->link);
	wm.restack = wm.changed = true;
	return w;
}

void win_destroy(struct win *w) {
	overview_forget(w);
	popups_forget(w);
	input_forget(w);
	surf_free(&w->icon);
	struct win *c, *next = NULL;
	wl_list_for_each(c, &wm.wins, link) if (c->parent == w) c->parent = w->parent;
	if (wm.focus == w) next = w->parent;
	wl_list_remove(&w->link);
	if (wm.focus == w) {
		wm.focus = next && win_visible(next) ? next : win_top();
		if (wm.focus) win_raise(wm.focus);
		wm.refocus = true;
	}
	for (int i = 0; i < P_N; i++) {
		river_decoration_v1_destroy(w->part[i].deco);
		scaler_done(&w->part[i].sc);
		wl_surface_destroy(w->part[i].s);
	}
	river_node_v1_destroy(w->node);
	river_window_v1_destroy(w->obj);
	free(w->title); free(w->app); free(w->ident); free(w->drawn.title);
	free(w);
	wm.changed = true;
	overview_dirty();
}

void win_manage(struct win *w) {
	if (w->fresh) {
		w->fresh = false;
		w->bar = w->app && !strcmp(w->app, "w31-bar") && !w->parent;
		river_window_v1_use_ssd(w->obj);
		if (!w->bar) river_window_v1_set_tiled(w->obj, 15); // sem sombra nem cantos redondos nos apps com CSD
		river_window_v1_set_capabilities(w->obj, 15);
		if (state_restore(w)) {
			w->placed = w->w > 0 || w->bar;
			if (w->max) w->do_max = true;
			else { w->pw = w->bar ? 0 : w->w; w->ph = w->bar ? 0 : w->h; w->do_propose = true; }
			w->w = w->h = 0;
		} else {
			if (w->app && !strcmp(w->app, "w31-progman")) w->desk = STICKY; // presente em todos os desktops
			if (!w->do_propose && !w->do_max && !w->do_full) { w->pw = w->ph = 0; w->do_propose = true; }
			if (w->bar) {
				w->desk = STICKY;
				wm.restack = true;
			} else {
				wm.focus = w;
				wm.refocus = true;
				win_raise(w);
			}
		}
	}
	if (w->do_full) {
		w->do_full = false;
		struct output *o = output_at(w->x + w->w / 2, w->y + w->h / 2);
		if (w->full && (w->full_on || o)) {
			river_window_v1_fullscreen(w->obj, w->full_on ? w->full_on : o->obj);
			river_window_v1_inform_fullscreen(w->obj);
		} else if (!w->full) {
			river_window_v1_exit_fullscreen(w->obj);
			river_window_v1_inform_not_fullscreen(w->obj);
		}
		w->full_on = NULL;
	}
	if (w->do_max) {
		w->do_max = false;
		struct output *o = w->w ? output_at(w->x + w->w / 2, w->y + w->h / 2) : output_cur();
		if (w->max && o) {
			river_window_v1_inform_maximized(w->obj);
			w->x = o->area.x;
			w->y = o->area.y + zi(FR_T);
			w->pw = o->area.w;
			w->ph = o->area.h - zi(FR_T);
			w->do_propose = true;
		} else if (!w->max) {
			river_window_v1_inform_unmaximized(w->obj);
		}
	}
	if (w->do_propose && !w->full) {
		w->do_propose = false;
		river_window_v1_propose_dimensions(w->obj, w->pw, w->ph);
	}
	if (w->do_close) { w->do_close = false; river_window_v1_close(w->obj); }
}

// ---- moldura: 4 superficies finas, para redimensionar barato em telas grandes

struct fdraw { struct win *w; int ox, oy, W, H, flags; };
static void draw_part(cairo_t *c, double pw, double ph, void *data) {
	struct fdraw *f = data;
	const double z = g_zoom;
	cairo_translate(c, -f->ox / z, -f->oy / z);
	d_frame(c, f->W / z, f->H / z, win_name(f->w), f->flags, f->w->pressed);
}

static void part_paint(struct win *w, int i, int ox, int oy, int pw, int ph, struct fdraw *f) {
	struct part *p = &w->part[i];
	bool on = pw > 0 && ph > 0;
	int b, t;
	if (!on && !p->mapped) return;
	frame_size(w, &b, &t);
	river_decoration_v1_sync_next_commit(p->deco);
	if (on) {
		river_decoration_v1_set_offset(p->deco, ox - b, oy - b - t);
		f->ox = ox; f->oy = oy;
		scaler_draw(&p->sc, p->s, pw, ph, draw_part, f);
	} else {
		wl_surface_attach(p->s, NULL, 0, 0);
	}
	wl_surface_commit(p->s);
	p->mapped = on;
	p->w = pw; p->h = ph;
}

static void frame_render(struct win *w) {
	int b, t, fl = win_flags(w) | (w->min && w->an.act ? FR_ACTIVE : 0);
	const int vw = w->vw, vh = w->vh;
	frame_size(w, &b, &t);
	const char *title = win_name(w);
	bool size = w->drawn.w != vw || w->drawn.h != vh || ((w->drawn.flags ^ fl) & FR_MAXIMIZED);
	bool flags = size || w->drawn.flags != fl;
	bool top = flags || w->drawn.pressed != w->pressed || !w->drawn.title || strcmp(w->drawn.title, title);
	if (!top) return;
	int W = vw + 2 * b, H = vh + 2 * b + t;
	struct fdraw f = { .w = w, .W = W, .H = H, .flags = fl };
	part_paint(w, P_TOP, 0, 0, W, b + t, &f);
	if (flags) {
		part_paint(w, P_LEFT, 0, b + t, b, vh, &f);
		part_paint(w, P_RIGHT, W - b, b + t, b, vh, &f);
		part_paint(w, P_BOTTOM, 0, H - b, b ? W : 0, b, &f);
	}
	w->drawn.w = vw; w->drawn.h = vh; w->drawn.flags = fl; w->drawn.pressed = w->pressed;
	setstr(&w->drawn.title, title);
}

void win_render(struct win *w) {
	struct output *o = output_at(w->x + w->w / 2, w->y + w->h / 2);
	const bool one = wm.outputs.next == wm.outputs.prev;
	int dx = 0;
	bool here = anim_shift(w->desk, o, &dx);
	const bool fly = w->an.on && w->an.icon;
	if (w->min && (one ? here : w->desk == wm.cur || w->desk == STICKY)) {
		if (!w->iplaced) icon_place(w);
		if (!w->icon && !fly) { // so quando a janela chega la
			w->icon = surf_new(H_ICON, w, w->ix, w->iy, zi(IW), zi(IH));
			icon_paint(w);
		}
		const int ix = w->ix + (one ? dx : 0); // desliza junto com o desktop
		if (w->icon && (w->icon->x != ix || w->icon->y != w->iy)) surf_move(w->icon, ix, w->iy);
	} else {
		surf_free(&w->icon);
	}
	if (!w->w) return;
	if (!w->placed) { w->placed = true; if (w->bar) bar_place(w); else if (!w->max && !w->full) place_new(w); }
	bool wait = false; // os dialogos voltam depois que a dona chega
	for (struct win *p = w->parent; p; p = p->parent) wait |= p->an.on && p->an.icon;
	bool v = here && (!minimized(w) || (fly && w->min)) && !wait && !(w->full && w->desk != STICKY && w->desk != wm.cur) && anim_place(w, w->full ? 0 : dx, o);
	if (v == w->hidden) {
		w->hidden = !v;
		if (v) river_window_v1_show(w->obj);
		else river_window_v1_hide(w->obj);
	}
	if (v && !w->full && !w->bar) frame_render(w);
}
