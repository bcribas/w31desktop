#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include "w31.h"

struct wl_shm *g_shm;
double g_zoom = 1, g_dens = 1;
bool g_smooth = true;
int g_dbl = 500;
const char *g_font = "Liberation Sans";

// ---- esquema de cores

#define CLASSIC { C_TEAL, C_WHITE, C_WHITE, C_BLACK, C_WHITE, C_BLACK, C_NAVY, C_WHITE, C_WHITE, C_BLACK, C_GRAY, C_WHITE, \
	C_BLACK, C_GRAY, C_GRAY, C_DARK, C_WHITE, C_BLACK, C_DARK, C_NAVY, C_WHITE }
const uint32_t g_col_default[S_COUNT] = CLASSIC;
uint32_t g_col[S_COUNT] = CLASSIC;
const char *const scol_key[S_COUNT] = {
	"desktop", "workspace", "window", "window-text", "menu", "menu-text", "title", "title-text", "inactive-title", "inactive-title-text", "border", "inactive-border",
	"frame", "scrollbar", "button-face", "button-shadow", "button-light", "button-text", "gray-text", "highlight", "highlight-text"
};
static void col_cb(const char *sec, const char *k, const char *v) {
	if (!strcmp(sec, "colors")) for (int i = 0; i < S_COUNT; i++) if (!strcmp(k, scol_key[i])) g_col[i] = strtoul(*v == '#' ? v + 1 : v, NULL, 16) & 0xFFFFFF;
}
void colors_load(void) {
	memcpy(g_col, g_col_default, sizeof g_col);
	char *p = config_path("colors.ini");
	ini_read(p, col_cb);
	free(p);
}

// ---- memoria compartilhada

void buf_free(struct buf *b) {
	if (!b) return;
	cairo_surface_destroy(b->cs);
	wl_buffer_destroy(b->wl);
	munmap(b->data, b->size);
	free(b);
}
static void rel_oneshot(void *d, struct wl_buffer *w) { buf_free(d); }
static void rel_keep(void *d, struct wl_buffer *w) { ((struct buf *)d)->busy = false; }
static const struct wl_buffer_listener oneshot_l = { rel_oneshot }, keep_l = { rel_keep };

