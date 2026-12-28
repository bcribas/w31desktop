// Fonte da interface e tamanho de tudo (zoom).
#include "control.h"

enum { F_FONT = 10, F_SHOW, F_ZOOM, F_FIND, F_SMOOTH };
static double zs_[ZOOM_N + 1]; // os tamanhos da lista
static int nz;
static char **fam;
static int nf, *hit, nh;
static int by_name(const void *a, const void *b) { return strcoll(*(char *const *)a, *(char *const *)b); }
static const char *cur(struct dlg *d) { int s = dlg_get(d, F_FONT)->sel; return s >= 0 && s < nh ? fam[hit[s]] : g_font; }
static void show(struct dlg *d, struct ctl *k, cairo_t *c) {
	const char *old = g_font;
	d_rect(c, COL(WINDOW), 0, 0, k->w, k->h);
	d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h);
	d_rgb(c, COL(WINDOWTEXT));
	const bool sm = g_smooth;
	g_smooth = dlg_get(d, F_SMOOTH)->on;
	g_font = cur(d);
	d_text(c, _("The quick brown fox jumps over the lazy dog. 0123456789", "Luís argüia à Júlia que brações, fé, chá e óxido. 0123456789"), FT_SMALL | FT_WRAP, 8, 6, k->w - 16, 34, AL_LEFT);
	d_text(c, _("File  Edit  View  Window  Help", "Arquivo  Editar  Exibir  Janela  Ajuda"), FT_BOLD, 8, 44, k->w - 16, 18, AL_LEFT);
	g_font = old;
	g_smooth = sm;
}
static void fill(struct dlg *d) {
	char *q = g_utf8_casefold(dlg_get(d, F_FIND)->text, -1), **v = malloc((nf + 1) * sizeof *v);
	int s = 0;
	nh = 0;
	for (int i = 0; i < nf; i++) {
		char *f = g_utf8_casefold(fam[i], -1);
		if (!*q || strstr(f, q)) { if (!strcmp(fam[i], g_font)) s = nh; hit[nh] = i; v[nh++] = fam[i]; }
		g_free(f);
	}
	g_free(q);
	dlg_items(d, F_FONT, v, nh);
	dlg_select(d, F_FONT, nh ? s : -1);
	free(v);
}
static void cb(struct dlg *d, int id) {
	if (id == F_FIND) fill(d);
	else if (id == ID_OK || id == ID_CANCEL) {
		if (id == ID_OK) {
			double z = zs_[dlg_get(d, F_ZOOM)->sel];
			if (strcmp(cur(d), g_font)) set_wm("", "font", cur(d));
			if (dlg_get(d, F_SMOOTH)->on != g_smooth) set_wm("", "smooth-fonts", dlg_get(d, F_SMOOTH)->on ? NULL : "0");
			if (z != g_zoom) { char *s = fmt("%g", z); set_wm("", "zoom", s); free(s); }
			dlg_close(d);
			wm_do("reload"); // tudo que esta aberto acompanha
			return;
		}
		dlg_close(d);
	}
	ui_dirty(d->w);
}
void fonts_open(struct uiwin *p) {
	struct dlg *d = dlg_open(p, _("Fonts", "Fontes"), 460, 336, cb, NULL);
	if (!nf) {
		PangoFontFamily **f;
		pango_font_map_list_families(pango_cairo_font_map_get_default(), &f, &nf);
		fam = malloc((nf + 1) * sizeof *fam);
		for (int i = 0; i < nf; i++) fam[i] = strdup(pango_font_family_get_name(f[i]));
		g_free(f);
		qsort(fam, nf, sizeof *fam, by_name);
		hit = malloc((nf + 1) * sizeof *hit);
	}
	dlg_add(d, CT_LABEL, -1, 14, 10, 300, 16, _("&Font of windows, menus and icons:", "&Fonte das janelas, menus e ícones:"));
	dlg_add(d, CT_EDIT, F_FIND, 14, 28, 326, 22, "");
	dlg_add(d, CT_LIST, F_FONT, 14, 56, 326, 8 * 16 + 2, "");
	dlg_add(d, CT_CUSTOM, F_SHOW, 14, 196, 326, 68, "")->draw = show;
	dlg_add(d, CT_CHECK, F_SMOOTH, 14, 272, 326, 18, _("&Smooth the edges of letters", "&Suavizar as bordas das letras"))->on = g_smooth;
	dlg_add(d, CT_LABEL, -1, 14, 298, 160, 22, _("Size of &everything:", "&Tamanho de tudo:"));
	dlg_add(d, CT_COMBO, F_ZOOM, 180, 298, 160, 22, "");
	char *z[ZOOM_N + 1], *l = wm_ask("list"), *at = l ? strstr(l, "\nzoom ") : NULL;
	double now = g_zoom, max = 4;
	int sel = 0;
	if (at) { at += 6; g_ascii_strtod(at, &at); max = g_ascii_strtod(at, NULL); } // so os que cabem nos monitores ligados
	free(l);
	nz = 0;
	for (int i = 0; i < ZOOM_N; i++) if (zoom_steps[i] <= max || zoom_steps[i] == now) zs_[nz++] = zoom_steps[i];
	for (int i = 0; i < nz; i++) if (zs_[i] == now) sel = i + 1;
	if (!sel) { zs_[nz++] = now; sel = nz; } // escrito a mao no arquivo
	for (int i = 0; i < nz; i++) z[i] = fmt(zs_[i] == 1 ? _("%g%% (original)", "%g%% (original)") : "%g%%", zs_[i] * 100);
	dlg_items(d, F_ZOOM, z, nz);
	dlg_select(d, F_ZOOM, sel - 1);
	for (int i = 0; i < nz; i++) free(z[i]);
	dlg_okcancel(d, 358, 14);
	fill(d);
}
