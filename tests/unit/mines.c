// Regras do Campo Minado, sem janela: o programa inteiro entra aqui, com a tela e o som trocados por nada.
#include "t.h"
#include "../../src/common/mdi.h"
static const char *heard = "";
static int saves;
#define ui_resize(...) ((void)0)
#define ui_dirty(w) ((void)(w))
#define ui_timer(...) ((void)0)
#define snd_play(e) (heard = (e))
static struct ctl none;
static struct dlg *no_open(struct uiwin *p, const char *t, int w, int h, dlg_cb cb, void *data) { saves++; return NULL; }
static struct ctl *no_add(struct dlg *d, enum ctype t, int id, int x, int y, int w, int h, const char *text) { return &none; }
static struct ctl *no_get(struct dlg *d, int id) { return &none; }
#define dlg_open no_open
#define dlg_add no_add
#define dlg_get no_get
#define main mines_main
#include "../../src/mines/mines.c"
#undef main

static void size(int w, int h, int n) { W = w; H = h; N = n; level = 3; restart(); }
static int mines(void) { int n = 0; for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) n += f[j][i].mine; return n; }
static bool near_ok(void) { for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) { int n = 0; AROUND(i, j, a, b) n += f[b][a].mine; if (n != f[j][i].near) return false; } return true; }
static double X(int i) { return (GX + i * CELL + CELL / 2) * zoom; }
static double Y(int j) { return MB_H + (gy() + j * CELL + CELL / 2) * zoom; }
static void press(int i, int j, int b, bool d) { motion(win, X(i), Y(j)); button(win, X(i), Y(j), b, d, false); }
static void tap(int i, int j, int b) { press(i, j, b, true); press(i, j, b, false); }
static void put_mines(int w, int h, int n, const int (*at)[2]) { // campo conhecido
	size(w, h, n);
	for (int k = 0; k < n; k++) f[at[k][1]][at[k][0]].mine = true;
	for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) AROUND(i, j, a, b) f[j][i].near += f[b][a].mine;
	state = PLAY;
	t0 = now_ms();
}