struct buf *buf_new(int w, int h, uint32_t f, bool oneshot) {
	struct buf *b = calloc(1, sizeof *b);
	b->w = w;
	b->h = h;
	b->size = (size_t)w * h * 4;
	int fd = memfd_create("w31", MFD_CLOEXEC);
	if (fd < 0 || ftruncate(fd, b->size) < 0) abort();
	b->data = mmap(NULL, b->size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
	if (b->data == MAP_FAILED) abort();
	struct wl_shm_pool *p = wl_shm_create_pool(g_shm, fd, b->size);
	b->wl = wl_shm_pool_create_buffer(p, 0, w, h, w * 4, f);
	wl_shm_pool_destroy(p);
	close(fd);
	b->cs = cairo_image_surface_create_for_data(b->data,
		f == WL_SHM_FORMAT_ARGB8888 ? CAIRO_FORMAT_ARGB32 : CAIRO_FORMAT_RGB24, w, h, w * 4);
	wl_buffer_add_listener(b->wl, oneshot ? &oneshot_l : &keep_l, b);
	return b;
}

int zi(double v) { return (int)lround(v * g_zoom); }
int zp(double v) { return (int)lround(v * g_zoom * g_dens); }
double zs(double v) { return zi(v) / g_zoom; }
double zoom_parse(const char *v) { // "1.25", "2"; de 1 a 4
	double z = g_ascii_strtod(v, NULL);
	return z < 1 || z != z ? 1 : z > 4 ? 4 : z;
}

void surface_draw(struct wl_surface *s, int w, int h, double k, draw_fn fn, void *data) {
	struct buf *b = buf_new((int)lround(w * k) < 1 ? 1 : (int)lround(w * k), (int)lround(h * k) < 1 ? 1 : (int)lround(h * k), WL_SHM_FORMAT_ARGB8888, true);
	cairo_t *c = cairo_create(b->cs);
	cairo_set_antialias(c, CAIRO_ANTIALIAS_NONE);
	cairo_scale(c, g_zoom * k, g_zoom * k);
	fn(c, w / g_zoom, h / g_zoom, data);
	cairo_destroy(c);
	cairo_surface_flush(b->cs);
	wl_surface_attach(s, b->wl, 0, 0);
	wl_surface_damage_buffer(s, 0, 0, b->w, b->h);
}

// ---- primitivas

void d_rgb(cairo_t *c, uint32_t v) {
	cairo_set_source_rgb(c, (v >> 16 & 255) / 255., (v >> 8 & 255) / 255., (v & 255) / 255.);
}
// Tudo e' pedido em "pixels 3.1" e cai em pixels inteiros da tela, qualquer que seja o tamanho escolhido (125%, 150%...): as bordas
// sao arredondadas (retangulos vizinhos continuam encostados) e as linhas de 1 tem sempre a mesma grossura, t.
struct dv { double z, ox, oy; int t; };
static struct dv dv_of(cairo_t *c) {
	cairo_matrix_t m;
	cairo_get_matrix(c, &m);
	double z = m.xx > 0 ? m.xx : 1;
	int t = (int)(z + .49);
	return (struct dv){ z, m.x0, m.y0, t < 1 ? 1 : t };
}
static int DX(const struct dv *d, double x) { return (int)floor(x * d->z + d->ox + .5); }
static int DY(const struct dv *d, double y) { return (int)floor(y * d->z + d->oy + .5); }
static int DZ(const struct dv *d, double v) { return (int)lround(zi(v) * d->z / g_zoom); } // uma medida que o window manager tambem usa em pixels inteiros
static void px(cairo_t *c, const struct dv *d, uint32_t v, int x0, int y0, int x1, int y1) {
	d_rgb(c, v);
	if (x1 <= x0 || y1 <= y0) return;
	cairo_rectangle(c, (x0 - d->ox) / d->z, (y0 - d->oy) / d->z, (x1 - x0) / d->z, (y1 - y0) / d->z);
	cairo_fill(c);
}
static void px_box(cairo_t *c, const struct dv *d, uint32_t v, int x0, int y0, int x1, int y1) {
	int t = d->t;
	px(c, d, v, x0, y0, x1, y0 + t);
	px(c, d, v, x0, y1 - t, x1, y1);
	px(c, d, v, x0, y0, x0 + t, y1);
	px(c, d, v, x1 - t, y0, x1, y1);
}
void d_rect(cairo_t *c, uint32_t v, double x, double y, double w, double h) {
	struct dv d = dv_of(c);
	int x0 = DX(&d, x), y0 = DY(&d, y), x1 = DX(&d, x + w), y1 = DY(&d, y + h);
	if (w > 0 && x1 == x0) x1++;
	if (h > 0 && y1 == y0) y1++;
	px(c, &d, v, x0, y0, x1, y1);
}
void d_hline(cairo_t *c, uint32_t v, double x, double y, double w) { struct dv d = dv_of(c); int y0 = DY(&d, y); px(c, &d, v, DX(&d, x), y0, DX(&d, x + w), y0 + d.t); }
void d_vline(cairo_t *c, uint32_t v, double x, double y, double h) { struct dv d = dv_of(c); int x0 = DX(&d, x); px(c, &d, v, x0, DY(&d, y), x0 + d.t, DY(&d, y + h)); }
void d_box(cairo_t *c, uint32_t v, double x, double y, double w, double h) {
	struct dv d = dv_of(c);
	px_box(c, &d, v, DX(&d, x), DY(&d, y), DX(&d, x + w), DY(&d, y + h));
}
void d_relief(cairo_t *c, uint32_t hi, uint32_t lo, double x, double y, double w, double h) {
	struct dv d = dv_of(c);
	int x0 = DX(&d, x), y0 = DY(&d, y), x1 = DX(&d, x + w), y1 = DY(&d, y + h), t = d.t;
	px(c, &d, hi, x0, y0, x1, y0 + t);
	px(c, &d, hi, x0, y0, x0 + t, y1);
	px(c, &d, lo, x0, y1 - t, x1, y1);
	px(c, &d, lo, x1 - t, y0, x1, y1);
}

static int font_px(double z, int style) { return (int)floor((style & FT_SMALL ? 11 : 13) * z + .3); }
static PangoLayout *layout_new(cairo_t *c, const char *s, int style, double z) {
	PangoLayout *l = pango_cairo_create_layout(c);
	cairo_font_options_t *o = cairo_font_options_create();
	cairo_font_options_set_antialias(o, g_smooth ? CAIRO_ANTIALIAS_GRAY : CAIRO_ANTIALIAS_NONE);
	cairo_font_options_set_hint_style(o, g_smooth ? CAIRO_HINT_STYLE_SLIGHT : CAIRO_HINT_STYLE_FULL);
	cairo_font_options_set_hint_metrics(o, CAIRO_HINT_METRICS_ON);
	pango_cairo_context_set_font_options(pango_layout_get_context(l), o);
	cairo_font_options_destroy(o);
	PangoFontDescription *f = pango_font_description_from_string(g_font);
	if (style & FT_BOLD) pango_font_description_set_weight(f, PANGO_WEIGHT_BOLD);
	pango_font_description_set_absolute_size(f, font_px(z, style) * PANGO_SCALE);
	pango_layout_set_font_description(l, f);
	pango_font_description_free(f);
	char *t = g_utf8_make_valid(s ? s : "", -1);
	char *amp = style & FT_MNEM ? strchr(t, '&') : NULL;
	if (amp) {
		memmove(amp, amp + 1, strlen(amp));
		PangoAttrList *al = pango_attr_list_new();
		PangoAttribute *u = pango_attr_underline_new(PANGO_UNDERLINE_SINGLE);
		u->start_index = amp - t;
		u->end_index = amp - t + 1;
		pango_attr_list_insert(al, u);
		pango_layout_set_attributes(l, al);
		pango_attr_list_unref(al);
	}
	pango_layout_set_text(l, t, -1);
	g_free(t);
	if (style & (FT_WRAP2 | FT_WRAP)) {
		pango_layout_set_wrap(l, PANGO_WRAP_WORD_CHAR);
		if (style & FT_WRAP2) pango_layout_set_height(l, -2);
	} else {
		pango_layout_set_single_paragraph_mode(l, TRUE);
	}
	return l;
}

// O texto e' composto ja no tamanho final, em pixels da tela: escalar depois deixaria o espacamento torto.
void d_text(cairo_t *c, const char *s, int style, double x, double y, double w, double h, int align) {
	struct dv d = dv_of(c);
	int x0 = DX(&d, x), x1 = DX(&d, x + (w < 1 ? 1 : w)), y0 = DY(&d, y), y1 = DY(&d, y + h), th;
	cairo_save(c);
	cairo_identity_matrix(c);
	PangoLayout *l = layout_new(c, s, style, d.z);
	pango_layout_set_width(l, (x1 - x0) * PANGO_SCALE);
	if (!(style & FT_WRAP)) pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
	pango_layout_set_alignment(l, align == AL_CENTER ? PANGO_ALIGN_CENTER : align == AL_RIGHT ? PANGO_ALIGN_RIGHT : PANGO_ALIGN_LEFT);
	pango_layout_get_pixel_size(l, NULL, &th);
	cairo_move_to(c, x0, y0 + (style & (FT_WRAP2 | FT_WRAP) ? 0 : floor((y1 - y0 - th) / 2.)));
	pango_cairo_show_layout(c, l);
	g_object_unref(l);
	cairo_restore(c);
	cairo_new_path(c);
}

void d_text_size(const char *s, int style, int wrap_w, int *w, int *h) {
	static cairo_t *c;
	const double z = g_zoom * g_dens;
	if (!c) {
		cairo_surface_t *cs = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
		c = cairo_create(cs);
		cairo_surface_destroy(cs);
	}
	PangoLayout *l = layout_new(c, s, style, z);
	if (wrap_w > 0) {
		pango_layout_set_width(l, (int)lround(wrap_w * z) * PANGO_SCALE);
		if (!(style & FT_WRAP)) pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
	}
	int tw, th;
	pango_layout_get_pixel_size(l, &tw, &th);
	if (w) *w = (int)ceil(tw / z - .01);
	if (h) *h = (int)ceil(th / z - .01);
	g_object_unref(l);
}

void d_icon(cairo_t *c, cairo_surface_t *icon, double x, double y, double size) {
	if (!icon) return;
	struct dv d = dv_of(c);
	int x0 = DX(&d, x), y0 = DY(&d, y), s = (int)lround(size * d.z), w = cairo_image_surface_get_width(icon);
	cairo_save(c);
	cairo_identity_matrix(c);
	cairo_translate(c, x0, y0);
	cairo_scale(c, (double)s / w, (double)s / w);
	cairo_set_source_surface(c, icon, 0, 0);
	cairo_pattern_set_filter(cairo_get_source(c), s == w ? CAIRO_FILTER_NEAREST : CAIRO_FILTER_GOOD);
	cairo_paint(c);
	cairo_restore(c);
}

void d_button(cairo_t *c, double x, double y, double w, double h, const char *label, bool pressed, bool dflt, bool focus) {
	// contorno preto com os cantos faltando, relevo branco/cinza
	struct dv d = dv_of(c);
	int x0 = DX(&d, x), y0 = DY(&d, y), x1 = DX(&d, x + w), y1 = DY(&d, y + h), t = d.t;
	px(c, &d, COL(FRAME), x0 + t, y0, x1 - t, y0 + t);
	px(c, &d, COL(FRAME), x0 + t, y1 - t, x1 - t, y1);
	px(c, &d, COL(FRAME), x0, y0 + t, x0 + t, y1 - t);
	px(c, &d, COL(FRAME), x1 - t, y0 + t, x1, y1 - t);
	if (dflt) { x++; y++; w -= 2; h -= 2; x0 += t; y0 += t; x1 -= t; y1 -= t; px_box(c, &d, COL(FRAME), x0, y0, x1, y1); }
	px(c, &d, COL(FACE), x0 + t, y0 + t, x1 - t, y1 - t);
	if (pressed) {
		px(c, &d, COL(SHADOW), x0 + t, y0 + t, x1 - t, y0 + 2 * t);
		px(c, &d, COL(SHADOW), x0 + t, y0 + t, x0 + 2 * t, y1 - t);
	} else {
		for (int i = t; i <= 2 * t; i += t) {
			px(c, &d, COL(LIGHT), x0 + i, y0 + i, x1 - i, y0 + i + t);
			px(c, &d, COL(LIGHT), x0 + i, y0 + i, x0 + i + t, y1 - i);
			px(c, &d, COL(SHADOW), x0 + i, y1 - i - t, x1 - i, y1 - i);
			px(c, &d, COL(SHADOW), x1 - i - t, y0 + i, x1 - i, y1 - i);
		}
	}
	int o = pressed ? 1 : 0;
	d_rgb(c, COL(BTNTEXT));
	d_text(c, label, FT_BOLD | FT_SMALL | FT_MNEM, x + 4 + o, y + o, w - 8, h, AL_CENTER);
	if (focus) d_dots(c, x + 5 + o, y + 4 + o, w - 10, h - 8);
}

static void arrow(cairo_t *c, const struct dv *d, uint32_t v, double cx, double cy, int n, char dir) { // cx, cy: o centro, em pixels da tela
	int h = (int)lround(n * d->z), w = 2 * h - 1;
	bool side = dir == 'l' || dir == 'r';
	int x0 = (int)floor(cx - (side ? h : w) / 2. + .5), y0 = (int)floor(cy - (side ? w : h) / 2. + .5);
	for (int i = 0; i < h; i++) { // da ponta para a base
		int at = dir == 'u' || dir == 'l' ? i : h - 1 - i, in = h - 1 - i, len = 2 * i + 1;
		if (side) px(c, d, v, x0 + at, y0 + in, x0 + at + 1, y0 + in + len);
		else px(c, d, v, x0 + in, y0 + at, x0 + in + len, y0 + at + 1);
	}
}
void d_arrow(cairo_t *c, uint32_t v, double cx, double cy, int n, char dir) { struct dv d = dv_of(c); arrow(c, &d, v, cx * d.z + d.ox, cy * d.z + d.oy, n, dir); }

static void small_button(cairo_t *c, const struct dv *d, int x0, int y0, int x1, int y1, bool pressed) {
	int t = d->t;
	px(c, d, COL(FACE), x0, y0, x1, y1);
	px(c, d, pressed ? COL(SHADOW) : COL(LIGHT), x0, y0, x1, y0 + t);
	px(c, d, pressed ? COL(SHADOW) : COL(LIGHT), x0, y0, x0 + t, y1);
	if (pressed) return;
	px(c, d, COL(SHADOW), x0 + t, y1 - 2 * t, x1, y1);
	px(c, d, COL(SHADOW), x1 - 2 * t, y0 + t, x1, y1);
}

void d_scrollbar(cairo_t *c, double x, double y, double h, int pos, int page, int total) {
	struct dv d = dv_of(c);
	int t = d.t, x0 = DX(&d, x - 1), x1 = DX(&d, x + 18), y0 = DY(&d, y - 1), y1 = DY(&d, y + h + 1);
	px_box(c, &d, COL(FRAME), x0, y0, x1, y1);
	x0 += t; y0 += t; x1 -= t; y1 -= t;
	const int s = x1 - x0;
	const double mid = x0 + s / 2. - .5 * d.z;
	px(c, &d, COL(SCROLL), x0, y0, x1, y1);
	small_button(c, &d, x0, y0, x1, y0 + s, false);
	arrow(c, &d, COL(BTNTEXT), mid, y0 + 8 * d.z, 4, 'u');
	small_button(c, &d, x0, y1 - s, x1, y1, false);
	arrow(c, &d, COL(BTNTEXT), mid, y1 - s + 8 * d.z, 4, 'd');
	px(c, &d, COL(FRAME), x0, y0 + s, x1, y0 + s + t);
	px(c, &d, COL(FRAME), x0, y1 - s - t, x1, y1 - s);
	if (total <= page) return;
	int track = y1 - y0 - 3 * s - 2 * t, ty = y0 + s + t + (int)((double)track * pos / (total - page));
	small_button(c, &d, x0, ty, x1, ty + s, false);
	px(c, &d, COL(FRAME), x0, ty - t, x1, ty);
	px(c, &d, COL(FRAME), x0, ty + s, x1, ty + s + t);
}

void d_hscrollbar(cairo_t *c, double x, double y, double w, int pos, int page, int total) {
	struct dv d = dv_of(c);
	int t = d.t, x0 = DX(&d, x - 1), x1 = DX(&d, x + w + 1), y0 = DY(&d, y - 1), y1 = DY(&d, y + 18);
	px_box(c, &d, COL(FRAME), x0, y0, x1, y1);
	x0 += t; y0 += t; x1 -= t; y1 -= t;
	const int s = y1 - y0;
	const double mid = y0 + s / 2.;
	px(c, &d, COL(SCROLL), x0, y0, x1, y1);
	small_button(c, &d, x0, y0, x0 + s, y1, false);
	arrow(c, &d, COL(BTNTEXT), x0 + 8 * d.z, mid, 4, 'l');
	small_button(c, &d, x1 - s, y0, x1, y1, false);
	arrow(c, &d, COL(BTNTEXT), x1 - s + 9 * d.z, mid, 4, 'r');
	px(c, &d, COL(FRAME), x0 + s, y0, x0 + s + t, y1);
	px(c, &d, COL(FRAME), x1 - s - t, y0, x1 - s, y1);
	if (total <= page) return;
	int track = x1 - x0 - 3 * s - 2 * t, tx = x0 + s + t + (int)((double)track * pos / (total - page));
	small_button(c, &d, tx, y0, tx + s, y1, false);
	px(c, &d, COL(FRAME), tx - t, y0, tx, y1);
	px(c, &d, COL(FRAME), tx + s, y0, tx + s + t, y1);
}
void d_progress(cairo_t *c, double x, double y, double w, double h, double fr, uint32_t fill, int style) {
	char *t = fmt("%d%%", (int)(fr * 100 + 1e-6));
	d_box(c, COL(WINDOWTEXT), x, y, w, h);
	for (int half = 0; half < 2; half++) { // o numero troca de cor onde a barra passa
		cairo_save(c);
		double f = floor((w - 2) * (fr > 1 ? 1 : fr));
		if (half) cairo_rectangle(c, x + 1, y + 1, f, h - 2); else cairo_rectangle(c, x + 1 + f, y + 1, w - 2 - f, h - 2);
		cairo_clip(c);
		if (half) d_rect(c, fill, x, y, w, h);
		d_rgb(c, half ? COL(HILITETEXT) : COL(WINDOWTEXT));
		d_text(c, t, style, x, y, w, h, AL_CENTER);
		cairo_restore(c);
	}
	free(t);
}
void d_check(cairo_t *c, double x, double y, bool on) {
	struct dv d = dv_of(c);
	int t = d.t, x0 = DX(&d, x), y0 = DY(&d, y), n = (int)lround(13 * d.z);
	px(c, &d, COL(WINDOW), x0, y0, x0 + n, y0 + n);
	px_box(c, &d, COL(WINDOWTEXT), x0, y0, x0 + n, y0 + n);
	x0 += t; y0 += t; n -= 2 * t;
	for (int j = 0; on && j < n; j++) {
		int a = (int)lround((double)j * (n - t) / (n - 1));
		px(c, &d, COL(WINDOWTEXT), x0 + a, y0 + j, x0 + a + t, y0 + j + 1);
		px(c, &d, COL(WINDOWTEXT), x0 + n - a - t, y0 + j, x0 + n - a, y0 + j + 1);
	}
}
void d_dots(cairo_t *c, double x, double y, double w, double h) {
	struct dv d = dv_of(c);
	cairo_pattern_t *src = cairo_pattern_reference(cairo_get_source(c)); // na cor corrente
	int t = d.t, x0 = DX(&d, x), y0 = DY(&d, y), x1 = DX(&d, x + w), y1 = DY(&d, y + h);
	cairo_save(c);
	cairo_identity_matrix(c);
	for (int i = x0; i < x1; i += 2 * t) { cairo_rectangle(c, i, y0, t, t); cairo_rectangle(c, i, y1 - t, t, t); }
	for (int i = y0; i < y1; i += 2 * t) { cairo_rectangle(c, x0, i, t, t); cairo_rectangle(c, x1 - t, i, t, t); }
	cairo_set_fill_rule(c, CAIRO_FILL_RULE_WINDING);
	cairo_fill(c);
	cairo_restore(c);
	cairo_set_source(c, src);
	cairo_pattern_destroy(src);
}
void d_art(cairo_t *c, double x, double y, int w, int h, uint32_t (*at)(const void *d, int x, int y), const void *data) { // desenho em pixels; at: 0xAARRGGBB
	struct dv d = dv_of(c);
	int k = (int)ceil(d.z - .001);
	if (k < 1) k = 1;
	cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w * k, h * k); // no multiplo inteiro acima, e reduzido: nenhum ponto fica maior que o vizinho
	uint32_t *p = (uint32_t *)cairo_image_surface_get_data(s);
	int st = cairo_image_surface_get_stride(s) / 4;
	for (int j = 0; j < h * k; j++) for (int i = 0; i < w * k; i++) p[j * st + i] = at(data, i / k, j / k);
	cairo_surface_mark_dirty(s);
	int x0 = DX(&d, x), y0 = DY(&d, y), W = (int)lround(w * d.z), H = (int)lround(h * d.z);
	cairo_save(c);
	cairo_identity_matrix(c);
	cairo_translate(c, x0, y0);
	cairo_scale(c, (double)W / (w * k), (double)H / (h * k));
	cairo_set_source_surface(c, s, 0, 0);
	cairo_pattern_set_filter(cairo_get_source(c), W == w * k ? CAIRO_FILTER_NEAREST : CAIRO_FILTER_BEST);
	cairo_paint(c);
	cairo_restore(c);
	cairo_surface_destroy(s);
}

