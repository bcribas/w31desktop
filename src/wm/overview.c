// Overview: todos os desktops lado a lado, com miniaturas ao vivo.
#include <math.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include "wm.h"

struct handle { struct ext_foreign_toplevel_handle_v1 *h; char *ident; struct wl_list link; };
static struct wl_list handles = { &handles, &handles };

static struct {
	struct surf *s, *ghost;
	struct buf *buf[2];
	uint64_t need[2];          // celulas a redesenhar em cada buffer (bit = desktop)
	bool full[2];              // buffer inteiro
	bool layout;               // refazer a grade
	bool waiting;              // aguardando frame callback
	int cols, rows, sel, n;
	double k;                  // escala das miniaturas
	double d;                  // pixels de verdade por pixel logico
	int cw, ch, gx, gy, x0, y0; // tamanho da celula, passo e origem da grade
	struct rect bb;            // area coberta por todos os monitores
	struct win *press;
	int press_desk, dx, dy;
	int ins;                   // soltar aqui abre um desktop novo antes deste; -1: nao
	bool press_side;           // a marca fica a direita da celula de antes (muda no fim de uma linha da grade)
	double px, py;
	uint32_t hold;             // esperando as miniaturas do desktop atual, ate este instante
	struct { bool on, close; uint32_t t0, last; int desk; double x, y, k; } z; // a camera; close: afastou, agora volta para um desktop
	cairo_surface_t *bg;       // o fundo da mesa no tamanho da celula
} ov;
enum { GAP = 28, LABEL = 22 };

bool overview_active(void) { return ov.s && !ov.z.close; }

// ---- captura das janelas

static void cap_stop(struct win *w) {
	if (w->cfr) ext_image_copy_capture_frame_v1_destroy(w->cfr);
	if (w->cses) ext_image_copy_capture_session_v1_destroy(w->cses);
	if (w->csrc) ext_image_capture_source_v1_destroy(w->csrc);
	buf_free(w->cbuf);
	w->cfr = NULL; w->cses = NULL; w->csrc = NULL; w->cbuf = NULL;
	w->cnext = 0;
	w->cw = w->ch = 0;
}

static void cell_dirty(int desk) {
	uint64_t m = desk == STICKY ? ~0ull : 1ull << desk;
	ov.need[0] |= m;
	ov.need[1] |= m;
}

// Reduz a captura para o tamanho da miniatura com media de ate 4x4 amostras por pixel.
static void make_thumb(struct win *w) {
	int tw = (int)round(w->w * ov.k * ov.d), th = (int)round(w->h * ov.k * ov.d);
	if (tw < 1 || th < 1 || !w->cbuf) return;
	if (!w->thumb || cairo_image_surface_get_width(w->thumb) != tw || cairo_image_surface_get_height(w->thumb) != th) {
		if (w->thumb) cairo_surface_destroy(w->thumb);
		w->thumb = cairo_image_surface_create(CAIRO_FORMAT_RGB24, tw, th);
	}
	// alguns apps (Firefox) entregam a captura com sobra em cima e a esquerda: usa o canto inferior direito
	double f = ov.d > 1 && w->cbuf->w >= (int)(w->w * ov.d) ? ov.d : 1; // num monitor com escala a captura vem em pixels de verdade
	int fw = (int)(w->w * f), fh = (int)(w->h * f), ox = w->cbuf->w > fw ? w->cbuf->w - fw : 0, oy = w->cbuf->h > fh ? w->cbuf->h - fh : 0;
	int sw = w->cbuf->w - ox, sh = w->cbuf->h - oy, ss = w->cbuf->w, ds = cairo_image_surface_get_stride(w->thumb) / 4;
	const uint32_t *src = (const uint32_t *)w->cbuf->data + (size_t)oy * ss + ox;
	cairo_surface_flush(w->thumb);
	uint32_t *dst = (uint32_t *)cairo_image_surface_get_data(w->thumb);
	int *xs = malloc(sizeof(int) * tw * 4);
	for (int i = 0; i < tw * 4; i++) xs[i] = (int)((i + .5) * sw / (tw * 4));
	for (int y = 0; y < th; y++) {
		const uint32_t *row[4];
		for (int j = 0; j < 4; j++) row[j] = src + (size_t)((y * 4 + j + .5) * sh / (th * 4)) * ss;
		for (int x = 0; x < tw; x++) {
			uint32_t rb = 0, g = 0;
			for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
				uint32_t p = row[j][xs[x * 4 + i]];
				rb += p & 0xFF00FF;
				g += p >> 8 & 0xFF;
			}
			dst[y * ds + x] = (rb >> 4 & 0xFF00FF) | (g >> 4) << 8;
		}
	}
	free(xs);
	if (w->cfmt == WL_SHM_FORMAT_XBGR8888 || w->cfmt == WL_SHM_FORMAT_ABGR8888)
		for (int i = 0; i < ds * th; i++) dst[i] = (dst[i] & 0xFF00) | (dst[i] >> 16 & 0xFF) | (dst[i] & 0xFF) << 16;
	cairo_surface_mark_dirty(w->thumb);
	cell_dirty(w->desk);
}

