// Mouse: botoes, velocidade, touchpad; e o ponteiro (cores e tamanho), que vira um tema Xcursor proprio.
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
#include "control.h"

// ---- ponteiros em pixels: X contorno, o preenchimento, . vazio
struct shape { const char *names; int hx, hy; const char *const *px; int w, h; }; // names: o primeiro e' o arquivo; os outros, apelidos
static const char *const arrow[] = {
	"X...........", "XX..........", "XoX.........", "XooX........", "XoooX.......", "XooooX......", "XoooooX.....", "XooooooX....", "XoooooooX...",
	"XooooooooX..", "XoooooXXXXX.", "XooXooX.....", "XoX.XooX....", "XX..XooX....", "X....XooX...", ".....XooX...", "......XX....", NULL };
static const char *const ibeam[] = { "XXX.XXX", "XooXooX", "XXXoXXX", "..XoX..", "..XoX..", "..XoX..", "..XoX..", "..XoX..", "..XoX..", "..XoX..", "..XoX..", "..XoX..", "XXXoXXX", "XooXooX", "XXX.XXX", NULL };
static const char *const glass[] = { "XXXXXXXXXXXXX", "XoooooooooooX", "XXXXXXXXXXXXX", ".XoooooooooX.", ".XoooooooooX.", ".XoXoXoXoXoX.", "..XoXoXoXoX..", "...XoXoXoX...", "....XoXoX....", ".....XXX.....", "....XoXoX....",
	"...XooXooX...", "..XoooooooX..", ".XooooXooooX.", ".XoooXoXoooX.", ".XoXoXoXoXoX.", "XXXXXXXXXXXXX", "XoooooooooooX", "XXXXXXXXXXXXX", NULL };
static const char *const hand[] = { ".....XX.........", "....XooX........", "....XooX........", "....XooX........", "....XooXXX......", "....XooXooXXX...", "....XooXooXooXX.", "....XooXooXooXoX", ".XX.XooXooXooXoX", "XooXXoooooooXooX",
	"XoooXooooooooooX", ".XooXooooooooooX", "..XoXooooooooooX", "...XoooooooooooX", "...XooooooooooX.", "....XoooooooooX.", ".....XooooooooX.", ".....XXXXXXXXXX.", NULL };
static const char *const cross[] = { ".......X.......", ".......X.......", ".......X.......", ".......X.......", ".......X.......", ".......X.......", "...............", "XXXXXX...XXXXXX", "...............", ".......X.......", ".......X.......", ".......X.......", ".......X.......", ".......X.......", ".......X.......", NULL };
static const char *const move4[] = { "..........X..........", ".........XoX.........", "........XoooX........", ".......XoooooX.......", ".......XXXoXXX.......", ".........XoX.........", ".........XoX.........", "...XX....XoX....XX...", "..XoX....XoX....XoX..", ".XooXXXXXXoXXXXXXooX.",
	"XoooooooooooooooooooX", ".XooXXXXXXoXXXXXXooX.", "..XoX....XoX....XoX..", "...XX....XoX....XX...", ".........XoX.........", ".........XoX.........", ".......XXXoXXX.......", ".......XoooooX.......", "........XoooX........", ".........XoX.........", "..........X..........", NULL };