char mnemonic(const char *label) {
	const unsigned char *a = label ? (const unsigned char *)strchr(label, '&') : NULL;
	if (a && a[1] == 0xC3 && a[2] >= 0x80) { // "&Ícones": a letra sem o acento, que e' a tecla que existe
		static const char plain[] = "aaaaaaaceeeeiiiidnooooo*ouuuuyts";
		return plain[a[2] & 0x1F];
	}
	return a && a[1] ? tolower(a[1]) : 0;
}

// ---- moldura

void d_frame(cairo_t *c, double W, double H, const char *title, int fl, int pressed) {
	const bool act = fl & FR_ACTIVE, max = fl & FR_MAXIMIZED, dlg = fl & FR_DIALOG;
	const struct dv d = dv_of(c);
	const int t = d.t, x0 = DX(&d, 0), y0 = DY(&d, 0), x1 = DX(&d, W), y1 = DY(&d, H), b = max ? 0 : DZ(&d, FR_B), T = DZ(&d, FR_T), s = T - t, xb = x0 + b, yb = y0 + b;
	const uint32_t bar = act ? COL(TITLE) : COL(ITITLE);
	if (!max) {
		px(c, &d, COL(FRAME), x0, y0, x1, y1);
		px(c, &d, dlg ? bar : act ? COL(BORDER) : COL(IBORDER), x0 + t, y0 + t, x1 - t, y1 - t);
		if (!(fl & (FR_FIXED | FR_DIALOG))) { // entalhes dos cantos
			const int k = b + T;
			for (int i = 0; i < 2; i++) {
				int nx = i ? x1 - k : x0 + k, ny = i ? y1 - k : y0 + k;
				px(c, &d, COL(FRAME), nx, y0, nx + t, y0 + b);
				px(c, &d, COL(FRAME), nx, y1 - b, nx + t, y1);
				px(c, &d, COL(FRAME), x0, ny, x0 + b, ny + t);
				px(c, &d, COL(FRAME), x1 - b, ny, x1, ny + t);
			}
		}
		px_box(c, &d, COL(FRAME), xb - t, yb - t, x1 - b + t, y1 - b + t);
	}
	px(c, &d, bar, xb, yb, x1 - b, yb + s);
	px(c, &d, COL(FRAME), xb, yb + s, x1 - b, yb + T);
	// caixa do menu de controle
	px(c, &d, pressed == Z_MENU ? COL(SHADOW) : COL(FACE), xb, yb, xb + s, yb + s);
	px(c, &d, COL(FRAME), xb + s, yb, xb + s + t, yb + s);
	const int gx = xb + (int)lround(3 * d.z), gy = yb + (int)lround(7 * d.z), gw = (int)lround(12 * d.z), gh = (int)lround(3 * d.z);
	px(c, &d, COL(SHADOW), gx + t, gy + t, gx + gw + t, gy + gh + t);
	px(c, &d, COL(FRAME), gx, gy, gx + gw, gy + gh);
	px(c, &d, COL(LIGHT), gx + t, gy + t, gx + gw - t, gy + gh - t);
	int r = x1 - b;
	const double mid = 8.5 * d.z;
	if (fl & FR_HASMAX) {
		r -= s;
		int o = pressed == Z_MAX ? t : 0;
		small_button(c, &d, r, yb, r + s, yb + s, o);
		if (max) {
			arrow(c, &d, COL(BTNTEXT), r + mid + o, yb + 5 * d.z + o, 4, 'u');
			arrow(c, &d, COL(BTNTEXT), r + mid + o, yb + 11 * d.z + o, 4, 'd');
		} else {
			arrow(c, &d, COL(BTNTEXT), r + mid + o, yb + 8 * d.z + o, 4, 'u');
		}
		r -= t;
		px(c, &d, COL(FRAME), r, yb, r + t, yb + s);
	}
	if (fl & FR_HASMIN) {
		r -= s;
		int o = pressed == Z_MIN ? t : 0;
		small_button(c, &d, r, yb, r + s, yb + s, o);
		arrow(c, &d, COL(BTNTEXT), r + mid + o, yb + 9 * d.z + o, 4, 'd');
		r -= t;
		px(c, &d, COL(FRAME), r, yb, r + t, yb + s);
	}
	d_rgb(c, act ? COL(TITLETEXT) : COL(ITITLETEXT));
	// centrado na barra inteira quando couber, como no original
	#define LG(v) ((v) / d.z)
	double by = LG(yb - d.oy), sh = LG(s), l = LG(xb + s + t - d.ox), rr = LG(r - d.ox), B = LG(b);
	int need;
	d_text_size(title, FT_BOLD, 0, &need, NULL);
	double side = fmax(l - B, W - B - rr), full = W - 2 * B - 2 * side - 4;
	if (need <= full) d_text(c, title, FT_BOLD, B + side + 2, by, full, sh, AL_CENTER);
	else d_text(c, title, FT_BOLD, l + 3, by, rr - l - 6, sh, AL_CENTER);
	#undef LG
}

