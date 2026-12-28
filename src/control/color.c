// Cores: esquemas, elemento por elemento, como o dialogo Color do 3.1.
#include <ctype.h>
#include <math.h>
#include <unistd.h>
#include "control.h"

// Um esquema: as cores na ordem de enum scol.
struct scheme { char *name; uint32_t c[S_COUNT]; bool own; };
static const struct { const char *en, *pt; uint32_t c[S_COUNT]; } builtin[] = {
	//                 mesa      area      janela    texto     menu      texto     titulo    texto     inativo   texto     borda     inativa   moldura   rolagem   botao     sombra    luz       texto     cinza     realce    texto
	{ "Classic", "Clássico", { 0x008080, 0xFFFFFF, 0xFFFFFF, 0x000000, 0xFFFFFF, 0x000000, 0x000080, 0xFFFFFF, 0xFFFFFF, 0x000000, 0xC0C0C0, 0xFFFFFF, 0x000000, 0xC0C0C0, 0xC0C0C0, 0x808080, 0xFFFFFF, 0x000000, 0x808080, 0x000080, 0xFFFFFF } },
	{ "Office Gray", "Cinza Escritório", { 0x808080, 0xC0C0C0, 0xFFFFFF, 0x000000, 0xC0C0C0, 0x000000, 0x000080, 0xFFFFFF, 0xC0C0C0, 0x808080, 0xC0C0C0, 0xC0C0C0, 0x000000, 0xC0C0C0, 0xC0C0C0, 0x808080, 0xFFFFFF, 0x000000, 0x808080, 0x000080, 0xFFFFFF } },
	{ "Midnight", "Meia-noite", { 0x000020, 0x101018, 0x181820, 0xE0E0E0, 0x202028, 0xE0E0E0, 0x204080, 0xFFFFFF, 0x282830, 0xA0A0A8, 0x404048, 0x282830, 0x000000, 0x303038, 0x404048, 0x202024, 0x606068, 0xF0F0F0, 0x808088, 0x3060B0, 0xFFFFFF } },
	{ "Green Phosphor", "Fósforo Verde", { 0x000000, 0x000800, 0x001000, 0x40FF40, 0x001000, 0x40FF40, 0x006000, 0xC0FFC0, 0x002000, 0x30A030, 0x003000, 0x001800, 0x20A020, 0x002000, 0x003800, 0x001800, 0x209020, 0x60FF60, 0x308030, 0x20A020, 0x000000 } },
	{ "Amber Terminal", "Terminal Âmbar", { 0x000000, 0x080400, 0x100800, 0xFFB000, 0x100800, 0xFFB000, 0x704000, 0xFFE0A0, 0x201000, 0xB07000, 0x302000, 0x181000, 0xA06800, 0x201400, 0x382400, 0x181000, 0x906000, 0xFFC040, 0x806020, 0xC08000, 0x000000 } },
	{ "Deep Sea", "Mar Aberto", { 0x004060, 0xC0E0E8, 0xF0FFFF, 0x002030, 0xE0F0F4, 0x002030, 0x006080, 0xFFFFFF, 0xA0C8D0, 0x205060, 0x80B0C0, 0xA0C8D0, 0x001820, 0x90C0D0, 0xA0C8D8, 0x507890, 0xF0FFFF, 0x001820, 0x708890, 0x0080A0, 0xFFFFFF } },
	{ "Rainforest", "Mata Atlântica", { 0x204020, 0xD8E0C8, 0xF8F8E8, 0x102010, 0xE8ECD8, 0x102010, 0x286028, 0xFFFFE0, 0xB8C8A0, 0x405038, 0x98B080, 0xB8C8A0, 0x081008, 0xB0C098, 0xB8C8A0, 0x708060, 0xF0F8E0, 0x102010, 0x808870, 0x508020, 0xFFFFFF } },
	{ "Coffee", "Cafezinho", { 0x402818, 0xE8DCC8, 0xFFF8E8, 0x201008, 0xF4E8D4, 0x201008, 0x603010, 0xFFF0D0, 0xD0B898, 0x604830, 0xB89870, 0xD0B898, 0x100800, 0xC8B090, 0xD0B898, 0x887050, 0xFFF4E0, 0x201008, 0x908070, 0x884818, 0xFFFFFF } },
	{ "Ipê Yellow", "Ipê-amarelo", { 0x604080, 0xFFF4C0, 0xFFFCE8, 0x201030, 0xFFF8D8, 0x201030, 0xE0A800, 0x201030, 0xF0E0A0, 0x605030, 0xE8D070, 0xF0E0A0, 0x201000, 0xF0DC90, 0xF0D878, 0xA88820, 0xFFFFF0, 0x201000, 0x908050, 0x604080, 0xFFFFFF } },
	{ "Rose", "Rosa", { 0x804060, 0xF8E8EC, 0xFFF8FA, 0x301020, 0xFCECF0, 0x301020, 0xA03860, 0xFFFFFF, 0xE8C0CC, 0x703850, 0xD8A0B0, 0xE8C0CC, 0x200810, 0xE8C8D0, 0xE8C0CC, 0xA07080, 0xFFF4F8, 0x301020, 0xA08890, 0xC04878, 0xFFFFFF } },
	{ "Mustard and Ketchup", "Mostarda e Ketchup", { 0xFFFF00, 0xFFFFFF, 0xFF0000, 0xFFFFFF, 0xFFFFFF, 0x000000, 0x000000, 0xFFFFFF, 0xFF0000, 0xFFFFFF, 0xFF0000, 0xFF0000, 0x000000, 0xFFFF00, 0xC0C0C0, 0x808080, 0xFFFFFF, 0x000000, 0xC0C0C0, 0x000000, 0xFFFFFF } },
	{ "High Contrast", "Alto Contraste", { 0x000000, 0x000000, 0x000000, 0xFFFFFF, 0x000000, 0xFFFFFF, 0xFFFF00, 0x000000, 0x000000, 0xFFFFFF, 0xFFFFFF, 0x808080, 0xFFFFFF, 0x404040, 0x000000, 0x808080, 0xFFFFFF, 0xFFFF00, 0x00FF00, 0xFFFF00, 0x000000 } },
	{ "Monochrome", "Monocromático", { 0x808080, 0xFFFFFF, 0xFFFFFF, 0x000000, 0xFFFFFF, 0x000000, 0x000000, 0xFFFFFF, 0xFFFFFF, 0x000000, 0xFFFFFF, 0xFFFFFF, 0x000000, 0xFFFFFF, 0xFFFFFF, 0x000000, 0xFFFFFF, 0x000000, 0x808080, 0x000000, 0xFFFFFF } },
};
enum { NBUILTIN = sizeof builtin / sizeof *builtin };
static const char *const elem_en[S_COUNT] = { "Desktop", "Application Workspace", "Window Background", "Window Text", "Menu Bar", "Menu Text", "Active Title Bar", "Active Title Bar Text", "Inactive Title Bar", "Inactive Title Bar Text",
	"Active Border", "Inactive Border", "Window Frame", "Scroll Bars", "Button Face", "Button Shadow", "Button Highlight", "Button Text", "Disabled Text", "Highlight", "Highlighted Text" };