static const char *const sizev[] = { "....X....", "...XoX...", "..XoooX..", ".XoooooX.", "XXXXoXXXX", "...XoX...", "...XoX...", "...XoX...", "...XoX...", "...XoX...", "...XoX...", "...XoX...", "...XoX...", "...XoX...", "...XoX...", "XXXXoXXXX", ".XoooooX.", "..XoooX..", "...XoX...", "....X....", NULL };
static const char *const sized[] = { "XXXXXXXX.......", "XoooooX........", "XooooX.........", "XoooX..........", "XooooX.........", "XoXoooX........", "XX.XoooX.......", "X...XoooX...X..", ".....XoooX.XX..", "......XoooXoX..", ".......XooooX..", "........XoooX..", ".......XooooX..", "......XoooooX..", ".....XXXXXXXX..", NULL };
static const char *const nogo[] = { "....XXXXXXX....", "..XXoooooooXX..", ".XoooXXXXXoooX.", ".XooooX...XooX.", "XooXoooX...XooX", "XooXXoooX..XooX", "XoX..XoooX..XoX", "XoX...XoooX.XoX", "XoX....XoooXXoX", "XooX....XoooooX", "XooX.....XooooX", ".XooX....XoooX.", ".XoooXXXXXoooX.", "..XXoooooooXX..", "....XXXXXXX....", NULL };
static const char *const helpq[] = { "X..........XXXXX..", "XX........XoooooX.", "XoX......XooXXXooX", "XooX.....XooX.XooX", "XoooX.....XX..XooX", "XooooX.......XooX.", "XoooooX.....XooX..", "XooooooX....XooX..", "XoooooooX...XXXX..", "XooooooooX..XooX..", "XoooooXXXXX.XooX..", "XooXooX......XX...", "XoX.XooX..........", "XX..XooX..........", "X....XooX.........", ".....XooX.........", "......XX..........", NULL };
static const char *const grab[] = { "...XX.XX.XX....", "..XooXooXooXX..", "..XooXooXooXoX.", "...XooooooooXoX", "..XXoooooooooooX", ".XooooooooooooX", ".XoooooooooooX.", "..XooooooooooX.", "...XooooooooX..", "....XoooooooX..", "....XXXXXXXXX..", NULL };
static const char *const plusa[] = { "X...............", "XX..............", "XoX.............", "XooX............", "XoooX...........", "XooooX..........", "XoooooX.........", "XooooooX........", "XoooooooX.......", "XooooooooX......", "XoooooXXXXX.....", "XooXooX..XXXXXXX", "XoX.XooX.XoooooX", "XX..XooX.XooXooX", "X....XooXXoXXXoX", ".....XooXXooXooX", "......XX.XoooooX", ".........XXXXXXX", NULL };
static const char *const zoomg[] = { "...XXXXX......", ".XXoooooXX....", ".XooXXXooX....", "XooX.X.XooX...", "XoX..X..XoX...", "XoXXXXXXXoX...", "XoX..X..XoX...", "XooX.X.XooX...", ".XooXXXooX....", ".XXoooooooX...", "...XXXXXoooX..", "........XoooX.", ".........XooX.", "..........XX..", NULL };

static const struct shape shapes[] = {
	{ "default left_ptr arrow top_left_arrow", 0, 0, arrow },
	{ "text xterm ibeam vertical-text", 3, 7, ibeam },
	{ "wait watch", 6, 9, glass },
	{ "progress left_ptr_watch half-busy", 0, 0, NULL }, // seta com ampulheta: montado abaixo
	{ "pointer hand2 hand1 pointing_hand", 5, 0, hand },
	{ "crosshair cross cell tcross", 7, 7, cross },
	{ "move fleur all-scroll size_all", 10, 10, move4 },
	{ "ns-resize n-resize s-resize row-resize sb_v_double_arrow v_double_arrow top_side bottom_side size_ver split_v", 4, 9, sizev },
	{ "ew-resize e-resize w-resize col-resize sb_h_double_arrow h_double_arrow left_side right_side size_hor split_h", 9, 4, NULL },
	{ "nwse-resize nw-resize se-resize top_left_corner bottom_right_corner size_fdiag", 6, 7, sized },
	{ "nesw-resize ne-resize sw-resize top_right_corner bottom_left_corner size_bdiag", 7, 7, NULL },
	{ "not-allowed no-drop crossed_circle forbidden circle", 7, 7, nogo },
	{ "help question_arrow whats_this left_ptr_help context-menu", 0, 0, helpq },
	{ "grabbing grab openhand closedhand dnd-move dnd-none", 7, 5, grab },
	{ "copy dnd-copy alias dnd-link", 0, 0, plusa },
	{ "zoom-in zoom-out", 5, 5, zoomg },
};
enum { NSH = sizeof shapes / sizeof *shapes, CV = 32 };