int main(void) {
	char *home = tmpdir();
	util_init();
	bool cnt = true, safe = true, room = true, nums = true;
	for (int k = 0; k < 300; k++) {
		static const int s[4][3] = { { 8, 8, 10 }, { 16, 16, 40 }, { 30, 16, 99 }, { 40, 24, 200 } };
		size(s[k % 4][0], s[k % 4][1], s[k % 4][2]);
		int x = k * 7 % W, y = k * 5 % H;
		tap(x, y, 1);
		cnt &= mines() == N; safe &= state != LOST && f[y][x].st == OPEN; room &= !f[y][x].near; nums &= near_ok();
	}
	ok("a quantidade de minas e' a pedida", cnt);
	ok("o primeiro toque nunca e' mina", safe);
	ok("e abre uma clareira", room);
	ok("os numeros batem com as minas", nums);
	size(8, 8, 49);
	tap(0, 0, 1);
	ok("campo lotado: ainda assim comeca", mines() == 49 && state != LOST);

	static const int corner[][2] = { { 7, 7 } };
	put_mines(8, 8, 1, corner);
	tap(0, 0, 1);
	ok("clareira abre tudo e vence", state == WON && !strcmp(heard, "mines-win") && f[7][7].st == FLAG && left == 0);
	put_mines(8, 8, 1, corner);
	tap(7, 7, 1);
	ok("pisar na mina perde", state == LOST && !strcmp(heard, "mines-boom") && hitx == 7);
	tap(0, 0, 1);
	ok("depois do fim nada abre", f[0][0].st == HID);

	static const int two[][2] = { { 1, 0 }, { 6, 6 } };
	put_mines(8, 8, 2, two);
	tap(1, 0, 3);
	ok("bandeira desconta", f[0][1].st == FLAG && left == 1);
	tap(1, 0, 1);
	ok("bandeira protege", f[0][1].st == FLAG && state == PLAY);
	tap(1, 0, 3);
	ok("interrogacao devolve", f[0][1].st == QUES && left == 2);
	tap(1, 0, 3);
	ok("e volta ao nada", f[0][1].st == HID && left == 2);
	marks = false; tap(1, 0, 3); tap(1, 0, 3);
	ok("sem marcas, pula a interrogacao", f[0][1].st == HID);
	marks = true;
	tap(0, 0, 1);
	press(0, 0, 1, true); press(0, 0, 3, true); press(0, 0, 3, false); press(0, 0, 1, false);
	ok("dois botoes sem bandeira: nada", f[1][1].st == HID && state == PLAY);
	tap(1, 0, 3);
	press(0, 0, 1, true); press(0, 0, 3, true); press(0, 0, 3, false); press(0, 0, 1, false);
	ok("com a bandeira certa, abre os vizinhos", f[1][0].st == OPEN && f[1][1].st == OPEN && state == PLAY);
	put_mines(8, 8, 2, two);
	tap(0, 0, 1); tap(1, 1, 3); tap(0, 0, 2);
	ok("com a errada, explode", state == LOST);

	put_mines(8, 8, 2, two);
	press(0, 0, 1, true); motion(win, X(5) + 1, 2); button(win, X(5), 2, 1, false, false);
	ok("soltar fora do campo nao abre", f[0][0].st == HID && opened == 0);
	press(3, 3, 1, true); press(1, 0, 1, false);
	ok("vale onde solta", state == LOST);
	double fx = bw() / 2., fy = MB_H + PAD + 18;
	button(win, fx, fy, 1, true, false); button(win, fx, fy, 1, false, false);
	ok("a carinha recomeca", state == READY && left == N && !mines());

	level = 0; W = H = 8; N = 1; best[0].t = 0; saves = 0;
	put_mines(8, 8, 1, corner); level = 0; secs = 12;
	tap(0, 0, 1);
	ok("primeiro tempo pede o nome", saves == 1);
	best[0].t = 5; put_mines(8, 8, 1, corner); level = 0; secs = 12;
	tap(0, 0, 1);
	ok("tempo pior nao pede", saves == 1);

	conf_cb("", "custom", "999 9 9"); conf_cb("", "custom", "9 9"); conf_cb("", "level", "77"); conf_cb("", "best0", "abc"); conf_cb("", "best9", "3 x");
	ok("arquivo estragado nao muda nada", W == 8 && H == 8 && level == 0 && best[0].t == 5);
	conf_cb("", "best1", "42 Fulano de Tal");
	ok("melhor tempo lido com nome inteiro", best[1].t == 42 && !strcmp(best[1].who, "Fulano de Tal"));

	for (int z = 1; z < 3; z++) for (int s = 0; s < 4; s++) for (int cl = 0; cl < 2; cl++) { // toda a arte, em todos os estados, sem sair da memoria
		zoom = z; color = cl;
		put_mines(8, 8, 2, two);
		state = s; hitx = 1; hity = 0;
		for (int j = 0; j < 8; j++) for (int i = 0; i < 8; i++) { f[j][i].st = (i + j) % 4; f[j][i].near = (i + j) % 9; }
		px = 2; py = 2; ldown = true; chord = s & 1; secs = 987; left = -12;
		cairo_surface_t *im = cairo_image_surface_create(CAIRO_FORMAT_RGB24, bw(), bh());
		cairo_t *c = cairo_create(im);
		led(c, 5, 5, left); smile(c, 60, 5, s & 1);
		for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) cell(c, i, j, GX + i * CELL, gy() + j * CELL);
		if (cairo_status(c)) ok("desenho", false);
		cairo_destroy(c);
		cairo_surface_destroy(im);
	}
	ok("desenha todos os estados", true);
	cleanup(home);
	return done();
}