static const char *const elem_pt[S_COUNT] = { "Área de Trabalho", "Fundo dos Aplicativos", "Fundo da Janela", "Texto da Janela", "Barra de Menus", "Texto dos Menus", "Título Ativo", "Texto do Título Ativo", "Título Inativo", "Texto do Título Inativo",
	"Borda Ativa", "Borda Inativa", "Moldura da Janela", "Barras de Rolagem", "Face do Botão", "Sombra do Botão", "Realce do Botão", "Texto do Botão", "Texto Desativado", "Seleção", "Texto Selecionado" };
static const uint32_t basic[48] = {
	0xFF8080, 0xFFFF80, 0x80FF80, 0x00FF80, 0x80FFFF, 0x0080FF, 0xFF80C0, 0xFF80FF, 0xFF0000, 0xFFFF00, 0x80FF00, 0x00FF40, 0x00FFFF, 0x0080C0, 0x8080C0, 0xFF00FF,
	0x804040, 0xFF8040, 0x00FF00, 0x008080, 0x004080, 0x8080FF, 0x800040, 0xFF0080, 0x800000, 0xFF8000, 0x008000, 0x008040, 0x0000FF, 0x0000A0, 0x800080, 0x8000FF,
	0x400000, 0x804000, 0x004000, 0x004040, 0x000080, 0x000040, 0x400040, 0x400080, 0x000000, 0x808000, 0x808040, 0x808080, 0x408080, 0xC0C0C0, 0x202020, 0xFFFFFF };

