// Area de trabalho: padrao 8x8, papel de parede.
#include <dirent.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <sys/stat.h>
#include "control.h"
#include "saver.h"

static const struct { const char *en, *pt; unsigned char b[8]; } pats[] = {
	{ "Dots 50%", "Pontos 50%", { 170, 85, 170, 85, 170, 85, 170, 85 } }, { "Dots 25%", "Pontos 25%", { 136, 0, 34, 0, 136, 0, 34, 0 } }, { "Bricks", "Tijolos", { 255, 128, 128, 128, 255, 8, 8, 8 } }, { "Grid", "Quadriculado", { 255, 128, 128, 128, 128, 128, 128, 128 } },
	{ "Weave", "Trama", { 136, 84, 34, 69, 136, 21, 34, 81 } }, { "Diamonds", "Losangos", { 16, 40, 68, 130, 68, 40, 16, 0 } }, { "Diagonal", "Diagonal", { 128, 64, 32, 16, 8, 4, 2, 1 } }, { "Waves", "Ondas", { 0, 48, 72, 132, 3, 0, 0, 0 } },
	{ "Tiles", "Azulejos", { 0, 126, 66, 90, 90, 66, 126, 0 } }, { "Stars", "Estrelas", { 16, 16, 124, 16, 16, 0, 1, 0 } }, { "Leaves", "Folhas", { 24, 60, 126, 126, 60, 24, 24, 0 } }, { "Tartan", "Xadrez Escocês", { 240, 240, 240, 240, 170, 85, 170, 85 } },
	{ "Rain", "Chuva", { 4, 4, 8, 0, 64, 64, 128, 0 } }, { "Zigzag", "Ziguezague", { 129, 66, 36, 24, 0, 0, 0, 0 } } };