static void fr_transform(void *d, struct ext_image_copy_capture_frame_v1 *f, uint32_t t) {}
static void fr_damage(void *d, struct ext_image_copy_capture_frame_v1 *f, int32_t x, int32_t y, int32_t w, int32_t h) {}
static void fr_time(void *d, struct ext_image_copy_capture_frame_v1 *f, uint32_t a, uint32_t b, uint32_t c) {}
static void fr_ready(void *d, struct ext_image_copy_capture_frame_v1 *f) {
	struct win *w = d;
	ext_image_copy_capture_frame_v1_destroy(f);
	w->cfr = NULL;
	make_thumb(w);
	w->cnext = now_ms() + 1000 / conf.fps; // o proximo quadro so chega quando a janela mudar
	if (!w->cnext) w->cnext = 1;
}
static void fr_failed(void *d, struct ext_image_copy_capture_frame_v1 *f, uint32_t why) {
	struct win *w = d;
	ext_image_copy_capture_frame_v1_destroy(f);
	w->cfr = NULL;
	w->cnext = now_ms() + 500;
}
static const struct ext_image_copy_capture_frame_v1_listener fr_l = { fr_transform, fr_damage, fr_time, fr_ready, fr_failed };

static void cap_frame(struct win *w) {
	w->cnext = 0;
	if (w->cfr || !w->cses || !w->cbuf) return;
	w->cfr = ext_image_copy_capture_session_v1_create_frame(w->cses);
	ext_image_copy_capture_frame_v1_add_listener(w->cfr, &fr_l, w);
	ext_image_copy_capture_frame_v1_attach_buffer(w->cfr, w->cbuf->wl);
	ext_image_copy_capture_frame_v1_damage_buffer(w->cfr, 0, 0, w->cbuf->w, w->cbuf->h);
	ext_image_copy_capture_frame_v1_capture(w->cfr);
}

static void ss_size(void *d, struct ext_image_copy_capture_session_v1 *s, uint32_t a, uint32_t b) { struct win *w = d; w->cw = a; w->ch = b; }
static int fmt_rank(uint32_t f) { // 0: nao serve; as GPUs costumam oferecer so XBGR
	return f == WL_SHM_FORMAT_XRGB8888 ? 4 : f == WL_SHM_FORMAT_ARGB8888 ? 3 : f == WL_SHM_FORMAT_XBGR8888 ? 2 : f == WL_SHM_FORMAT_ABGR8888 ? 1 : 0;
}
static void ss_shm(void *d, struct ext_image_copy_capture_session_v1 *s, uint32_t f) {
	struct win *w = d;
	if (fmt_rank(f) > fmt_rank(w->cfmt)) w->cfmt = f;
}
static void ss_dev(void *d, struct ext_image_copy_capture_session_v1 *s, struct wl_array *a) {}
static void ss_fmt(void *d, struct ext_image_copy_capture_session_v1 *s, uint32_t f, struct wl_array *m) {}
static void ss_done(void *d, struct ext_image_copy_capture_session_v1 *s) {
	struct win *w = d;
	if (w->cw < 1 || w->ch < 1 || !fmt_rank(w->cfmt)) return;
	if (w->cbuf && w->cbuf->w == w->cw && w->cbuf->h == w->ch) return;
	if (w->cfr) { ext_image_copy_capture_frame_v1_destroy(w->cfr); w->cfr = NULL; }
	buf_free(w->cbuf);
	w->cbuf = buf_new(w->cw, w->ch, w->cfmt, false);
	cap_frame(w);
}
static void ss_stop(void *d, struct ext_image_copy_capture_session_v1 *s) { cap_stop(d); }
static const struct ext_image_copy_capture_session_v1_listener ss_l = { ss_size, ss_shm, ss_dev, ss_fmt, ss_done, ss_stop };

