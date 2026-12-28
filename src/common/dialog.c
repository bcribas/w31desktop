// Dialogos com os controles do 3.1.
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"
#include "cursor-shape-v1-client-protocol.h"

enum { ROW = 16, FS = FT_BOLD | FT_SMALL, CB_ROWS = 12 };
#define PASSIVE(k) ((k)->t == CT_LABEL || (k)->t == CT_ICON || (k)->t == CT_GROUP || (k)->t == CT_PROGRESS || (k)->t == CT_TEXT)
#define DEAD(k) (PASSIVE(k) || (k)->dis || (k)->hide)

struct ctl *dlg_get(struct dlg *d, int id) { // rotulo so se nao houver um controle com o mesmo id
	struct ctl *lab = NULL;
	for (int i = 0; i < d->n; i++) if (d->c[i].id == id) { if (d->c[i].t != CT_LABEL) return &d->c[i]; if (id > 0 && !lab) lab = &d->c[i]; }
	return lab;
}
struct ctl *dlg_add(struct dlg *d, enum ctype t, int id, int x, int y, int w, int h, const char *text) {
	if (d->n >= (int)(sizeof d->c / sizeof *d->c)) abort();
	struct ctl *c = &d->c[d->n++];
	*c = (struct ctl){ .t = t, .id = id, .x = x, .y = y, .w = w, .h = h, .text = strdup(text ? text : ""), .sel = -1 };
	if (t == CT_SCROLL || t == CT_PROGRESS) c->max = 100;
	if (t == CT_EDIT) c->cur = strlen(c->text); // comeca com tudo selecionado
	if (d->focus < 0 && !PASSIVE(c)) d->focus = d->n - 1;
	return c;
}
void dlg_items(struct dlg *d, int id, char **items, int n) {
	struct ctl *c = dlg_get(d, id);
	for (int i = 0; i < c->n; i++) free(c->items[i]);
	c->items = realloc(c->items, (n ? n : 1) * sizeof *items);
	for (int i = 0; i < n; i++) c->items[i] = strdup(items[i]);
	c->n = n;
	c->top = 0;
	c->sel = -1;
	ui_dirty(d->w);
}
void dlg_focus(struct dlg *d, int id) { d->focus = dlg_get(d, id) - d->c; ui_dirty(d->w); }
void dlg_settext(struct dlg *d, int id, const char *s) {
	struct ctl *c = dlg_get(d, id);
	setstr(&c->text, s);
	c->cur = c->mark = strlen(s);
	c->off = 0;
	ui_dirty(d->w);
}

void dlg_show(struct dlg *d, int id, bool on) { for (int i = 0; i < d->n; i++) if (d->c[i].id == id) d->c[i].hide = !on; ui_dirty(d->w); }
void dlg_enable(struct dlg *d, int id, bool on) { for (int i = 0; i < d->n; i++) if (d->c[i].id == id) d->c[i].dis = !on; ui_dirty(d->w); }
void dlg_okcancel(struct dlg *d, int x, int y) {
	dlg_add(d, CT_BUTTON, ID_OK, x, y, 84, 26, "OK");
	dlg_add(d, CT_BUTTON, ID_CANCEL, x, y + 32, 84, 26, _("Cancel", "Cancelar"));
}

static int rows(struct ctl *c) { return (c->h - 2) / ROW; }
void dlg_select(struct dlg *d, int id, int sel) {
	struct ctl *c = dlg_get(d, id);
	c->sel = sel < c->n ? sel : c->n - 1;
	if (c->t == CT_LIST && c->sel >= 0) { int r = rows(c); if (c->sel < c->top || c->sel >= c->top + r) c->top = c->sel < r ? 0 : c->sel - r / 2; if (c->top + r > c->n) c->top = c->n > r ? c->n - r : 0; }
	ui_dirty(d->w);
}
static int text_w(const char *s, int n) {
	char *t = strndup(s, n);
	int w;
	d_text_size(t, FS, 0, &w, NULL);
	free(t);
	return w;
}

static char *shown(struct ctl *k) { // o texto do campo como aparece; free depois
	if (!k->secret) return strdup(k->text);
	char *t = calloc(1, strlen(k->text) + 1), *o = t;
	for (const char *p = k->text; *p; p++) if ((*p & 0xC0) != 0x80) *o++ = '*';
	return t;
}
static int edit_x(struct ctl *k, int at) { // x do byte at, a partir do comeco do texto
	if (!k->secret) return text_w(k->text, at);
	int n = 0;
	for (int i = 0; i < at; i++) n += (k->text[i] & 0xC0) != 0x80;
	return text_w("****************************************************************", n > 64 ? 64 : n);
}
static void row_text(cairo_t *c, struct ctl *k, const char *s, int x, int y, int w) { // colunas separadas por \t
	if (!strchr(s, '\t')) { d_text(c, s, FS, x, y, w, ROW, AL_LEFT); return; }
	char *t = strdup(s), *p = t;
	for (int i = 0; p; i++) {
		char *e = strchr(p, '\t');
		if (e) *e++ = 0;
		int a = i ? k->tabs[i > 6 ? 5 : i - 1] : 0, b = e && i < 6 && k->tabs[i] ? k->tabs[i] - 6 : w;
		if (b > a) d_text(c, p, FS, x + a, y, b - a, ROW, AL_LEFT);
		p = e;
	}
	free(t);
}
static void arrow(cairo_t *c, uint32_t v, double x, double y) { // a seta sublinhada do combo
	d_arrow(c, v, x + 3.5, y + 2, 4, 'd');
	d_hline(c, v, x, y + 5, 7);
}

