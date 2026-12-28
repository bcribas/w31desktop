// Geometria e desenho: barra de unidades, arvore, lista (Nome, Detalhes, Icones), ferramentas e status.
#include <sys/stat.h>
#include <time.h>
#include "fm.h"

int tool_down, hover;
struct dropat drop;
struct band band;
GHashTable *cutset;
bool show_tools = true, show_status = true, show_drives = true;

cairo_surface_t *ic(const char *name, int px) {
	static GHashTable *h;
	if (!h) h = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	char *k = g_strdup_printf("%s:%d", name, px);
	cairo_surface_t *s = g_hash_table_lookup(h, k);
	if (s) { g_free(k); return s; }
	char *p = fmt(W31_DATADIR "/icons/%s.svg", name);
	s = icon_load(p, px);
	free(p);
	if (!s) s = icon_generic(px);
	g_hash_table_insert(h, k, s);
	return s;
}

// ---- geometria

static double drive_w(struct drive *d) { int w; d_text_size(d->name, FT_SMALL, 0, &w, NULL); return 16 + 4 + (w > 110 ? 110 : w) + 10; }
static double drives_h(double w) { // quantas linhas a barra de unidades ocupa
	double x = 4;
	int r = 1;
	for (int i = 0; i < ndrv; i++) { double k = drive_w(&drv[i]); if (x + k > w && x > 4) { x = 4; r++; } x += k; }
	return r * 21 + 4;
}
struct geo geo_of(struct fwin *w) {
	struct geo g = { 0 };
	mdi_area(&md, &w->m, &g.x, &g.y, &g.w, &g.h);
	g.dh = show_drives && !w->search ? drives_h(g.w) : 0;
	if (g.dh > g.h / 2) g.dh = 0;
	bool flat = w->search || w->trash || !w->tree;
	g.tree = !flat && w->panes != P_DIR;
	g.list = flat || w->panes != P_TREE;
	double sp = w->split;
	if (sp > g.w - 90) sp = g.w - 90;
	if (sp < 60) sp = 60;
	g.tx = g.x; g.ty = g.ly = g.y + g.dh; g.th = g.lh = g.h - g.dh;
	g.tw = !g.tree ? 0 : g.list ? sp : g.w;
	g.lx = g.x + (g.tree ? g.tw + 4 : 0);
	g.lw = g.list ? g.x + g.w - g.lx : 0;
	return g;
}
static void measure(struct fwin *w) { // a coluna de nomes: mede so os mais compridos
	int best[24] = { 0 }, at[24], n = 0, cap = w->view == V_NAME ? 260 : 340;
	for (int i = 0; i < w->n; i++) {
		int l = g_utf8_strlen(w->e[i]->name, -1), k;
		if (n == 24 && l <= best[23]) continue;
		for (k = n < 24 ? n++ : 23; k > 0 && best[k - 1] < l; k--) { best[k] = best[k - 1]; at[k] = at[k - 1]; }
		best[k] = l; at[k] = i;
	}
	w->colw = 60;
	for (int k = 0; k < n; k++) { int tw; d_text_size(w->e[at[k]]->name, 0, 0, &tw, NULL); if (tw > w->colw) w->colw = tw; }
	if (w->colw > cap) w->colw = cap;
	w->colw += 16 + 4 + 14;
}
struct lay lay_of(struct fwin *w) {
	struct geo g = geo_of(w);
	struct lay l = { .w = g.lw, .h = g.lh };
	if (!w->colw) measure(w);
	if (w->view == V_NAME) {
		l.rows = (int)(g.lh / ROW);
		if (l.rows < 1) l.rows = 1;
		l.cols = (w->n + l.rows - 1) / l.rows;
		l.sb = l.cols * w->colw > g.lw && l.cols > 1;
		if (l.sb) { l.h -= 18; l.rows = (int)(l.h / ROW); if (l.rows < 1) l.rows = 1; l.cols = (w->n + l.rows - 1) / l.rows; }
		l.page = (int)(g.lw / w->colw);
		if (l.page < 1) l.page = 1;
		l.total = l.cols;
	} else if (w->view == V_DETAIL) {
		l.h -= HEAD;
		l.rows = l.page = l.h < ROW ? 1 : (int)(l.h / ROW);
		l.cols = 1; l.total = w->n;
		if ((l.sb = l.total > l.page)) l.w -= 18;
	} else {
		l.cols = (int)(g.lw / CELLW);
		if (l.cols < 1) l.cols = 1;
		l.rows = (w->n + l.cols - 1) / l.cols;
		if ((l.sb = l.rows * CELLH > g.lh)) { l.w -= 18; l.cols = l.w < CELLW ? 1 : (int)(l.w / CELLW); l.rows = (w->n + l.cols - 1) / l.cols; }
		l.page = (int)g.lh; l.total = l.rows * CELLH;
	}
	return l;
}
bool item_rect(struct fwin *w, int i, double *x, double *y, double *iw, double *ih) {
	struct geo g = geo_of(w);
	struct lay l = lay_of(w);
	if (w->view == V_NAME) {
		*x = g.lx + (i / l.rows - w->top) * w->colw; *y = g.ly + i % l.rows * ROW; *iw = w->colw; *ih = ROW;
		return i / l.rows >= w->top && *x < g.lx + l.w;
	}
	if (w->view == V_DETAIL) { *x = g.lx; *y = g.ly + HEAD + (i - w->top) * ROW; *iw = l.w; *ih = ROW; return i >= w->top && *y < g.ly + g.lh; }
	*x = g.lx + i % l.cols * CELLW; *y = g.ly + i / l.cols * CELLH - w->top; *iw = CELLW; *ih = CELLH;
	return *y + CELLH > g.ly && *y < g.ly + g.lh;
}
int item_at(struct fwin *w, double x, double y) {
	struct geo g = geo_of(w);
	struct lay l = lay_of(w);
	double X = x - g.lx, Y = y - g.ly;
	int i;
	if (!g.list || X < 0 || Y < 0 || X >= l.w) return -1;
	if (w->view == V_NAME) {
		if ((int)(Y / ROW) >= l.rows) return -1;
		i = ((int)(X / w->colw) + w->top) * l.rows + (int)(Y / ROW);
		if (i < w->n) { int tw; d_text_size(w->e[i]->name, 0, 0, &tw, NULL); if (fmod(X, w->colw) > tw + 28) return -1; } // ao lado do nome: vazio, para poder puxar o laco
	} else if (w->view == V_DETAIL) {
		if (Y < HEAD) return -1;
		i = (int)((Y - HEAD) / ROW) + w->top;
		if (X > w->colw && !w->search && !w->trash && X > w->colw + 330) return -1;
	} else {
		if ((int)(X / CELLW) >= l.cols) return -1;
		double cx = fmod(X, CELLW), cy = fmod(Y + w->top, CELLH);
		i = (int)((Y + w->top) / CELLH) * l.cols + (int)(X / CELLW);
		if (cx < 8 || cx > CELLW - 8 || cy < 2 || cy > CELLH - 6) return -1;
	}
	return i < w->n ? i : -1;
}
static int tree_page(struct geo *g) { int p = (int)(g->th / ROW); return p < 1 ? 1 : p; }
int row_at(struct fwin *w, double x, double y) {
	struct geo g = geo_of(w);
	if (!g.tree || x < g.tx || x >= g.tx + g.tw || y < g.ty || y >= g.ty + g.th) return -1;
	int i = (int)((y - g.ty) / ROW) + w->ttop;
	return i < w->nrow ? i : -1;
}
static void drive_pos(struct geo *g, int k, double *x, double *y, double *dw) {
	double cx = 4, cy = 3;
	for (int i = 0; i <= k; i++) { *dw = drive_w(&drv[i]); if (cx + *dw > g->w && cx > 4) { cx = 4; cy += 21; } if (i < k) cx += *dw; }
	*x = g->x + cx; *y = g->y + cy;
}
int drive_at(struct fwin *w, double x, double y) {
	struct geo g = geo_of(w);
	if (!g.dh || y < g.y || y >= g.y + g.dh) return -1;
	for (int i = 0; i < ndrv; i++) { double dx, dy, dw; drive_pos(&g, i, &dx, &dy, &dw); if (x >= dx && x < dx + dw && y >= dy && y < dy + 21) return i; }
	return -1;
}
void view_clamp(struct fwin *w) {
	if (!win) return;
	struct geo g = geo_of(w);
	struct lay l = lay_of(w);
	int m = l.total - l.page;
	if (w->top > m) w->top = m;
	if (w->top < 0) w->top = 0;
	m = w->nrow - tree_page(&g);
	if (w->ttop > m) w->ttop = m;
	if (w->ttop < 0) w->ttop = 0;
}
void view_show(struct fwin *w, int i) {
	struct lay l = lay_of(w);
	if (i < 0) return;
	if (w->view == V_ICON) { int y = i / l.cols * CELLH; if (y < w->top) w->top = y; if (y + CELLH > w->top + l.page) w->top = y + CELLH - l.page; }
	else { int k = w->view == V_NAME ? i / l.rows : i; if (k < w->top) w->top = k; if (k >= w->top + l.page) w->top = k - l.page + 1; }
	view_clamp(w);
}
void view_tree_show(struct fwin *w) {
	struct geo g = geo_of(w);
	int p = tree_page(&g);
	for (int i = 0; i < w->nrow; i++) if (g_file_equal(w->row[i]->f, w->dir)) {
		if (i < w->ttop) w->ttop = i > 2 ? i - 2 : 0;
		if (i >= w->ttop + p) w->ttop = i - p + 1 + (p > 6 ? 2 : 0);
	}
	view_clamp(w);
}