static void stamp(char m[CV][CV], const char *const *p, int ox, int oy) {
	for (int y = 0; p[y] && y + oy < CV; y++) for (int x = 0; p[y][x] && x + ox < CV; x++) if (p[y][x] != '.') m[y + oy][x + ox] = p[y][x];
}
static void shape_get(int i, char m[CV][CV]) {
	char t[CV][CV];
	memset(m, '.', CV * CV);
	if (i == 3) { // seta + ampulheta reduzida
		static const char *const small[] = { "XXXXXXX", "XoooooX", ".XoXoX.", "..XoX..", "...X...", "..XoX..", ".XoXoX.", "XoXoXoX", "XXXXXXX", NULL };
		stamp(m, arrow, 0, 0);
		stamp(m, small, 12, 2);
	} else if (i == 8) { // deitado
		memset(t, '.', sizeof t);
		stamp(t, sizev, 0, 0);
		for (int y = 0; y < CV; y++) for (int x = 0; x < CV; x++) m[x][y] = t[y][x];
	} else if (i == 10) { // espelhado
		memset(t, '.', sizeof t);
		stamp(t, sized, 0, 0);
		for (int y = 0; y < 15; y++) for (int x = 0; x < 15; x++) m[y][14 - x] = t[y][x];
	} else stamp(m, shapes[i].px, 0, 0);
}
static void put32(FILE *f, uint32_t v) { unsigned char b[4] = { v, v >> 8, v >> 16, v >> 24 }; fwrite(b, 1, 4, f); }
static bool cursor_write(const char *path, int i, uint32_t fill, uint32_t line) { // formato Xcursor, 4 tamanhos
	char m[CV][CV];
	shape_get(i, m);
	FILE *f = fopen(path, "we");
	if (!f) return false;
	put32(f, 0x72756358); put32(f, 16); put32(f, 0x10000); put32(f, 4);
	uint32_t pos = 16 + 4 * 12;
	for (int z = 1; z <= 4; z++) { put32(f, 0xFFFD0002); put32(f, 24 * z); put32(f, pos); pos += 36 + 4 * CV * CV * z * z; }
	for (int z = 1; z <= 4; z++) {
		put32(f, 36); put32(f, 0xFFFD0002); put32(f, 24 * z); put32(f, 1);
		put32(f, CV * z); put32(f, CV * z); put32(f, shapes[i].hx * z); put32(f, shapes[i].hy * z); put32(f, 0);
		for (int y = 0; y < CV * z; y++) for (int x = 0; x < CV * z; x++) { char p = m[y / z][x / z]; put32(f, p == '.' ? 0 : 0xFF000000 | (p == 'X' ? line : fill)); }
	}
	return fclose(f) == 0;
}
#define THEME "w31-pointer"
static bool theme_write(uint32_t fill, uint32_t line) {
	char *data = getenv("XDG_DATA_HOME") && *getenv("XDG_DATA_HOME") ? strdup(getenv("XDG_DATA_HOME")) : fmt("%s/.local/share", getenv("HOME") ?: "");
	char *dir = fmt("%s/icons/" THEME "/cursors", data), *idx = fmt("%s/icons/" THEME "/index.theme", data);
	bool ok = g_mkdir_with_parents(dir, 0755) == 0;
	FILE *f = ok ? fopen(idx, "we") : NULL;
	if (f) { fprintf(f, "[Icon Theme]\nName=W31 Pointer\nComment=Gerado pelo Painel de Controle\nInherits=Adwaita\n"); fclose(f); }
	for (int i = 0; i < NSH && ok; i++) {
		char *names = strdup(shapes[i].names), *sv, *first = strtok_r(names, " ", &sv), *n, *path = fmt("%s/%s", dir, first), *tmp = fmt("%s/.novo", dir);
		ok = cursor_write(tmp, i, fill, line) && rename(tmp, path) == 0;
		while ((n = strtok_r(NULL, " ", &sv))) { char *l = fmt("%s/%s", dir, n); unlink(l); if (symlink(first, l) < 0) ok = false; free(l); }
		free(names); free(path); free(tmp);
	}
	free(data); free(dir); free(idx);
	return ok && f;
}

// ---- dialogo do ponteiro

