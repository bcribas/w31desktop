#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "anim.h"
#include "w31.h"

const char *const saver_kinds[5] = { "none", "blank", "stars", "marquee", "lines" };

// ---- opcoes
static int num(const char *v, int lo, int hi) { int n = atoi(v); return n < lo ? lo : n > hi ? hi : n; }
void saver_defaults(struct saver_opt *o) {
	*o = (struct saver_opt){ .kind = "stars", .delay = 5, .star_speed = 5, .star_count = 80, .text_speed = 5, .text_size = 2, .text_fg = 0xFFFF00, .text_bg = 0x000080,
		.line_shapes = 2, .line_count = 8, .line_speed = 5 };
	snprintf(o->text, sizeof o->text, "%s", _("Be right back!", "Já volto!"));
}
void saver_set(struct saver_opt *o, const char *sec, const char *k, const char *v) {
	if (!strcmp(sec, "saver")) {
		if (!strcmp(k, "name")) { for (int i = 0; i < 5; i++) if (!strcmp(v, saver_kinds[i])) strcpy(o->kind, v); }
		else if (!strcmp(k, "delay")) o->delay = num(v, 1, 180);
		else if (!strcmp(k, "password")) o->password = atoi(v);
	} else if (!strcmp(sec, "stars")) {
		if (!strcmp(k, "speed")) o->star_speed = num(v, 1, 10);
		else if (!strcmp(k, "count")) o->star_count = num(v, 10, 200);
	} else if (!strcmp(sec, "marquee")) {
		if (!strcmp(k, "text")) snprintf(o->text, sizeof o->text, "%s", v);
		else if (!strcmp(k, "speed")) o->text_speed = num(v, 1, 10);
		else if (!strcmp(k, "size")) o->text_size = num(v, 0, 3);
		else if (!strcmp(k, "color")) o->text_fg = strtoul(v, NULL, 16) & 0xFFFFFF;
		else if (!strcmp(k, "background")) o->text_bg = strtoul(v, NULL, 16) & 0xFFFFFF;
		else if (!strcmp(k, "random")) o->text_random = atoi(v);
	} else if (!strcmp(sec, "lines")) {
		if (!strcmp(k, "shapes")) o->line_shapes = num(v, 1, 4);
		else if (!strcmp(k, "count")) o->line_count = num(v, 1, 20);
		else if (!strcmp(k, "speed")) o->line_speed = num(v, 1, 10);
	}
}
static struct saver_opt *into;
static void ini_cb(const char *sec, const char *k, const char *v) { saver_set(into, sec, k, v); }
void saver_load(struct saver_opt *o) {
	saver_defaults(o);
	into = o;
	char *p = config_path("saver.ini");
	ini_read(p, ini_cb);
	free(p);
}

// ---- pintar na memoria
static double rnd(double a, double b) { return a + (b - a) * (random() / (double)RAND_MAX); }
static void mark(struct anim *a, int x, int y, int w, int h) {
	int x1 = x + w, y1 = y + h;
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (x1 > a->w) x1 = a->w;
	if (y1 > a->h) y1 = a->h;
	if (x >= x1 || y >= y1) return;
	for (int j = y / TILE; j <= (y1 - 1) / TILE; j++) memset(a->dirty + j * a->tw + x / TILE, 1, (x1 - 1) / TILE - x / TILE + 1);
}
static void rect(struct anim *a, int x, int y, int w, int h, uint32_t c) {
	mark(a, x, y, w, h);
	for (int j = y < 0 ? 0 : y; j < y + h && j < a->h; j++) for (int i = x < 0 ? 0 : x; i < x + w && i < a->w; i++) a->px[j * a->w + i] = c;
}
static void line(struct anim *a, double x0, double y0, double x1, double y1, int t, uint32_t c) {
	int n = (int)fmax(fabs(x1 - x0), fabs(y1 - y0)) + 1;
	double dx = (x1 - x0) / n, dy = (y1 - y0) / n;
	for (int i = 0; i <= n; i++) {
		int x = (int)(x0 + dx * i), y = (int)(y0 + dy * i);
		for (int v = 0; v < t; v++) for (int u = 0; u < t; u++) if (x + u >= 0 && y + v >= 0 && x + u < a->w && y + v < a->h) {
			a->px[(y + v) * a->w + x + u] = c;
			a->dirty[(y + v) / TILE * a->tw + (x + u) / TILE] = 1;
		}
	}
}

