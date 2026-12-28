// Campo Minado, nas regras e no jeito do que vinha com o 3.1. Toda a arte e' desenhada aqui.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "mdi.h"

enum { CELL = 16, PAD = 10, HEAD = 36, MAXW = 40, MAXH = 24 };
enum { HID, FLAG, QUES, OPEN };
enum { READY, PLAY, WON, LOST };
static struct uiwin *win;
static int W = 8, H = 8, N = 10, level, zoom = 1; // zoom: tamanho dobrado, so do tabuleiro
static bool marks = true, color = true, sound = true;
static struct { bool mine; uint8_t st, near; } f[MAXH][MAXW];
static int state, left, opened, secs, hitx, hity;
static uint32_t t0;
static int px = -1, py;       // casa sob o ponteiro com o botao apertado
static bool ldown, rdown, chord, face;
static struct { int t; char *who; } best[3];
static const struct { int w, h, n; const char *en, *pt; } lv[3] = { { 8, 8, 10, "Beginner", "Iniciante" }, { 16, 16, 40, "Intermediate", "Intermediário" }, { 30, 16, 99, "Expert", "Experiente" } };

// ---- medidas do tabuleiro, antes do zoom
static int bw(void) { return W * CELL + 2 * PAD + 6; }
static int bh(void) { return HEAD + 3 * PAD + H * CELL + 10; }
enum { GX = PAD + 3 };
static int gy(void) { return HEAD + 2 * PAD + 6; }
static void fit(void) { ui_resize(win, bw() * zoom, MB_H + bh() * zoom); ui_dirty(win); }

// ---- jogo
static void beep_(const char *ev) { if (sound) snd_play(ev); }
static void tick(void *d) {
	if (state != PLAY) return;
	int s = (now_ms() - t0) / 1000 + 1;
	if (s > 999) s = 999;
	if (s != secs) { secs = s; ui_dirty(win); }
	ui_timer(1000 - (now_ms() - t0) % 1000 + 5, tick, NULL);
}
static void restart(void) {
	memset(f, 0, sizeof f);
	state = READY; left = N; opened = secs = 0; px = -1; hitx = -1;
	ldown = rdown = chord = false;
	fit();
}
#define AROUND(x, y, i, j) for (int j = (y) > 0 ? (y) - 1 : 0; j <= (y) + 1 && j < H; j++) for (int i = (x) > 0 ? (x) - 1 : 0; i <= (x) + 1 && i < W; i++)
static void lay(int x, int y) { // as minas so sao postas no primeiro toque, longe dele: ninguem perde de saida
	bool room = W * H - 9 >= N;
	for (int k = 0; k < N;) {
		int i = random() % W, j = random() % H;
		if (f[j][i].mine || (i == x && j == y) || (room && abs(i - x) < 2 && abs(j - y) < 2)) continue;
		f[j][i].mine = true;
		k++;
	}
	for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) AROUND(i, j, a, b) f[j][i].near += f[b][a].mine;
	state = PLAY;
	t0 = now_ms();
	tick(NULL);
}
static void record(void);
static void open_(int x, int y) {
	static int stack[MAXW * MAXH * 9][2];
	int n = 0;
	stack[n][0] = x; stack[n++][1] = y;
	while (n) {
		x = stack[--n][0]; y = stack[n][1];
		if (f[y][x].st == OPEN || f[y][x].st == FLAG) continue;
		f[y][x].st = OPEN;
		if (f[y][x].mine) { if (state != LOST) { hitx = x; hity = y; } state = LOST; continue; }
		opened++;
		if (!f[y][x].near) AROUND(x, y, i, j) if (f[j][i].st != OPEN) { stack[n][0] = i; stack[n++][1] = j; }
	}
	if (state == LOST) beep_("mines-boom");
	else if (opened == W * H - N) {
		state = WON;
		left = 0;
		for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) if (f[j][i].mine) f[j][i].st = FLAG;
		beep_("mines-win");
		if (level < 3 && (!best[level].t || secs < best[level].t)) record();
	}
	ui_dirty(win);
}
static void around(int x, int y) { // os dois botoes: abre os vizinhos se as bandeiras ja batem com o numero
	int n = 0;
	if (f[y][x].st != OPEN || !f[y][x].near) return;
	AROUND(x, y, i, j) n += f[j][i].st == FLAG;
	if (n == f[y][x].near) AROUND(x, y, i, j) if (state == PLAY) open_(i, j);
}