static void cap_start(struct win *w) {
	struct handle *h;
	if (w->cses || !wm.ccm || !wm.csm || !w->ident) return;
	wl_list_for_each(h, &handles, link) {
		if (!h->ident || strcmp(h->ident, w->ident)) continue;
		w->cfmt = UINT32_MAX;
		w->csrc = ext_foreign_toplevel_image_capture_source_manager_v1_create_source(wm.csm, h->h);
		w->cses = ext_image_copy_capture_manager_v1_create_session(wm.ccm, w->csrc, 0);
		ext_image_copy_capture_session_v1_add_listener(w->cses, &ss_l, w);
		return;
	}
}

// ---- lista de toplevels: so serve para achar a fonte de captura pelo identificador

static void h_closed(void *d, struct ext_foreign_toplevel_handle_v1 *t) {
	struct handle *h = d;
	wl_list_remove(&h->link);
	ext_foreign_toplevel_handle_v1_destroy(t);
	free(h->ident);
	free(h);
}
static void h_done(void *d, struct ext_foreign_toplevel_handle_v1 *t) { ov.layout = ov.s != NULL; }
static void h_str(void *d, struct ext_foreign_toplevel_handle_v1 *t, const char *s) {}
static void h_ident(void *d, struct ext_foreign_toplevel_handle_v1 *t, const char *s) { setstr(&((struct handle *)d)->ident, s); }
static const struct ext_foreign_toplevel_handle_v1_listener h_l = { h_closed, h_done, h_str, h_str, h_ident };
static void ftl_new(void *d, struct ext_foreign_toplevel_list_v1 *l, struct ext_foreign_toplevel_handle_v1 *t) {
	struct handle *h = calloc(1, sizeof *h);
	h->h = t;
	wl_list_insert(&handles, &h->link);
	ext_foreign_toplevel_handle_v1_add_listener(t, &h_l, h);
}
static void ftl_fin(void *d, struct ext_foreign_toplevel_list_v1 *l) {}
static const struct ext_foreign_toplevel_list_v1_listener ftl_l = { ftl_new, ftl_fin };
void overview_init(void) { // logo apos o bind, para nao perder as janelas que ja existem
	ext_foreign_toplevel_list_v1_add_listener(wm.ftl, &ftl_l, NULL);
}

// ---- grade