// Para os testes: com W31_FITS=arquivo, cada texto que nao cabe no lugar dele (em geral numa das duas linguas) vira uma linha ali.
static void fits(struct dlg *d) {
	if (!ui_fitting()) return;
	int tw;
	d_text_size(d->title, FT_BOLD, 0, &tw, NULL);
	if (tw > d->w->w - 44) ui_misfit("%s: titulo largo demais", d->title); // (o menu de controle, dos dois lados para ficar no meio)
	struct { int x, y, w, h; } r[80]; // onde cada texto cai de verdade
	for (int i = 0; i < d->n; i++) {
		struct ctl *k = &d->c[i];
		int w = 0, h = 0, max = k->w, left = 0;
		memset(&r[i], 0, sizeof r[i]);
		if (k->hide || k->x >= d->w->w) continue; // (a direita da borda: aparece quando a janela cresce)
		if (k->x < 0 || k->y < 0 || k->x + k->w > d->w->w || k->y + k->h > d->w->h) ui_misfit("%s: controle fora da janela: %d,%d %dx%d '%s'", d->title, k->x, k->y, k->w, k->h, k->text);
		if (k->t == CT_COMBO && !k->tabs[0]) for (int j = 0; j < k->n; j++) { d_text_size(k->items[j], FS, 0, &w, NULL); if (w > k->w - 25) ui_misfit("%s: item largo demais: '%s' (%d em %d)", d->title, k->items[j], w, k->w - 25); }
		if (!*k->text || k->t == CT_EDIT || k->t == CT_COMBO || k->t == CT_LIST || k->t == CT_CUSTOM) continue;
		if (k->t == CT_TEXT) { d_text_size(k->text, FS | FT_WRAP, k->w, &w, &h); if (h > k->h) ui_misfit("%s: texto alto demais: '%s' (%d em %d)", d->title, k->text, h, k->h); }
		else {
			d_text_size(k->text, k->t == CT_BUTTON ? FT_BOLD | FT_SMALL | FT_MNEM : FS | FT_MNEM, 0, &w, &h);
			if (k->t == CT_BUTTON) max -= 8;
			if (k->t == CT_CHECK || k->t == CT_RADIO) max -= left = 19;
			if (k->t == CT_GROUP) max -= 20;
			if (w > max) ui_misfit("%s: texto cortado: '%s' (%d em %d)", d->title, k->text, w, max);
		}
		if (k->t == CT_LABEL || k->t == CT_CHECK || k->t == CT_RADIO) { r[i].x = k->x; r[i].w = left + w; r[i].h = 14; r[i].y = k->y + (k->h - 14) / 2; }
		else if (k->t != CT_GROUP) { r[i].x = k->x; r[i].y = k->y; r[i].w = k->t == CT_TEXT ? w : k->w; r[i].h = k->t == CT_TEXT ? h : k->h; }
	}
	for (int i = 0; i < d->n; i++) for (int j = 0; j < d->n; j++) { // um texto por cima de outro controle
		struct ctl *b = &d->c[j];
		int bw = r[j].w, bh = r[j].h;
		if (i == j || !r[i].w || b->hide || b->x >= d->w->w || b->t == CT_GROUP || d->c[i].t == CT_BUTTON) continue;
		if (!bw && (b->t == CT_EDIT || b->t == CT_COMBO || b->t == CT_LIST || b->t == CT_CUSTOM)) { r[j].x = b->x; r[j].y = b->y; bw = b->w; bh = b->h; }
		if (bw && r[i].x < r[j].x + bw && r[j].x < r[i].x + r[i].w && r[i].y < r[j].y + bh && r[j].y < r[i].y + r[i].h) ui_misfit("%s: '%s' por cima de '%s' (%d,%d)", d->title, d->c[i].text, b->text, b->x, b->y);
	}
	for (int i = 0; i < d->n; i++) for (int j = 0; j < i; j++) { // a mesma letra com Alt em dois controles: o segundo nunca seria alcancado
		struct ctl *a = &d->c[i], *b = &d->c[j];
		#define TYPED(k) ((k)->hide || (k)->x >= d->w->w || (k)->t == CT_EDIT || (k)->t == CT_LIST || (k)->t == CT_COMBO || (k)->t == CT_CUSTOM)
		if (!TYPED(a) && !TYPED(b) && mnemonic(a->text) && mnemonic(a->text) == mnemonic(b->text)) ui_misfit("%s: Alt+%c em '%s' e '%s'", d->title, mnemonic(a->text), b->text, a->text);
	}
}
struct ring { const char **px; bool on; uint32_t fg; };
static uint32_t ring_at(const void *d, int x, int y) { // botao de radio
	const struct ring *r = d;
	bool dot = r->on && ((x >= 4 && x < 8 && y >= 3 && y < 9) || (x >= 3 && x < 9 && y >= 4 && y < 8));
	return dot || r->px[y][x] == '#' ? 0xFF000000 | r->fg : 0;
}
static void draw(struct uiwin *u, cairo_t *c) {
	struct dlg *d = u->data;
	fits(d);
	d_rect(c, COL(WINDOW), 0, 0, u->w, u->h);
	bool on_button = d->focus >= 0 && d->c[d->focus].t == CT_BUTTON;
	for (int i = 0; i < d->n; i++) {
		struct ctl *k = &d->c[i];
		bool f = i == d->focus && u->active && !d->child;
		uint32_t fg = k->dis ? COL(GRAYTEXT) : COL(WINDOWTEXT);
		if (k->hide) continue;
		d_rgb(c, fg);
		switch (k->t) {
		case CT_LABEL: d_text(c, k->text, FS | FT_MNEM, k->x, k->y, k->w, k->h, AL_LEFT); break;
		case CT_TEXT: d_text(c, k->text, FS | FT_WRAP, k->x, k->y, k->w, k->h, AL_LEFT); break;
		case CT_ICON: if (k->icon) d_icon(c, k->icon, k->x, k->y, 32); break;
		case CT_GROUP: {
			int tw;
			d_text_size(k->text, FS | FT_MNEM, 0, &tw, NULL);
			d_box(c, COL(WINDOWTEXT), k->x, k->y + 8, k->w, k->h - 8);
			d_hline(c, COL(WINDOW), k->x + 7, k->y + 8, tw + 6);
			d_rgb(c, fg);
			d_text(c, k->text, FS | FT_MNEM, k->x + 10, k->y, tw + 4, 16, AL_LEFT);
			break;
		}
		case CT_BUTTON:
			d_button(c, k->x, k->y, k->w, k->h, k->text, d->press == i && k->on, f || (k->id == ID_OK && !on_button), f);
			if (k->dis) { d_rect(c, COL(FACE), k->x + 5, k->y + 4, k->w - 10, k->h - 8); d_rgb(c, COL(GRAYTEXT)); d_text(c, k->text, FT_BOLD | FT_SMALL | FT_MNEM, k->x + 4, k->y, k->w - 8, k->h, AL_CENTER); }
			break;
		case CT_CHECK: case CT_RADIO:
			if (k->t == CT_CHECK) d_check(c, k->x, k->y + 3, k->on);
			else {
				static const char *ring[12] = { "....####....", "..##....##..", ".#........#.", ".#........#.", "#..........#", "#..........#",
					"#..........#", "#..........#", ".#........#.", ".#........#.", "..##....##..", "....####...." };
				d_art(c, k->x, k->y + 4, 12, 12, ring_at, &(struct ring){ ring, k->on, fg });
			}
			d_rgb(c, fg);
			d_text(c, k->text, FS | FT_MNEM, k->x + 19, k->y, k->w - 19, 19, AL_LEFT);
			if (f) { int tw; d_text_size(k->text, FS | FT_MNEM, 0, &tw, NULL); d_dots(c, k->x + 17, k->y + 2, tw + 4, 15); }
			break;
		case CT_EDIT: {
			d_box(c, fg, k->x, k->y, k->w, k->h);
			char *t = shown(k);
			int cx = edit_x(k, k->cur), in = k->w - 8;
			if (cx - k->off > in) k->off = cx - in;
			if (cx < k->off) k->off = cx;
			cairo_save(c);
			cairo_rectangle(c, k->x + 3, k->y + 1, k->w - 6, k->h - 2);
			cairo_clip(c);
			int x0 = k->x + 4 - k->off;
			d_rgb(c, fg);
			d_text(c, t, FS, x0, k->y, 8000, k->h, AL_LEFT);
			if (f && k->cur != k->mark) {
				int a = k->cur < k->mark ? k->cur : k->mark, b = k->cur < k->mark ? k->mark : k->cur, xa = x0 + edit_x(k, a), xb = x0 + edit_x(k, b);
				d_rect(c, COL(HILITE), xa, k->y + 2, xb - xa, k->h - 4);
				cairo_rectangle(c, xa, k->y + 2, xb - xa, k->h - 4);
				cairo_clip(c);
				d_rgb(c, COL(HILITETEXT));
				d_text(c, t, FS, x0, k->y, 8000, k->h, AL_LEFT);
			} else if (f) d_rect(c, COL(WINDOWTEXT), x0 + cx, k->y + 3, 1, k->h - 6);
			free(t);
			cairo_restore(c);
			break;
		}
		case CT_LIST: {
			d_box(c, fg, k->x, k->y, k->w, k->h);
			int r = rows(k), lw = k->n > r ? k->w - 18 : k->w;
			for (int j = 0; j < r && k->top + j < k->n; j++) {
				bool sel = k->top + j == k->sel;
				if (sel) d_rect(c, COL(HILITE), k->x + 1, k->y + 1 + j * ROW, lw - 2, ROW);
				d_rgb(c, sel ? COL(HILITETEXT) : fg);
				row_text(c, k, k->items[k->top + j], k->x + 4, k->y + 1 + j * ROW, lw - 8);
				if (sel && f) d_dots(c, k->x + 1, k->y + 1 + j * ROW, lw - 2, ROW);
			}
			if (k->n > r) d_scrollbar(c, k->x + k->w - 18, k->y + 1, k->h - 2, k->top, r, k->n);
			break;
		}
		case CT_COMBO: {
			int bw = 17;
			d_box(c, fg, k->x, k->y, k->w - bw + 1, k->h);
			if (f) d_rect(c, COL(HILITE), k->x + 2, k->y + 2, k->w - bw - 3, k->h - 4);
			d_rgb(c, f ? COL(HILITETEXT) : fg);
			if (k->sel >= 0 && k->sel < k->n) row_text(c, k, k->items[k->sel], k->x + 5, k->y + (k->h - ROW) / 2, k->w - bw - 8);
			d_button(c, k->x + k->w - bw, k->y, bw, k->h, "", d->press == i, false, false);
			arrow(c, k->dis ? COL(GRAYTEXT) : COL(BTNTEXT), k->x + k->w - bw + 5, k->y + (k->h - 6) / 2);
			break;
		}
		case CT_SCROLL:
			d_hscrollbar(c, k->x + 1, k->y + 1, k->w - 2, k->val - k->min, 0, k->dis || k->max <= k->min ? 0 : k->max - k->min);
			if (f) d_dots(c, k->x - 2, k->y - 2, k->w + 4, 23);
			break;
		case CT_PROGRESS: {
			d_progress(c, k->x, k->y, k->w, k->h, k->max > 0 ? (double)k->val / k->max : 0, COL(HILITE), FS);
			break;
		}
		case CT_CUSTOM:
			cairo_save(c);
			cairo_translate(c, k->x, k->y);
			k->draw(d, k, c);
			if (f && k->mouse) d_dots(c, -3, -3, k->w + 6, k->h + 6);
			cairo_restore(c);
			break;
		}
	}
}