static struct dlg *dl;
static struct scheme *sch;
static int nsch, elem = S_DESKTOP;
static uint32_t col[S_COUNT], custom[16];
static int cus_n;
static bool wide;
enum { F_SCHEME = 10, F_SAVE, F_REMOVE, F_VIEW, F_MORE, F_ELEM, F_BASIC, F_CUSTOM, F_DEFINE, F_POINTER, F_APPLY, F_NAME = 40 };
enum { NARROW = 340, WIDE = 640, H = 418 };

static void sch_add(const char *name, const uint32_t *c, bool own) {
	sch = realloc(sch, (nsch + 1) * sizeof *sch);
	sch[nsch] = (struct scheme){ strdup(name), { 0 }, own };
	memcpy(sch[nsch++].c, c, sizeof col);
}
static void sch_cb(const char *sec, const char *k, const char *v) {
	uint32_t c[S_COUNT];
	const char *p = v;
	int n = 0, used;
	if (!strcmp(sec, "custom")) { int i = atoi(k); if (i >= 0 && i < 16) custom[i] = strtoul(v, NULL, 16) & 0xFFFFFF; return; }
	if (strcmp(sec, "schemes")) return;
	while (n < S_COUNT && sscanf(p, "%x%n", &c[n], &used) == 1) { p += used; n++; }
	if (n == S_COUNT) sch_add(k, c, true);
}
static void sch_load(void) {
	for (int i = 0; i < nsch; i++) free(sch[i].name);
	nsch = 0;
	for (int i = 0; i < NBUILTIN; i++) sch_add(_(builtin[i].en, builtin[i].pt), builtin[i].c, false);
	for (int i = 0; i < 16; i++) custom[i] = 0xFFFFFF;
	char *p = config_path("schemes.ini");
	ini_read(p, sch_cb);
	free(p);
}
static void sch_fill(void) {
	char *v[256];
	int n = 0, s = -1;
	for (int i = 0; i < nsch && n < 256; i++) { if (!memcmp(sch[i].c, col, sizeof col)) s = i; v[n++] = sch[i].name; }
	dlg_items(dl, F_SCHEME, v, n);
	dlg_select(dl, F_SCHEME, s);
	dlg_enable(dl, F_REMOVE, s >= 0 && sch[s].own);
}

static void apply(void) {
	char *p = config_path("colors.ini"), *t = fmt("%s.novo", p), *old = ini_get("wm.ini", "", "desktop");
	FILE *f = fopen(t, "we");
	if (f) {
		fprintf(f, "# Cores do desktop (Painel de Controle)\n[colors]\n");
		for (int i = 0; i < S_COUNT; i++) fprintf(f, "%s = %06X\n", scol_key[i], col[i]);
		if (fclose(f) == 0) rename(t, p);
	}
	free(p); free(t);
	if (old) { free(old); set_wm("", "desktop", NULL); } // o jeito antigo de escolher a cor do fundo ganharia desta
	wm_do("reload");
	spawn("w31-theme >/dev/null");
}

// ---- amostra: um pedaco de tela com todos os elementos; clicar escolhe o elemento
#define PV_W 312
#define PV_H 196
struct spot { int e, x, y, w, h; };
static const struct spot spots[] = { // de cima para baixo
	{ S_BTNTEXT, 232, 128, 30, 12 }, { S_LIGHT, 215, 121, 64, 3 }, { S_SHADOW, 215, 144, 64, 4 }, { S_FACE, 214, 120, 66, 28 },
	{ S_HILITETEXT, 30, 106, 70, 12 }, { S_HILITE, 26, 104, 110, 16 }, { S_WINDOWTEXT, 30, 88, 60, 12 }, { S_SCROLL, 279, 82, 17, 68 }, { S_GRAYTEXT, 110, 66, 60, 14 },
	{ S_MENUTEXT, 30, 66, 70, 14 }, { S_MENU, 22, 64, 274, 18 }, { S_WINDOW, 22, 83, 257, 67 }, { S_TITLETEXT, 100, 47, 110, 14 }, { S_TITLE, 41, 45, 217, 18 }, { S_FRAME, 22, 63, 274, 1 }, { S_FRAME, 22, 82, 274, 1 }, { S_BORDER, 16, 39, 286, 117 },
	{ S_WORKSPACE, 16, 158, 0, 0 },
	{ S_ITITLETEXT, 60, 15, 110, 14 }, { S_ITITLE, 33, 13, 180, 18 }, { S_IBORDER, 8, 7, 230, 60 }, { S_DESKTOP, 0, 0, PV_W, PV_H } };