// ---- arte
static void bevel(cairo_t *c, int x, int y, int w, int h, int t, bool up) { // relevo de t pontos
	uint32_t a = up ? C_WHITE : color ? C_DARK : C_BLACK, b = up ? color ? C_DARK : C_BLACK : C_WHITE;
	for (int k = 0; k < t; k++) {
		d_rect(c, a, x + k, y + k, w - 2 * k - 1, 1); d_rect(c, a, x + k, y + k, 1, h - 2 * k - 1);
		d_rect(c, b, x + k + 1, y + h - 1 - k, w - 2 * k - 1, 1); d_rect(c, b, x + w - 1 - k, y + k + 1, 1, h - 2 * k - 1);
	}
}
static void bits(cairo_t *c, const char *const *art, int h, int x, int y) { // k preto r vermelho w branco y amarelo d cinza o oliva
	for (int j = 0; j < h; j++) for (int i = 0; art[j][i]; i++) {
		char v = art[j][i];
		if (v == '.') continue;
		uint32_t p = v == 'k' ? C_BLACK : v == 'w' ? C_WHITE : v == 'r' ? 0xFF0000 : v == 'y' ? 0xFFFF00 : v == 'o' ? 0x808000 : C_DARK;
		if (!color) p = v == 'w' || v == 'y' ? C_WHITE : C_BLACK;
		d_rect(c, p, x + i, y + j, 1, 1);
	}
}
static void led(cairo_t *c, int x, int y, int v) { // tres digitos de sete segmentos
	static const uint8_t seg[12] = { 0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F, 0x40, 0 };
	uint32_t on = color ? 0xFF0000 : C_WHITE, off = color ? 0x400000 : C_BLACK;
	d_rect(c, C_BLACK, x, y, 41, 25);
	bevel(c, x - 1, y - 1, 43, 27, 1, false);
	int d[3] = { v < 0 ? 10 : v / 100 % 10, abs(v) / 10 % 10, abs(v) % 10 };
	for (int k = 0; k < 3; k++) {
		int X = x + 2 + k * 13, s = seg[d[k]];
#define S(b) (s & (b) ? on : off)
		for (int t = 0; t < 2; t++) {
			d_rect(c, S(1), X + 1 + t, y + 2 + t, 9 - 2 * t, 1);
			d_rect(c, S(8), X + 1 + t, y + 22 - t, 9 - 2 * t, 1);
			d_rect(c, S(32), X + t, y + 3 + t, 1, 8 - t); d_rect(c, S(2), X + 10 - t, y + 3 + t, 1, 8 - t);
			d_rect(c, S(16), X + t, y + 13, 1, 9 - t); d_rect(c, S(4), X + 10 - t, y + 13, 1, 9 - t);
			d_rect(c, S(64), X + 2, y + 11 + t, 7, 1);
		}
	}
}
static void smile(cairo_t *c, int x, int y, bool dn) {
	d_rect(c, C_GRAY, x, y, 24, 24);
	d_box(c, C_BLACK, x - 1, y - 1, 26, 26);
	if (dn) { d_rect(c, C_DARK, x, y, 24, 1); d_rect(c, C_DARK, x, y, 1, 24); } else bevel(c, x, y, 24, 24, 2, true);
	static const char *const ball[17] = { "......kkkkk......", "....kkyyyyykk....", "...kyyyyyyyyyk...", "..kyyyyyyyyyyyk..", ".kyyyyyyyyyyyyyk.", ".kyyyyyyyyyyyyyk.", "kyyyyyyyyyyyyyyyk", "kyyyyyyyyyyyyyyyk", "kyyyyyyyyyyyyyyyk",
		"kyyyyyyyyyyyyyyyk", "kyyyyyyyyyyyyyyyk", ".kyyyyyyyyyyyyyk.", ".kyyyyyyyyyyyyyk.", "..kyyyyyyyyyyyk..", "...kyyyyyyyyyk...", "....kkyyyyykk....", "......kkkkk......" };
	static const char *const mood[4][9] = { // a partir da linha 5
		{ "...kk....kk...", "...kk....kk...", "..............", "..............", "..k........k..", "...k......k...", "....kk..kk....", "......kk......", ".............." }, // tranquilo
		{ "...kk....kk...", "...kk....kk...", "..............", "..............", ".....kkkk.....", "....k....k....", "....k....k....", ".....kkkk.....", ".............." }, // prendendo a respiracao
		{ "kkkkkkkkkkkkkk", "..kkkk..kkkk..", "..kkkk..kkkk..", "...kk....kk...", "..............", "...k......k...", "....kkkkkk....", "..............", ".............." }, // de oculos escuros
		{ "..k.k....k.k..", "...k......k...", "..k.k....k.k..", "..............", "..............", "....kkkkkk....", "...k......k...", "..k........k..", ".............." } }; // que pena
	int m = state == WON ? 2 : state == LOST ? 3 : ldown && px >= 0 ? 1 : 0;
	x += 3 + dn; y += 3 + dn;
	bits(c, ball, 17, x, y);
	bits(c, mood[m], 9, x + 1, y + 5);
}
static void cell(cairo_t *c, int i, int j, int x, int y) {
	static const char *const mine[13] = { "......k......", "......k......", "..k.kkkkk.k..", "...kkkkkkk...", "..kkwwkkkkk..", "..kkwwkkkkk..", "kkkkkkkkkkkkk", "..kkkkkkkkk..", "..kkkkkkkkk..", "...kkkkkkk...", "..k.kkkkk.k..", "......k......", "......k......" };
	static const char *const flag[11] = { "....rr..", "..rrrr..", ".rrrrr..", "..rrrr..", "....rr..", ".....k..", ".....k..", "...kkkk.", ".kkkkkkk", ".kkkkkkk", "........" };
	static const uint32_t num[9] = { 0, 0x0000FF, 0x008000, 0xFF0000, 0x000080, 0x800000, 0x008080, 0x000000, 0x808080 };
	int st = f[j][i].st;
	bool over = state == WON || state == LOST, mn = f[j][i].mine;
	bool down = !over && px >= 0 && (st == HID || st == QUES) && (chord ? abs(i - px) < 2 && abs(j - py) < 2 : ldown && i == px && j == py);
	d_rect(c, C_GRAY, x, y, CELL, CELL);
	if (st == OPEN || down || (state == LOST && mn && st != FLAG) || (state == LOST && st == FLAG && !mn)) {
		if (i == hitx && j == hity && state == LOST) d_rect(c, color ? 0xFF0000 : C_WHITE, x, y, CELL, CELL);
		d_rect(c, C_DARK, x, y, CELL, 1); d_rect(c, C_DARK, x, y, 1, CELL);
		if (st == QUES && down) goto ques;
		if (down) return;
		if (mn || (st == FLAG && !mn)) {
			bits(c, mine, 13, x + 2, y + 2);
			if (!mn) for (int k = 0; k < 13; k++) { d_rect(c, color ? 0xFF0000 : C_WHITE, x + 2 + k, y + 2 + k, 2, 1); d_rect(c, color ? 0xFF0000 : C_WHITE, x + 13 - k, y + 2 + k, 2, 1); } // bandeira errada
		} else if (f[j][i].near) {
			char t[2] = { '0' + f[j][i].near, 0 };
			d_rgb(c, color ? num[f[j][i].near] : C_BLACK);
			d_text(c, t, FT_BOLD, x + 1, y + 1, CELL, CELL, AL_CENTER);
		}
		return;
	}
	bevel(c, x, y, CELL, CELL, 2, true);
	if (st == FLAG) bits(c, flag, 11, x + 3, y + 3);
	if (st != QUES) return;
ques:
	d_rgb(c, C_BLACK);
	d_text(c, "?", FT_BOLD, x + 1, y, CELL, CELL, AL_CENTER);
}
static struct mbar mb;
static void draw(struct uiwin *u, cairo_t *c) {
	cairo_save(c);
	cairo_translate(c, 0, MB_H);
	cairo_scale(c, zoom, zoom);
	int w = bw(), h = bh();
	d_rect(c, C_GRAY, 0, 0, w, h);
	bevel(c, 0, 0, w + 3, h + 3, 3, true);
	bevel(c, PAD, PAD, w - 2 * PAD, HEAD, 2, false);
	bevel(c, PAD, gy() - 3, W * CELL + 6, H * CELL + 6, 3, false);
	led(c, PAD + 7, PAD + 6, left);
	led(c, w - PAD - 7 - 41, PAD + 6, secs);
	smile(c, w / 2 - 12, PAD + 6, face);
	for (int j = 0; j < H; j++) for (int i = 0; i < W; i++) cell(c, i, j, GX + i * CELL, gy() + j * CELL);
	cairo_restore(c);
	mbar_draw(&mb, c);
}