static void fire(struct dlg *d, struct ctl *k) {
	if (k->t == CT_CHECK) k->on = !k->on;
	if (k->t == CT_RADIO) { // so os vizinhos: cada grupo e' independente
		for (struct ctl *p = k; p >= d->c && p->t == CT_RADIO; p--) p->on = false;
		for (struct ctl *p = k; p < d->c + d->n && p->t == CT_RADIO; p++) p->on = false;
		k->on = true;
	}
	ui_dirty(d->w);
	d->cb(d, k->id);
}
static void list_sel(struct dlg *d, struct ctl *k, int i) {
	if (!k->n) return;
	k->sel = i < 0 ? 0 : i >= k->n ? k->n - 1 : i;
	if (k->sel < k->top) k->top = k->sel;
	if (k->sel >= k->top + rows(k)) k->top = k->sel - rows(k) + 1;
	ui_dirty(d->w);
	d->cb(d, k->id);
}
static void list_scroll(struct ctl *k, int by) {
	int max = k->n > rows(k) ? k->n - rows(k) : 0;
	k->top += by;
	k->top = k->top < 0 ? 0 : k->top > max ? max : k->top;
}

// ---- combo: a lista cai num popup
static struct { struct uiwin *w; struct dlg *d; struct ctl *k; int hot; bool armed; } cb;
static int cb_rows(void) { return cb.k->n < CB_ROWS ? cb.k->n : CB_ROWS; }
static void cb_draw(struct uiwin *u, cairo_t *c) {
	if (!cb.w) return;
	struct ctl *k = cb.k;
	int r = cb_rows(), w = u->w - (k->n > r ? 17 : 0);
	d_rect(c, COL(WINDOW), 0, 0, u->w, u->h);
	d_box(c, COL(WINDOWTEXT), 0, 0, u->w, u->h);
	for (int j = 0; j < r; j++) {
		bool sel = k->top + j == cb.hot;
		if (sel) d_rect(c, COL(HILITE), 1, 1 + j * ROW, w - 2, ROW);
		d_rgb(c, sel ? COL(HILITETEXT) : COL(WINDOWTEXT));
		row_text(c, k, k->items[k->top + j], 5, 1 + j * ROW, w - 8);
	}
	if (k->n > r) d_scrollbar(c, u->w - 18, 1, u->h - 2, k->top, r, k->n);
}
static void cb_end(int pick) {
	struct dlg *d = cb.d;
	struct ctl *k = cb.k;
	if (!cb.w) return;
	ui_close(cb.w);
	cb.w = NULL;
	ui_dirty(d->w);
	if (pick >= 0 && pick != k->sel) { k->sel = pick; d->cb(d, k->id); }
}
static void cb_close(struct uiwin *u) { cb_end(-1); }
static void cb_scroll(int by) { int r = cb_rows(), m = cb.k->n - r; cb.k->top += by; cb.k->top = cb.k->top < 0 ? 0 : cb.k->top > m ? m : cb.k->top; ui_dirty(cb.w); }
static int cb_at(struct uiwin *u, double x, double y) { int j = (int)((y - 1) / ROW); return x < 1 || y < 1 || j >= cb_rows() || (cb.k->n > cb_rows() && x > u->w - 18) ? -1 : cb.k->top + j; }
static void cb_motion(struct uiwin *u, double x, double y) { int i = cb.w ? cb_at(u, x, y) : -1; if (i >= 0) { cb.armed = true; cb.hot = i; ui_dirty(u); } }
static void cb_button(struct uiwin *u, double x, double y, int b, bool down, bool dbl) {
	if (!cb.w) return;
	int i = cb_at(u, x, y);
	if (down && i < 0 && x > u->w - 18) {
		double h = u->h - 2;
		if (y < 18) cb_scroll(-1); else if (y > h - 17) cb_scroll(1); else { cb.k->top = (int)((y - 18) / (h - 34) * (cb.k->n - cb_rows()) + .5); cb_scroll(0); }
	} else if (down) cb.armed = true;
	else if (cb.armed && i >= 0) cb_end(i);
}
static void cb_wheel(struct uiwin *u, double x, double y, int dir) { if (cb.w) cb_scroll(3 * dir); }
static const struct uiops cb_ops = { .draw = cb_draw, .motion = cb_motion, .button = cb_button, .wheel = cb_wheel, .close = cb_close };
static void cb_open(struct dlg *d, struct ctl *k) {
	if (!k->n) return;
	cb.d = d; cb.k = k; cb.hot = k->sel; cb.armed = false;
	int r = cb_rows();
	k->top = k->sel < 0 || k->sel < r ? 0 : k->sel > k->n - r ? k->n - r : k->sel - r / 2;
	cb.w = ui_popup(d->w, &cb_ops, NULL, k->x, k->y + k->h - 1, k->w, r * ROW + 2, false, true);
}
static bool cb_key(uint32_t sym) { // o teclado continua no dialogo
	int s = sym == XKB_KEY_Up ? -1 : sym == XKB_KEY_Down ? 1 : sym == XKB_KEY_Prior ? -CB_ROWS : sym == XKB_KEY_Next ? CB_ROWS : sym == XKB_KEY_Home ? -10000 : sym == XKB_KEY_End ? 10000 : 0;
	if (!cb.w) return false;
	if (s) {
		cb.hot += s;
		cb.hot = cb.hot < 0 ? 0 : cb.hot >= cb.k->n ? cb.k->n - 1 : cb.hot;
		if (cb.hot < cb.k->top) cb.k->top = cb.hot;
		if (cb.hot >= cb.k->top + cb_rows()) cb.k->top = cb.hot - cb_rows() + 1;
		ui_dirty(cb.w);
	} else if (sym == XKB_KEY_Return || sym == XKB_KEY_KP_Enter || sym == XKB_KEY_Tab) cb_end(cb.hot);
	else if (sym == XKB_KEY_Escape) cb_end(-1);
	return true;
}