static void relayout(void) {
	ov.layout = false;
	ov.bb = outputs_bbox();
	ov.n = wm.ndesk;
	if (ov.sel >= ov.n) ov.sel = ov.n - 1;
	double best = 0, old = ov.k;
	int lab = zi(LABEL);
	for (int c = 1; c <= ov.n; c++) { // numero de colunas que deixa as miniaturas maiores
		int r = (ov.n + c - 1) / c;
		double kw = (double)(ov.s->w - GAP * (c + 1)) / c / ov.bb.w, kh = (double)(ov.s->h - (GAP + lab) * r - GAP) / r / ov.bb.h;
		double k = kw < kh ? kw : kh;
		if (k > best) { best = k; ov.cols = c; ov.rows = r; }
	}
	ov.k = best > .6 ? .6 : best;
	ov.cw = (int)(ov.bb.w * ov.k);
	ov.ch = (int)(ov.bb.h * ov.k);
	ov.gx = ov.cw + GAP;
	ov.gy = ov.ch + GAP + lab;
	ov.x0 = (ov.s->w - (ov.cols * ov.gx - GAP)) / 2;
	ov.y0 = (ov.s->h - (ov.rows * ov.gy - GAP)) / 2;
	ov.full[0] = ov.full[1] = true;
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) {
		if (w->bar) continue;
		cap_start(w);
		if (ov.k != old && w->cbuf && !w->cfr) make_thumb(w);
	}
}
static struct rect cell(int d) { return (struct rect){ ov.x0 + d % ov.cols * ov.gx, ov.y0 + d / ov.cols * ov.gy, ov.cw, ov.ch }; }
static int cell_at(double x, double y) {
	for (int d = 0; d < ov.n; d++) {
		struct rect r = cell(d);
		if (x >= r.x - GAP / 2 && x < r.x + r.w + GAP / 2 && y >= r.y - GAP / 2 && y < r.y + r.h + GAP / 2 + zi(LABEL)) return d;
	}
	return -1;
}
// Entre duas celulas (o vao e mais um pouco de cada lado): a posicao que um desktop novo teria ali. -1: nao e' um vao.
static int gap_at(double x, double y) {
	int d = cell_at(x, y), near = ov.cw / 12 > GAP / 2 ? ov.cw / 12 : GAP / 2;
	if (d < 0) return -1;
	struct rect r = cell(d);
	int p = x < r.x + near ? d : x >= r.x + r.w - near ? d + 1 : -1;
	return p >= ov.n - 1 ? -1 : p; // junto ao vazio do fim, e' ele mesmo
}
static void draw_ins(cairo_t *c) { // a marca de onde o desktop novo vai entrar
	if (ov.ins < 0) return;
	bool tail = ov.ins % ov.cols == 0 && ov.ins > 0 && ov.press_side; // fim da linha de cima
	struct rect r = cell(tail ? ov.ins - 1 : ov.ins);
	int x = tail ? r.x + r.w + GAP / 2 : r.x - GAP / 2;
	d_rect(c, C_BLACK, x - 5, r.y - 1, 10, r.h + 2);
	d_rect(c, 0xFFFF00, x - 4, r.y, 8, r.h);
}
// Retangulo da janela dentro da celula (com moldura), ou do icone se minimizada.
static struct rect mini(struct win *w, struct rect c) {
	int x, y, W, H, b, t;
	if (w->min) {
		x = w->ix; y = w->iy; W = zi(76); H = zi(66);
	} else if (w->full) {
		x = w->x; y = w->y; W = w->w; H = w->h;
		struct output *o = output_at(x + W / 2, y + H / 2);
		if (o) { x = o->r.x; y = o->r.y; }
	} else {
		frame_size(w, &b, &t);
		x = w->x - b; y = w->y - b - t; W = w->w + 2 * b; H = w->h + 2 * b + t;
	}
	return (struct rect){ c.x + (int)((x - ov.bb.x) * ov.k), c.y + (int)((y - ov.bb.y) * ov.k), (int)(W * ov.k), (int)(H * ov.k) };
}
static struct win *win_at(int d, double x, double y) {
	struct win *w;
	struct rect c = cell(d);
	wl_list_for_each_reverse(w, &wm.wins, link) {
		if ((w->desk != d && w->desk != STICKY) || !w->w || w->bar) continue;
		struct rect r = mini(w, c);
		if (x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) return w;
	}
	return NULL;
}

static cairo_surface_t *cell_bg(void) { // papel de parede e padrao, uma vez so
	int W = (int)ceil(ov.cw * ov.d), H = (int)ceil(ov.ch * ov.d);
	if (ov.bg && cairo_image_surface_get_width(ov.bg) == W && cairo_image_surface_get_height(ov.bg) == H) return ov.bg;
	overview_bg();
	ov.bg = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
	cairo_t *c = cairo_create(ov.bg);
	struct output *o;
	d_rect(c, conf.desktop, 0, 0, W, H);
	wl_list_for_each(o, &wm.outputs, link) {
		double k = ov.k * ov.d;
		cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, (int)ceil(o->r.w * k), (int)ceil(o->r.h * k));
		cairo_t *x = cairo_create(s);
		cairo_scale(x, k, k);
		bg_paint(x, o->r.w, o->r.h);
		cairo_destroy(x);
		cairo_set_source_surface(c, s, (int)((o->r.x - ov.bb.x) * k), (int)((o->r.y - ov.bb.y) * k));
		cairo_paint(c);
		cairo_surface_destroy(s);
	}
	cairo_destroy(c);
	return ov.bg;
}
void overview_bg(void) { if (ov.bg) cairo_surface_destroy(ov.bg); ov.bg = NULL; }