// ---- desenho

static const char *small_icon(struct ent *e) {
	if (e->up) return "f-up";
	if (e->mount) return "d-net";
	if (e->dir) return "f-dir";
	if (e->exec) return "f-prog";
	return e->type && strcmp(e->type, "application/octet-stream") && !g_str_has_prefix(e->type, "application/x-sharedlib") ? "f-doc" : "f-other";
}
static const char *big_icon(struct ent *e) {
	const char *t = e->type ? e->type : "";
	if (e->dir || e->exec) return small_icon(e);
	if (!strncmp(t, "image/", 6)) return "f-img";
	if (!strncmp(t, "audio/", 6)) return "f-snd";
	if (!strncmp(t, "video/", 6)) return "f-vid";
	return is_archive(t) ? "f-zip" : small_icon(e);
}
static char *clipped(const char *s, int style, int max) { // corta com "..."
	int w;
	d_text_size(s, style, 0, &w, NULL);
	if (w <= max) return g_strdup(s);
	int lo = 0, hi = g_utf8_strlen(s, -1);
	while (lo < hi) {
		int m = (lo + hi + 1) / 2;
		char *a = g_utf8_substring(s, 0, m), *b = g_strconcat(a, "...", NULL);
		d_text_size(b, style, 0, &w, NULL);
		if (w <= max) lo = m; else hi = m - 1;
		g_free(a); g_free(b);
	}
	char *a = g_utf8_substring(s, 0, lo), *r = g_strconcat(a, "...", NULL);
	g_free(a);
	return r;
}
static void text(cairo_t *c, const char *s, int style, double x, double y, double w, double h, int al) {
	char *t = clipped(s, style, (int)w);
	d_text(c, t, style, x, y, w, h, al);
	g_free(t);
}
static void when(gint64 t, char *b, size_t n) { time_t s = t; struct tm tm; *b = 0; if (t > 0 && localtime_r(&s, &tm)) strftime(b, n, "%x  %H:%M", &tm); }
static void modes(guint32 m, char *b) { for (int i = 0; i < 9; i++) b[i] = m & 0400 >> i ? "rwxrwxrwx"[i] : '-'; b[9] = 0; if (m & S_ISUID) b[2] = 's'; if (m & S_ISGID) b[5] = 's'; if (m & S_ISVTX) b[8] = 't'; }
static bool is_cut(struct ent *e) { return cutset && !e->up && g_hash_table_contains(cutset, e->f); }