static void pv_draw(struct dlg *d, struct ctl *k, cairo_t *c) {
	uint32_t real[S_COUNT];
	memcpy(real, g_col, sizeof real);
	memcpy(g_col, col, sizeof real); // desenha com as cores em prova, pelas mesmas funcoes das janelas de verdade
	d_rect(c, COL(DESKTOP), 0, 0, k->w, k->h);
	cairo_save(c);
	cairo_translate(c, 8, 7);
	d_frame(c, 230, 90, _("Inactive Window", "Janela Inativa"), FR_HASMIN | FR_HASMAX, 0);
	cairo_restore(c);
	cairo_save(c);
	cairo_translate(c, 16, 39);
	d_frame(c, 286, 117, _("Active Window", "Janela Ativa"), FR_ACTIVE | FR_HASMIN | FR_HASMAX, 0);
	cairo_restore(c);
	int x = 22, y = 64;
	d_rect(c, COL(MENU), x - 1, y, 274, 18);
	d_rgb(c, COL(MENUTEXT)); d_text(c, _("Normal", "Normal"), FT_BOLD | FT_SMALL, x + 8, y, 80, 18, AL_LEFT);
	d_rgb(c, COL(GRAYTEXT)); d_text(c, _("Disabled", "Desativado"), FT_BOLD | FT_SMALL, x + 88, y, 90, 18, AL_LEFT);
	d_rect(c, COL(FRAME), x - 1, y + 18, 274, 1);
	d_rect(c, COL(WINDOW), x - 1, y + 19, 274, 67);
	d_rgb(c, COL(WINDOWTEXT)); d_text(c, _("Window Text", "Texto da Janela"), FT_BOLD | FT_SMALL, x + 8, y + 22, 180, 16, AL_LEFT);
	d_rect(c, COL(HILITE), x + 4, y + 40, 130, 16);
	d_rgb(c, COL(HILITETEXT)); d_text(c, _("Highlighted Text", "Texto Selecionado"), FT_BOLD | FT_SMALL, x + 8, y + 40, 124, 16, AL_LEFT);
	d_button(c, 200, 118, 72, 28, _("Button", "Botão"), false, false, false);
	d_scrollbar(c, 278, 83, 67, 1, 2, 6);
	memcpy(g_col, real, sizeof real);
	d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h);
}
static void elem_show(int e) { elem = e; dlg_select(dl, F_ELEM, e); }
static void pv_mouse(struct dlg *d, struct ctl *k, double x, double y, int ev) {
	if (ev != 1) return;
	for (size_t i = 0; i < sizeof spots / sizeof *spots; i++) {
		const struct spot *s = &spots[i];
		if (x >= s->x && y >= s->y && x < s->x + s->w && y < s->y + s->h) { elem_show(s->e); return; }
	}
}
static void grid(cairo_t *c, struct ctl *k, const uint32_t *v, int n, int cols) {
	for (int i = 0; i < n; i++) {
		int x = i % cols * 32, y = i / cols * 22;
		d_rect(c, v[i], x + 2, y + 2, 26, 16);
		d_box(c, COL(WINDOWTEXT), x + 2, y + 2, 26, 16);
		if (v[i] == col[elem]) { d_box(c, COL(WINDOWTEXT), x, y, 30, 20); }
	}
}
static void basic_draw(struct dlg *d, struct ctl *k, cairo_t *c) { grid(c, k, basic, 48, 8); }
static void custom_draw(struct dlg *d, struct ctl *k, cairo_t *c) { grid(c, k, custom, 16, 8); }
static void grid_mouse(struct dlg *d, struct ctl *k, double x, double y, int ev) {
	int i = (int)(y / 22) * 8 + (int)(x / 32), n = k->id == F_BASIC ? 48 : 16;
	if (ev != 1 || x >= 256 || i < 0 || i >= n) return;
	if (k->id == F_CUSTOM) cus_n = i;
	col[elem] = (k->id == F_BASIC ? basic : custom)[i];
	sch_fill();
}
static void defined(uint32_t c, void *d) {
	if (!dl) return;
	custom[cus_n] = c;
	char k[8], v[8];
	snprintf(k, sizeof k, "%d", cus_n); snprintf(v, sizeof v, "%06X", c);
	ini_set("schemes.ini", "custom", k, v);
	cus_n = (cus_n + 1) % 16;
	col[elem] = c;
	sch_fill();
}