// ---- melhores tempos
static void conf_cb(const char *sec, const char *k, const char *v) {
	if (!strcmp(k, "level")) level = atoi(v) < 0 || atoi(v) > 3 ? 0 : atoi(v);
	else if (!strcmp(k, "custom")) { int a, b, n; if (sscanf(v, "%d %d %d", &a, &b, &n) == 3 && a >= 8 && a <= MAXW && b >= 8 && b <= MAXH && n >= 1 && n <= (a - 1) * (b - 1)) { W = a; H = b; N = n; } }
	else if (!strcmp(k, "marks")) marks = atoi(v);
	else if (!strcmp(k, "color")) color = atoi(v);
	else if (!strcmp(k, "sound")) sound = atoi(v);
	else if (!strcmp(k, "large")) zoom = atoi(v) ? 2 : 1;
	else if (!strncmp(k, "best", 4) && k[4] >= '0' && k[4] < '3') { int n = 0, t = 0; if (sscanf(v, "%d %n", &t, &n) == 1 && t > 0) { best[k[4] - '0'].t = t; setstr(&best[k[4] - '0'].who, v + n); } }
}
static void put(const char *k, int v) { char b[16]; snprintf(b, sizeof b, "%d", v); ini_set("mines.ini", "", k, b); }
static void set_level(int l) {
	level = l;
	if (l < 3) { W = lv[l].w; H = lv[l].h; N = lv[l].n; }
	put("level", l);
	restart();
}
static struct dlg *dl;
enum { F_WHO = 10, F_RESET, F_W, F_H, F_N };
static void best_save(int i) {
	char k[8], *v = best[i].t ? fmt("%d %s", best[i].t, best[i].who ?: "") : NULL;
	snprintf(k, sizeof k, "best%d", i);
	ini_set("mines.ini", "", k, v);
	free(v);
}
static void best_open(void);
static void who_cb(struct dlg *d, int id) {
	if (id != ID_OK && id != ID_CANCEL) return;
	const char *t = dlg_get(d, F_WHO)->text;
	best[level].t = secs;
	setstr(&best[level].who, *t ? t : _("Anonymous", "Anônimo"));
	best_save(level);
	dl = NULL;
	dlg_close(d);
	best_open();
}
static void record(void) {
	if (dl) return;
	dl = dlg_open(win, _("Best Time", "Melhor Tempo"), 280, 126, who_cb, NULL);
	char *t = fmt(_("You have the best time for the %s level! Type your name:", "Você fez o melhor tempo do nível %s! Digite o seu nome:"), _(lv[level].en, lv[level].pt));
	dlg_add(dl, CT_TEXT, -1, 16, 12, 250, 36, t);
	free(t);
	dlg_add(dl, CT_EDIT, F_WHO, 16, 54, 248, 20, best[level].who ?: "");
	dlg_get(dl, F_WHO)->mark = 0;
	dlg_add(dl, CT_BUTTON, ID_OK, 98, 88, 84, 26, "OK");
}
static void best_fill(struct dlg *d) {
	for (int i = 0; i < 3; i++) {
		char *t = best[i].t ? fmt(_("%s:\t%d seconds\t%s", "%s:\t%d segundos\t%s"), _(lv[i].en, lv[i].pt), best[i].t, best[i].who ?: "") : fmt(_("%s:\t(none yet)\t", "%s:\t(ainda não há)\t"), _(lv[i].en, lv[i].pt));
		char *a = strtok(t, "\t"), *b = strtok(NULL, "\t"), *c = strtok(NULL, "\t");
		dlg_settext(d, 20 + i * 3, a ?: ""); dlg_settext(d, 21 + i * 3, b ?: ""); dlg_settext(d, 22 + i * 3, c ?: "");
		free(t);
	}
}
static void best_cb(struct dlg *d, int id) {
	if (id == F_RESET) { for (int i = 0; i < 3; i++) { best[i].t = 0; best_save(i); } best_fill(d); return; }
	dl = NULL;
	dlg_close(d);
}
static void best_open(void) {
	if (dl) return;
	dl = dlg_open(win, _("Best Times", "Melhores Tempos"), 380, 126, best_cb, NULL);
	for (int i = 0; i < 9; i++) dlg_add(dl, CT_LABEL, 20 + i, i % 3 == 0 ? 16 : i % 3 == 1 ? 122 : 234, 14 + i / 3 * 22, i % 3 == 2 ? 136 : 108, 18, "");
	best_fill(dl);
	dlg_add(dl, CT_BUTTON, ID_OK, 200, 88, 84, 26, "OK");
	dlg_add(dl, CT_BUTTON, F_RESET, 90, 88, 98, 26, _("&Reset", "&Zerar"));
}
static void custom_cb(struct dlg *d, int id) {
	if (id == ID_OK) {
		int a = atoi(dlg_get(d, F_W)->text), b = atoi(dlg_get(d, F_H)->text), n = atoi(dlg_get(d, F_N)->text);
		W = a < 8 ? 8 : a > MAXW ? MAXW : a;
		H = b < 8 ? 8 : b > MAXH ? MAXH : b;
		N = n < 1 ? 1 : n > (W - 1) * (H - 1) ? (W - 1) * (H - 1) : n;
		char *t = fmt("%d %d %d", W, H, N);
		ini_set("mines.ini", "", "custom", t);
		free(t);
		set_level(3);
	}
	if (id != ID_OK && id != ID_CANCEL) return;
	dl = NULL;
	dlg_close(d);
}
static void custom(void) {
	if (dl) return;
	dl = dlg_open(win, _("Custom Field", "Campo Personalizado"), 290, 116, custom_cb, NULL);
	const char *l[] = { _("&Width:", "&Largura:"), _("&Height:", "&Altura:"), _("&Mines:", "&Minas:") };
	int v[] = { W, H, N };
	for (int i = 0; i < 3; i++) {
		char b[16];
		snprintf(b, sizeof b, "%d", v[i]);
		dlg_add(dl, CT_LABEL, -1, 16, 16 + i * 30, 80, 20, l[i]);
		dlg_add(dl, CT_EDIT, F_W + i, 100, 16 + i * 30, 60, 20, b);
	}
	dlg_okcancel(dl, 192, 16);
}