enum { F_THEME = 10, F_FILL, F_LINE, F_PFILL, F_PLINE, F_SIZE, F_SHOW, F_APPLY, F_PRESET };
static struct dlg *pd;
static uint32_t pfill, pline;
static char *themes[128];
static int nth;
static const struct { const char *en, *pt; uint32_t fill, line; } presets[] = {
	{ "White", "Branco", 0xFFFFFF, 0x000000 }, { "Black", "Preto", 0x000000, 0xFFFFFF }, { "Red", "Vermelho", 0xFF0000, 0xFFFFFF }, { "Yellow", "Amarelo", 0xFFFF00, 0x000000 },
	{ "Green", "Verde", 0x00FF00, 0x000000 }, { "Cyan", "Ciano", 0x00FFFF, 0x000000 }, { "Title bar colors", "Cores da barra de título", 1, 1 } };
static void theme_add(const char *n) { for (int i = 0; i < nth; i++) if (!strcmp(themes[i], n)) return; if (nth < 128) themes[nth++] = strdup(n); }
static void themes_scan(void) {
	char *own = fmt("%s/.local/share/icons", getenv("HOME") ?: ""), *old = fmt("%s/.icons", getenv("HOME") ?: "");
	const char *dirs[] = { own, old, "/usr/share/icons" };
	while (nth) free(themes[--nth]);
	for (int k = 0; k < 3; k++) {
		DIR *d = opendir(dirs[k]);
		struct dirent *e;
		while (d && (e = readdir(d))) {
			char *p = fmt("%s/%s/cursors", dirs[k], e->d_name);
			struct stat s;
			if (*e->d_name != '.' && strcmp(e->d_name, THEME) && stat(p, &s) == 0 && S_ISDIR(s.st_mode)) theme_add(e->d_name);
			free(p);
		}
		if (d) closedir(d);
	}
	free(own); free(old);
}
static void sw_draw(struct dlg *d, struct ctl *k, cairo_t *c) { d_rect(c, k->id == F_PFILL ? pfill : pline, 0, 0, k->w, k->h); d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h); }
static void show_draw(struct dlg *d, struct ctl *k, cairo_t *c) {
	static const int which[] = { 0, 4, 1, 2, 6, 9 };
	int z = dlg_get(d, F_SIZE)->sel + 1;
	bool own = dlg_get(d, F_THEME)->sel == 0;
	d_rect(c, COL(DESKTOP), 0, 0, k->w / 2, k->h);
	d_rect(c, COL(WINDOW), k->w / 2, 0, k->w / 2, k->h);
	d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h);
	if (!own) { d_rgb(c, COL(WINDOWTEXT)); d_text(c, _("(drawn by the theme)", "(desenhado pelo tema)"), FT_BOLD | FT_SMALL, k->w / 2 + 4, 0, k->w / 2 - 8, k->h, AL_CENTER); return; }
	cairo_rectangle(c, 1, 1, k->w - 2, k->h - 2);
	cairo_clip(c);
	for (int i = 0; i < 6; i++) {
		char m[CV][CV];
		shape_get(which[i], m);
		int ox = 14 + i * k->w / 6, oy = 12;
		for (int y = 0; y < CV; y++) for (int x = 0; x < CV; x++) if (m[y][x] != '.') d_rect(c, m[y][x] == 'X' ? pline : pfill, ox + x * z, oy + y * z, z, z);
	}
}
static void color_got(uint32_t c, void *which) { if (!pd) return; if (which) pline = c; else pfill = c; ui_dirty(pd->w); }
static void sw_mouse(struct dlg *d, struct ctl *k, double x, double y, int ev) { if (ev == 1) pick_color(d->w, k->id == F_PFILL ? pfill : pline, color_got, k->id == F_PFILL ? NULL : (void *)1); }
static void p_enable(void) {
	bool own = dlg_get(pd, F_THEME)->sel == 0;
	static const int ids[] = { F_FILL, F_LINE, F_PFILL, F_PLINE, F_PRESET };
	for (int i = 0; i < 5; i++) dlg_enable(pd, ids[i], own);
}
static bool p_apply(void) {
	struct ctl *t = dlg_get(pd, F_THEME);
	int size = 24 * (dlg_get(pd, F_SIZE)->sel + 1);
	if (t->sel == 0) {
		if (!theme_write(pfill, pline)) { failed(pd->w, _("Pointer", "Ponteiro"), _("Could not write the pointer theme in ~/.local/share/icons.", "Não consegui gravar o tema do ponteiro em ~/.local/share/icons.")); return false; }
		char v[8];
		snprintf(v, sizeof v, "%06X", pfill); ini_set("pointer.ini", "", "fill", v);
		snprintf(v, sizeof v, "%06X", pline); ini_set("pointer.ini", "", "outline", v);
		set_wm("input", "cursor-theme", "default"); // o tema e' o mesmo com outras cores: passar por outro nome faz o river reler
		wm_do("reload");
	}
	set_wm("input", "cursor-theme", t->sel == 0 ? THEME : t->sel == 1 ? NULL : themes[t->sel - 2]);
	set_wmi("input", "cursor-size", size);
	wm_do("reload");
	return true;
}
static void p_cb(struct dlg *d, int id) {
	if (id == F_THEME) p_enable();
	else if (id == F_PRESET) {
		int i = dlg_get(d, F_PRESET)->sel;
		pfill = presets[i].fill; pline = presets[i].line;
		if (pfill == 1) { pfill = COL(TITLE); pline = COL(TITLETEXT); }
	} else if (id == F_APPLY) p_apply();
	else if (id == ID_CANCEL || (id == ID_OK && p_apply())) { pd = NULL; dlg_close(d); return; }
	ui_dirty(d->w);
}
void pointer_open(struct uiwin *p) {
	if (pd) return;
	struct dlg *d = pd = dlg_open(p, _("Mouse Pointer", "Ponteiro do Mouse"), 460, 300, p_cb, NULL);
	struct ctl *c;
	char *cur = get_str("wm.ini", "input", "cursor-theme", NULL), *f = get_str("pointer.ini", "", "fill", "FFFFFF"), *l = get_str("pointer.ini", "", "outline", "000000"), *v[130];
	pfill = strtoul(f, NULL, 16); pline = strtoul(l, NULL, 16);
	free(f); free(l);
	themes_scan();
	int n = 0, sel = cur ? 0 : 1;
	v[n++] = _("W31 (choose the colors)", "W31 (escolha as cores)");
	v[n++] = _("From GNOME", "O do GNOME");
	for (int i = 0; i < nth; i++) { if (cur && !strcmp(cur, themes[i])) sel = n; v[n++] = themes[i]; }
	free(cur);
	dlg_add(d, CT_LABEL, -1, 14, 14, 90, 22, _("&Theme:", "&Tema:"));
	dlg_add(d, CT_COMBO, F_THEME, 104, 14, 236, 22, "");
	dlg_items(d, F_THEME, v, n);
	dlg_select(d, F_THEME, sel);
	dlg_add(d, CT_LABEL, -1, 14, 46, 90, 22, _("&Size:", "Ta&manho:"));
	dlg_add(d, CT_COMBO, F_SIZE, 104, 46, 236, 22, "");
	char *sz[] = { _("Small (24)", "Pequeno (24)"), _("Medium (48)", "Médio (48)"), _("Large (72)", "Grande (72)"), _("Extra large (96)", "Enorme (96)") };
	dlg_items(d, F_SIZE, sz, 4);
	int s = get_int("wm.ini", "input", "cursor-size", atoi(getenv("XCURSOR_SIZE") ?: "24")) / 24 - 1;
	dlg_select(d, F_SIZE, s < 0 ? 0 : s > 3 ? 3 : s);
	dlg_add(d, CT_LABEL, F_PRESET, 14, 80, 90, 22, _("&Colors:", "&Cores:"));
	dlg_add(d, CT_COMBO, F_PRESET, 104, 80, 236, 22, "");
	char *pn[8];
	for (int i = 0; i < 7; i++) pn[i] = (char *)_(presets[i].en, presets[i].pt);
	dlg_items(d, F_PRESET, pn, 7);
	for (int i = 0; i < 6; i++) if (presets[i].fill == pfill && presets[i].line == pline) dlg_select(d, F_PRESET, i);
	dlg_add(d, CT_LABEL, F_FILL, 104, 112, 62, 22, _("&Inside:", "&Dentro:"));
	c = dlg_add(d, CT_CUSTOM, F_PFILL, 168, 112, 46, 22, ""); c->draw = sw_draw; c->mouse = sw_mouse;
	dlg_add(d, CT_LABEL, F_LINE, 230, 112, 62, 22, _("&Outline:", "Conto&rno:"));
	c = dlg_add(d, CT_CUSTOM, F_PLINE, 294, 112, 46, 22, ""); c->draw = sw_draw; c->mouse = sw_mouse;
	c = dlg_add(d, CT_CUSTOM, F_SHOW, 14, 148, 432, 136, ""); c->draw = show_draw;
	dlg_okcancel(d, 360, 14);
	dlg_add(d, CT_BUTTON, F_APPLY, 360, 78, 84, 26, _("&Apply", "&Aplicar"));
	p_enable();
}

