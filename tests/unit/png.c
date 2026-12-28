// Textos das miniaturas: gravar, ler, trocar e aguentar arquivo estragado
#include "t.h"
#include <cairo.h>
#include <string.h>
#include "../../src/fileman/png.h"

static cairo_status_t add(void *d, const unsigned char *b, unsigned n) { g_byte_array_append(d, b, n); return CAIRO_STATUS_SUCCESS; }
struct in { const guchar *b; gsize n, at; };
static cairo_status_t get(void *d, unsigned char *o, unsigned n) { struct in *s = d; if (n > s->n - s->at) return CAIRO_STATUS_READ_ERROR; memcpy(o, s->b + s->at, n); s->at += n; return CAIRO_STATUS_SUCCESS; }
static bool is(GByteArray *p, const char *k, const char *want) { char *t = thumb_text(p->data, p->len, k); bool r = !g_strcmp0(t, want); g_free(t); return r; }
static int times(GByteArray *p, const char *w) { int c = 0; for (gsize i = 0, n = strlen(w); i + n <= p->len; i++) c += !memcmp(p->data + i, w, n); return c; }

int main(void) {
	cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 40, 30);
	cairo_t *c = cairo_create(s);
	cairo_set_source_rgb(c, 1, 0, 0); cairo_paint(c); cairo_destroy(c);
	GByteArray *a = g_byte_array_new();
	cairo_surface_write_to_png_stream(s, add, a);
	ok("PNG do cairo serve", png_ok(a->data, a->len));
	ok("sem textos", is(a, "Thumb::MTime", NULL));
	GByteArray *b = thumb_tag(a->data, a->len, "file:///a%20b.jpg", "1234567890");
	ok("grava a origem e a data", b && is(b, "Thumb::URI", "file:///a%20b.jpg") && is(b, "Thumb::MTime", "1234567890"));
	static const guchar crc[] = "1234567890\xb8\xa8\xbb\xc4";
	bool found = false;
	for (guint i = 0; b && i + 14 <= b->len; i++) found |= !memcmp(b->data + i, crc, 14);
	ok("com a soma de verificacao certa", found);
	struct in in = { b->data, b->len, 0 };
	cairo_surface_t *r = cairo_image_surface_create_from_png_stream(get, &in);
	ok("a imagem continua a mesma", !cairo_surface_status(r) && cairo_image_surface_get_width(r) == 40 && (*(uint32_t *)cairo_image_surface_get_data(r) & 0xFFFFFF) == 0xFF0000);
	GByteArray *d = thumb_tag(b->data, b->len, "file:///c", "7");
	ok("gravar de novo troca, nao soma", d && is(d, "Thumb::MTime", "7") && times(d, "Thumb::MTime") == 1 && times(d, "tEXt") == 3);
	ok("nao e' PNG", !thumb_tag((const guchar *)"GIF89a", 6, "x", "1") && !thumb_text((const guchar *)"", 0, "x"));
	int whole = 0;
	for (guint n = 0; n < b->len; n++) { // cortado em qualquer lugar
		guchar *x = g_memdup2(b->data, n);
		GByteArray *t = thumb_tag(x, n, "u", "1");
		if (t) { whole++; g_byte_array_unref(t); }
		g_free(thumb_text(x, n, "Thumb::MTime")); g_free(x);
	}
	ok("cortado nao passa por inteiro", whole == 0);
	srand(31);
	for (int i = 0; i < 60000; i++) { // bytes trocados: nao pode ler fora (o ASan confere)
		guchar *x = g_memdup2(b->data, b->len);
		for (int k = rand() % 4; k >= 0; k--) x[rand() % (k ? b->len : 120)] = rand();
		GByteArray *t = thumb_tag(x, b->len, "u", "1");
		if (t) g_byte_array_unref(t);
		g_free(thumb_text(x, b->len, "Thumb::MTime")); g_free(x);
	}
	ok("60 mil arquivos estragados", true);
	guchar *big = g_memdup2(a->data, a->len);
	big[16] = 1;
	ok("tamanho absurdo e' recusado", !png_ok(big, a->len));
	g_free(big); g_byte_array_unref(a); g_byte_array_unref(b); g_byte_array_unref(d);
	cairo_surface_destroy(s); cairo_surface_destroy(r);
	return done();
}