static void scroll_to(struct dlg *d, struct ctl *k, int v) {
	v = v < k->min ? k->min : v > k->max ? k->max : v;
	if (v == k->val) return;
	k->val = v;
	ui_dirty(d->w);
	d->cb(d, k->id);
}
static int scroll_step(struct ctl *k) { int s = (k->max - k->min) / 20; return s < 1 ? 1 : s; }
static void scroll_mouse(struct dlg *d, struct ctl *k, double x, bool first) {
	double t = k->w - 2 - 3 * 17 - 2; // curso do polegar
	if (first && x < 18) { scroll_to(d, k, k->val - scroll_step(k)); return; }
	if (first && x > k->w - 18) { scroll_to(d, k, k->val + scroll_step(k)); return; }
	double f = (x - 18 - 8) / t;
	scroll_to(d, k, k->min + (int)((f < 0 ? 0 : f > 1 ? 1 : f) * (k->max - k->min) + .5));
}
static int hit(struct dlg *d, double x, double y) {
	for (int i = 0; i < d->n; i++) {
		struct ctl *k = &d->c[i];
		if (!DEAD(k) && x >= k->x && y >= k->y && x < k->x + k->w && y < k->y + k->h) return i;
	}
	return -1;
}
static int next_char(const char *s, int i, int dir) { // anda um caractere UTF-8
	int n = strlen(s);
	do i += dir; while (i > 0 && i < n && (s[i] & 0xC0) == 0x80);
	return i < 0 ? 0 : i > n ? n : i;
}
static int edit_at(struct ctl *k, double x) {
	int i = 0, n = strlen(k->text), best = 0;
	double bd = 1e9;
	for (;; i = next_char(k->text, i, 1)) {
		double dist = x - (k->x + 4 - k->off + edit_x(k, i));
		if (dist < 0) dist = -dist;
		if (dist < bd) { bd = dist; best = i; }
		if (i >= n) break;
	}
	return best;
}