static void save_cb(struct dlg *d, int id) {
	if (id != ID_OK && id != ID_CANCEL) return;
	char *n = strdup(dlg_get(d, F_NAME)->text);
	dlg_close(d);
	g_strdelimit(n, "=[]#;\n", ' ');
	g_strstrip(n);
	if (id == ID_OK && *n) {
		char v[S_COUNT * 7 + 1] = "";
		for (int i = 0; i < S_COUNT; i++) sprintf(v + strlen(v), "%06X ", col[i]);
		ini_set("schemes.ini", "schemes", n, v);
		sch_load();
		sch_fill();
	}
	free(n);
}
static void cb(struct dlg *d, int id) {
	struct ctl *s = dlg_get(d, F_SCHEME);
	switch (id) {
	case F_SCHEME: memcpy(col, sch[s->sel].c, sizeof col); dlg_enable(d, F_REMOVE, sch[s->sel].own); break;
	case F_SAVE: {
		struct dlg *n = dlg_open(d->w, _("Save Scheme", "Salvar Esquema"), 340, 92, save_cb, NULL);
		dlg_add(n, CT_LABEL, -1, 14, 14, 210, 16, _("Save color scheme &as:", "Salvar o esquema &como:"));
		dlg_add(n, CT_EDIT, F_NAME, 14, 34, 210, 22, s->sel >= 0 && sch[s->sel].own ? sch[s->sel].name : "");
		dlg_okcancel(n, 240, 14);
		break;
	}
	case F_REMOVE:
		if (s->sel < 0 || !sch[s->sel].own) break;
		ini_set("schemes.ini", "schemes", sch[s->sel].name, NULL);
		sch_load();
		sch_fill();
		break;
	case F_MORE:
		wide = true;
		dlg_enable(d, F_MORE, false);
		ui_resize(d->w, WIDE, H);
		break;
	case F_ELEM: elem = dlg_get(d, F_ELEM)->sel; ui_dirty(d->w); break;
	case F_DEFINE: pick_color(d->w, col[elem], defined, NULL); break;
	case F_POINTER: pointer_open(d->w); break;
	case F_APPLY: apply(); break;
	case ID_OK: apply(); // fallthrough
	case ID_CANCEL: dl = NULL; dlg_close(d); break;
	}
}
void color_open(struct uiwin *p) {
	sch_load();
	colors_load();
	memcpy(col, g_col, sizeof col);
	wide = false;
	struct dlg *d = dl = dlg_open(p, _("Color", "Cores"), NARROW, H, cb, NULL);
	struct ctl *c;
	dlg_add(d, CT_GROUP, -1, 10, 8, 320, 88, _("Color &Schemes", "&Esquemas de Cores"));
	dlg_add(d, CT_COMBO, F_SCHEME, 22, 30, 296, 22, "");
	dlg_add(d, CT_BUTTON, F_SAVE, 22, 60, 142, 26, _("S&ave Scheme...", "&Salvar Esquema..."));
	dlg_add(d, CT_BUTTON, F_REMOVE, 176, 60, 142, 26, _("&Remove Scheme", "&Remover Esquema"));
	c = dlg_add(d, CT_CUSTOM, F_VIEW, 14, 106, PV_W, PV_H, "");
	c->draw = pv_draw; c->mouse = pv_mouse;
	dlg_add(d, CT_BUTTON, F_MORE, 14, 314, 152, 26, _("Color &Palette >>", "&Paleta de Cores >>"));
	dlg_add(d, CT_BUTTON, F_POINTER, 174, 314, 152, 26, _("&Mouse Pointer...", "Ponteiro do &Mouse..."));
	dlg_add(d, CT_BUTTON, ID_OK, 14, 376, 96, 28, "OK");
	dlg_add(d, CT_BUTTON, ID_CANCEL, 122, 376, 96, 28, _("Cancel", "Cancelar"));
	dlg_add(d, CT_BUTTON, F_APPLY, 230, 376, 96, 28, _("App&ly", "Ap&licar"));
	dlg_add(d, CT_LABEL, -1, 354, 14, 200, 16, _("Screen &Element:", "Elemen&to da Tela:"));
	dlg_add(d, CT_COMBO, F_ELEM, 354, 34, 270, 22, "");
	dlg_items(d, F_ELEM, (char **)(lang_pt ? elem_pt : elem_en), S_COUNT);
	dlg_add(d, CT_LABEL, -1, 354, 70, 200, 16, _("&Basic Colors:", "Cores &Básicas:"));
	c = dlg_add(d, CT_CUSTOM, F_BASIC, 354, 92, 256, 132, "");
	c->draw = basic_draw; c->mouse = grid_mouse;
	dlg_add(d, CT_LABEL, -1, 354, 238, 200, 16, _("&Custom Colors:", "Cores Perso&nalizadas:"));
	c = dlg_add(d, CT_CUSTOM, F_CUSTOM, 354, 260, 256, 44, "");
	c->draw = custom_draw; c->mouse = grid_mouse;
	dlg_add(d, CT_BUTTON, F_DEFINE, 354, 316, 256, 26, _("&Define Custom Colors...", "&Definir Cores Personalizadas..."));
	sch_fill();
	elem_show(S_DESKTOP);
}

