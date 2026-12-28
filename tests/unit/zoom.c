// Tamanho da interface: contas, limites, bordas nitidas em tamanhos quebrados, e a caixa de controle facil de acertar.
#include "t.h"
#include "../../src/common/w31.h"

static bool crisp(double z, double dens) { // caixas e botoes em posicoes quaisquer so tem as cores pedidas: nada de meio-tom
	g_zoom = z; g_dens = dens;
	const int W = zp(200), H = zp(60);
	cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_RGB24, W, H);
	cairo_t *c = cairo_create(s);
	cairo_scale(c, z * dens, z * dens);
	d_rect(c, C_GRAY, 0, 0, 220, 80);
	d_box(c, C_BLACK, 3, 3, 41, 23);
	d_button(c, 51, 5, 37, 27, "", false, false, false);
	d_box(c, C_BLACK, 101, 1, 1, 50);
	cairo_destroy(c);
	cairo_surface_flush(s);
	int bad = 0, black = 0;
	for (int y = 0; y < H; y++) {
		uint32_t *p = (uint32_t *)(cairo_image_surface_get_data(s) + y * cairo_image_surface_get_stride(s));
		for (int x = 0; x < W; x++) { uint32_t v = p[x] & 0xFFFFFF; bad += v != C_GRAY && v != C_BLACK && v != C_WHITE && v != C_DARK; black += !v; }
	}
	cairo_surface_destroy(s);
	if (bad) printf("  zoom %g, escala %g: %d pontos borrados\n", z, dens, bad);
	return !bad && black > 100;
}
int main(void) {
	util_init();
	ok("tamanhos em ordem, de 1 a 4", zoom_steps[0] == 1 && zoom_steps[ZOOM_N - 1] == 4);
	bool up = true;
	for (int i = 1; i < ZOOM_N; i++) up &= zoom_steps[i] > zoom_steps[i - 1];
	ok("e sempre crescentes", up);
	ok("le do arquivo", zoom_parse("1.25") == 1.25 && zoom_parse("2") == 2 && zoom_parse("0") == 1 && zoom_parse("") == 1 && zoom_parse("abc") == 1 && zoom_parse("99") == 4 && zoom_parse("nan") == 1 && zoom_parse("-2") == 1);
	ok("o maior que cabe", zoom_max(1600, 1000) == 2 && zoom_max(1366, 768) == 1.5 && zoom_max(3440, 1440) == 3 && zoom_max(3840, 2160) == 4 && zoom_max(1920, 1200) == 2.5 && zoom_max(640, 480) == 1 && zoom_max(320, 200) == 1 && zoom_max(0, 0) == 1);
	ok("3440x1440 de 34 polegadas: pixels originais", zoom_for(3440, 800) == 1);
	ok("1920x1080 de 24 polegadas: pixels originais", zoom_for(1920, 531) == 1);
	ok("1366x768 de 14 polegadas: pixels originais", zoom_for(1366, 309) == 1);
	ok("1920x1200 de 14 polegadas: 125%", zoom_for(1920, 302) == 1.25);
	ok("2880x1800 de 14 polegadas: 200%", zoom_for(2880, 302) == 2);
	ok("o mesmo com a escala do monitor em 2: ja esta grande", zoom_for(1440, 302) == 1);
	ok("3840x2400 de 14 polegadas: no maximo 300%", zoom_for(3840, 302) >= 2.5 && zoom_for(3840, 302) <= 3 && zoom_for(9000, 302) == 3);
	ok("TV e projetor sem medida: originais", zoom_for(1920, 160) == 1 && zoom_for(1920, 0) == 1 && zoom_for(0, 300) == 1);
	bool fit = true;
	for (int i = 0; i < ZOOM_N; i++) for (int v = 0; v < 300; v++) {
		g_zoom = zoom_steps[i]; g_dens = 1;
		fit &= abs((int)(v * g_zoom) - zi(v)) <= 1 && zs(zs(v)) == zs(v) && zi(v + 1) > zi(v);
	}
	ok("arredondar nao faz nada sumir nem sobrepor", fit);
	bool cr = true;
	for (int i = 0; i < ZOOM_N; i++) { cr &= crisp(zoom_steps[i], 1); cr &= crisp(zoom_steps[i], 1.5); cr &= crisp(zoom_steps[i], 2); }
	ok("bordas nitidas em todos os tamanhos e escalas", cr);

	// ---- a caixa de controle ( - ): toda ela, mais os 2 pontos de dentro da borda
	const int fl = FR_ACTIVE | FR_HASMIN | FR_HASMAX;
	bool all = true, m = true;
	for (double y = FR_B - 2; y < FR_B + FR_T; y += .5) for (double x = FR_B - 2; x < FR_B + FR_S + 1; x += .5) all &= frame_zone(400, 300, x, y, fl) == Z_MENU;
	ok("a caixa inteira e' o menu", all);
	for (double y = 0; y < FR_T; y += .5) for (double x = 0; x <= FR_S; x += .5) m &= frame_zone(400, 300, x, y, fl | FR_MAXIMIZED) == Z_MENU;
	ok("maximizada: ate o canto da tela", m);
	ok("o canto ainda redimensiona", frame_zone(400, 300, 1, 1, fl) == (Z_EDGE | 1 | 4) && frame_zone(400, 300, 399, 299, fl) == (Z_EDGE | 2 | 8) && frame_zone(400, 300, 1, 150, fl) == (Z_EDGE | 4));
	ok("titulo e botoes no lugar", frame_zone(400, 300, 200, 12, fl) == Z_TITLE && frame_zone(400, 300, 390, 12, fl) == Z_MAX && frame_zone(400, 300, 371, 12, fl) == Z_MIN && frame_zone(400, 300, 200, 100, fl) == Z_NONE);
	return done();
}