enum { NP = sizeof pats / sizeof *pats };
static const char *const modes[] = { "fill", "fit", "stretch", "center", "tile" };
static int anim0;
static const char *const anims[] = { "off", "fast", "normal", "slow" };
enum { F_PAT = 10, F_EDIT, F_WALL, F_BROWSE, F_MODE, F_SHOW, F_APPLY, F_LOCKS, F_COLOR, F_ANIM, E_GRID = 40, E_CLEAR };
static struct dlg *dd;
static unsigned char pat[8], own[8];
static bool has_own;
static char *walls[256], *wall; // wall: a imagem escolhida; NULL nenhuma
static int nw;
static cairo_surface_t *thumb;
static int by_name(const void *a, const void *b) { return strcoll(strrchr(*(char *const *)a, '/'), strrchr(*(char *const *)b, '/')); }
static bool image(const char *n) { const char *e = strrchr(n, '.'); return e && (!strcasecmp(e, ".png") || !strcasecmp(e, ".jpg") || !strcasecmp(e, ".jpeg") || !strcasecmp(e, ".webp") || !strcasecmp(e, ".svg") || !strcasecmp(e, ".jxl") || !strcasecmp(e, ".avif") || !strcasecmp(e, ".bmp") || !strcasecmp(e, ".heic")); }
static void scan(const char *dir, int depth) {
	DIR *d = dir ? opendir(dir) : NULL;
	struct dirent *e;
	while (d && nw < 250 && (e = readdir(d))) {
		if (*e->d_name == '.') continue;
		char *p = fmt("%s/%s", dir, e->d_name);
		struct stat s;
		if (stat(p, &s) == 0 && S_ISDIR(s.st_mode)) { if (depth) scan(p, depth - 1); }
		else if (image(e->d_name)) walls[nw++] = strdup(p);
		free(p);
	}
	if (d) closedir(d);
}
// "w31-control --convert origem destino": PNG de no maximo 5120 px, num processo a parte porque pode demorar
int convert_image(const char *from, const char *to) {
	GError *e = NULL;
	int w = 0, h = 0;
	gdk_pixbuf_get_file_info(from, &w, &h);
	GdkPixbuf *p = w > 5120 || h > 5120 ? gdk_pixbuf_new_from_file_at_size(from, 5120, 5120, &e) : gdk_pixbuf_new_from_file(from, &e);
	char *dir = g_path_get_dirname(to), *tmp = fmt("%s.novo", to);
	g_mkdir_with_parents(dir, 0700);
	GdkPixbuf *r = p ? gdk_pixbuf_apply_embedded_orientation(p) : NULL;
	bool ok = r && gdk_pixbuf_save(r, tmp, "png", &e, "compression", "1", NULL) && rename(tmp, to) == 0;
	if (e) fprintf(stderr, "%s\n", e->message);
	return ok ? 0 : 1;
}
static char *cache(const char *n) { return fmt("%s/w31/%s", g_get_user_cache_dir(), n); }
static bool any(const unsigned char *b) { for (int i = 0; i < 8; i++) if (b[i]) return true; return false; }
static void show(struct dlg *d, struct ctl *k, cairo_t *c) { // miniatura num monitor
	int m = dlg_get(d, F_MODE)->sel, W = k->w - 24, H = k->h - 34;
	d_rect(c, COL(FRAME), 0, 0, k->w, k->h - 14); d_rect(c, COL(FACE), 1, 1, k->w - 2, k->h - 16);
	d_rect(c, COL(LIGHT), 1, 1, k->w - 2, 2); d_rect(c, COL(LIGHT), 1, 1, 2, k->h - 16);
	d_rect(c, COL(FRAME), k->w / 2 - 20, k->h - 14, 40, 10); d_rect(c, COL(FACE), k->w / 2 - 19, k->h - 14, 38, 9);
	d_rect(c, COL(FRAME), k->w / 2 - 40, k->h - 5, 80, 5); d_rect(c, COL(FACE), k->w / 2 - 39, k->h - 4, 78, 3);
	d_rect(c, COL(FRAME), 11, 9, W + 2, H + 2);
	cairo_save(c);
	cairo_translate(c, 12, 10);
	cairo_rectangle(c, 0, 0, W, H);
	cairo_clip(c);
	if (saver_draw(c, W, H)) { cairo_restore(c); return; }
	d_rect(c, COL(DESKTOP), 0, 0, W, H);
	if (any(pat)) for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (pat[y & 7] >> (7 - (x & 7)) & 1) d_rect(c, COL(WINDOWTEXT), x, y, 1, 1);
	if (thumb) {
		double iw = cairo_image_surface_get_width(thumb), ih = cairo_image_surface_get_height(thumb), sx = W / iw, sy = H / ih;
		if (m == 0) sx = sy = sx > sy ? sx : sy;
		if (m == 1) sx = sy = sx < sy ? sx : sy;
		if (m == 3) sx = sy = (sx < sy ? sx : sy) * .6;
		if (m == 4) sx = sy = (sx < sy ? sx : sy) * .4;
		cairo_pattern_t *p = cairo_pattern_create_for_surface(thumb);
		if (m != 4) cairo_translate(c, (W - iw * sx) / 2, (H - ih * sy) / 2);
		else cairo_pattern_set_extend(p, CAIRO_EXTEND_REPEAT);
		cairo_scale(c, sx, sy);
		cairo_set_source(c, p);
		if (m == 4) cairo_paint(c);
		else { cairo_rectangle(c, 0, 0, iw, ih); cairo_fill(c); }
		cairo_pattern_destroy(p);
	}
	cairo_restore(c);
}
static void thumb_load(void) {
	if (thumb) cairo_surface_destroy(thumb);
	thumb = NULL;
	GdkPixbuf *p = wall ? gdk_pixbuf_new_from_file_at_size(wall, 400, 400, NULL) : NULL;
	if (!p) return;
	int w = gdk_pixbuf_get_width(p), h = gdk_pixbuf_get_height(p), n = gdk_pixbuf_get_n_channels(p), rs = gdk_pixbuf_get_rowstride(p);
	const guchar *px = gdk_pixbuf_read_pixels(p);
	thumb = cairo_image_surface_create(CAIRO_FORMAT_RGB24, w, h);
	unsigned char *o = cairo_image_surface_get_data(thumb);
	int st = cairo_image_surface_get_stride(thumb);
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) { const guchar *q = px + y * rs + x * n; ((uint32_t *)(o + y * st))[x] = q[0] << 16 | q[1] << 8 | q[2]; }
	cairo_surface_mark_dirty(thumb);
	g_object_unref(p);
}
static void wall_fill(void) {
	char *v[260];
	int s = 0;
	v[0] = _("(None)", "(Nenhum)");
	for (int i = 0; i < nw; i++) { v[i + 1] = strrchr(walls[i], '/') + 1; if (wall && !strcmp(wall, walls[i])) s = i + 1; }
	dlg_items(dd, F_WALL, v, nw + 1);
	dlg_select(dd, F_WALL, s);
	dlg_enable(dd, F_MODE, wall != NULL);
	thumb_load();
	ui_dirty(dd->w);
}
static void picked(const char *path, void *d) {
	if (!dd) return;
	setstr(&wall, path);
	bool have = false;
	for (int i = 0; i < nw; i++) have |= !strcmp(walls[i], path);
	if (!have && nw < 256) walls[nw++] = strdup(path);
	wall_fill();
	for (int i = 0; i < dd->n; i++) if (dd->c[i].id == ID_OK && dd->c[i].t == CT_BUTTON) dd->focus = i; // escolhido: Enter confirma, em vez de procurar de novo
}
static void pat_fill(int sel) {
	char *v[NP + 2];
	int n = 0;
	v[n++] = _("(None)", "(Nenhum)");
	for (int i = 0; i < NP; i++) v[n++] = (char *)_(pats[i].en, pats[i].pt);
	if (has_own) v[n++] = _("My pattern", "Meu padrão");
	dlg_items(dd, F_PAT, v, n);
	dlg_select(dd, F_PAT, sel);
}