static void draw_mini(cairo_t *c, struct win *w, struct rect r) {
	cairo_surface_t *ic = icon_for_app(w->app);
	if (w->min) {
		double s = zi(32) * ov.k;
		if (s < 14) s = 14;
		cairo_save(c);
		cairo_translate(c, r.x + (r.w - s) / 2, r.y);
		cairo_scale(c, s / cairo_image_surface_get_width(ic), s / cairo_image_surface_get_width(ic));
		cairo_set_source_surface(c, ic, 0, 0);
		cairo_paint(c);
		cairo_restore(c);
		return;
	}
	int b, t;
	frame_size(w, &b, &t);
	int tb = w->full ? 0 : (int)ceil((b + t) * ov.k), sb = w->full || !b ? 0 : (int)ceil(b * ov.k);
	bool act = w == wm.focus;
	d_rect(c, COL(FRAME), r.x - 1, r.y - 1, r.w + 2, r.h + 2);
	if (tb) {
		d_rect(c, act ? COL(BORDER) : COL(IBORDER), r.x, r.y, r.w, r.h);
		d_rect(c, act ? COL(TITLE) : COL(ITITLE), r.x + sb, r.y + sb, r.w - 2 * sb, tb - sb);
	}
	int x = r.x + sb, y = r.y + tb, iw = r.w - 2 * sb, ih = r.h - tb - sb;
	if (iw < 1 || ih < 1) return;
	cairo_save(c);
	cairo_rectangle(c, x, y, iw, ih);
	cairo_clip(c);
	if (w->thumb) {
		double kx = (double)iw / cairo_image_surface_get_width(w->thumb), ky = (double)ih / cairo_image_surface_get_height(w->thumb);
		cairo_translate(c, x, y);
		cairo_scale(c, kx, ky);
		cairo_set_source_surface(c, w->thumb, 0, 0);
		cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_BILINEAR);
		cairo_paint(c);
	} else {
		d_rect(c, COL(WINDOW), x, y, iw, ih);
		cairo_set_source_surface(c, ic, x + (iw - cairo_image_surface_get_width(ic)) / 2, y + (ih - cairo_image_surface_get_height(ic)) / 2);
		cairo_paint(c);
	}
	cairo_restore(c);
}

static void draw_cell(cairo_t *c, int d) {
	struct rect r = cell(d);
	const int g = GAP / 2 - 2, lab = zi(LABEL);
	cairo_save(c);
	cairo_rectangle(c, r.x - g, r.y - g, r.w + 2 * g, r.h + 2 * g + lab);
	cairo_clip(c);
	d_rect(c, C_DARK, r.x - g, r.y - g, r.w + 2 * g, r.h + 2 * g + lab);
	bool cur = d == wm.cur, sel = d == ov.sel;
	if (sel) d_rect(c, COL(HILITE), r.x - 7, r.y - 7, r.w + 14, r.h + 14 + lab);
	d_rect(c, COL(FRAME), r.x - 1, r.y - 1, r.w + 2, r.h + 2);
	cairo_save(c);
	cairo_rectangle(c, r.x, r.y, r.w, r.h);
	cairo_clip(c);
	cairo_save(c);
	cairo_translate(c, r.x, r.y);
	cairo_scale(c, 1 / ov.d, 1 / ov.d);
	cairo_set_source_surface(c, cell_bg(), 0, 0);
	cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_NEAREST);
	cairo_paint(c);
	cairo_restore(c);
	struct win *w;
	int count = 0;
	wl_list_for_each(w, &wm.wins, link) if (w->w && w->min && (w->desk == d || w->desk == STICKY)) { draw_mini(c, w, mini(w, r)); count++; }
	wl_list_for_each(w, &wm.wins, link) if (w->w && !w->bar && !w->min && w != ov.press && (w->desk == d || w->desk == STICKY)) { draw_mini(c, w, mini(w, r)); count++; }
	cairo_restore(c);
	char *t = d == ov.n - 1 && !count ? fmt("%d - %s", d + 1, _("New", "Novo")) : cur ? fmt("%d - %s", d + 1, _("Current", "Atual")) : fmt("%d", d + 1);
	cairo_save(c);
	cairo_translate(c, r.x, r.y + r.h + 3);
	cairo_scale(c, g_zoom, g_zoom);
	d_rgb(c, C_WHITE);
	d_text(c, t, FT_BOLD, 0, 0, (double)r.w / g_zoom, LABEL - 4, AL_CENTER);
	cairo_restore(c);
	free(t);
	cairo_restore(c);
}