static void button(struct uiwin *u, double x, double y, int b, bool down, bool dbl) {
	struct dlg *d = u->data;
	if (b != 1 || (d->child && down)) return;
	int i = hit(d, x, y);
	if (!down) {
		int p = d->press;
		d->press = -1;
		if (p >= 0 && d->c[p].t == CT_COMBO) ui_dirty(u);
		if (p >= 0 && d->c[p].t == CT_CUSTOM && d->c[p].mouse) d->c[p].mouse(d, &d->c[p], x - d->c[p].x, y - d->c[p].y, -1);
		else if (p >= 0 && d->c[p].t == CT_BUTTON) { bool in = d->c[p].on; d->c[p].on = false; ui_dirty(u); if (in) fire(d, &d->c[p]); }
		return;
	}
	if (i < 0) return;
	struct ctl *k = &d->c[i];
	d->focus = i;
	d->press = i;
	ui_dirty(u);
	if (k->t == CT_BUTTON) k->on = true;
	else if (k->t == CT_COMBO) cb_open(d, k);
	else if (k->t == CT_SCROLL) scroll_mouse(d, k, x - k->x, true);
	else if (k->t == CT_CUSTOM) { k->dbl = dbl; if (k->mouse) k->mouse(d, k, x - k->x, y - k->y, 1); }
	else if (k->t == CT_CHECK || k->t == CT_RADIO) fire(d, k);
	else if (k->t == CT_EDIT) { k->cur = edit_at(k, x); k->mark = dbl ? 0 : k->cur; if (dbl) k->cur = strlen(k->text); }
	else if (k->t == CT_LIST) {
		int r = rows(k);
		if (k->n > r && x >= k->x + k->w - 19) {
			double yy = y - k->y - 1, h = k->h - 2;
			if (yy < 17) list_scroll(k, -1);
			else if (yy > h - 17) list_scroll(k, 1);
			else { k->top = (int)((yy - 17) / (h - 34) * (k->n - r) + .5); list_scroll(k, 0); }
			return;
		}
		int j = k->top + (int)((y - k->y - 1) / ROW);
		if (j >= k->n) return;
		k->sel = j;
		d->cb(d, dbl ? k->id | ID_DBL : k->id);
	}
}
static void motion(struct uiwin *u, double x, double y) {
	struct dlg *d = u->data;
	int i = hit(d, x, y);
	ui_cursor(i >= 0 && d->c[i].t == CT_EDIT ? WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_TEXT : WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT);
	if (d->press < 0 || x < -999) return;
	struct ctl *k = &d->c[d->press];
	if (k->t == CT_SCROLL && x >= k->x + 18 && x < k->x + k->w - 18) scroll_mouse(d, k, x - k->x, false);
	if (k->t == CT_CUSTOM && k->mouse) k->mouse(d, k, x - k->x, y - k->y, 0);
	if (k->t == CT_EDIT) { k->cur = edit_at(k, x); ui_dirty(u); }
	if (k->t == CT_BUTTON && k->on != (i == d->press)) { k->on = i == d->press; ui_dirty(u); }
}
static void wheel(struct uiwin *u, double x, double y, int dir) {
	struct dlg *d = u->data;
	if (d->child) return;
	struct ctl *k = NULL;
	int i = hit(d, x, y);
	if (i >= 0 && d->c[i].wheel) { d->c[i].wheel(d, &d->c[i], dir); return; }
	if (i >= 0 && (d->c[i].t == CT_LIST || d->c[i].t == CT_SCROLL)) k = &d->c[i];
	for (int j = 0; j < d->n && !k; j++) if (d->c[j].t == CT_LIST && !d->c[j].hide) k = &d->c[j]; // fora de tudo: a primeira lista
	if (!k) return;
	if (k->t == CT_LIST) list_scroll(k, ui_line * dir); else scroll_to(d, k, k->val + dir * scroll_step(k));
	ui_dirty(u);
}

