#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "mdi.h"
#include "cursor-shape-v1-client-protocol.h"

// ---- barra de menus

const char *mbar_tmp(struct mbar *m, char *s) {
	if (m->ntmp >= (int)(sizeof m->tmp / sizeof *m->tmp)) { free(s); return ""; }
	return m->tmp[m->ntmp++] = s;
}
static double mb_x(struct mbar *m, int i) { // inicio do titulo i
	double x = m->x0 + 1;
	for (int k = 0; k < i; k++) { int w; d_text_size(m->label(k), FT_BOLD | FT_MNEM, 0, &w, NULL); x += w + 16; }
	return x;
}
static int mb_at(struct mbar *m, double x, double y) {
	if (y < 0 || y >= MB_H) return -1;
	for (int i = 0; i < m->n; i++) if (x >= mb_x(m, i) && x < mb_x(m, i + 1)) return i;
	return -1;
}
static void mb_cb(int id, void *d) {
	struct mbar *m = d;
	int was = m->open;
	m->open = -1;
	ui_dirty(m->w);
	if (id == MENU_LEFT) mbar_open(m, (was + m->n - 1) % m->n);
	else if (id == MENU_RIGHT) mbar_open(m, (was + 1) % m->n);
	else if (id > 0) m->pick(id);
}
void mbar_open(struct mbar *m, int i) {
	if (ui_shut(m->w, mb_x(m, i), MB_H - 1)) return; // clicou no titulo do menu aberto: so fecha
	struct mitem it[64];
	int n = m->fill(i, it);
	for (int a = 0; a < m->n && ui_fitting(); a++) for (int b = 0; b < a; b++) if (mnemonic(m->label(a)) == mnemonic(m->label(b))) ui_misfit("barra de menu: a letra %c repetida", mnemonic(m->label(a)));
	ui_menu(m->w, mb_x(m, i), MB_H - 1, it, n, mb_cb, m);
	while (m->ntmp) free(m->tmp[--m->ntmp]);
	m->open = i;
	ui_dirty(m->w);
}
void mbar_draw(struct mbar *m, cairo_t *c) {
	d_rect(c, COL(MENU), 0, 0, m->w->w, MB_H - 1);
	d_hline(c, COL(FRAME), 0, MB_H - 1, m->w->w);
	for (int i = 0; i < m->n; i++) {
		double x = mb_x(m, i), w = mb_x(m, i + 1) - x;
		if (m->open == i) d_rect(c, COL(HILITE), x, 0, w, MB_H - 1);
		d_rgb(c, m->open == i ? COL(HILITETEXT) : COL(MENUTEXT));
		d_text(c, m->label(i), FT_BOLD | FT_MNEM, x + 8, 0, w, MB_H - 1, AL_LEFT);
	}
}
bool mbar_button(struct mbar *m, double x, double y) {
	int i = mb_at(m, x, y);
	if (i >= 0 && now_ms() - m->slid < 700) ui_reopen(); // acabou de abrir por passar o ponteiro: o clique era para abrir
	if (i >= 0) mbar_open(m, i);
	return i >= 0;
}
void mbar_motion(struct mbar *m, double x, double y) {
	if (m->open < 0 || !ui_menu_open()) return;
	int i = mb_at(m, x, y);
	if (i >= 0 && i != m->open) { mbar_open(m, i); m->slid = now_ms(); }
}
bool mbar_key(struct mbar *m, uint32_t sym, uint32_t mods) {
	if (sym == XKB_KEY_F10 && !mods) { mbar_open(m, 0); return true; }
	if (!(mods & UM_ALT) || sym >= 128) return false;
	for (int i = 0; i < m->n; i++) if (mnemonic(m->label(i)) == tolower(sym)) { mbar_open(m, i); return true; }
	return false;
}

// ---- janelas internas

double mdi_height(struct mdi *m) { return m->win->h - m->top - m->bottom; }
struct mdi_win *mdi_top(struct mdi *m) { return m->n ? m->v[m->n - 1] : NULL; }
struct mdi_win *mdi_active(struct mdi *m) { return m->n && m->v[m->n - 1]->st != MDI_MIN ? m->v[m->n - 1] : NULL; }
bool mdi_maximized(struct mdi *m) { struct mdi_win *g = mdi_active(m); return g && g->st == MDI_MAX; }
static int count_open(struct mdi *m) { int n = 0; for (int i = 0; i < m->n; i++) n += m->v[i]->st != MDI_MIN; return n; }
static void resized(struct mdi *m, struct mdi_win *g) { if (m->sized) m->sized(g); }

