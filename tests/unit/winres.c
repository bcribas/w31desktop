// Le um arquivo do Windows e diz o que achou; com --fuzz, estraga copias dele de mil jeitos e confere que nada quebra (use com ASan).
#include "t.h"
#include "../../src/common/winres.h"

static unsigned rng = 31;
static unsigned rnd(void) { return rng = rng * 1103515245 + 12345, rng >> 8; }
static void all(const uint8_t *d, size_t n) {
	int c = winres_count(d, n);
	for (int i = -1; i <= c && i < 6; i++) { cairo_surface_t *s = winres_icon(d, n, i, 32); if (s) cairo_surface_destroy(s); }
	size_t m;
	char l;
	uint8_t *x = winres_expand(d, n, &m, &l);
	if (x) { winres_count(x, m); free(x); }
}
int main(int argc, char **argv) {
	size_t n;
	bool fuzz = argc == 3 && !strcmp(argv[1], "--fuzz");
	uint8_t *d = argc > 1 ? winres_read(argv[argc - 1], 64 << 20, &n) : NULL;
	if (!d) { fprintf(stderr, "uso: winres [--fuzz] arquivo\n"); return 2; }
	if (!fuzz) {
		size_t m = n;
		char l = 0;
		uint8_t *x = winres_expand(d, n, &m, &l), *u = x ? x : d;
		int c = winres_count(u, m);
		printf("comprimido=%d ultima=%c tamanho=%zu icones=%d", x != NULL, l ? l : '-', m, c);
		for (int i = 0; i < c; i++) {
			cairo_surface_t *s = winres_icon(u, m, i, 32);
			if (!s) { printf(" erro"); continue; }
			uint32_t *p = (uint32_t *)cairo_image_surface_get_data(s), st = cairo_image_surface_get_stride(s) / 4;
			int w = cairo_image_surface_get_width(s), h = cairo_image_surface_get_height(s);
			printf(" %dx%d:%08x,%08x,%08x", w, h, p[0], p[w - 1], p[(h - 1) * st]); // tres cantos
			cairo_surface_destroy(s);
		}
		printf("\n");
		free(x);
	} else for (int i = 0; i < 20000; i++) {
		size_t len = i % 5 ? n : rnd() % (n + 1);
		uint8_t *b = malloc(len ? len : 1); // do tamanho exato, para o ASan pegar uma leitura a mais
		memcpy(b, d, len);
		for (int k = rnd() % 12; k >= 0 && len; k--) { size_t at = i & 1 ? rnd() % len : rnd() % (len < 512 ? len : 512); b[at] = rnd() % 3 ? rnd() : 0xFF; }
		all(b, len);
		free(b);
	}
	free(d);
	return 0;
}