static void edit_put(struct dlg *d, struct ctl *k, const char *s, int n) { // troca a selecao por s
	int a = k->cur < k->mark ? k->cur : k->mark, b = k->cur < k->mark ? k->mark : k->cur;
	char *t = fmt("%.*s%.*s%s", a, k->text, n, s, k->text + b);
	free(k->text);
	k->text = t;
	k->cur = k->mark = a + n;
	ui_dirty(d->w);
	d->cb(d, k->id);
}
static struct dlg *paste_to;
static void pasted(const char *s, void *data) {
	struct dlg *d = data;
	if (paste_to != d || d->focus < 0 || d->c[d->focus].t != CT_EDIT) return; // o dialogo pode ter fechado
	paste_to = NULL;
	edit_put(d, &d->c[d->focus], s, strcspn(s, "\r\n"));
}
static bool edit_key(struct dlg *d, struct ctl *k, uint32_t sym, uint32_t m, const char *utf) {
	int to = -1;
	if (sym == XKB_KEY_Left) to = next_char(k->text, k->cur, -1);
	else if (sym == XKB_KEY_Right) to = next_char(k->text, k->cur, 1);
	else if (sym == XKB_KEY_Home) to = 0;
	else if (sym == XKB_KEY_End) to = strlen(k->text);
	if (to >= 0) { k->cur = to; if (!(m & UM_SHIFT)) k->mark = to; ui_dirty(d->w); return true; }
	if (sym == XKB_KEY_BackSpace || sym == XKB_KEY_Delete) {
		if (k->cur == k->mark) k->mark = next_char(k->text, k->cur, sym == XKB_KEY_Delete ? 1 : -1);
		if (k->cur != k->mark) edit_put(d, k, "", 0);
		return true;
	}
	if (m & UM_CTRL && sym == XKB_KEY_a) { k->mark = 0; k->cur = strlen(k->text); ui_dirty(d->w); return true; }
	if ((m & UM_CTRL && sym == XKB_KEY_v) || (m & UM_SHIFT && sym == XKB_KEY_Insert)) { paste_to = d; ui_paste(pasted, d); return true; }
	if (utf && *utf) { edit_put(d, k, utf, strlen(utf)); return true; }
	return false;
}

