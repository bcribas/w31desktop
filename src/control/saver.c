// Protetor de tela: a parte de baixo do dialogo Area de Trabalho, como no 3.1. Grava ~/.config/w31/saver.ini; quem conta o tempo e' o w31-idle.
#include "control.h"
#include "../saver/anim.h"
#include "saver.h"

enum { F_NAME = 60, F_DELAY, F_TRY, F_SETUP, F_PASS, F_A = 80, F_B, F_C, F_TEXT, F_FG, F_BG, F_SIZE, F_RANDOM, F_SAMPLE };
static const int mins[] = { 1, 2, 3, 5, 10, 15, 20, 30, 45, 60 };
enum { NM = sizeof mins / sizeof *mins };
static struct dlg *dd, *su;
static struct saver_opt o, before; // before: para o Cancelar das opcoes
static struct anim *pv;            // miniatura animada
static int pw, ph;

// ---- miniatura
static void tick(void *x) {
	if (!pv || !dd) return;
	anim_step(pv, 1. / 25);
	ui_dirty(dd->w);
	ui_timer(40, tick, NULL);
}
static void restart(void) {
	if (!pv) return;
	anim_free(pv);
	pv = anim_new(&o, pw, ph);
}
void saver_preview(bool on) {
	if (on && !pv) { pv = anim_new(&o, pw, ph); ui_timer(40, tick, NULL); }
	else if (on) restart();
	else if (pv) { anim_free(pv); pv = NULL; }
}
bool saver_draw(cairo_t *c, int w, int h) { // dentro do monitorzinho
	pw = w; ph = h;
	if (!pv || !strcmp(o.kind, "none")) return false;
	if (pv->w != w || pv->h != h) restart();
	cairo_surface_t *s = cairo_image_surface_create_for_data((unsigned char *)pv->px, CAIRO_FORMAT_RGB24, pv->w, pv->h, pv->w * 4);
	cairo_set_source_surface(c, s, 0, 0);
	cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_NEAREST);
	cairo_paint(c);
	cairo_surface_destroy(s);
	return true;
}