// ---- editor de padrao
static unsigned char ed[8];
static bool paint;
static void grid_draw(struct dlg *d, struct ctl *k, cairo_t *c) {
	d_rect(c, COL(WINDOWTEXT), 0, 0, k->w, k->h);
	for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) d_rect(c, ed[y] >> (7 - x) & 1 ? COL(WINDOWTEXT) : COL(DESKTOP), 1 + x * 16, 1 + y * 16, 15, 15);
}
static void samp_draw(struct dlg *d, struct ctl *k, cairo_t *c) {
	d_rect(c, COL(DESKTOP), 0, 0, k->w, k->h);
	for (int y = 0; y < k->h; y++) for (int x = 0; x < k->w; x++) if (ed[y & 7] >> (7 - (x & 7)) & 1) d_rect(c, COL(WINDOWTEXT), x, y, 1, 1);
	d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h);
}
static void grid_mouse(struct dlg *d, struct ctl *k, double x, double y, int ev) {
	int cx = (int)(x / 16), cy = (int)(y / 16);
	if (ev < 0 || x < 0 || y < 0 || cx > 7 || cy > 7) return;
	int bit = 1 << (7 - cx);
	if (ev == 1) paint = !(ed[cy] & bit);
	ed[cy] = paint ? ed[cy] | bit : ed[cy] & ~bit;
	ui_dirty(d->w);
}
static void ed_cb(struct dlg *d, int id) {
	if (id == E_CLEAR) { memset(ed, 0, 8); ui_dirty(d->w); }
	if (id == ID_OK) { memcpy(own, ed, 8); memcpy(pat, ed, 8); has_own = true; pat_fill(NP + 1); ui_dirty(dd->w); }
	if (id == ID_OK || id == ID_CANCEL) dlg_close(d);
}
static void edit(void) {
	memcpy(ed, pat, 8);
	struct dlg *d = dlg_open(dd->w, _("Edit Pattern", "Editar Padrão"), 340, 160, ed_cb, NULL);
	struct ctl *k = dlg_add(d, CT_CUSTOM, E_GRID, 14, 14, 129, 129, "");
	k->draw = grid_draw; k->mouse = grid_mouse;
	dlg_add(d, CT_CUSTOM, -1, 160, 14, 64, 129, "")->draw = samp_draw;
	dlg_okcancel(d, 240, 14);
	dlg_add(d, CT_BUTTON, E_CLEAR, 240, 86, 86, 26, _("C&lear", "&Limpar"));
}

