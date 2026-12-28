// Animacoes: o desktop que desliza (sozinho ou acompanhando os dedos no touchpad) e a janela que cresce ate o lugar novo.
// Curtas, desligaveis (animation em wm.ini), e so visuais: foco, desktop atual e tamanhos ja valem desde o primeiro instante.
#include <math.h>
#include "wm.h"

enum { NOWHERE = -2 };
static struct {
	bool on, hand;       // hand: quem manda no progresso sao os dedos
	int from, to, dir;   // dir 1: o que chega vem da direita
	double p, p0, end;   // progresso: 0 so o que sai, 1 so o que chega
	uint32_t t0;
	int ms;
} sl;
static uint32_t last; // o ultimo quadro

int anim_ms(void) { return conf.anim; }
double anim_ease(double t) { t = t < 0 ? 0 : t > 1 ? 1 : t; return 1 - (1 - t) * (1 - t) * (1 - t); } // sai depressa, chega devagar
int anim_step(void) { int hz = wm.hz >= 30000 ? wm.hz / 1000 : 60; return hz > 240 ? 4 : 1000 / hz; }

static struct rect outer(struct win *w) {
	int b, t;
	frame_size(w, &b, &t);
	return (struct rect){ w->x - b, w->y - b - t, w->w + 2 * b, w->h + 2 * b + t };
}

// ---- desktops

void anim_desk(int from, int to) { // chamada com wm.cur ainda em from
	if (!anim_ms() || wm.op.type || wm.locked || overview_active()) { anim_stop(); return; }
	int dir = to > from ? 1 : -1;
	double p = 0;
	if (sl.on && to == sl.from && from == sl.to) p = 1 - sl.p; // voltando no meio do caminho
	else if (sl.on && dir == sl.dir) { from = sl.from; p = sl.p; } // ja vai para esse lado: segue sem salto
	sl = (typeof(sl)){ .on = true, .from = from, .to = to, .dir = dir, .p = p, .p0 = p, .end = 1, .ms = (int)(anim_ms() * (.4 + .6 * (1 - p))) };
}
void anim_hand(double v) { // v: quanto do caminho os dedos andaram; positivo vai para o proximo desktop
	int dir = v > 0 ? 1 : -1, to = wm.cur + dir;
	double p = fabs(v);
	if (to < 0 || to >= wm.ndesk) { to = NOWHERE; p = .06 * (1 - exp(-3 * p)); } // nao ha mais nada desse lado: cede um pouco e volta
	sl = (typeof(sl)){ .on = true, .hand = true, .from = wm.cur, .to = to, .dir = dir, .p = p > 1 ? 1 : p };
	dirty();
}
void anim_hand_end(bool go) {
	if (!sl.on || !sl.hand) return;
	sl.hand = false;
	if (go && sl.to != NOWHERE) { desk_go(sl.to); return; }
	sl.p0 = sl.p; sl.end = 0; sl.t0 = 0; sl.ms = anim_ms() ? anim_ms() : 1;
	dirty();
}
void anim_desk_gone(int d) { // um desktop vazio do meio sumiu e os outros mudaram de numero
	sl.from = sl.from == d ? NOWHERE : sl.from > d ? sl.from - 1 : sl.from;
	sl.to = sl.to == d ? NOWHERE : sl.to > d ? sl.to - 1 : sl.to;
}
void anim_desk_new(int d) { if (sl.from >= d) sl.from++; if (sl.to >= d) sl.to++; } // apareceu um no meio
bool anim_shift(int desk, struct output *o, int *dx) { // este desktop esta a vista? e quanto deslocado?
	*dx = 0;
	if (desk == STICKY || !sl.on || !o) return desk == STICKY || desk == wm.cur;
	if (desk == sl.from) *dx = (int)lround(-sl.dir * sl.p * o->r.w);
	else if (desk == sl.to) *dx = (int)lround(sl.dir * (1 - sl.p) * o->r.w);
	else return false;
	return abs(*dx) < o->r.w;
}
bool anim_sliding(void) { return sl.on; }

// ---- janelas