static void focus_step(struct dlg *d, int dir) {
	for (int i = 0; i < d->n; i++) {
		d->focus = (d->focus + dir + d->n) % d->n;
		struct ctl *k = &d->c[d->focus];
		if (DEAD(k) || (k->t == CT_CUSTOM && !k->mouse) || (k->t == CT_RADIO && !k->on)) continue;
		if (k->t == CT_EDIT) { k->mark = 0; k->cur = strlen(k->text); }
		break;
	}
	ui_dirty(d->w);
}
static void key(struct uiwin *u, uint32_t sym, uint32_t m, const char *utf) {
	struct dlg *d = u->data;
	struct ctl *k = d->focus >= 0 ? &d->c[d->focus] : NULL;
	if (d->child || cb_key(sym)) return;
	if (sym == XKB_KEY_Escape) { d->cb(d, ID_CANCEL); return; }
	if (sym == XKB_KEY_Tab && !(m & UM_SHIFT)) { focus_step(d, 1); return; }
	if (sym == XKB_KEY_ISO_Left_Tab || sym == XKB_KEY_Tab) { focus_step(d, -1); return; }
	if (sym == XKB_KEY_Return || sym == XKB_KEY_KP_Enter) {
		if (k && k->t == CT_BUTTON) fire(d, k);
		else d->cb(d, ID_OK);
		return;
	}
	if (m & UM_ALT && sym < 128) { // Alt+letra: rotulo leva ao controle seguinte
		for (int i = 0; i < d->n; i++) {
			if (d->c[i].t == CT_EDIT || d->c[i].t == CT_LIST || d->c[i].t == CT_COMBO || d->c[i].hide || (d->c[i].dis && !PASSIVE(&d->c[i])) || mnemonic(d->c[i].text) != tolower(sym)) continue;
			if (PASSIVE(&d->c[i])) { if (i + 1 >= d->n) return; d->focus = i; focus_step(d, 1); }
			else { d->focus = i; fire(d, &d->c[i]); }
			return;
		}
		return;
	}
	if (!k || DEAD(k)) return;
	if (k->key && k->key(d, k, sym)) return;
	if (k->t == CT_BUTTON && (sym == XKB_KEY_Up || sym == XKB_KEY_Left || sym == XKB_KEY_Down || sym == XKB_KEY_Right)) { // so entre botoes vizinhos
		int i = d->focus + (sym == XKB_KEY_Down || sym == XKB_KEY_Right ? 1 : -1);
		if (i >= 0 && i < d->n && d->c[i].t == CT_BUTTON && !DEAD(&d->c[i])) { d->focus = i; ui_dirty(u); }
		return;
	}
	if (k->t == CT_COMBO && (sym == XKB_KEY_F4 || sym == XKB_KEY_space)) { cb_open(d, k); return; }
	if (k->t == CT_SCROLL && (sym == XKB_KEY_Left || sym == XKB_KEY_Right || sym == XKB_KEY_Home || sym == XKB_KEY_End)) {
		scroll_to(d, k, sym == XKB_KEY_Home ? k->min : sym == XKB_KEY_End ? k->max : k->val + (sym == XKB_KEY_Left ? -1 : 1) * scroll_step(k));
		return;
	}
	if (k->t == CT_LIST && k->n && (sym == XKB_KEY_Home || sym == XKB_KEY_End)) { list_sel(d, k, sym == XKB_KEY_Home ? 0 : k->n - 1); return; }
	int step = sym == XKB_KEY_Up ? -1 : sym == XKB_KEY_Down ? 1 : sym == XKB_KEY_Prior ? -10 : sym == XKB_KEY_Next ? 10 : 0;
	if (step && k->t == CT_RADIO) {
		int i = d->focus, a = i, b = i;
		while (a > 0 && d->c[a - 1].t == CT_RADIO) a--;
		while (b < d->n - 1 && d->c[b + 1].t == CT_RADIO) b++;
		i = step > 0 ? (i == b ? a : i + 1) : i == a ? b : i - 1;
		if (d->c[i].dis) return;
		d->focus = i;
		fire(d, &d->c[i]);
	} else if (k->t == CT_COMBO && k->n && (step || sym == XKB_KEY_Home || sym == XKB_KEY_End)) {
		int j = sym == XKB_KEY_Home ? 0 : sym == XKB_KEY_End ? k->n - 1 : k->sel + step;
		j = j < 0 ? 0 : j >= k->n ? k->n - 1 : j;
		if (j != k->sel) { k->sel = j; ui_dirty(u); d->cb(d, k->id); }
	} else if (step && k->t == CT_LIST) list_sel(d, k, k->sel < 0 && step < 0 ? 0 : k->sel + step);
	else if (step && k->t == CT_EDIT) { // num campo, as setas andam na lista do dialogo
		for (int i = 0; i < d->n; i++) if (d->c[i].t == CT_LIST && !DEAD(&d->c[i])) { list_sel(d, &d->c[i], d->c[i].sel < 0 && step < 0 ? 0 : d->c[i].sel + step); break; }
	} else if (k->t == CT_EDIT) edit_key(d, k, sym, m, utf);
	else if (sym == XKB_KEY_space && (k->t == CT_BUTTON || k->t == CT_CHECK || k->t == CT_RADIO)) fire(d, k);
	else if ((k->t == CT_LIST || k->t == CT_COMBO) && sym < 128 && isalnum(sym)) {
		for (int j = 1; j <= k->n; j++) if (tolower((unsigned char)*k->items[(k->sel + j + k->n) % k->n]) == tolower(sym)) { int to = (k->sel + j + k->n) % k->n; if (k->t == CT_LIST) list_sel(d, k, to); else if (to != k->sel) { k->sel = to; ui_dirty(u); d->cb(d, k->id); } break; }
	}
}
static void closed(struct uiwin *u) { struct dlg *d = u->data; if (!d->child) d->cb(d, ID_CANCEL); }
static const struct uiops ops = { .draw = draw, .button = button, .motion = motion, .wheel = wheel, .key = key, .close = closed };