// ---- seletor: matiz x saturacao, luminosidade e os numeros

static struct { struct dlg *d; double h, s, l; uint32_t c; void (*cb)(uint32_t, void *); void *data; bool busy; } pk;
enum { P_BOX = 10, P_LUM, P_SHOW, P_R, P_G, P_B, P_HEX, PB_W = 192, PB_H = 144 };
static double hue(double p, double q, double t) { t -= floor(t); return t < 1 / 6. ? p + (q - p) * 6 * t : t < .5 ? q : t < 2 / 3. ? p + (q - p) * (2 / 3. - t) * 6 : p; }
static uint32_t from_hsl(double h, double s, double l) {
	double q = l < .5 ? l * (1 + s) : l + s - l * s, p = 2 * l - q;
	return (uint32_t)(hue(p, q, h + 1 / 3.) * 255 + .5) << 16 | (uint32_t)(hue(p, q, h) * 255 + .5) << 8 | (uint32_t)(hue(p, q, h - 1 / 3.) * 255 + .5);
}
static void to_hsl(uint32_t c) {
	double r = (c >> 16 & 255) / 255., g = (c >> 8 & 255) / 255., b = (c & 255) / 255., mx = fmax(r, fmax(g, b)), mn = fmin(r, fmin(g, b)), d = mx - mn;
	pk.l = (mx + mn) / 2;
	if (d == 0) { pk.s = 0; return; } // cinza: mantem a matiz onde estava
	pk.s = pk.l > .5 ? d / (2 - mx - mn) : d / (mx + mn);
	pk.h = (mx == r ? (g - b) / d + (g < b ? 6 : 0) : mx == g ? (b - r) / d + 2 : (r - g) / d + 4) / 6;
}
static void pk_text(int skip) {
	char t[8];
	pk.busy = true;
	for (int i = 0; i < 3; i++) if (skip != P_R + i) { snprintf(t, sizeof t, "%d", pk.c >> (16 - 8 * i) & 255); dlg_settext(pk.d, P_R + i, t); }
	if (skip != P_HEX) { snprintf(t, sizeof t, "%06X", pk.c); dlg_settext(pk.d, P_HEX, t); }
	pk.busy = false;
	ui_dirty(pk.d->w);
}
static void box_draw(struct dlg *d, struct ctl *k, cairo_t *c) {
	for (int y = 0; y < PB_H; y += 6) for (int x = 0; x < PB_W; x += 6) d_rect(c, from_hsl((x + 3.) / PB_W, 1 - (y + 3.) / PB_H, .5), x, y, 6, 6);
	d_box(c, COL(WINDOWTEXT), 0, 0, PB_W, PB_H);
	int x = (int)(pk.h * PB_W), y = (int)((1 - pk.s) * PB_H);
	cairo_rectangle(c, 0, 0, PB_W, PB_H);
	cairo_clip(c);
	d_rect(c, 0, x - 8, y - 1, 5, 3); d_rect(c, 0, x + 4, y - 1, 5, 3); d_rect(c, 0, x - 1, y - 8, 3, 5); d_rect(c, 0, x - 1, y + 4, 3, 5);
}
static void lum_draw(struct dlg *d, struct ctl *k, cairo_t *c) {
	for (int y = 0; y < PB_H; y += 4) d_rect(c, from_hsl(pk.h, pk.s, 1 - (y + 2.) / PB_H), 0, y, 16, 4);
	d_box(c, COL(WINDOWTEXT), 0, 0, 16, PB_H);
	int y = (int)((1 - pk.l) * PB_H);
	for (int i = 0; i < 6; i++) d_rect(c, COL(WINDOWTEXT), 18 + i, y - i, 1, 2 * i + 1);
}
static void show_draw(struct dlg *d, struct ctl *k, cairo_t *c) { d_rect(c, pk.c, 0, 0, k->w, k->h); d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h); }
static double unit(double v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void pk_mouse(struct dlg *d, struct ctl *k, double x, double y, int ev) {
	if (ev < 0) return;
	if (k->id == P_BOX) { pk.h = unit(x / PB_W); pk.s = unit(1 - y / PB_H); if (pk.l == 0 || pk.l == 1) pk.l = .5; }
	else pk.l = unit(1 - y / PB_H);
	pk.c = from_hsl(pk.h, pk.s, pk.l);
	pk_text(0);
}
static void pk_cb(struct dlg *d, int id) {
	if (id == ID_OK || id == ID_CANCEL) {
		void (*done)(uint32_t, void *) = pk.cb;
		uint32_t c = pk.c;
		void *data = pk.data;
		pk.d = NULL;
		dlg_close(d);
		if (id == ID_OK) done(c, data);
	} else if (!pk.busy && id >= P_R && id <= P_HEX) {
		if (id == P_HEX) { const char *t = dlg_get(d, P_HEX)->text; if (*t == '#') t++; if (strlen(t) != 6 || strspn(t, "0123456789abcdefABCDEF") != 6) return; pk.c = strtoul(t, NULL, 16); }
		else { int v = atoi(dlg_get(d, id)->text), sh = 16 - 8 * (id - P_R); pk.c = (pk.c & ~(255u << sh)) | (uint32_t)(v < 0 ? 0 : v > 255 ? 255 : v) << sh; }
		to_hsl(pk.c);
		pk_text(id);
	}
}
bool pick_color(struct uiwin *parent, uint32_t start, void (*done)(uint32_t, void *), void *data) {
	if (pk.d) return false;
	pk.cb = done; pk.data = data; pk.c = start; pk.h = .6;
	to_hsl(start);
	struct dlg *d = pk.d = dlg_open(parent, _("Custom Color Selector", "Escolher Cor"), 400, 250, pk_cb, NULL);
	struct ctl *c = dlg_add(d, CT_CUSTOM, P_BOX, 16, 16, PB_W, PB_H, "");
	c->draw = box_draw; c->mouse = pk_mouse;
	c = dlg_add(d, CT_CUSTOM, P_LUM, 222, 16, 24, PB_H, "");
	c->draw = lum_draw; c->mouse = pk_mouse;
	c = dlg_add(d, CT_CUSTOM, P_SHOW, 16, 172, 60, 34, "");
	c->draw = show_draw;
	static const char *const en[] = { "&Red:", "&Green:", "&Blue:", "He&x:" }, *const pt[] = { "&Vermelho:", "V&erde:", "&Azul:", "He&x:" };
	for (int i = 0; i < 4; i++) {
		dlg_add(d, CT_LABEL, -1, 262, 16 + i * 30, 66, 22, _(en[i], pt[i]));
		dlg_add(d, CT_EDIT, P_R + i, 328, 16 + i * 30, 58, 22, "");
	}
	dlg_add(d, CT_BUTTON, ID_OK, 200, 210, 88, 26, "OK");
	dlg_add(d, CT_BUTTON, ID_CANCEL, 298, 210, 88, 26, _("Cancel", "Cancelar"));
	pk_text(0);
	return true;
}