// ---- touchpad

enum { T_TAP = 10, T_DRAG, T_NAT, T_DWT, T_SPEED, T_SCROLL, T_CLICK, T_OFF, T_SWIPE };
static void t_cb(struct dlg *d, int id) {
	if (id == ID_OK) {
		static const char *const sc[] = { NULL, "two-finger", "edge" }, *const cl[] = { NULL, "areas", "fingers" };
		char v[16];
		set_wmi("input", "touchpad-tap", dlg_get(d, T_TAP)->on);
		set_wmi("input", "touchpad-tap-drag", dlg_get(d, T_DRAG)->on);
		set_wmi("input", "touchpad-natural-scroll", dlg_get(d, T_NAT)->on);
		set_wmi("input", "touchpad-disable-while-typing", dlg_get(d, T_DWT)->on);
		set_wmi("input", "touchpad-gestures", dlg_get(d, T_SWIPE)->on);
		set_wmi("input", "touchpad-off", !dlg_get(d, T_OFF)->on);
		snprintf(v, sizeof v, "%.2f", dlg_get(d, T_SPEED)->val / 100.);
		set_wm("input", "touchpad-speed", v);
		set_wm("input", "touchpad-scroll", sc[dlg_get(d, T_SCROLL)->sel]);
		set_wm("input", "touchpad-click", cl[dlg_get(d, T_CLICK)->sel]);
		wm_do("reload");
	}
	if (id == ID_OK || id == ID_CANCEL) dlg_close(d);
}
static bool onoff(const char *key, int dflt) { // wm.ini, ou o que a sessao herdou do GNOME (W31_INPUT)
	char *v = ini_get("wm.ini", "input", key);
	if (!v) {
		char *k = fmt("%s=", key), *p = strstr(getenv("W31_INPUT") ?: "", k);
		if (p) v = strndup(p + strlen(k), strcspn(p + strlen(k), ";"));
		free(k);
	}
	bool r = v && *v ? !strcmp(v, "1") || !strcmp(v, "true") : dflt;
	free(v);
	return r;
}
static double speed(const char *key) {
	char *v = ini_get("wm.ini", "input", key), *k = fmt("%s=", key), *p = strstr(getenv("W31_INPUT") ?: "", k);
	double r = v ? atof(v) : p ? atof(p + strlen(k)) : 0;
	free(v); free(k);
	return r;
}
static void touch_open(struct uiwin *p) {
	struct dlg *d = dlg_open(p, "Touchpad", 440, 296, t_cb, NULL);
	struct ctl *c;
	dlg_add(d, CT_CHECK, T_OFF, 14, 12, 300, 19, _("Touchpad &enabled", "Touchpad &ligado"))->on = !onoff("touchpad-off", 0);
	dlg_add(d, CT_CHECK, T_TAP, 14, 36, 300, 19, _("&Tap to click", "&Tocar para clicar"))->on = onoff("touchpad-tap", 1);
	dlg_add(d, CT_CHECK, T_DRAG, 14, 60, 300, 19, _("Tap twice and hold to &drag", "Tocar duas vezes e segurar &arrasta"))->on = onoff("touchpad-tap-drag", 1);
	dlg_add(d, CT_CHECK, T_NAT, 14, 84, 300, 19, _("&Natural scrolling (content follows fingers)", "Rolagem &natural (o conteúdo segue os dedos)"))->on = onoff("touchpad-natural-scroll", 1);
	dlg_add(d, CT_CHECK, T_DWT, 14, 108, 300, 19, _("Disable while t&yping", "Desligar enquanto &digito"))->on = onoff("touchpad-disable-while-typing", 1);
	dlg_add(d, CT_CHECK, T_SWIPE, 14, 132, 410, 19, _("Three fingers: s&wipe to change desktop, up for all", "Três dedos: para os lados troca de desktop, para &cima mostra todos"))->on = onoff("touchpad-gestures", 1);
	dlg_add(d, CT_LABEL, -1, 14, 166, 110, 19, _("&Speed:", "&Velocidade:"));
	c = dlg_add(d, CT_SCROLL, T_SPEED, 130, 166, 200, 19, "");
	c->min = -100; c->val = (int)(speed("touchpad-speed") * 100);
	dlg_add(d, CT_LABEL, -1, 14, 200, 110, 22, _("S&croll with:", "&Rolar com:"));
	dlg_add(d, CT_COMBO, T_SCROLL, 130, 200, 200, 22, "");
	char *sc[] = { _("Automatic", "Automático"), _("Two fingers", "Dois dedos"), _("The right edge", "A borda direita") }, *cl[] = { _("Automatic", "Automático"), _("Areas at the bottom", "Áreas na parte de baixo"), _("Two fingers", "Dois dedos") };
	dlg_items(d, T_SCROLL, sc, 3);
	char *v = get_str("wm.ini", "input", "touchpad-scroll", "");
	dlg_select(d, T_SCROLL, !strcmp(v, "two-finger") ? 1 : !strcmp(v, "edge") ? 2 : 0);
	free(v);
	dlg_add(d, CT_LABEL, -1, 14, 232, 114, 22, _("Ri&ght click with:", "Botão dir&eito com:"));
	dlg_add(d, CT_COMBO, T_CLICK, 130, 232, 200, 22, "");
	dlg_items(d, T_CLICK, cl, 3);
	v = get_str("wm.ini", "input", "touchpad-click", "");
	dlg_select(d, T_CLICK, !strcmp(v, "areas") ? 1 : !strcmp(v, "fingers") ? 2 : 0);
	free(v);
	dlg_okcancel(d, 344, 14);
}