static bool may(struct win *w) { return anim_ms() && w->w && w->placed && !w->bar && !wm.op.type && !sl.on && !overview_active(); }
static void start(struct win *w, struct rect r) { w->an = (typeof(w->an)){ .on = true, .from = r, .now = r, .born = now_ms() }; }
void anim_win(struct win *w) { // antes de mudar o lugar ou o tamanho de uma janela
	if (!may(w) || w->hidden || w->min || (w->an.on && !w->an.t0)) return;
	start(w, w->an.on ? w->an.now : outer(w));
}
void anim_icon(struct win *w) { // antes de minimizar ou restaurar: a janela encolhe ate virar o icone, ou cresce a partir dele
	if (!may(w) || w->full || !w->iplaced || (w->desk != STICKY && w->desk != wm.cur)) { w->an.on = false; return; }
	start(w, w->an.on ? w->an.now : w->min ? icon_rect(w) : outer(w));
	w->an.icon = true;
	w->an.act = w->drawn.flags & FR_ACTIVE;
}
static struct rect win_now(struct win *w, struct rect to) {
	if (!w->an.t0) {
		if (w->do_propose || w->do_max || w->do_full) return w->an.now; // o programa ainda nem soube
		w->an.t0 = last;
	}
	const double e = anim_ease((double)(last - w->an.t0) / anim_ms());
	struct rect a = w->an.from;
#define L(f) (int)lround(a.f + (to.f - a.f) * e)
	return w->an.now = (struct rect){ L(x), L(y), L(w), L(h) };
}
// Poe a janela no lugar deste quadro. Menor que o tamanho dela, a moldura encolhe junto (frame_render) e o conteudo e' recortado. false: nao aparece.
bool anim_place(struct win *w, int dx, struct output *o) {
	int b, t;
	frame_size(w, &b, &t);
	struct rect full = outer(w), r = w->an.on ? win_now(w, w->min ? icon_rect(w) : full) : full;
	const bool cut = r.w < full.w || r.h < full.h;
	r.x += dx;
	if (!cut && !dx) output_snap(o, &r.x, &r.y);
	const int x = r.x + b, y = r.y + b + t;
	if (r.w > full.w) r.w = full.w;
	if (r.h > full.h) r.h = full.h;
	w->vw = r.w - 2 * b < 1 ? 1 : r.w - 2 * b;
	w->vh = r.h - 2 * b - t < 1 ? 1 : r.h - 2 * b - t;
	bool clip = false;
	if (dx && o && wm.outputs.next != wm.outputs.prev) { // varios monitores: nao invade o vizinho
		int x2 = r.x + r.w, y2 = r.y + r.h;
		if (r.x < o->r.x) r.x = o->r.x;
		if (r.y < o->r.y) r.y = o->r.y;
		if (x2 > o->r.x + o->r.w) x2 = o->r.x + o->r.w;
		if (y2 > o->r.y + o->r.h) y2 = o->r.y + o->r.h;
		r.w = x2 - r.x; r.h = y2 - r.y;
		clip = true;
	}
	if (r.w < 1 || r.h < 1) return false;
	river_node_v1_set_position(w->node, x, y);
	// Sempre recortado: em volta da janela, um programa GNOME tem uma faixa invisivel de 12 pontos que cobriria o nosso titulo e os botoes dele
	if (w->clw != w->vw || w->clh != w->vh) river_window_v1_set_content_clip_box(w->obj, 0, 0, w->clw = w->vw, w->clh = w->vh);
	if (clip) river_window_v1_set_clip_box(w->obj, r.x - x, r.y - y, r.w, r.h);
	else if (w->clipped) river_window_v1_set_clip_box(w->obj, 0, 0, 0, 0);
	w->clipped = clip;
	return true;
}

// ---- tempo

void anim_begin(void) { // inicio de um quadro
	last = now_ms();
	if (!last) last = 1;
	struct win *w; // chegou; ou saiu de vista no meio (outro desktop), ou o programa nao responde: nada disso segura a animacao
	wl_list_for_each(w, &wm.wins, link) if ((w->an.t0 && (int)(last - w->an.t0) >= anim_ms()) || (int)(last - w->an.born) > anim_ms() + 600) w->an.on = false;
	if (!sl.on || sl.hand) return;
	if (!sl.t0) sl.t0 = last;
	double t = sl.ms > 0 ? (double)(last - sl.t0) / sl.ms : 1;
	sl.p = sl.p0 + (sl.end - sl.p0) * anim_ease(t);
	if (t >= 1) sl.on = false;
}
static bool busy(void) {
	if (sl.on && !sl.hand) return true;
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) if (w->an.on) return true;
	return false;
}
void anim_stop(void) {
	bool was = sl.on || busy();
	sl.on = false;
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) w->an.on = false;
	if (was) dirty();
}
int anim_timeout(void) {
	if (!busy()) return -1;
	int d = (int)(last + anim_step() - now_ms());
	return d < 0 ? 0 : d > 100 ? 100 : d;
}
void anim_tick(void) { if (busy() && (int)(now_ms() - last) >= anim_step()) dirty(); }