void mdi_add(struct mdi *m, struct mdi_win *g) {
	m->v = realloc(m->v, (m->n + 1) * sizeof *m->v);
	m->v[m->n++] = g;
}
void mdi_remove(struct mdi *m, struct mdi_win *g) {
	int i = 0;
	while (i < m->n && m->v[i] != g) i++;
	if (i == m->n) return;
	memmove(m->v + i, m->v + i + 1, (--m->n - i) * sizeof *m->v);
	if (m->drag.g == g) m->drag.kind = 0;
}
void mdi_raise(struct mdi *m, struct mdi_win *g) {
	int i = 0;
	while (i < m->n && m->v[i] != g) i++;
	if (i == m->n) return;
	memmove(m->v + i, m->v + i + 1, (m->n - i - 1) * sizeof *m->v);
	m->v[m->n - 1] = g;
}
void mdi_area(struct mdi *m, struct mdi_win *g, double *x, double *y, double *w, double *h) {
	bool max = g->st == MDI_MAX;
	const double b = zs(FR_B), t = zs(FR_T), x0 = zs(g->x), y0 = zs(m->top + g->y); // nos mesmos pixels em que d_frame poe a moldura
	*x = max ? 0 : x0 + b;
	*y = max ? m->top : y0 + b + t;
	*w = max ? m->win->w : zs(g->x + g->w) - x0 - 2 * b;
	*h = max ? mdi_height(m) : zs(m->top + g->y + g->h) - y0 - 2 * b - t;
}
void mdi_clamp(struct mdi *m, struct mdi_win *g) {
	double H = mdi_height(m);
	if (g->w < m->minw) g->w = m->minw;
	if (g->h < m->minh) g->h = m->minh;
	if (g->x > m->win->w - 40) g->x = m->win->w - 40;
	if (g->x + g->w < 60) g->x = 60 - g->w;
	if (g->y > H - 24) g->y = H - 24;
	if (g->y < 0) g->y = 0;
	resized(m, g);
}
void mdi_arrange_icons(struct mdi *m) {
	int per = (int)(m->win->w / MDI_IW), k = 0;
	if (per < 1) per = 1;
	for (int i = 0; i < m->n; i++) {
		if (m->v[i]->st != MDI_MIN) continue;
		int pos = k++;
		if (m->sort_icons) { // ordem alfabetica: nao dancam quando a pilha muda
			pos = 0;
			for (int j = 0; j < m->n; j++) if (m->v[j]->st == MDI_MIN && j != i && strcoll(m->v[j]->name, m->v[i]->name) < 0) pos++;
		}
		m->v[i]->ix = pos % per * MDI_IW;
		m->v[i]->iy = mdi_height(m) - (pos / per + 1) * MDI_IH;
	}
}
static double free_h(struct mdi *m) { // altura acima dos icones
	int per = (int)(m->win->w / MDI_IW), k = m->n - count_open(m);
	double h = mdi_height(m) - (per > 0 ? (k + per - 1) / per : 0) * MDI_IH;
	return h < 160 ? 160 : h;
}
void mdi_cascade(struct mdi *m) {
	int k = 0;
	for (int i = 0; i < m->n; i++) if (m->v[i]->st != MDI_MIN) {
		struct mdi_win *g = m->v[i];
		g->st = MDI_NORMAL;
		g->w = floor(m->win->w * .7); g->h = floor(free_h(m) * .7);
		g->x = g->y = k++ % 8 * (FR_T + FR_B);
		mdi_clamp(m, g);
	}
	m->changed();
}
void mdi_tile(struct mdi *m, bool horizontal) {
	int n = count_open(m), k = 0;
	if (!n) return;
	int c = horizontal ? (n < 4 ? 1 : (int)sqrt(n)) : (int)ceil(sqrt(n)), r = (n + c - 1) / c;
	for (int i = m->n - 1; i >= 0; i--) if (m->v[i]->st != MDI_MIN) {
		struct mdi_win *g = m->v[i];
		int row = k / c, in = row == r - 1 ? n - row * c : c, col = k % c;
		g->st = MDI_NORMAL;
		g->x = floor(m->win->w * col / in); g->w = floor(m->win->w * (col + 1) / in) - g->x;
		g->y = floor(free_h(m) * row / r); g->h = floor(free_h(m) * (row + 1) / r) - g->y;
		mdi_clamp(m, g);
		k++;
	}
	m->changed();
}
void mdi_state(struct mdi *m, struct mdi_win *g, int st) {
	// como no original, maximizado vale para todas: trocar de janela mantem maximizado
	if (st == MDI_MAX || (st == MDI_NORMAL && g->st == MDI_MAX)) for (int i = 0; i < m->n; i++) if (m->v[i]->st != MDI_MIN) m->v[i]->st = st;
	bool was_max = g->st == MDI_MAX;
	g->st = st;
	mdi_raise(m, g);
	if (st == MDI_MIN) {
		memmove(m->v + 1, m->v, (m->n - 1) * sizeof *m->v); // vai para o fundo; a de cima fica ativa
		m->v[0] = g;
		if (was_max) for (int i = 0; i < m->n; i++) if (m->v[i]->st == MDI_MAX) m->v[i]->st = MDI_NORMAL;
	}
	mdi_arrange_icons(m);
	for (int i = 0; i < m->n; i++) resized(m, m->v[i]);
	m->changed();
}
void mdi_activate(struct mdi *m, struct mdi_win *g) {
	bool max = mdi_maximized(m);
	if (g->st == MDI_MIN) { mdi_state(m, g, max ? MDI_MAX : MDI_NORMAL); mdi_clamp(m, g); }
	else mdi_raise(m, g);
	m->changed();
}
void mdi_next(struct mdi *m, int dir) {
	if (m->n < 2) return;
	struct mdi_win *g = m->v[m->n - 1];
	if (dir > 0) { // a ativa vai para o fundo
		memmove(m->v + 1, m->v, (m->n - 1) * sizeof *m->v);
		m->v[0] = g;
	} else mdi_raise(m, m->v[0]);
	m->changed();
}
struct mdi_win *mdi_at(struct mdi *m, double x, double y, int *zone) {
	*zone = Z_NONE;
	y -= m->top;
	if (y < 0 || y >= mdi_height(m)) return NULL;
	if (mdi_maximized(m)) return mdi_active(m);
	for (int i = m->n - 1; i >= 0; i--) {
		struct mdi_win *g = m->v[i];
		if (g->st != MDI_NORMAL || x < g->x || y < g->y || x >= g->x + g->w || y >= g->y + g->h) continue;
		*zone = frame_zone(g->w, g->h, x - g->x, y - g->y, FR_HASMIN | FR_HASMAX);
		return g;
	}
	for (int i = m->n - 1; i >= 0; i--) if (m->v[i]->st == MDI_MIN && x >= m->v[i]->ix && x < m->v[i]->ix + MDI_IW && y >= m->v[i]->iy && y < m->v[i]->iy + MDI_IH) return m->v[i];
	return NULL;
}