static struct wl_callback *frame_cb;
static void on_frame(void *d, struct wl_callback *cb, uint32_t t) { wl_callback_destroy(cb); frame_cb = NULL; ov.waiting = false; }
static const struct wl_callback_listener frame_l = { on_frame };

// A camera: que pedaco da grade enche o monitor. O compositor estica; aqui nao se redesenha nada.
static void camera(double t) { // 0: so a celula; 1: a grade inteira
	double e = anim_ease(t);
	struct rect r = cell(ov.z.desk);
	double x = r.x + (ov.s->x - ov.bb.x) * ov.k, y = r.y + (ov.s->y - ov.bb.y) * ov.k, w = ov.s->w * ov.k, h = ov.s->h * ov.k;
	if (e >= 1) { ov.z.x = ov.z.y = 0; ov.z.k = 1; scaler_crop(&ov.s->sc, 0, 0, 0, 0); return; }
	x -= x * e; y -= y * e; w += (ov.s->w - w) * e; h += (ov.s->h - h) * e;
	if (x < 0) x = 0;
	if (y < 0) y = 0;
	if (x + w > ov.s->w - .1) w = ov.s->w - .1 - x;
	if (y + h > ov.s->h - .1) h = ov.s->h - .1 - y;
	ov.z.x = x; ov.z.y = y; ov.z.k = w / ov.s->w;
	scaler_crop(&ov.s->sc, x * ov.d, y * ov.d, w * ov.d, h * ov.d);
}
static void through(double *x, double *y) { // clicou com a camera ainda andando: vale o que se ve, nao onde vai ficar
	if (!ov.z.on || !ov.z.k) return;
	*x = ov.z.x + *x * ov.z.k;
	*y = ov.z.y + *y * ov.z.k;
}
static bool shots_ready(void) { // as janelas a vista ja tem miniatura?
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) if (!w->bar && w->w && win_visible(w) && w->cses && !w->cnext) return false;
	return true;
}
static void redraw(void) {
	if (ov.z.close) return;
	if (ov.layout) relayout();
	if (ov.hold) {
		if ((int)(ov.hold - now_ms()) > 0 && !shots_ready()) return;
		ov.hold = 0;
		ov.z.on = true;
		ov.z.t0 = ov.z.last = now_ms();
		camera(0);
	}
	if (ov.waiting) return;
	int i = ov.buf[0] && !ov.buf[0]->busy ? 0 : ov.buf[1] && !ov.buf[1]->busy ? 1 : -1;
	if (i < 0) return;
	uint64_t mask = ov.n >= 64 ? ~0ull : (1ull << ov.n) - 1;
	if (!ov.full[i] && !(ov.need[i] & mask)) return;
	bool all = ov.full[i];
	cairo_t *c = cairo_create(ov.buf[i]->cs);
	cairo_set_antialias(c, CAIRO_ANTIALIAS_NONE);
	cairo_scale(c, ov.d, ov.d);
	if (ov.full[i]) d_rect(c, C_DARK, 0, 0, ov.s->w, ov.s->h);
	for (int d = 0; d < ov.n; d++) if (ov.full[i] || ov.need[i] >> d & 1) {
		draw_cell(c, d);
		struct rect r = cell(d);
		int x = (int)floor((r.x - GAP / 2) * ov.d), y = (int)floor((r.y - GAP / 2) * ov.d); // em pontos do buffer: nos da superficie valeria o recorte da camera, e sobrariam pedacos velhos na tela
		if (!all) wl_surface_damage_buffer(ov.s->s, x, y, (int)ceil((r.x + r.w + GAP) * ov.d) - x, (int)ceil((r.y + r.h + GAP + zi(LABEL)) * ov.d) - y);
	}
	draw_ins(c); // por cima das bordas das vizinhas
	if (all) wl_surface_damage_buffer(ov.s->s, 0, 0, INT32_MAX, INT32_MAX);
	cairo_destroy(c);
	cairo_surface_flush(ov.buf[i]->cs);
	ov.full[i] = false;
	ov.need[i] = 0;
	ov.buf[i]->busy = true;
	wl_surface_attach(ov.s->s, ov.buf[i]->wl, 0, 0);
	frame_cb = wl_surface_frame(ov.s->s);
	wl_callback_add_listener(frame_cb, &frame_l, NULL);
	ov.waiting = true;
	wl_surface_commit(ov.s->s);
}