static void draw_item(struct fwin *w, cairo_t *c, int i, double x, double y, double iw, double ih, bool act) {
	struct ent *e = w->e[i];
	bool target = drop.w == w && drop.kind == 3 && drop.i == i, hot = (e->sel && act) || target, cur = i == w->cur && act;
	int tw, th;
	if (w->view == V_ICON) {
		bool wait = false;
		if (!e->img && !e->img_tried) { e->img = thumb_get(e, THUMB, &wait); e->img_tried = !wait && !e->img; }
		if (e->img) {
			int a = cairo_image_surface_get_width(e->img), b = cairo_image_surface_get_height(e->img);
			double px = x + floor((CELLW - a) / 2.), py = y + 2 + floor((THUMB - b) / 2.);
			cairo_set_source_surface(c, e->img, px, py);
			cairo_paint(c);
			d_box(c, COL(SHADOW), px - 1, py - 1, a + 2, b + 2);
		} else d_icon(c, ic(big_icon(e), 32), x + (CELLW - 32) / 2, y + 18, 32);
		if (e->link) d_icon(c, ic("f-link", 16), x + (CELLW - 32) / 2, y + 36, 16);
		d_text_size(e->name, FT_SMALL | FT_WRAP2, CELLW - 6, &tw, &th);
		if (tw > CELLW - 6) tw = CELLW - 6;
		double tx = x + floor((CELLW - tw) / 2.);
		if (hot) d_rect(c, COL(HILITE), tx - 2, y + THUMB + 6, tw + 4, th);
		else if (e->sel) d_box(c, COL(WINDOWTEXT), tx - 2, y + THUMB + 6, tw + 4, th);
		d_rgb(c, hot ? COL(HILITETEXT) : is_cut(e) ? COL(GRAYTEXT) : COL(WINDOWTEXT));
		d_text(c, e->name, FT_SMALL | FT_WRAP2, x + 3, y + THUMB + 6, CELLW - 6, th, AL_CENTER);
		if (cur && !e->sel) d_dots(c, tx - 2, y + THUMB + 6, tw + 4, th);
		return;
	}
	char *nm = clipped(e->name, 0, w->colw - 34);
	d_text_size(nm, 0, 0, &tw, NULL);
	double full = w->view == V_DETAIL ? iw - 2 : tw + 26;
	if (hot) d_rect(c, COL(HILITE), x + 1, y, full, ih);
	d_icon(c, ic(small_icon(e), 16), x + 4, y + 1, 16);
	if (e->link) d_icon(c, ic("f-link", 16), x + 4, y + 1, 16);
	uint32_t fg = hot ? COL(HILITETEXT) : is_cut(e) ? COL(GRAYTEXT) : COL(WINDOWTEXT);
	d_rgb(c, fg);
	d_text(c, nm, 0, x + 24, y, tw + 4, ih, AL_LEFT);
	g_free(nm);
	if (w->view == V_DETAIL && !e->up) {
		char b[64], p[12];
		double X = x + w->colw;
		if (!e->dir) { char *s = size_str(e->size); d_text(c, s, 0, X, y, 72, ih, AL_RIGHT); free(s); }
		when(e->mtime, b, sizeof b);
		d_text(c, b, 0, X + 90, y, 140, ih, AL_LEFT);
		if (w->search || w->trash || e->where) text(c, e->where ? e->where : "", 0, X + 230, y, iw - w->colw - 236, ih, AL_LEFT);
		else if (e->mode) { modes(e->mode, p); d_text(c, p, 0, X + 230, y, 100, ih, AL_LEFT); }
	}
	if (e->sel && !hot) d_box(c, COL(WINDOWTEXT), x + 1, y, full, ih);
	if (cur) { d_rgb(c, fg); d_dots(c, x + 1, y, full, ih); }
}
static double head_x(struct fwin *w, int k) { const int x[] = { 0, w->colw, w->colw + 86, w->colw + 226 }; return k < 4 ? x[k] : 1e5; } // Nome, Tamanho, Data, Atributos
int head_at(struct fwin *w, double x, double y) {
	struct geo g = geo_of(w);
	if (w->view != V_DETAIL || !g.list || y < g.ly || y >= g.ly + HEAD || x < g.lx) return -1;
	for (int k = 0; k < 3; k++) if (x - g.lx < head_x(w, k + 1)) return (int[]){ SB_NAME, SB_SIZE, SB_DATE }[k];
	return -1;
}
static void draw_list(struct fwin *w, cairo_t *c, struct geo *g, bool act) {
	struct lay l = lay_of(w);
	cairo_save(c);
	cairo_rectangle(c, g->lx, g->ly, g->lw, g->lh);
	cairo_clip(c);
	d_rect(c, COL(WINDOW), g->lx, g->ly, g->lw, g->lh);
	int first = w->view == V_NAME ? w->top * l.rows : w->view == V_DETAIL ? w->top : w->top / CELLH * l.cols;
	double x, y, iw, ih;
	for (int i = first; i < w->n && item_rect(w, i, &x, &y, &iw, &ih); i++) draw_item(w, c, i, x, y, iw, ih, act && w->focus == 1);
	if (w->view == V_DETAIL) {
		const char *t[] = { _("Name", "Nome"), _("Size", "Tamanho"), _("Modified", "Modificado"), w->search || w->trash ? _("Location", "Local") : _("Attributes", "Atributos") };
		for (int k = 0; k < 4; k++) {
			double a = g->lx + head_x(w, k), b = k < 3 ? g->lx + head_x(w, k + 1) : g->lx + g->lw;
			if (b <= a) break;
			d_rect(c, COL(FACE), a, g->ly, b - a, HEAD - 1);
			d_rect(c, COL(LIGHT), a, g->ly, b - a, 1); d_rect(c, COL(LIGHT), a, g->ly, 1, HEAD - 1);
			d_rect(c, COL(FRAME), b - 1, g->ly, 1, HEAD); d_rect(c, COL(FRAME), a, g->ly + HEAD - 1, b - a, 1);
			d_rgb(c, COL(BTNTEXT));
			bool by = k < 3 && w->sort == (enum sortby[]){ SB_NAME, SB_SIZE, SB_DATE }[k];
			d_text(c, t[k], FT_SMALL | (by ? FT_BOLD : 0), a + 6, g->ly, b - a - 8, HEAD - 1, AL_LEFT);
		}
	}
	if (l.sb) { if (w->view == V_NAME) d_hscrollbar(c, g->lx, g->ly + g->lh - 17, g->lw, w->top, l.page, l.total); else d_scrollbar(c, g->lx + g->lw - 17, g->ly, g->lh, w->top, l.page, l.total); }
	const char *msg = w->err ? w->err : w->n ? NULL : w->loading ? _("Reading...", "Lendo...") : w->search ? NULL : _("No files found.", "Nenhum arquivo aqui.");
	if (msg) { d_rgb(c, COL(WINDOWTEXT)); d_text(c, msg, FT_WRAP, g->lx + 10, g->ly + (w->view == V_DETAIL ? HEAD : 0) + 8 + (w->n ? w->n * ROW : 0), g->lw - 30, 60, AL_LEFT); }
	if (drop.w == w && drop.kind == 4) { d_box(c, COL(HILITE), g->lx + 1, g->ly + 1, g->lw - 2, g->lh - 2); d_box(c, COL(HILITE), g->lx + 2, g->ly + 2, g->lw - 4, g->lh - 4); }
	if (band.on && act) d_dots(c, fmin(band.x, band.x1), fmin(band.y, band.y1), fabs(band.x1 - band.x) + 1, fabs(band.y1 - band.y) + 1);
	cairo_restore(c);
}
static void draw_tree(struct fwin *w, cairo_t *c, struct geo *g, bool act) {
	int page = tree_page(g);
	bool sb = w->nrow > page;
	cairo_save(c);
	cairo_rectangle(c, g->tx, g->ty, g->tw, g->th);
	cairo_clip(c);
	d_rect(c, COL(WINDOW), g->tx, g->ty, g->tw, g->th);
	for (int i = w->ttop; i < w->nrow && i <= w->ttop + page; i++) {
		struct node *n = w->row[i];
		double x = g->tx + 6 + n->depth * 20, y = g->ty + (i - w->ttop) * ROW;
		bool here = g_file_equal(n->f, w->dir), target = drop.w == w && drop.kind == 2 && drop.i == i, hot = target || (here && act && w->focus == 0);
		int tw;
		uint32_t ln = COL(SHADOW);
		if (n->depth) { d_rect(c, ln, x - 12, y, 1, n->last ? ROW / 2 : ROW); d_rect(c, ln, x - 12, y + ROW / 2, 12, 1); }
		for (struct node *u = n->up; u && u->up; u = u->up) if (!u->last) d_rect(c, ln, g->tx + 6 + u->depth * 20 - 12, y, 1, ROW); // os ramos que continuam abaixo
		d_icon(c, ic(here ? "f-open" : "f-dir", 16), x, y + 1, 16);
		if (n->link) d_icon(c, ic("f-link", 16), x, y + 1, 16);
		if (show_more && !n->open && n->more) { d_rect(c, C_BLACK, x + 4, y + 9, 7, 1); d_rect(c, C_BLACK, x + 7, y + 6, 1, 7); }
		if (show_more && n->open && n->n && !here) d_rect(c, C_BLACK, x + 4, y + 9, 7, 1);
		d_text_size(n->name, 0, 0, &tw, NULL);
		if (hot) d_rect(c, COL(HILITE), x + 18, y, tw + 6, ROW);
		else if (here) d_box(c, COL(WINDOWTEXT), x + 18, y, tw + 6, ROW);
		d_rgb(c, hot ? COL(HILITETEXT) : COL(WINDOWTEXT));
		d_text(c, n->name, 0, x + 21, y, tw + 4, ROW, AL_LEFT);
	}
	if (sb) d_scrollbar(c, g->tx + g->tw - 17, g->ty, g->th, w->ttop, page, w->nrow);
	cairo_restore(c);
}
void view_draw(struct mdi_win *m, cairo_t *c, double x, double y, double wd, double h, bool active) {
	struct fwin *w = (struct fwin *)m;
	struct geo g = geo_of(w);
	bool act = active && win->active;
	cairo_save(c);
	cairo_rectangle(c, x, y, wd, h);
	cairo_clip(c);
	if (g.dh) {
		d_rect(c, COL(FACE), g.x, g.y, g.w, g.dh);
		d_rect(c, COL(FRAME), g.x, g.y + g.dh - 1, g.w, 1);
		struct drive *me = drive_of(w);
		for (int i = 0; i < ndrv; i++) {
			double dx, dy, dw;
			drive_pos(&g, i, &dx, &dy, &dw);
			bool target = drop.w == w && drop.kind == 1 && drop.i == i;
			if (target) d_rect(c, COL(HILITE), dx, dy - 1, dw - 4, 20);
			d_icon(c, ic(drv[i].icon, 16), dx + 2, dy + 1, 16);
			d_rgb(c, target ? COL(HILITETEXT) : drv[i].kind == D_VOLUME ? COL(GRAYTEXT) : COL(BTNTEXT));
			text(c, drv[i].name, FT_SMALL, dx + 21, dy, dw - 26, 18, AL_LEFT);
			if (&drv[i] == me) d_box(c, COL(FRAME), dx, dy - 1, dw - 4, 20);
		}
	}
	if (g.tree) draw_tree(w, c, &g, act);
	if (g.tree && g.list) { d_rect(c, COL(FACE), g.tx + g.tw, g.ty, 4, g.th); d_rect(c, COL(FRAME), g.tx + g.tw, g.ty, 1, g.th); d_rect(c, COL(FRAME), g.tx + g.tw + 3, g.ty, 1, g.th); }
	if (g.list) draw_list(w, c, &g, act);
	cairo_restore(c);
}
void view_icon(struct mdi_win *g, cairo_t *c, double x, double y) { struct fwin *w = (struct fwin *)g; struct drive *d = drive_of(w); d_icon(c, ic(w->search ? "t-find" : w->trash ? "d-trash" : d && d->root && g_file_equal(d->root, w->dir) ? d->icon : "f-open", 32), x, y, 32); }