void mdi_draw(struct mdi *m, cairo_t *c) {
	struct mdi_win *act = mdi_active(m);
	double x, y, w, h;
	cairo_save(c);
	cairo_rectangle(c, 0, m->top, m->win->w, mdi_height(m));
	cairo_clip(c);
	d_rect(c, COL(WORKSPACE), 0, m->top, m->win->w, mdi_height(m));
	if (act && act->st == MDI_MAX) { mdi_area(m, act, &x, &y, &w, &h); m->draw(act, c, x, y, w, h, true); }
	else {
		uint32_t ws = COL(WORKSPACE);
		bool dark = (ws >> 16 & 255) * 3 + (ws >> 8 & 255) * 6 + (ws & 255) < 1280;
		for (int i = 0; i < m->n; i++) if (m->v[i]->st == MDI_MIN) {
			struct mdi_win *g = m->v[i];
			bool sel = i == m->n - 1;
			int tw, th;
			d_text_size(g->name, FT_SMALL | FT_WRAP2, MDI_IW - 4, &tw, &th);
			m->icon(g, c, g->ix + (MDI_IW - 32) / 2, m->top + g->iy);
			if (sel) d_rect(c, COL(TITLE), g->ix + floor((MDI_IW - tw) / 2) - 2, m->top + g->iy + 32, tw + 4, th);
			d_rgb(c, sel ? COL(TITLETEXT) : dark ? C_WHITE : C_BLACK);
			d_text(c, g->name, FT_SMALL | FT_WRAP2, g->ix + 2, m->top + g->iy + 32, MDI_IW - 4, th, AL_CENTER);
		}
		for (int i = 0; i < m->n; i++) if (m->v[i]->st == MDI_NORMAL) {
			struct mdi_win *g = m->v[i];
			cairo_save(c);
			cairo_translate(c, g->x, m->top + g->y);
			d_frame(c, g->w, g->h, g->name, (g == act && m->win->active ? FR_ACTIVE : 0) | FR_HASMIN | FR_HASMAX, m->drag.kind == 4 && m->drag.g == g ? m->drag.zone : 0);
			cairo_restore(c);
			mdi_area(m, g, &x, &y, &w, &h);
			m->draw(g, c, x, y, w, h, g == act);
		}
	}
	cairo_restore(c);
}
void mdi_draw_box(struct mdi *m, cairo_t *c) {
	if (!mdi_maximized(m)) return;
	d_rect(c, COL(FACE), 0, 0, 18, 19); d_vline(c, COL(FRAME), 18, 0, 19);
	d_rect(c, COL(SHADOW), 6, 9, 8, 3); d_rect(c, COL(LIGHT), 5, 8, 8, 3); d_box(c, COL(FRAME), 5, 8, 8, 3);
	cairo_save(c);
	cairo_rectangle(c, m->win->w - 19, 0, 19, 19);
	cairo_clip(c);
	cairo_translate(c, m->win->w - 140, 0);
	d_frame(c, 140, 60, "", FR_MAXIMIZED | FR_HASMAX, m->drag.kind == 4 ? Z_MAX : 0);
	cairo_restore(c);
}