// ---- mouse

enum { M_SPEED = 10, M_DBL, M_TEST, M_SWAP, M_NAT, M_ACCEL, M_MID, M_PTR, M_PAD, M_SHOW };
static bool test_on;
static void test_draw(struct dlg *d, struct ctl *k, cairo_t *c) { // caixa TEST: duplo clique inverte
	d_rect(c, test_on ? COL(WINDOWTEXT) : COL(WINDOW), 0, 0, k->w, k->h);
	d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h);
	d_rgb(c, test_on ? COL(WINDOW) : COL(WINDOWTEXT));
	d_text(c, _("TEST", "TESTE"), FT_BOLD, 0, 0, k->w, k->h, AL_CENTER);
}
static void test_mouse(struct dlg *d, struct ctl *k, double x, double y, int ev) {
	static uint32_t last;
	if (ev != 1) return;
	uint32_t now = now_ms();
	if (now - last < (uint32_t)(1000 - dlg_get(d, M_DBL)->val)) { test_on = !test_on; last = 0; ui_dirty(d->w); } else last = now;
}
static void show2_draw(struct dlg *d, struct ctl *k, cairo_t *c) { // o desenho do mouse, com o botao principal escuro
	bool sw = dlg_get(d, M_SWAP)->on;
	d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h);
	d_rect(c, COL(WINDOWTEXT), sw ? k->w / 2 : 0, 0, k->w / 2, 24);
	d_rect(c, COL(WINDOWTEXT), 0, 24, k->w, 1);
	d_rect(c, COL(WINDOWTEXT), k->w / 2, 0, 1, 24);
	d_rgb(c, sw ? COL(WINDOWTEXT) : COL(WINDOW)); d_text(c, _("L", "E"), FT_BOLD, 0, 0, k->w / 2, 24, AL_CENTER);
	d_rgb(c, sw ? COL(WINDOW) : COL(WINDOWTEXT)); d_text(c, _("R", "D"), FT_BOLD, k->w / 2, 0, k->w / 2, 24, AL_CENTER);
}
static void m_save(struct dlg *d) {
	char v[16];
	snprintf(v, sizeof v, "%.2f", dlg_get(d, M_SPEED)->val / 100.);
	set_wm("input", "mouse-speed", v);
	set_wmi("input", "double-click", 1000 - dlg_get(d, M_DBL)->val);
	set_wmi("input", "mouse-left-handed", dlg_get(d, M_SWAP)->on);
	set_wmi("input", "touchpad-left-handed", dlg_get(d, M_SWAP)->on);
	set_wmi("input", "mouse-natural-scroll", dlg_get(d, M_NAT)->on);
	set_wmi("input", "mouse-middle-emulation", dlg_get(d, M_MID)->on);
	set_wm("input", "mouse-accel", dlg_get(d, M_ACCEL)->on ? "adaptive" : "flat");
	wm_do("reload");
}
static void m_cb(struct dlg *d, int id) {
	if (id == M_PTR) pointer_open(d->w);
	else if (id == M_PAD) touch_open(d->w);
	else if (id == ID_OK || id == ID_CANCEL) { if (id == ID_OK) m_save(d); dlg_close(d); }
}
void mouse_open(struct uiwin *p) {
	struct dlg *d = dlg_open(p, "Mouse", 440, 316, m_cb, NULL);
	struct ctl *c;
	char *a = ini_get("wm.ini", "input", "mouse-accel");
	bool accel = a ? !strcmp(a, "adaptive") : !strstr(getenv("W31_INPUT") ?: "", "mouse-accel=flat");
	free(a);
	dlg_add(d, CT_GROUP, -1, 12, 8, 210, 62, _("&Tracking Speed", "&Velocidade"));
	c = dlg_add(d, CT_SCROLL, M_SPEED, 24, 28, 186, 19, "");
	c->min = -100; c->val = (int)(speed("mouse-speed") * 100);
	dlg_add(d, CT_LABEL, -1, 24, 48, 90, 16, _("Slow", "Lento"));
	dlg_add(d, CT_LABEL, -1, 176, 48, 40, 16, _("Fast", "Rápido"));
	dlg_add(d, CT_GROUP, -1, 12, 78, 210, 62, _("&Double Click Speed", "Velocidade do &Duplo Clique"));
	c = dlg_add(d, CT_SCROLL, M_DBL, 24, 98, 186, 19, "");
	c->min = 200; c->max = 800; c->val = 1000 - get_int("wm.ini", "input", "double-click", 500);
	dlg_add(d, CT_LABEL, -1, 24, 118, 90, 16, _("Slow", "Lento"));
	dlg_add(d, CT_LABEL, -1, 176, 118, 40, 16, _("Fast", "Rápido"));
	c = dlg_add(d, CT_CUSTOM, M_SHOW, 246, 16, 60, 60, ""); c->draw = show2_draw;
	c = dlg_add(d, CT_CUSTOM, M_TEST, 240, 100, 72, 34, ""); c->draw = test_draw; c->mouse = test_mouse;
	dlg_add(d, CT_CHECK, M_SWAP, 14, 152, 400, 19, _("&Swap left/right buttons", "&Trocar os botões esquerdo e direito"))->on = onoff("mouse-left-handed", 0);
	dlg_add(d, CT_CHECK, M_ACCEL, 14, 176, 400, 19, _("Pointer &acceleration", "&Aceleração do ponteiro"))->on = accel;
	dlg_add(d, CT_CHECK, M_NAT, 14, 200, 400, 19, _("&Natural scrolling", "Rolagem &natural"))->on = onoff("mouse-natural-scroll", 0);
	dlg_add(d, CT_CHECK, M_MID, 14, 224, 400, 19, _("Left and right together act as the &middle button", "Esquerdo e direito juntos valem o botão do &meio"))->on = onoff("mouse-middle-emulation", 0);
	dlg_add(d, CT_BUTTON, M_PTR, 14, 262, 200, 28, _("&Pointer Colors and Size...", "&Cores e Tamanho..."));
	dlg_add(d, CT_BUTTON, M_PAD, 226, 262, 120, 28, _("To&uchpad...", "Touch&pad..."));
	dlg_okcancel(d, 344, 14);
	char *devs = cmd_out("cat /proc/bus/input/devices 2>/dev/null");
	dlg_enable(d, M_PAD, g_strstr_len(devs, -1, "ouchpad") || g_strstr_len(devs, -1, "ouchPad") || g_strstr_len(devs, -1, "rackpad"));
	free(devs);
}