// ---- abrir, fechar e interagir

static void buffers(void) {
	ov.d = ov.s->sc.k;
	for (int i = 0; i < 2; i++) { buf_free(ov.buf[i]); ov.buf[i] = buf_new((int)lround(ov.s->w * ov.d), (int)lround(ov.s->h * ov.d), WL_SHM_FORMAT_XRGB8888, false); ov.need[i] = 0; }
	scaler_size(&ov.s->sc, ov.s->w, ov.s->h);
}
void overview_dens(void) { // a escala do monitor so chega depois de aparecer
	if (!ov.s || ov.s->sc.k == ov.d) return;
	buffers();
	ov.k = 0; // refaz as miniaturas
	ov.layout = true;
}
static void leave(int d) { // fecha com a camera entrando no desktop d
	if (!overview_active()) return;
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) cap_stop(w);
	surf_free(&ov.ghost);
	ov.press = NULL;
	if (!anim_ms() || ov.hold || d < 0 || d >= ov.n || !ov.s->sc.vp) { overview_close(); return; }
	if (wm.grab == ov.s) { wm.grab = NULL; wm.refocus = true; }
	ov.z = (typeof(ov.z)){ .on = true, .close = true, .t0 = now_ms(), .desk = d };
	dirty();
}
void overview_toggle(void) {
	if (overview_active()) { leave(wm.cur); return; }
	overview_close(); // ainda fechando: comeca de novo
	struct output *o = output_cur();
	if (!o || !o->r.w || wm.op.type) return;
	menu_close();
	tasks_close();
	ov.s = surf_new(H_OVERVIEW, NULL, o->r.x, o->r.y, o->r.w, o->r.h);
	buffers();
	ov.sel = wm.cur;
	ov.waiting = false;
	ov.layout = true;
	ov.press = NULL;
	ov.ins = -1;
	ov.z = (typeof(ov.z)){ .desk = wm.cur };
	ov.hold = anim_ms() && scaler_crop(&ov.s->sc, 0, 0, 0, 0) ? now_ms() + 150 : 0; // um instante so: as miniaturas costumam chegar em poucos ms
	wm.grab = ov.s;
	wm.refocus = true;
	redraw();
	dirty();
}
void overview_close(void) {
	if (!ov.s) return;
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) cap_stop(w);
	if (frame_cb) { wl_callback_destroy(frame_cb); frame_cb = NULL; }
	surf_free(&ov.ghost);
	surf_free(&ov.s);
	for (int i = 0; i < 2; i++) { buf_free(ov.buf[i]); ov.buf[i] = NULL; }
	ov.press = NULL;
	ov.hold = 0;
	ov.z = (typeof(ov.z)){ 0 };
}
void overview_dirty(void) { if (overview_active()) ov.layout = true; }

static void go(int d, struct win *w) {
	bool a = anim_ms() && ov.s && ov.s->sc.vp;
	if (!a) overview_close();
	desk_go(d); // com a tela ainda aberta: o desktop troca por baixo, sem deslizar
	if (w && !w->closed) win_focus(w);
	if (a) leave(d);
}
static void select_desk(int d) {
	if (d < 0 || d >= ov.n || d == ov.sel) return;
	cell_dirty(ov.sel);
	ov.sel = d;
	cell_dirty(d);
}