// ---- opcoes de cada um
static void sw_draw(struct dlg *d, struct ctl *k, cairo_t *c) { d_rect(c, k->id == F_FG ? o.text_fg : o.text_bg, 0, 0, k->w, k->h); d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h); }
static void col_got(uint32_t c, void *x) { if (!su) return; *(x ? &o.text_bg : &o.text_fg) = c; restart(); ui_dirty(su->w); }
static void sw_mouse(struct dlg *d, struct ctl *k, double x, double y, int ev) { if (ev == -1 && x >= 0 && y >= 0 && x < k->w && y < k->h) pick_color(d->w, k->id == F_FG ? o.text_fg : o.text_bg, col_got, k->id == F_FG ? NULL : &o); }
static void setup_cb(struct dlg *d, int id) {
	if (id == ID_OK || id == ID_CANCEL) {
		if (id == ID_CANCEL) o = before;
		su = NULL;
		dlg_close(d);
		restart();
		return;
	}
	bool st = !strcmp(o.kind, "stars"), li = !strcmp(o.kind, "lines");
	if (id == F_A) *(st ? &o.star_speed : li ? &o.line_speed : &o.text_speed) = dlg_get(d, F_A)->val;
	if (id == F_B) *(st ? &o.star_count : &o.line_count) = dlg_get(d, F_B)->val;
	if (id == F_C) o.line_shapes = dlg_get(d, F_C)->sel + 1;
	if (id == F_TEXT) snprintf(o.text, sizeof o.text, "%s", dlg_get(d, F_TEXT)->text);
	if (id == F_SIZE) o.text_size = dlg_get(d, F_SIZE)->sel;
	if (id == F_RANDOM) o.text_random = dlg_get(d, F_RANDOM)->on;
	restart();
}
static void slider(struct dlg *d, int id, int y, const char *label, int v, int lo, int hi) {
	dlg_add(d, CT_LABEL, -1, 14, y, 120, 19, label);
	struct ctl *k = dlg_add(d, CT_SCROLL, id, 140, y, 170, 19, "");
	k->min = lo; k->max = hi; k->val = v;
}
static void setup(void) {
	bool st = !strcmp(o.kind, "stars"), li = !strcmp(o.kind, "lines"), ma = !strcmp(o.kind, "marquee");
	if (!st && !li && !ma) return;
	before = o;
	struct dlg *d = su = dlg_open(dd->w, st ? _("Starfield Setup", "Campo de Estrelas") : li ? _("Colored Lines Setup", "Linhas Coloridas") : _("Marquee Setup", "Letreiro"), 424, ma ? 218 : li ? 128 : 92, setup_cb, NULL);
	int y = 16;
	if (ma) {
		dlg_add(d, CT_LABEL, -1, 14, y, 120, 20, _("&Text:", "&Texto:"));
		dlg_add(d, CT_EDIT, F_TEXT, 14, y + 22, 296, 20, o.text);
		y += 56;
	}
	slider(d, F_A, y, _("&Speed:", "&Velocidade:"), st ? o.star_speed : li ? o.line_speed : o.text_speed, 1, 10);
	y += 36;
	if (st) slider(d, F_B, y, _("&Density:", "&Quantas estrelas:"), o.star_count, 10, 200);
	if (li) {
		slider(d, F_B, y, _("&Lines in each:", "&Linhas em cada:"), o.line_count, 1, 20);
		char *v[] = { "1", "2", "3", "4" };
		dlg_add(d, CT_LABEL, -1, 14, y + 36, 120, 22, _("S&hapes:", "&Figuras:"));
		dlg_add(d, CT_COMBO, F_C, 140, y + 36, 70, 22, "");
		dlg_items(d, F_C, v, 4);
		dlg_select(d, F_C, o.line_shapes - 1);
	}
	if (ma) {
		char *v[] = { (char *)_("Small", "Pequena"), (char *)_("Medium", "Média"), (char *)_("Large", "Grande"), (char *)_("Huge", "Enorme") };
		dlg_add(d, CT_LABEL, -1, 14, y, 120, 22, _("Si&ze:", "Ta&manho:"));
		dlg_add(d, CT_COMBO, F_SIZE, 140, y, 170, 22, "");
		dlg_items(d, F_SIZE, v, 4);
		dlg_select(d, F_SIZE, o.text_size);
		for (int i = 0; i < 2; i++) {
			dlg_add(d, CT_LABEL, -1, 14 + i * 160, y + 36, 60, 22, i ? _("Bac&k:", "F&undo:") : _("&Letters:", "&Letras:"));
			struct ctl *k = dlg_add(d, CT_CUSTOM, i ? F_BG : F_FG, 80 + i * 160, y + 36, 70, 22, "");
			k->draw = sw_draw; k->mouse = sw_mouse;
		}
		dlg_add(d, CT_CHECK, F_RANDOM, 14, y + 72, 300, 19, _("At a &different height each time", "Cada vez em uma &altura"))->on = o.text_random;
	}
	dlg_okcancel(d, 326, 14);
	saver_preview(true);
}

