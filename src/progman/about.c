// Sobre o Gerenciador de Programas. O 3.1 escondia uma coisa aqui; este tambem.
#include <glib.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "about.h"

enum { AW = 392, AH = 232, STAGE = 1, SX = 176, SY = 26, SW = 196, SH = 150 }; // SX...: a tela de projecao
static struct dlg *ab;
static cairo_surface_t *img;
static bool show;     // a cortina abriu
static uint32_t t0;

// ---- pintura em pontos dobrados
static void dot(cairo_t *c, uint32_t v, double x, double y, double w, double h) { d_rect(c, v, x * 2, y * 2, w * 2, h * 2); }
static void ell(cairo_t *c, uint32_t v, double cx, double cy, double rx, double ry) {
	for (int y = (int)-ry; y <= ry; y++) { double w = floor(rx * sqrt(fmax(0, 1 - y * y / ((ry + .5) * (ry + .5))))); dot(c, v, cx - w, cy + y, 2 * w + 1, 1); }
}
static void capybara(cairo_t *c, uint32_t ms) { // olhando para a tela, de gravata, com uma laranja na cabeca
	const uint32_t fur = 0x9A6A3A, dk = 0x6A4420, lt = 0xBE905C, k = C_BLACK;
	double breath = sin(ms / 700.) > 0 ? 0 : 1, nod = ms / 2600 % 3 == 2 && ms % 2600 < 300 ? 1 : 0;
	bool blink = ms % 3700 < 140;
	for (int i = 0; i < 2; i++) { // contorno, depois o recheio
		uint32_t v = i ? fur : k;
		double g = i ? 0 : 1;
		ell(c, v, 25, 32 + breath, 21 + g, 13 - breath + g);
		ell(c, i ? dk : k, 11, 44, 5 + g, 3 + g); ell(c, i ? dk : k, 32, 44, 5 + g, 3 + g);
		ell(c, v, 45, 17 + nod, 11 + g, 9 + g);
		dot(c, v, 48 - g, 11 + nod - g, 14 + 2 * g, 13 + 2 * g);
		ell(c, i ? dk : k, 37, 8 + nod, 3 + g, 3 + g);
	}
	ell(c, lt, 27, 37, 15, 6);
	dot(c, k, 62, 11 + nod, 1, 13); dot(c, dk, 58, 11 + nod, 4, 6); dot(c, k, 60, 13 + nod, 1, 2); dot(c, dk, 53, 21 + nod, 8, 1); // focinho e boca
	if (blink) dot(c, k, 47, 14 + nod, 4, 1);
	else { dot(c, k, 47, 12 + nod, 3, 4); dot(c, C_WHITE, 48, 12 + nod, 1, 1); }
	for (int i = 0; i < 5; i++) { dot(c, 0xE00000, 38 + i, 27 - 4 + i + nod, 1, 9 - 2 * i); dot(c, 0xE00000, 47 - i, 27 - 4 + i + nod, 1, 9 - 2 * i); } // gravata
	dot(c, 0x800000, 42, 25 + nod, 2, 5);
	ell(c, k, 44, 3 + nod, 5, 5); ell(c, 0xFF9000, 44, 3 + nod, 4, 4); dot(c, 0xFFC060, 42, 1 + nod, 2, 1); dot(c, 0x008000, 45, -2 + nod, 3, 1); dot(c, k, 44, -2 + nod, 1, 1);
}
static void curtain(cairo_t *c, double x, double w, double h) {
	for (int i = 0; i < w; i += 2) { double f = sin((x + i) / 5.); d_rect(c, f > .5 ? 0xC00000 : f > -.3 ? 0x980000 : 0x600000, x + i, 0, 2, h); }
}
static const char *who(void) {
	const char *n = g_get_real_name();
	return n && *n && strcmp(n, "Unknown") ? n : g_get_user_name();
}
static void credits(cairo_t *c, uint32_t ms) {
	const struct { int k; const char *t; } l[] = { // 1: titulo; 0: nome; 2: grande
		{ 2, "W31" }, { 0, _("a 1992 desktop, made in 2026", "um desktop de 1992, feito em 2026") }, { 0, "" }, { 0, "" },
		{ 1, _("Starring", "Estrelando") }, { 0, _("the Program Manager", "o Gerenciador de Programas") }, { 0, _("the File Manager", "o Gerenciador de Arquivos") }, { 0, _("the Control Panel", "o Painel de Controle") }, { 0, "" },
		{ 1, _("Direction and nostalgia", "Direção e saudade") }, { 0, who() }, { 0, "" },
		{ 1, _("Pixels, one by one", "Pontinhos, um por um") }, { 0, "Claude" }, { 0, "" },
		{ 1, _("Moving the scenery", "Mexendo o cenário") }, { 0, "river, wlroots, Wayland" }, { 0, "cairo, pango, librsvg" }, { 0, "Fedora Linux" }, { 0, "" },
		{ 1, _("Special appearance", "Participação especial") }, { 0, _("the capybara", "a capivara") }, { 0, _("(and the orange)", "(e a laranja)") }, { 0, "" },
		{ 1, _("Thanks to everyone who", "Obrigado a quem nunca") }, { 0, _("never closed the Program", "fechou o Gerenciador de") }, { 0, _("Manager back then", "Programas naquela época") }, { 0, "" },
		{ 0, _("No pointer was lost", "Nenhum ponteiro se perdeu") }, { 0, _("during the making.", "durante as filmagens.") }, { 0, "" }, { 0, "" },
		{ 2, _("The End", "Fim") } };
	const int n = sizeof l / sizeof *l, LH = 17, total = n * LH + SH;
	double y = SY + SH - (ms / 45) % total;
	cairo_save(c);
	cairo_rectangle(c, SX + 4, SY + 4, SW - 8, SH - 8);
	cairo_clip(c);
	for (int i = 0; i < n; i++, y += LH) {
		if (!*l[i].t || y < SY - LH || y > SY + SH) continue;
		d_rgb(c, l[i].k == 1 ? 0xFFFF00 : l[i].k == 2 ? 0x00FFFF : C_WHITE);
		d_text(c, l[i].t, l[i].k ? FT_BOLD : 0, SX + 4, floor(y), SW - 8, LH, AL_CENTER);
	}
	cairo_restore(c);
}
static void draw(struct dlg *d, struct ctl *k, cairo_t *c) {
	cairo_save(c);
	cairo_rectangle(c, 0, 0, k->w, k->h);
	cairo_clip(c);
	if (!show) {
		d_icon(c, img, 22, 24, 32);
		d_rgb(c, COL(WINDOWTEXT));
		d_text(c, _("Program Manager", "Gerenciador de Programas"), FT_BOLD, 76, 20, 300, 18, AL_LEFT);
		char *v = fmt(_("W31, version %s", "W31, versão %s"), W31_VERSION);
		d_text(c, v, FT_BOLD | FT_SMALL, 76, 40, 300, 18, AL_LEFT);
		free(v);
		d_text(c, _("A classic desktop for modern Linux, built on the river compositor.\n\nFree software, under the GNU GPL version 3 or later. It comes with no warranty.", "Desktop clássico para Linux moderno, feito sobre o compositor river.\n\nSoftware livre, sob a GNU GPL versão 3 ou posterior. Sem garantia alguma."), FT_SMALL | FT_BOLD | FT_WRAP, 76, 66, 296, 110, AL_LEFT);
		d_rect(c, COL(WINDOWTEXT), 76, 184, 296, 1);
		v = fmt(_("Licensed to: %s", "Licenciado para: %s"), who());
		d_text(c, v, FT_BOLD | FT_SMALL, 76, 192, 296, 18, AL_LEFT);
		free(v);
		cairo_restore(c);
		return;
	}
	uint32_t ms = now_ms() - t0;
	d_rect(c, 0x101040, 0, 0, k->w, k->h);
	for (int i = 0; i < 40; i++) if ((ms / 400 + i * 7) % 11) d_rect(c, i % 3 ? 0x8080C0 : C_WHITE, (i * 97) % k->w, (i * 53) % 150, 1, 1);
	d_rect(c, 0x804000, 0, AH - 46, k->w, 46); // o palco
	for (int i = 0; i < 6; i++) d_rect(c, 0x602800, 0, AH - 46 + i * 8, k->w, 1);
	d_rect(c, C_BLACK, SX - 2, SY - 2, SW + 4, SH + 4); d_rect(c, C_GRAY, SX, SY, SW, SH); d_rect(c, 0x000060, SX + 4, SY + 4, SW - 8, SH - 8);
	d_rect(c, C_BLACK, SX + SW / 2 - 1, 0, 2, SY - 2);
	credits(c, ms);
	cairo_save(c);
	cairo_translate(c, 26, AH - 116);
	capybara(c, ms);
	cairo_restore(c);
	double open = fmin(1, ms / 1800.), w = floor((1 - open * open * (3 - 2 * open)) * (k->w / 2. - 18)) + 18; // as cortinas
	curtain(c, 0, w, k->h);
	curtain(c, k->w - w, w, k->h);
	for (int i = 0; i * 24 < k->w; i++) for (int j = 0; j < 12; j++) { double r = floor(sqrt(144 - j * j)); d_rect(c, j > 8 ? 0xFFC000 : 0xB00000, i * 24 + 12 - r, j, 2 * r, 1); } // sanefa
	cairo_restore(c);
}
static void tick(void *x) {
	if (!ab || !show) return;
	ui_dirty(ab->w);
	ui_timer(45, tick, NULL);
}
static void mouse(struct dlg *d, struct ctl *k, double x, double y, int ev) {
	if (ev == 1 && k->dbl && !show && (ui_mods & (UM_CTRL | UM_SHIFT)) == (UM_CTRL | UM_SHIFT) && x >= 22 && x < 54 && y >= 24 && y < 56) {
		show = true;
		t0 = now_ms();
		snd_play("start");
		tick(NULL);
	}
	for (int i = 0; i < d->n; i++) if (d->c[i].id == ID_OK) d->focus = i; // nada denuncia que havia onde clicar
}
static void cb(struct dlg *d, int id) {
	if (id != ID_OK && id != ID_CANCEL) return;
	ui_timer(-1, tick, NULL);
	ab = NULL;
	if (img) cairo_surface_destroy(img);
	img = NULL;
	dlg_close(d);
}
void about_open(struct uiwin *parent) {
	if (ab) return;
	show = false;
	img = icon_own("w31-progman", zp(32));
	struct dlg *d = ab = dlg_open(parent, _("About the Program Manager", "Sobre o Gerenciador de Programas"), AW, AH + 46, cb, NULL);
	dlg_add(d, CT_BUTTON, ID_OK, AW / 2 - 42, AH + 10, 84, 26, "OK");
	struct ctl *k = dlg_add(d, CT_CUSTOM, STAGE + 10, 0, 0, AW, AH, "");
	k->draw = draw; k->mouse = mouse;
}