static bool closing;
static void finish(void) {
	wm_do("reload");
	if (closing) { struct dlg *d = dd; dd = NULL; saver_closed(); dlg_close(d); }
}
static void converted(struct dlg *d, int st, char *out, char *err, void *to) {
	if (st) failed(d->w, _("Wallpaper", "Papel de Parede"), err);
	else { set_wm("", "wallpaper", to); set_wm("", "wallpaper-source", wall); finish(); }
	free(to);
}
static void apply(void) {
	char b[64];
	saver_save();
	snprintf(b, sizeof b, "%d %d %d %d %d %d %d %d", pat[0], pat[1], pat[2], pat[3], pat[4], pat[5], pat[6], pat[7]);
	set_wm("", "pattern", any(pat) ? b : NULL);
	if (has_own) { snprintf(b, sizeof b, "%d %d %d %d %d %d %d %d", own[0], own[1], own[2], own[3], own[4], own[5], own[6], own[7]); ini_set("schemes.ini", "pattern", "own", b); }
	set_wm("", "wallpaper-mode", modes[dlg_get(dd, F_MODE)->sel]);
	if (dlg_get(dd, F_ANIM)->sel != anim0) set_wm("", "animation", anims[anim0 = dlg_get(dd, F_ANIM)->sel]);
	const char *e = wall ? strrchr(wall, '.') : NULL;
	if (!wall || (e && !strcasecmp(e, ".png"))) { set_wm("", "wallpaper", wall); set_wm("", "wallpaper-source", NULL); finish(); return; }
	char *old = ini_get("wm.ini", "", "wallpaper-source");
	if (old && !strcmp(old, wall)) { free(old); finish(); return; } // so mudou o modo
	free(old);
	char *n = fmt("wallpaper-%08x.png", g_str_hash(wall)), *to = cache(n), *me = g_file_read_link("/proc/self/exe", NULL), *rm = fmt("%s/w31/wallpaper-*.png", g_get_user_cache_dir());
	char *sh = fmt("rm -f %s; exec \"$0\" --convert \"$1\" \"$2\"", rm); // so guarda a copia da imagem em uso
	const char *const a[] = { "sh", "-c", sh, me, wall, to, NULL };
	cmd_run(dd, a, NULL, converted, to);
	free(n); g_free(me); free(rm); free(sh);
}
static void cb(struct dlg *d, int id) {
	int s;
	if (saver_cb(id)) { ui_dirty(d->w); return; }
	if (id == F_PAT || id == F_WALL || id == F_MODE || id == F_EDIT || id == F_BROWSE) saver_preview(false); // a miniatura volta a ser a da mesa
	switch (id) {
	case F_PAT:
		s = dlg_get(d, F_PAT)->sel;
		if (!s) memset(pat, 0, 8); else memcpy(pat, s <= NP ? pats[s - 1].b : own, 8);
		break;
	case F_EDIT: edit(); break;
	case F_WALL: s = dlg_get(d, F_WALL)->sel; setstr(&wall, s ? walls[s - 1] : NULL); dlg_enable(d, F_MODE, wall != NULL); thumb_load(); break;
	case F_BROWSE: file_open(d->w, _("Browse", "Procurar"), wall ? wall : g_get_user_special_dir(G_USER_DIRECTORY_PICTURES), _("Pictures", "Imagens"), "*.png;*.jpg;*.jpeg;*.webp;*.svg;*.jxl;*.avif;*.bmp;*.heic", picked, NULL); break;
	case F_COLOR: color_open(d->w); break;
	case F_LOCKS: spawn("w31-lock"); break;
	case F_APPLY: closing = false; apply(); break;
	case ID_OK: closing = true; apply(); return;
	case ID_CANCEL: dd = NULL; saver_closed(); dlg_close(d); return;
	}
	ui_dirty(d->w);
}
static bool nums(const char *s, unsigned char *b) {
	int v[8];
	if (!s || sscanf(s, "%d %d %d %d %d %d %d %d", v, v + 1, v + 2, v + 3, v + 4, v + 5, v + 6, v + 7) != 8) return false;
	for (int i = 0; i < 8; i++) b[i] = v[i];
	return true;
}
void desktop_open(struct uiwin *p) {
	if (dd) return;
	struct dlg *d = dd = dlg_open(p, _("Desktop", "Área de Trabalho"), 480, 462, cb, NULL);
	char *o = ini_get("schemes.ini", "pattern", "own"), *c = ini_get("wm.ini", "", "pattern"), *m = get_str("wm.ini", "", "wallpaper-mode", "tile"), *w = ini_get("wm.ini", "", "wallpaper-source");
	int s = 0;
	has_own = nums(o, own);
	memset(pat, 0, 8);
	if (nums(c, pat) && any(pat)) {
		for (int i = 0; i < NP; i++) if (!memcmp(pat, pats[i].b, 8)) s = i + 1;
		if (!s) { memcpy(own, pat, 8); has_own = true; s = NP + 1; }
	}
	if (!w) w = ini_get("wm.ini", "", "wallpaper");
	setstr(&wall, w && *w ? w : NULL);
	while (nw) free(walls[--nw]);
	scan("/usr/share/backgrounds", 3);
	scan(g_get_user_special_dir(G_USER_DIRECTORY_PICTURES), 0);
	if (nw) qsort(walls, nw, sizeof *walls, by_name);
	struct ctl *k = dlg_add(d, CT_CUSTOM, F_SHOW, 90, 12, 190, 126, "");
	k->draw = show;
	dlg_add(d, CT_GROUP, -1, 12, 146, 346, 62, _("&Pattern", "&Padrão"));
	dlg_add(d, CT_COMBO, F_PAT, 24, 170, 214, 22, "");
	dlg_add(d, CT_BUTTON, F_EDIT, 250, 168, 96, 26, _("&Edit...", "&Editar..."));
	dlg_add(d, CT_GROUP, -1, 12, 216, 346, 116, _("&Wallpaper", "Papel de Pa&rede"));
	dlg_add(d, CT_COMBO, F_WALL, 24, 240, 214, 22, "");
	dlg_add(d, CT_BUTTON, F_BROWSE, 250, 238, 96, 26, _("&Browse...", "Proc&urar..."));
	dlg_add(d, CT_LABEL, -1, 24, 278, 80, 22, _("&Show as:", "&Mostrar:"));
	dlg_add(d, CT_COMBO, F_MODE, 108, 278, 238, 22, "");
	char *mv[] = { _("Fill the screen", "Encher a tela"), _("Whole picture", "A imagem inteira"), _("Stretched", "Esticada"), _("Centered", "No centro"), _("Side by side", "Lado a lado") };
	dlg_items(d, F_MODE, mv, 5);
	for (int i = 0; i < 5; i++) if (!strcmp(m, modes[i])) dlg_select(d, F_MODE, i);
	if (!wall) dlg_select(d, F_MODE, 0);
	saver_ui(d, 336);
	dlg_okcancel(d, 376, 14);
	dlg_add(d, CT_BUTTON, F_APPLY, 376, 78, 90, 26, _("&Apply", "&Aplicar"));
	dlg_add(d, CT_BUTTON, F_COLOR, 376, 122, 90, 26, _("Co&lors...", "&Cores..."));
	dlg_add(d, CT_LABEL, -1, 376, 220, 90, 16, _("A&nimations:", "A&nimações:"));
	dlg_add(d, CT_COMBO, F_ANIM, 376, 240, 90, 22, "");
	char *av[] = { _("None", "Nenhuma"), _("Fast", "Rápidas"), _("Normal", "Normais"), _("Slow", "Lentas") }, *an = get_str("wm.ini", "", "animation", "normal");
	dlg_items(d, F_ANIM, av, 4);
	dlg_select(d, F_ANIM, 2);
	for (int i = 0; i < 4; i++) if (!strcmp(an, anims[i])) dlg_select(d, F_ANIM, i);
	anim0 = dlg_get(d, F_ANIM)->sel; // no arquivo tambem vale um numero (ms): so muda se mexerem aqui
	free(an);
	pat_fill(s);
	if (w && *w) picked(w, NULL);
	else wall_fill();
	free(o); free(c); free(m); free(w);
}