// ---- no dialogo principal
static void fill(void) {
	bool some = strcmp(o.kind, "none") != 0;
	for (int i = 0; i < 5; i++) if (!strcmp(o.kind, saver_kinds[i])) dlg_select(dd, F_NAME, i);
	dlg_enable(dd, F_SETUP, some && strcmp(o.kind, "blank"));
	dlg_enable(dd, F_TRY, some); dlg_enable(dd, F_DELAY, some); dlg_enable(dd, F_PASS, some);
}
void saver_ui(struct dlg *d, int y) {
	dd = d;
	saver_load(&o);
	dlg_add(d, CT_GROUP, -1, 12, y, 346, 114, _("Screen Sa&ver", "Pro&tetor de Tela"));
	dlg_add(d, CT_COMBO, F_NAME, 24, y + 24, 214, 22, "");
	char *v[] = { (char *)_("(None)", "(Nenhum)"), (char *)_("Blank Screen", "Tela Preta"), (char *)_("Starfield", "Campo de Estrelas"), (char *)_("Marquee", "Letreiro"), (char *)_("Colored Lines", "Linhas Coloridas") };
	dlg_items(d, F_NAME, v, 5);
	dlg_add(d, CT_BUTTON, F_TRY, 250, y + 22, 96, 26, _("&Test", "Te&star"));
	dlg_add(d, CT_LABEL, F_DELAY, 24, y + 58, 90, 22, _("A&fter:", "Depois &de:"));
	dlg_add(d, CT_COMBO, F_DELAY, 118, y + 58, 120, 22, "");
	char *m[NM];
	int s = 0;
	for (int i = 0; i < NM; i++) { m[i] = mins[i] == 60 ? strdup(_("1 hour", "1 hora")) : fmt(mins[i] == 1 ? _("%d minute", "%d minuto") : _("%d minutes", "%d minutos"), mins[i]); if (abs(mins[i] - o.delay) < abs(mins[s] - o.delay)) s = i; }
	dlg_items(d, F_DELAY, m, NM);
	for (int i = 0; i < NM; i++) free(m[i]);
	dlg_select(d, F_DELAY, s);
	dlg_add(d, CT_BUTTON, F_SETUP, 250, y + 56, 96, 26, _("Set&up...", "&Opções..."));
	dlg_add(d, CT_CHECK, F_PASS, 24, y + 88, 300, 19, _("Ask for the passwor&d when coming back", "Pedir a sen&ha ao voltar"))->on = o.password;
	fill();
}
bool saver_cb(int id) { // true: era daqui
	switch (id) {
	case F_NAME: strcpy(o.kind, saver_kinds[dlg_get(dd, F_NAME)->sel]); fill(); saver_preview(true); return true;
	case F_DELAY: o.delay = mins[dlg_get(dd, F_DELAY)->sel]; return true;
	case F_PASS: o.password = dlg_get(dd, F_PASS)->on; return true;
	case F_SETUP: setup(); return true;
	case F_TRY: {
		char *q = shq(o.text), *c = fmt("exec w31-saver --test saver.name=%s stars.speed=%d stars.count=%d marquee.text=%s marquee.speed=%d marquee.size=%d marquee.color=%06X marquee.background=%06X marquee.random=%d lines.shapes=%d lines.count=%d lines.speed=%d",
			o.kind, o.star_speed, o.star_count, q, o.text_speed, o.text_size, o.text_fg, o.text_bg, o.text_random, o.line_shapes, o.line_count, o.line_speed);
		spawn(c);
		free(q); free(c);
		return true;
	}
	}
	return false;
}
static void put(const char *sec, const char *k, const char *f, int v) { char b[16]; snprintf(b, sizeof b, f, v); ini_set("saver.ini", sec, k, b); }
void saver_save(void) {
	ini_set("saver.ini", "saver", "name", o.kind);
	put("saver", "delay", "%d", o.delay); put("saver", "password", "%d", o.password);
	put("stars", "speed", "%d", o.star_speed); put("stars", "count", "%d", o.star_count);
	ini_set("saver.ini", "marquee", "text", o.text);
	put("marquee", "speed", "%d", o.text_speed); put("marquee", "size", "%d", o.text_size); put("marquee", "random", "%d", o.text_random);
	put("marquee", "color", "%06X", o.text_fg); put("marquee", "background", "%06X", o.text_bg);
	put("lines", "shapes", "%d", o.line_shapes); put("lines", "count", "%d", o.line_count); put("lines", "speed", "%d", o.line_speed);
	spawn("exec w31-idle"); // conta o tempo novo
}
void saver_closed(void) { ui_timer(-1, tick, NULL); saver_preview(false); dd = NULL; }