struct dlg *dlg_open(struct uiwin *parent, const char *title, int w, int h, dlg_cb cb, void *data) {
	struct dlg *d = calloc(1, sizeof *d);
	d->cb = cb;
	d->data = data;
	d->focus = d->press = -1;
	snprintf(d->title, sizeof d->title, "%s", title);
	d->w = ui_open(&ops, d, title, w, h, parent, true);
	if (parent && parent->op == &ops && !((struct dlg *)parent->data)->child) { d->parent = parent->data; d->parent->child = d; }
	return d;
}
void dlg_close(struct dlg *d) {
	if (d->w->dead) return;
	while (d->child) { struct dlg *c = d->child; c->cb(c, ID_CANCEL); if (d->child == c) dlg_close(c); }
	if (d->parent) { d->parent->child = NULL; ui_dirty(d->parent->w); }
	if (cb.w && cb.d == d) { ui_close(cb.w); cb.w = NULL; }
	cmd_forget(d);
	if (paste_to == d) paste_to = NULL;
	ui_close(d->w);
	for (int i = 0; i < d->n; i++) {
		for (int j = 0; j < d->c[i].n; j++) free(d->c[i].items[j]);
		free(d->c[i].items);
		free(d->c[i].text);
	}
	free(d);
}

struct ask { void (*yes)(void *); void *data; };
static void msg_cb(struct dlg *d, int id) {
	struct ask a = d->data ? *(struct ask *)d->data : (struct ask){ 0 };
	free(d->data);
	d->data = NULL;
	dlg_close(d);
	if (id == ID_OK && a.yes) a.yes(a.data);
}
static struct dlg *message(struct uiwin *parent, const char *title, const char *text, bool ask, const char *snd) {
	int w, h, tw = 0;
	d_text_size(text, FS | FT_WRAP, 0, &w, &h); // as quebras do texto valem; linhas longas quebram em 460
	tw = w > 460 ? 460 : w < 200 ? 200 : w;
	d_text_size(text, FS | FT_WRAP, tw, NULL, &h);
	struct dlg *d = dlg_open(parent, title, tw + 48, h + 72, msg_cb, NULL);
	dlg_add(d, CT_TEXT, -1, 24, 18, tw + 2, h, text);
	int x = (tw + 48 - (ask ? 180 : 84)) / 2;
	dlg_add(d, CT_BUTTON, ID_OK, x, h + 34, 84, 26, "OK");
	if (ask) dlg_add(d, CT_BUTTON, ID_CANCEL, x + 96, h + 34, 84, 26, _("Cancel", "Cancelar"));
	snd_play(snd);
	return d;
}
struct dlg *ui_message(struct uiwin *parent, const char *title, const char *text) { return message(parent, title, text, false, "asterisk"); }
struct dlg *ui_alert(struct uiwin *parent, const char *title, const char *text) { return message(parent, title, text, false, "stop"); }
void ui_ask(struct uiwin *parent, const char *title, const char *text, void (*yes)(void *), void *data) {
	struct dlg *d = message(parent, title, text, true, "question");
	struct ask *a = d->data = malloc(sizeof *a);
	*a = (struct ask){ yes, data };
}
