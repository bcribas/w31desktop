// Dialogo "Mudar Icone": colecoes a escolher (programas instalados, os nossos, os do Windows 3.1 que o usuario importou) ou qualquer arquivo.
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "filedlg.h"
#include "winres.h"

enum { F_FROM = 10, F_GRID, F_BROWSE, F_NAME, CELL = 40, NCOL = 8, NROW = 6 };
enum { SRC_APPS, SRC_OWN, SRC_ALL, SRC_FILE };
struct src { int kind; char *label, *path; };
struct pick {
	void (*cb)(const char *, void *);
	void *data;
	char *cur;
	struct src *src;
	int nsrc;
	struct { char *name; cairo_surface_t *img; } *ic;
	int nic, sel, top;
};

static void src_add(struct pick *p, int kind, const char *label, const char *path) {
	p->src = realloc(p->src, (p->nsrc + 1) * sizeof *p->src);
	p->src[p->nsrc++] = (struct src){ kind, strdup(label), path ? strdup(path) : NULL };
}
static void ic_clear(struct pick *p) {
	for (int i = 0; i < p->nic; i++) { free(p->ic[i].name); cairo_surface_destroy(p->ic[i].img); }
	free(p->ic);
	p->ic = NULL;
	p->nic = p->top = 0;
	p->sel = -1;
}
static void ic_add(struct pick *p, const char *name, cairo_surface_t *img) {
	for (int i = 0; img && i < p->nic; i++) if (!strcmp(p->ic[i].name, name)) { cairo_surface_destroy(img); return; }
	if (!img || p->nic >= 4000) { if (img) cairo_surface_destroy(img); return; }
	p->ic = realloc(p->ic, (p->nic + 1) * sizeof *p->ic);
	p->ic[p->nic].name = strdup(name);
	p->ic[p->nic++].img = img;
}
static void from_file(struct pick *p, const char *path) {
	if (!winres_name(path)) { ic_add(p, path, icon_load(path, zp(32))); return; }
	size_t n = 0;
	uint8_t *d = winres_read(path, 64 << 20, &n);
	int cnt = d ? winres_count(d, n) : 0;
	free(d);
	for (int i = 0; i < cnt && i < 1000; i++) { char *s = fmt("%s,%d", path, i); ic_add(p, s, icon_load(s, zp(32))); free(s); }
}
static int by_str(const void *a, const void *b) { return strcasecmp(*(char *const *)a, *(char *const *)b); }
static int listdir(const char *dir, char ***out) {
	DIR *d = opendir(dir);
	struct dirent *e;
	int n = 0;
	*out = NULL;
	while (d && (e = readdir(d))) if (*e->d_name != '.') { *out = realloc(*out, (n + 1) * sizeof **out); (*out)[n++] = strdup(e->d_name); }
	if (d) closedir(d);
	if (n) qsort(*out, n, sizeof **out, by_str);
	return n;
}
static void fill(struct dlg *d) {
	struct pick *p = d->data;
	int k = dlg_get(d, F_FROM)->sel;
	ic_clear(p);
	if (k < 0) return;
	struct src *s = &p->src[k];
	if (s->kind == SRC_APPS) {
		struct app **v;
		int n = apps_scan(&v);
		for (int i = 0; i < n; i++) { if (v[i]->icon) ic_add(p, v[i]->icon, icon_load(v[i]->icon, zp(32))); app_free(v[i]); }
		free(v);
	} else if (s->kind == SRC_FILE) from_file(p, s->path);
	else {
		char **v;
		int n = listdir(s->path, &v);
		for (int i = 0; i < n; i++) {
			char *f = fmt("%s/%s", s->path, v[i]);
			if (s->kind == SRC_ALL ? winres_name(f) : strncmp(v[i], "t-", 2) != 0) from_file(p, f); // t-: os da barra do Gerenciador de Arquivos, de 16x16
			free(f); free(v[i]);
		}
		free(v);
	}
	for (int i = 0; p->cur && i < p->nic; i++) if (!strcmp(p->ic[i].name, p->cur)) { p->sel = i; p->top = i / NCOL > NROW - 1 ? i / NCOL - NROW / 2 : 0; }
	ui_dirty(d->w);
}
static int lines(struct pick *p) { return (p->nic + NCOL - 1) / NCOL; }
static void scroll(struct dlg *d, int to) {
	struct pick *p = d->data;
	int max = lines(p) - NROW;
	p->top = to > max ? max : to;
	if (p->top < 0) p->top = 0;
	ui_dirty(d->w);
}
static void draw(struct dlg *d, struct ctl *k, cairo_t *c) {
	struct pick *p = d->data;
	d_rect(c, COL(WINDOW), 0, 0, k->w, k->h);
	d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h);
	for (int i = p->top * NCOL; i < p->nic && i < (p->top + NROW) * NCOL; i++) {
		int x = 1 + i % NCOL * CELL, y = 1 + (i / NCOL - p->top) * CELL;
		if (i == p->sel) d_rect(c, COL(HILITE), x, y, CELL, CELL);
		d_icon(c, p->ic[i].img, x + 4, y + 4, 32);
	}
	if (!p->nic) { d_rgb(c, COL(GRAYTEXT)); d_text(c, _("(no icons here)", "(nenhum ícone aqui)"), FT_BOLD | FT_SMALL, 0, 0, k->w, k->h, AL_CENTER); }
	if (lines(p) > NROW) d_scrollbar(c, k->w - 18, 1, k->h - 2, p->top, NROW, lines(p));
}
static void done(struct dlg *d, bool ok) {
	struct pick *p = d->data, k = *p;
	char *name = ok && p->sel >= 0 ? strdup(p->ic[p->sel].name) : NULL;
	ic_clear(p);
	for (int i = 0; i < k.nsrc; i++) { free(k.src[i].label); free(k.src[i].path); }
	free(k.src); free(k.cur); free(p);
	dlg_close(d);
	if (name) k.cb(name, k.data);
	free(name);
}
static void mouse(struct dlg *d, struct ctl *k, double x, double y, int ev) {
	struct pick *p = d->data;
	if (lines(p) > NROW && x > k->w - 19 && ev >= 0) {
		double h = k->h - 2;
		if (ev == 1 && y < 18) scroll(d, p->top - 1);
		else if (ev == 1 && y > h - 17) scroll(d, p->top + 1);
		else if (y > 18 && y < h - 17) scroll(d, (int)((y - 18) / (h - 34) * (lines(p) - NROW) + .5));
		return;
	}
	int cx = (int)((x - 1) / CELL), i = (p->top + (int)((y - 1) / CELL)) * NCOL + cx;
	if (ev != 1 || cx >= NCOL || i >= p->nic || y < 1 || y > k->h - 2) return;
	p->sel = i;
	ui_dirty(d->w);
	if (k->dbl) done(d, true);
}
static void wheel(struct dlg *d, struct ctl *k, int dir) { scroll(d, ((struct pick *)d->data)->top + dir); }
static bool key(struct dlg *d, struct ctl *k, uint32_t s) {
	struct pick *p = d->data;
	int by = s == XKB_KEY_Left ? -1 : s == XKB_KEY_Right ? 1 : s == XKB_KEY_Up ? -NCOL : s == XKB_KEY_Down ? NCOL : s == XKB_KEY_Prior ? -NCOL * NROW : s == XKB_KEY_Next ? NCOL * NROW : 0;
	if (!by || !p->nic) return false;
	int i = p->sel < 0 ? 0 : p->sel + by;
	if (i >= 0 && i < p->nic) p->sel = i;
	int r = p->sel / NCOL;
	scroll(d, r < p->top ? r : r >= p->top + NROW ? r - NROW + 1 : p->top);
	return true;
}
static void sources(struct dlg *d, int sel) {
	struct pick *p = d->data;
	char **v = malloc(p->nsrc * sizeof *v);
	for (int i = 0; i < p->nsrc; i++) v[i] = p->src[i].label;
	dlg_items(d, F_FROM, v, p->nsrc);
	free(v);
	dlg_select(d, F_FROM, sel);
	fill(d);
}
static void browsed(const char *path, void *data) {
	struct dlg *d = data;
	struct pick *p = d->data;
	src_add(p, SRC_FILE, strrchr(path, '/') + 1, path);
	sources(d, p->nsrc - 1);
}
static void cb(struct dlg *d, int id) {
	if (id == F_FROM) fill(d);
	else if (id == F_BROWSE) file_open(d->w, _("Browse", "Procurar"), NULL, _("Icons and programs", "Ícones e programas"), "*.ico;*.exe;*.dll;*.cpl;*.icl;*.scr;*.svg;*.png", browsed, d);
	else if (id == ID_OK || id == ID_CANCEL) done(d, id == ID_OK);
}
void icon_pick(struct uiwin *parent, const char *cur, void (*fn)(const char *, void *), void *data) {
	struct pick *p = calloc(1, sizeof *p);
	p->cb = fn; p->data = data; p->sel = -1;
	p->cur = cur && *cur ? strdup(cur) : NULL;
	struct dlg *d = dlg_open(parent, _("Change Icon", "Mudar Ícone"), 450, 64 + NROW * CELL, cb, p);
	char *own = fmt("%s/icons", getenv("W31_SHARE") ?: W31_DATADIR), *old = data_path("win31"), **v;
	int n = listdir(old, &v), sel = 0;
	src_add(p, SRC_APPS, _("Installed programs", "Programas instalados"), NULL);
	src_add(p, SRC_OWN, _("W31 icons", "Ícones do W31"), own);
	if (cur && !strncmp(cur, own, strlen(own))) sel = 1;
	for (int i = 0, first = 1; i < n; i++) {
		char *f = fmt("%s/%s", old, v[i]);
		if (winres_name(f)) {
			if (first) { src_add(p, SRC_ALL, _("Windows 3.1: all", "Windows 3.1: todos"), old); if (!sel) sel = p->nsrc - 1; }
			first = 0;
			char *l = fmt("Windows 3.1: %s", v[i]);
			src_add(p, SRC_FILE, l, f);
			free(l);
			if (cur && !strncmp(cur, f, strlen(f))) sel = p->nsrc - 1;
		}
		free(f); free(v[i]);
	}
	free(v); free(own); free(old);
	dlg_add(d, CT_LABEL, -1, 12, 12, 70, 22, _("&From:", "&De:"));
	dlg_add(d, CT_COMBO, F_FROM, 62, 12, 278, 22, "");
	struct ctl *g = dlg_add(d, CT_CUSTOM, F_GRID, 12, 46, NCOL * CELL + 20, NROW * CELL + 2, "");
	g->draw = draw; g->mouse = mouse; g->wheel = wheel; g->key = key;
	dlg_okcancel(d, 356, 12);
	dlg_add(d, CT_BUTTON, F_BROWSE, 356, 88, 84, 26, _("&Browse...", "&Procurar..."));
	d->focus = 2;
	sources(d, sel);
}