// ---- campo de estrelas: voando para a frente
struct star { double x, y, z; int px, py, s; };
struct sky { int n; struct star v[]; };
static void star_new(struct star *s, bool far) { s->x = rnd(-1, 1); s->y = rnd(-1, 1); s->z = far ? 1 : rnd(.05, 1); s->s = 0; }
static void stars(struct anim *a, double dt) {
	struct sky *k = a->data;
	double v = .06 * a->o.star_speed * a->o.star_speed / 5. + .04, big = a->h / 1000. < .5 ? .5 : a->h / 1000.;
	for (int i = 0; i < k->n; i++) {
		struct star *s = &k->v[i];
		if (s->s) rect(a, s->px, s->py, s->s, s->s, 0);
		s->z -= v * dt;
		double x = a->w / 2. + s->x / s->z * a->w * .35, y = a->h / 2. + s->y / s->z * a->h * .35;
		if (s->z < .02 || x < 0 || y < 0 || x >= a->w || y >= a->h) { star_new(s, true); continue; }
		int g = (int)(90 + 165 * (1 - s->z));
		if (g > 255) g = 255;
		s->px = (int)x; s->py = (int)y;
		s->s = 1 + (int)((1 - s->z) * (1 - s->z) * 4 * big);
		rect(a, s->px, s->py, s->s, s->s, g << 16 | g << 8 | g);
	}
}

// ---- letreiro
struct sign { cairo_surface_t *t; int tw, th; double x; int y, lx; };
static void sign_place(struct anim *a, struct sign *s) {
	s->x = a->w;
	s->y = a->o.text_random && a->h > s->th ? (int)rnd(0, a->h - s->th) : (a->h - s->th) / 2;
}
static struct sign *sign_new(struct anim *a) {
	static const double part[] = { .06, .10, .16, .26 };
	struct sign *s = calloc(1, sizeof *s);
	cairo_surface_t *tmp = cairo_image_surface_create(CAIRO_FORMAT_RGB24, 1, 1);
	cairo_t *c = cairo_create(tmp);
	PangoFontDescription *f = pango_font_description_from_string(g_font);
	pango_font_description_set_weight(f, PANGO_WEIGHT_BOLD);
	pango_font_description_set_absolute_size(f, fmax(9, a->h * part[a->o.text_size]) * PANGO_SCALE);
	cairo_font_options_t *fo = cairo_font_options_create();
	cairo_font_options_set_antialias(fo, CAIRO_ANTIALIAS_NONE);
	for (int pass = 0; pass < 2; pass++) { // mede; depois desenha
		PangoLayout *l = pango_cairo_create_layout(c);
		char *t = g_utf8_make_valid(*a->o.text ? a->o.text : " ", -1);
		pango_cairo_context_set_font_options(pango_layout_get_context(l), fo);
		pango_layout_set_font_description(l, f);
		pango_layout_set_single_paragraph_mode(l, TRUE);
		pango_layout_set_text(l, t, -1);
		g_free(t);
		if (!pass) {
			pango_layout_get_pixel_size(l, &s->tw, &s->th);
			if (s->tw < 1) s->tw = 1;
			if (s->tw > 30000) s->tw = 30000;
			if (s->th < 1) s->th = 1;
			cairo_destroy(c);
			cairo_surface_destroy(tmp);
			s->t = cairo_image_surface_create(CAIRO_FORMAT_RGB24, s->tw, s->th);
			c = cairo_create(s->t);
			d_rect(c, a->o.text_bg, 0, 0, s->tw, s->th);
			d_rgb(c, a->o.text_fg);
		} else pango_cairo_show_layout(c, l);
		g_object_unref(l);
	}
	cairo_destroy(c);
	cairo_surface_flush(s->t);
	cairo_font_options_destroy(fo);
	pango_font_description_free(f);
	sign_place(a, s);
	s->lx = a->w;
	return s;
}
static void marquee(struct anim *a, double dt) {
	struct sign *s = a->data;
	s->x -= a->w * (.02 + .035 * a->o.text_speed) * dt;
	int x = (int)floor(s->x), st = cairo_image_surface_get_stride(s->t) / 4;
	const uint32_t *t = (const uint32_t *)cairo_image_surface_get_data(s->t);
	mark(a, x, s->y, s->lx - x + s->tw, s->th);
	for (int j = 0; j < s->th; j++) {
		int y = s->y + j;
		if (y < 0 || y >= a->h) continue;
		for (int i = x < 0 ? 0 : x; i < s->lx + s->tw && i < a->w; i++) a->px[y * a->w + i] = i - x < s->tw ? t[j * st + i - x] & 0xFFFFFF : a->o.text_bg;
	}
	s->lx = x;
	if (x + s->tw < 0) { sign_place(a, s); s->lx = a->w; }
}