int frame_zone(double W, double H, double x, double y, int fl) {
	const double b = fl & FR_MAXIMIZED ? 0 : FR_B, s = FR_S, k = b + FR_T;
	const double in = fl & FR_MAXIMIZED ? 0 : 2; // os 2 pontos de dentro da borda ja contam como a caixa de controle: e' um alvo pequeno
	if (x >= b - in && y >= b - in && x < b + s + 1 && y < b + FR_T) return Z_MENU;
	if (x < b || y < b || x >= W - b || y >= H - b) {
		if (fl & (FR_FIXED | FR_DIALOG)) return Z_TITLE;
		int e = (y < b ? 1 : 0) | (y >= H - b ? 2 : 0) | (x < b ? 4 : 0) | (x >= W - b ? 8 : 0);
		if (e & 3) e |= x < k ? 4 : x >= W - k ? 8 : 0;
		if (e & 12) e |= y < k ? 1 : y >= H - k ? 2 : 0;
		return Z_EDGE | e;
	}
	if (y >= b + FR_T) return Z_NONE;
	if (x < b + s + 1) return Z_MENU;
	double r = W - b;
	if (fl & FR_HASMAX) { r -= s + 1; if (x >= r) return Z_MAX; }
	if (fl & FR_HASMIN) { r -= s + 1; if (x >= r) return Z_MIN; }
	return Z_TITLE;
}