// ---- menus
enum { M_NEW = 1, M_L0, M_L1, M_L2, M_CUSTOM, M_MARKS, M_COLOR, M_SOUND, M_LARGE, M_BEST, M_EXIT, M_HOW, M_ABOUT };
static const char *label(int i) { return i ? _("&Help", "Aj&uda") : _("&Game", "&Jogo"); }
static int fill(int i, struct mitem *m) {
	int n = 0;
#define MI(l, a, id, fl) m[n++] = (struct mitem){ l, a, id, fl }
	if (i) { MI(_("&How to Play...", "&Como Jogar..."), "F1", M_HOW, 0); MI(_("&About...", "&Sobre..."), NULL, M_ABOUT, 0); return n; }
	MI(_("&New", "&Novo"), "F2", M_NEW, 0);
	MI(NULL, NULL, 0, 0);
	MI(_("&Beginner", "&Iniciante"), NULL, M_L0, level == 0 ? MF_CHECK : 0);
	MI(_("&Intermediate", "In&termediário"), NULL, M_L1, level == 1 ? MF_CHECK : 0);
	MI(_("&Expert", "&Experiente"), NULL, M_L2, level == 2 ? MF_CHECK : 0);
	MI(_("&Custom...", "&Personalizado..."), NULL, M_CUSTOM, level == 3 ? MF_CHECK : 0);
	MI(NULL, NULL, 0, 0);
	MI(_("&Marks (?)", "&Marcas (?)"), NULL, M_MARKS, marks ? MF_CHECK : 0);
	MI(_("Co&lor", "C&or"), NULL, M_COLOR, color ? MF_CHECK : 0);
	MI(_("&Sound", "&Som"), NULL, M_SOUND, sound ? MF_CHECK : 0);
	MI(_("Double Si&ze", "&Dobro do Tamanho"), NULL, M_LARGE, zoom > 1 ? MF_CHECK : 0);
	MI(NULL, NULL, 0, 0);
	MI(_("Best &Times...", "Me&lhores Tempos..."), NULL, M_BEST, 0);
	MI(NULL, NULL, 0, 0);
	MI(_("E&xit", "Sai&r"), "Alt+F4", M_EXIT, 0);
	return n;
}
static void pick(int id) {
	switch (id) {
	case M_NEW: restart(); break;
	case M_L0: case M_L1: case M_L2: set_level(id - M_L0); break;
	case M_CUSTOM: custom(); break;
	case M_MARKS: put("marks", marks = !marks); break;
	case M_COLOR: put("color", color = !color); ui_dirty(win); break;
	case M_SOUND: put("sound", sound = !sound); break;
	case M_LARGE: zoom = zoom > 1 ? 1 : 2; put("large", zoom > 1); fit(); break;
	case M_BEST: best_open(); break;
	case M_EXIT: ui_quit(); break;
	case M_HOW: ui_message(win, _("How to Play", "Como Jogar"), _("Open every square without a mine.\nA number tells how many mines touch that square.\n\nLeft button: opens.\nRight button: flag, question mark, nothing.\nBoth buttons, or the middle one, on a number: opens the neighbors, if its flags are already placed.\nThe face starts a new game.",
		"Abra todas as casas que não têm mina.\nO número diz quantas minas encostam naquela casa.\n\nBotão esquerdo: abre.\nBotão direito: bandeira, interrogação, nada.\nOs dois botões, ou o do meio, num número: abre os vizinhos, se as bandeiras dele já estão postas.\nA carinha começa outro jogo.")); break;
	case M_ABOUT: ui_message(win, _("About", "Sobre"), _("Minefield\nPart of the W31 desktop.", "Campo Minado\nParte do desktop W31.")); break;
	}
}
static struct mbar mb = { .n = 2, .label = label, .fill = fill, .pick = pick, .open = -1, .x0 = 3 };