static void zone_cursor(int z) {
	static const uint32_t by[16] = { [1] = 19, [2] = 22, [4] = 25, [8] = 18, [5] = 21, [9] = 20, [6] = 24, [10] = 23 }; // wp_cursor_shape
	ui_cursor(z & Z_EDGE && by[z & 15] ? by[z & 15] : WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT);
}
bool mdi_motion(struct mdi *m, double x, double y) {
	struct mdi_win *g = m->drag.g;
	double dx = x - m->drag.x, dy = y - m->drag.y;
	int z;
	switch (m->drag.kind) {
	case 1: g->x = m->drag.ox + dx; g->y = m->drag.oy + dy; mdi_clamp(m, g); break;
	case 2: {
		int e = m->drag.edges;
		double w = m->drag.ow + (e & 8 ? dx : e & 4 ? -dx : 0), h = m->drag.oh + (e & 2 ? dy : e & 1 ? -dy : 0);
		if (w < m->minw) w = m->minw;
		if (h < m->minh) h = m->minh;
		if (e & 4) g->x = m->drag.ox + m->drag.ow - w;
		if (e & 1) g->y = m->drag.oy + m->drag.oh - h;
		g->w = w; g->h = h;
		mdi_clamp(m, g);
		break;
	}
	case 4: return true;
	default:
		mdi_at(m, x, y, &z);
		zone_cursor(z);
		return z != Z_NONE;
	}
	ui_dirty(m->win);
	return true;
}
bool mdi_button(struct mdi *m, double x, double y, int b, bool down, bool dbl) {
	int z;
	struct mdi_win *g = mdi_at(m, x, y, &z), *act = mdi_active(m);
	if (!down) {
		int k = m->drag.kind;
		m->drag.kind = 0;
		if (k == 1 || k == 2) m->changed();
		if (k == 4) {
			ui_dirty(m->win);
			if (!m->drag.g) { if (act && y < MB_H && x > m->win->w - 19) mdi_state(m, act, MDI_NORMAL); }
			else if (g == m->drag.g && z == m->drag.zone) mdi_state(m, g, z == Z_MIN ? MDI_MIN : MDI_MAX);
		}
		return k != 0;
	}
	if (y < MB_H && mdi_maximized(m) && b == 1) {
		if (x < 19) { if (dbl) { ui_menu_close(); mdi_state(m, act, MDI_MIN); } else m->menu(act, 0, MB_H - 1); return true; }
		if (x > m->win->w - 19) { m->drag.kind = 4; m->drag.g = NULL; m->drag.zone = Z_MAX; ui_dirty(m->win); return true; }
	}
	if (!g) return false;
	if (g->st == MDI_MIN) {
		mdi_raise(m, g);
		ui_dirty(m->win);
		if (dbl) { ui_menu_close(); mdi_activate(m, g); }
		else if (b == 3) m->menu(g, g->ix, m->top + g->iy);
		return true;
	}
	if (g != mdi_top(m)) { mdi_raise(m, g); m->changed(); }
	if (z == Z_NONE) return false;
	double mx = g->x + FR_B - 1, my = m->top + g->y + FR_B + FR_S;
	if (b != 1) { m->menu(g, mx, my); return true; }
	m->drag.g = g; m->drag.x = x; m->drag.y = y; m->drag.ox = g->x; m->drag.oy = g->y; m->drag.ow = g->w; m->drag.oh = g->h;
	if (z == Z_MENU) { if (dbl) { ui_menu_close(); mdi_state(m, g, MDI_MIN); } else m->menu(g, mx, my); }
	else if (z == Z_MIN || z == Z_MAX) { m->drag.kind = 4; m->drag.zone = z; ui_dirty(m->win); }
	else if (z & Z_EDGE) { m->drag.kind = 2; m->drag.edges = z & 15; }
	else if (dbl) mdi_state(m, g, MDI_MAX);
	else m->drag.kind = 1;
	return true;
}
void mdi_resized(struct mdi *m) {
	mdi_arrange_icons(m);
	for (int i = 0; i < m->n; i++) mdi_clamp(m, m->v[i]);
}