// ---- barra de ferramentas

static const struct tool { const char *icon; int id; const char *en, *pt; } tools[] = {
	{ "t-back", A_BACK, "Back", "Voltar" }, { "t-fwd", A_FWD, "Forward", "Avançar" }, { "t-up", A_UP, "Up one folder", "Subir uma pasta" }, { NULL },
	{ "t-net", A_CONNECT, "Connect a network drive", "Conectar unidade de rede" }, { "t-eject", A_EJECT, "Eject or disconnect", "Ejetar ou desconectar" }, { NULL },
	{ "t-name", A_VNAME, "Names only", "Só os nomes" }, { "t-detail", A_VDETAIL, "All file details", "Todos os detalhes" }, { "t-icons", A_VICON, "Icons and thumbnails", "Ícones e miniaturas" }, { NULL },
	{ "t-byname", A_BYNAME, "Sort by name", "Ordenar por nome" }, { "t-bytype", A_BYTYPE, "Sort by type", "Ordenar por tipo" }, { "t-bysize", A_BYSIZE, "Sort by size", "Ordenar por tamanho" }, { "t-bydate", A_BYDATE, "Sort by date", "Ordenar por data" }, { NULL },
	{ "t-window", A_NEWWIN, "New window", "Nova janela" }, { "t-new", A_NEWDIR, "New folder", "Criar pasta" }, { NULL },
	{ "t-copy", A_COPY, "Copy files to...", "Copiar arquivos para..." }, { "t-move", A_MOVE, "Move files to...", "Mover arquivos para..." }, { "t-del", A_DELETE, "Delete files", "Excluir arquivos" }, { NULL },
	{ "t-find", A_SEARCH, "Search", "Procurar" }, { "t-term", A_TERM, "Terminal here", "Terminal aqui" } };