static void draw_ghost(cairo_t *c, double w, double h, void *data) {
	cairo_scale(c, 1. / g_zoom, 1. / g_zoom);
	draw_mini(c, data, (struct rect){ 1, 1, (int)lround(w * g_zoom) - 2, (int)lround(h * g_zoom) - 2 });
}
void overview_motion(double x, double y) {
	if (!overview_active()) return;
	ov.px = x; ov.py = y;
	through(&x, &y);
	int d = cell_at(x, y);
	if (d >= 0) select_desk(d);
	if (!ov.press) return;
	if (!ov.ghost) {
		if (ov.z.on) return; // espera a camera parar
		if (hypot(x - ov.dx, y - ov.dy) < 6) return;
		struct win *w = ov.press;
		struct rect r = mini(w, cell(ov.press_desk));
		ov.ghost = surf_new(H_MENU, NULL, 0, 0, r.w + 2, r.h + 2);
		struct wl_region *rg = wl_compositor_create_region(wm.comp);
		wl_surface_set_input_region(ov.ghost->s, rg);
		wl_region_destroy(rg);
		surf_paint(ov.ghost, draw_ghost, w);
		ov.dx -= r.x; ov.dy -= r.y;
		cell_dirty(w->desk); // some da celula de origem enquanto e arrastada
	}
	surf_move(ov.ghost, ov.s->x + (int)x - ov.dx, ov.s->y + (int)y - ov.dy);
	int g = gap_at(x, y);
	if (g >= 0 && (g == ov.press->desk || g == ov.press->desk + 1) && desk_only(ov.press->desk, ov.press)) g = -1; // ja esta sozinha: daria no mesmo
	bool side = d >= 0 && g == d + 1;
	if (g == ov.ins && (g < 0 || side == ov.press_side)) return;
	ov.ins = g;
	ov.press_side = side;
	ov.full[0] = ov.full[1] = true;
}
void overview_button(double x, double y, bool down) {
	if (!overview_active()) return;
	through(&x, &y);
	int d = cell_at(x, y);
	if (down) {
		ov.press = d >= 0 ? win_at(d, x, y) : NULL;
		ov.press_desk = d;
		ov.dx = (int)x; ov.dy = (int)y;
		return;
	}
	struct win *w = ov.press;
	bool dragged = ov.ghost != NULL;
	int ins = ov.ins;
	ov.press = NULL;
	ov.ins = -1;
	surf_free(&ov.ghost);
	if (dragged && w) {
		cell_dirty(w->desk);
		if (ins >= 0 && (ins = desk_insert(ins)) >= 0) { desk_send(w, ins); ov.sel = ins; }
		else if (d >= 0 && d != w->desk) desk_send(w, d);
		ov.layout = true;
	} else if (d < 0) {
		leave(wm.cur);
	} else if (d == ov.press_desk) {
		go(d, w);
	}
}
void overview_key(uint32_t sym) {
	int s = ov.sel;
	switch (sym) {
	case XKB_KEY_Escape: leave(wm.cur); return;
	case XKB_KEY_Return: case XKB_KEY_KP_Enter: case XKB_KEY_space: go(s, NULL); return;
	case XKB_KEY_Left: s--; break;
	case XKB_KEY_Right: case XKB_KEY_Tab: s++; break;
	case XKB_KEY_Up: s -= ov.cols; break;
	case XKB_KEY_Down: s += ov.cols; if (s >= ov.n && ov.sel / ov.cols < ov.rows - 1) s = ov.n - 1; break;
	case XKB_KEY_Home: s = 0; break;
	case XKB_KEY_End: s = ov.n - 1; break;
	default:
		if (sym >= '1' && sym <= '9' && (int)sym - '1' < ov.n) go(sym - '1', NULL);
		else if (sym == '0' && ov.n >= 10) go(9, NULL);
		return;
	}
	select_desk(s);
}

int overview_timeout(void) {
	if (!ov.s) return -1;
	uint32_t now = now_ms();
	int best = ov.hold ? 5 : -1;
	if (ov.z.on) { best = (int)(ov.z.last + anim_step() - now); if (best < 0) best = 0; }
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) if (w->cnext) {
		int d = (int)(w->cnext - now);
		if (d < 0) d = 0;
		if (best < 0 || d < best) best = d;
	}
	return best;
}
void overview_tick(void) {
	if (!ov.s) return;
	uint32_t now = now_ms();
	if (ov.z.on && (int)(now - ov.z.last) >= anim_step()) {
		double t = (double)(now - ov.z.t0) / anim_ms();
		ov.z.last = now;
		if (t >= 1) ov.z.on = false;
		if (t >= 1 && ov.z.close) { overview_close(); dirty(); return; }
		camera(ov.z.close ? 1 - t : t);
		wl_surface_commit(ov.s->s);
	}
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) if (w->cnext && (int)(w->cnext - now) <= 0) cap_frame(w);
	redraw();
}
void overview_forget(struct win *w) {
	if (ov.press == w) { ov.press = NULL; ov.ins = -1; ov.full[0] = ov.full[1] = true; surf_free(&ov.ghost); }
	cap_stop(w);
	if (w->thumb) cairo_surface_destroy(w->thumb);
	w->thumb = NULL;
	overview_dirty();
}