// ---- mouse
static bool at(double x, double y, int *i, int *j) {
	x = x / zoom - GX; y = (y - MB_H) / zoom - gy();
	*i = (int)(x / CELL); *j = (int)(y / CELL);
	return x >= 0 && y >= 0 && *i < W && *j < H;
}
static bool on_face(double x, double y) { x /= zoom; y = (y - MB_H) / zoom; return x >= bw() / 2 - 12 && x < bw() / 2 + 12 && y >= PAD + 6 && y < PAD + 30; }
static bool face_press;
static void button(struct uiwin *u, double x, double y, int b, bool down, bool dbl) {
	int i, j;
	if (down && mbar_button(&mb, x, y)) return;
	bool in = at(x, y, &i, &j), over = state == WON || state == LOST;
	ui_dirty(u);
	if (down && b == 1 && on_face(x, y)) { face = face_press = true; return; }
	if (!down && b == 1 && face_press) { bool go = face; face = face_press = false; if (go) restart(); return; }
	if (over) { ldown = rdown = chord = false; px = -1; return; }
	if (down) {
		if (b == 1) ldown = true;
		if (b == 3) rdown = true;
		if (b == 2 || (ldown && rdown)) chord = true;
		else if (b == 3 && in && f[j][i].st != OPEN) {
			int s = f[j][i].st;
			f[j][i].st = s == HID ? FLAG : s == FLAG && marks ? QUES : HID;
			left += s == FLAG ? 1 : s == HID ? -1 : 0;
		}
		if (in && (ldown || chord)) { px = i; py = j; }
		return;
	}
	bool was = ldown, ch = chord;
	if (b == 1) ldown = false;
	if (b == 3) rdown = false;
	if (ch) { // o primeiro que solta vale; o outro nao abre nada
		chord = ldown = false;
		if (in && state == PLAY) around(i, j);
	} else if (b == 1 && was && in) {
		if (state == READY && f[j][i].st != FLAG) lay(i, j);
		open_(i, j);
	}
	px = -1;
}
static void motion(struct uiwin *u, double x, double y) {
	int i, j;
	mbar_motion(&mb, x, y);
	if (face_press && face != on_face(x, y)) { face = !face; ui_dirty(u); }
	if (!ldown && !chord) return;
	if (!at(x, y, &i, &j)) i = -1;
	if (i != px || j != py) { px = i; py = j; ui_dirty(u); }
}
static void key(struct uiwin *u, uint32_t s, uint32_t m, const char *utf) {
	if (mbar_key(&mb, s, m)) return;
	if (s == XKB_KEY_F2) restart();
	if (s == XKB_KEY_F1) pick(M_HOW);
}
static void closed(struct uiwin *u) { ui_quit(); }
static const struct uiops ops = { .draw = draw, .button = button, .motion = motion, .key = key, .close = closed };

int main(int argc, char **argv) {
	if (!ui_init("w31-mines")) return 1;
	const char *seed = getenv("W31_MINES_SEED"); // para os testes
	srandom(seed ? (unsigned)atoi(seed) : (unsigned)time(NULL) ^ (unsigned)getpid());
	char *p = config_path("mines.ini");
	ini_read(p, conf_cb);
	free(p);
	if (level < 3) { W = lv[level].w; H = lv[level].h; N = lv[level].n; }
	win = ui_open(&ops, NULL, _("Minefield", "Campo Minado"), bw() * zoom, MB_H + bh() * zoom, NULL, true);
	mb.w = win;
	restart();
	ui_run();
	return 0;
}