enum { NTOOL = sizeof tools / sizeof *tools };
static double box_w(void) { double w = win->w - 12; for (int i = 0; i < NTOOL; i++) w -= tools[i].icon ? 23 : 8; return w < 60 ? 0 : w; }
static bool tool_on(int id) {
	struct fwin *w = fm_top();
	return w && (id == A_VNAME + (int)w->view || id == A_BYNAME + (int)w->sort);
}
static bool tool_ok(int id) {
	struct fwin *w = fm_top();
	if (!w) return id == A_CONNECT || id == A_NEWWIN;
	if (id == A_BACK) return w->at > 0;
	if (id == A_FWD) return w->hist && w->at + 1 < (int)w->hist->len;
	if (id == A_COPY || id == A_MOVE || id == A_DELETE) return fm_nsel(w) > 0;
	if (id == A_EJECT) { struct drive *d = drive_of(w); return d && d->mount && (g_mount_can_unmount(d->mount) || g_mount_can_eject(d->mount)); }
	return true;
}
int tool_at(double x, double y) {
	double bw = box_w(), tx = bw ? bw + 8 : 4;
	if (!show_tools || y < MB_H || y >= MB_H + BAR) return 0;
	if (bw && x >= 4 && x < 4 + bw) return -1;
	for (int i = 0; i < NTOOL; i++) { if (!tools[i].icon) { tx += 8; continue; } if (x >= tx && x < tx + 23) return tool_ok(tools[i].id) ? tools[i].id : 0; tx += 23; }
	return 0;
}
const char *tool_tip(int id) { for (int i = 0; i < NTOOL; i++) if (tools[i].icon && tools[i].id == id) return _(tools[i].en, tools[i].pt); return NULL; }
void tools_draw(cairo_t *c) {
	struct fwin *w = fm_top();
	double bw = box_w(), x = bw ? bw + 8 : 4, y = MB_H;
	d_rect(c, COL(FACE), 0, y, win->w, BAR);
	d_rect(c, COL(FRAME), 0, y + BAR - 1, win->w, 1);
	if (bw) {
		d_rect(c, COL(WINDOW), 4, y + 3, bw, 21);
		d_box(c, COL(FRAME), 4, y + 3, bw, 21);
		char *p = w && !w->search ? path_str(w->dir) : strdup(w ? w->name : "");
		d_rgb(c, COL(WINDOWTEXT));
		text(c, p, 0, 10, y + 3, bw - 10, 21, AL_LEFT);
		free(p);
	}
	for (int i = 0; i < NTOOL; i++) {
		if (!tools[i].icon) { x += 8; continue; }
		bool on = tool_on(tools[i].id) || tool_down == tools[i].id, ok = tool_ok(tools[i].id);
		d_button(c, x, y + 2, 23, 23, "", on, false, false);
		if (!ok) cairo_push_group(c);
		d_icon(c, ic(tools[i].icon, 16), x + 3 + on, y + 5 + on, 16);
		if (!ok) { cairo_pop_group_to_source(c); cairo_paint_with_alpha(c, .3); }
		x += 23;
	}
}