// ---- linhas: quadrilateros que rebatem nas bordas e deixam rastro
enum { MAXTRAIL = 20 };
struct quad { double x[4], y[4], dx[4], dy[4]; struct { double x[4], y[4]; bool on; } old[MAXTRAIL]; int at; double hue; };
struct quads { double acc; struct quad q[4]; };
static uint32_t hue(double h) { // 0 a 6
	h = fmod(h, 6);
	double x = 1 - fabs(fmod(h, 2) - 1), r = h < 1 || h >= 5 ? 1 : h < 2 || h >= 4 ? x : 0, g = h < 1 ? x : h < 3 ? 1 : h < 4 ? x : 0, b = h < 2 ? 0 : h < 3 ? x : h < 5 ? 1 : x;
	return (uint32_t)(r * 255) << 16 | (uint32_t)(g * 255) << 8 | (uint32_t)(b * 255);
}
static void quads(struct anim *a, double dt) {
	struct quads *k = a->data;
	int t = a->h > 1300 ? 2 : 1;
	k->acc += dt;
	if (k->acc > .2) k->acc = .2;
	for (const double tick = 1 / 25.; k->acc >= tick; k->acc -= tick) for (int i = 0; i < a->o.line_shapes; i++) {
		struct quad *q = &k->q[i];
		double v = (.5 + a->o.line_speed * .35) * a->h / 1000. * 4;
		q->at = (q->at + 1) % a->o.line_count;
		if (q->old[q->at].on) for (int p = 0; p < 4; p++) { int r = (p + 1) & 3; line(a, q->old[q->at].x[p], q->old[q->at].y[p], q->old[q->at].x[r], q->old[q->at].y[r], t, 0); }
		for (int p = 0; p < 4; p++) {
			q->x[p] += q->dx[p] * v; q->y[p] += q->dy[p] * v;
			if (q->x[p] < 0 || q->x[p] > a->w - 1) { q->dx[p] = (q->x[p] < 0 ? 1 : -1) * rnd(.4, 1.6); q->x[p] = q->x[p] < 0 ? 0 : a->w - 1; }
			if (q->y[p] < 0 || q->y[p] > a->h - 1) { q->dy[p] = (q->y[p] < 0 ? 1 : -1) * rnd(.4, 1.6); q->y[p] = q->y[p] < 0 ? 0 : a->h - 1; }
			q->old[q->at].x[p] = q->x[p]; q->old[q->at].y[p] = q->y[p];
		}
		q->old[q->at].on = true;
		q->hue += .02;
		for (int p = 0; p < 4; p++) { int r = (p + 1) & 3; line(a, q->x[p], q->y[p], q->x[r], q->y[r], t, hue(q->hue)); }
	}
}

// ----

struct anim *anim_new(const struct saver_opt *o, int w, int h) {
	static bool seeded;
	if (!seeded) { srandom(time(NULL)); seeded = true; }
	struct anim *a = calloc(1, sizeof *a);
	a->o = *o; a->w = w; a->h = h;
	a->tw = (w + TILE - 1) / TILE; a->th = (h + TILE - 1) / TILE;
	a->px = calloc((size_t)w * h, 4);
	a->dirty = malloc(a->tw * a->th);
	a->fps = 30;
	memset(a->dirty, 1, a->tw * a->th);
	if (!strcmp(o->kind, "stars")) {
		int n = (int)(o->star_count * 6 * sqrt((double)w * h / (1920 * 1080.)));
		if (n < 12) n = 12;
		struct sky *k = calloc(1, sizeof *k + n * sizeof *k->v);
		k->n = n;
		for (int i = 0; i < n; i++) star_new(&k->v[i], false);
		a->data = k;
	} else if (!strcmp(o->kind, "marquee")) {
		for (int i = 0; i < w * h; i++) a->px[i] = o->text_bg;
		a->data = sign_new(a);
		a->fps = 60;
	} else if (!strcmp(o->kind, "lines")) {
		struct quads *k = a->data = calloc(1, sizeof *k);
		for (int i = 0; i < 4; i++) for (int p = 0; p < 4; p++) {
			struct quad *q = &k->q[i];
			q->x[p] = rnd(0, w - 1); q->y[p] = rnd(0, h - 1);
			q->dx[p] = rnd(.4, 1.6) * (random() & 1 ? 1 : -1); q->dy[p] = rnd(.4, 1.6) * (random() & 1 ? 1 : -1);
			if (!p) q->hue = rnd(0, 6);
		}
	}
	return a;
}
void anim_step(struct anim *a, double dt) {
	if (dt > .25) dt = .25; // a tela estava apagada: segue de onde parou
	if (!strcmp(a->o.kind, "stars")) stars(a, dt);
	else if (!strcmp(a->o.kind, "marquee")) marquee(a, dt);
	else if (!strcmp(a->o.kind, "lines")) quads(a, dt);
}
void anim_free(struct anim *a) {
	if (!a) return;
	if (!strcmp(a->o.kind, "marquee")) cairo_surface_destroy(((struct sign *)a->data)->t);
	free(a->data); free(a->px); free(a->dirty);
	free(a);
}