// ---- barra de status

static void field(cairo_t *c, double x, double w, const char *s) {
	double y = win->h - STAT;
	d_rect(c, COL(SHADOW), x, y + 3, w, 1); d_rect(c, COL(SHADOW), x, y + 3, 1, STAT - 6);
	d_rect(c, COL(LIGHT), x, y + STAT - 3, w, 1); d_rect(c, COL(LIGHT), x + w - 1, y + 3, 1, STAT - 5);
	d_rgb(c, COL(BTNTEXT));
	text(c, s, FT_SMALL, x + 6, y + 3, w - 10, STAT - 6, AL_LEFT);
}
void status_draw(cairo_t *c) {
	struct fwin *w = fm_top();
	double mid = floor(win->w * .42);
	d_rect(c, COL(FACE), 0, win->h - STAT, win->w, STAT);
	d_rect(c, COL(FRAME), 0, win->h - STAT, win->w, 1);
	const char *tip = hover == -1 ? _("Go to a folder (Ctrl+L)", "Ir para uma pasta (Ctrl+L)") : hover ? tool_tip(hover) : NULL;
	char *a = NULL, *b = NULL;
	if (w && w->dtotal && !w->search) {
		struct drive *d = drive_of(w);
		char *f = size_str(w->dfree), *t = size_str(w->dtotal);
		a = fmt(_("%s: %s free, %s total", "%s: %s livres de %s"), d ? d->name : w->name, f, t);
		free(f); free(t);
	}
	if (w) {
		int n = 0, dirs = 0, sel = 0, one = -1;
		guint64 sz = 0, ssz = 0;
		for (int i = 0; i < w->n; i++) { struct ent *e = w->e[i]; if (e->up) continue; n++; dirs += e->dir; sz += e->size; if (e->sel) { sel++; ssz += e->size; one = i; } }
		char *s = size_str(sel ? ssz : sz);
		if (w->loading && !w->n) b = strdup(_("Reading...", "Lendo..."));
		else if (w->finder) b = fmt(_("Searching... %d found (Esc stops)", "Procurando... %d achados (Esc para)"), n);
		else if (sel == 1) b = w->e[one]->dir ? fmt("%s", w->e[one]->name) : fmt("%s (%s)", w->e[one]->name, s);
		else if (sel) b = fmt(_("%d items selected (%s)", "%d itens escolhidos (%s)"), sel, s);
		else b = fmt(_("%d files, %d folders (%s)", "%d arquivos, %d pastas (%s)"), n - dirs, dirs, s);
		free(s);
	}
	field(c, 6, mid - 10, tip ? tip : a ? a : "");
	field(c, mid + 2, win->w - mid - 8, b ? b : "");
	free(a); free(b);
}
