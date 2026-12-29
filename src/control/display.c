// Monitores: mapa que se arrasta, resolucao, escala, rotacao e luz noturna.
// O que o usuario confirma fica em ~/.config/w31/displays.ini; "w31-control --displays" reaplica (ao entrar e ao ligar um monitor).
#include <math.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include "control.h"
#include "json.h"

struct mode { int w, h; double hz; };
struct out { char *name, *key, *label; bool on; struct mode m[128]; int nm, cur, pref; int x, y, tr; double scale; };
static const char *const trs[] = { "normal", "90", "180", "270", "flipped", "flipped-90", "flipped-180", "flipped-270" };
enum { MAXO = 8 };
static struct out cur[MAXO], old[MAXO]; // o que esta na tela do dialogo; o que valia ao abrir
static int no, nold;

static int load(struct out *o) {
	char *j = cmd_out("wlr-randr --json 2>/dev/null");
	JsonNode *r = json_from_string(j, NULL);
	int n = 0;
	for (int i = 0; i < j_len(r) && n < MAXO; i++) {
		JsonNode *e = j_at(r, i), *ms = j_get(e, "modes"), *p = j_get(e, "position");
		struct out *v = &o[n];
		*v = (struct out){ .name = strdup(j_str(e, "name")), .on = j_bool(e, "enabled"), .cur = -1, .pref = 0, .x = j_int(p, "x"), .y = j_int(p, "y"), .scale = j_num(e, "scale") };
		char *k = fmt("%s %s %s", j_str(e, "make"), j_str(e, "model"), j_str(e, "serial"));
		g_strstrip(g_strdelimit(k, "[]=\n", ' '));
		v->key = strlen(k) > 3 ? strdup(k) : strdup(v->name);
		v->label = *j_str(e, "model") ? fmt("%s (%s)", j_str(e, "model"), v->name) : strdup(v->name);
		free(k);
		for (int t = 0; t < 8; t++) if (!strcmp(j_str(e, "transform"), trs[t])) v->tr = t;
		for (int m = 0; m < j_len(ms) && v->nm < 128; m++) {
			JsonNode *q = j_at(ms, m);
			if (j_bool(q, "current")) v->cur = v->nm;
			if (j_bool(q, "preferred")) v->pref = v->nm;
			v->m[v->nm++] = (struct mode){ j_int(q, "width"), j_int(q, "height"), j_num(q, "refresh") };
		}
		if (v->cur < 0) v->cur = v->pref;
		if (v->scale <= 0) v->scale = 1;
		for (int t = 0; t < n; t++) if (!strcmp(o[t].key, v->key)) setstr(&v->key, v->name); // dois monitores iguais: pelo conector
		n++;
	}
	if (r) json_node_unref(r);
	free(j);
	return n;
}
static void lsize(const struct out *o, int *w, int *h) { // tamanho no espaco comum, ja com escala e rotacao
	int a = o->nm ? o->m[o->cur].w : 1024, b = o->nm ? o->m[o->cur].h : 768;
	*w = (int)round((o->tr & 1 ? b : a) / o->scale);
	*h = (int)round((o->tr & 1 ? a : b) / o->scale);
}
static void mode_str(const struct mode *m, char *b, size_t n) { // como o wlr-randr le e como fica no displays.ini: 3440x1440@99.982
	char hz[32] = "";
	if (m->hz > 0) g_ascii_formatd(hz, sizeof hz, "%.3f", m->hz); // telas virtuais podem nao ter frequencia, e o wlr-randr recusa "@0"
	snprintf(b, n, "%dx%d%s%s", m->w, m->h, *hz ? "@" : "", hz);
}
static bool apply(const struct out *o, int n) { // tudo num pedido so; o wlroots costuma recusar a primeira tentativa de religar um monitor
	GString *c = g_string_new("wlr-randr");
	for (int i = 0; i < n; i++) {
		char *q = shq(o[i].name);
		g_string_append_printf(c, " --output %s %s", q, o[i].on ? "--on" : "--off");
		free(q);
		if (!o[i].on) continue;
		char sc[64];
		if (o[i].nm) { mode_str(&o[i].m[o[i].cur], sc, sizeof sc); g_string_append_printf(c, " --mode %s", sc); }
		g_ascii_formatd(sc, sizeof sc, "%.4f", o[i].scale);
		g_string_append_printf(c, " --pos %d,%d --transform %s --scale %s", o[i].x, o[i].y, trs[o[i].tr], sc);
	}
	bool ok = false;
	for (int t = 0; t < 4 && !ok; t++) {
		if (t) usleep(300000);
		char *line = fmt("%s >/dev/null 2>&1 && echo ok", c->str), *r = cmd_out(line);
		ok = !strncmp(r, "ok", 2);
		free(r); free(line);
	}
	g_string_free(c, TRUE);
	return ok;
}
static bool lid_closed(void) {
	GDBusConnection *b = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL);
	GVariant *v = b ? g_dbus_connection_call_sync(b, "org.freedesktop.login1", "/org/freedesktop/login1", "org.freedesktop.DBus.Properties", "Get", g_variant_new("(ss)", "org.freedesktop.login1.Manager", "LidClosed"), G_VARIANT_TYPE("(v)"), 0, 1500, NULL, NULL) : NULL, *x;
	bool r = false;
	if (v) { g_variant_get(v, "(v)", &x); r = g_variant_is_of_type(x, G_VARIANT_TYPE_BOOLEAN) && g_variant_get_boolean(x); g_variant_unref(x); g_variant_unref(v); }
	if (b) g_object_unref(b);
	return r;
}
static bool panel(const struct out *o) { // a tela embutida do laptop
	const char *own = getenv("W31_PANEL");
	return own ? !strcmp(o->name, own) : !strncmp(o->name, "eDP", 3) || !strncmp(o->name, "LVDS", 4) || !strncmp(o->name, "DSI", 3);
}
static void save(const struct out *o, int n) {
	bool lid = lid_closed();
	for (int i = 0; i < n; i++) {
		if (lid && panel(&o[i]) && !o[i].on) continue; // apagada so por causa da tampa: ao abrir tem de voltar
		char b[64];
		ini_set("displays.ini", o[i].key, "on", o[i].on ? "1" : "0");
		if (o[i].nm) { mode_str(&o[i].m[o[i].cur], b, sizeof b); ini_set("displays.ini", o[i].key, "mode", b); }
		snprintf(b, sizeof b, "%d,%d", o[i].x, o[i].y); ini_set("displays.ini", o[i].key, "pos", b);
		g_ascii_formatd(b, sizeof b, "%.4g", o[i].scale); ini_set("displays.ini", o[i].key, "scale", b);
		ini_set("displays.ini", o[i].key, "transform", trs[o[i].tr]);
	}
}
static bool saved(struct out *o) { // poe em o o que esta guardado; true se mudou algo
	char *on = ini_get("displays.ini", o->key, "on"), *v;
	struct out was = *o;
	if (!on) return false;
	o->on = atoi(on);
	free(on);
	if ((v = ini_get("displays.ini", o->key, "mode"))) {
		int w = 0, h = 0, best = -1;
		char *at = strchr(v, '@');
		double hz = at ? g_ascii_strtod(at + 1, NULL) : 0;
		if (sscanf(v, "%dx%d", &w, &h) == 2) for (int i = 0; i < o->nm; i++)
			if (o->m[i].w == w && o->m[i].h == h && (best < 0 || fabs(o->m[i].hz - hz) < fabs(o->m[best].hz - hz))) best = i;
		if (best >= 0) o->cur = best;
		free(v);
	}
	if ((v = ini_get("displays.ini", o->key, "pos"))) { sscanf(v, "%d,%d", &o->x, &o->y); free(v); }
	if ((v = ini_get("displays.ini", o->key, "scale"))) { double s = g_ascii_strtod(v, NULL); if (s >= .5 && s <= 4) o->scale = s; free(v); }
	if ((v = ini_get("displays.ini", o->key, "transform"))) { for (int t = 0; t < 8; t++) if (!strcmp(v, trs[t])) o->tr = t; free(v); }
	return was.on != o->on || (o->on && (was.cur != o->cur || was.x != o->x || was.y != o->y || was.tr != o->tr || fabs(was.scale - o->scale) > .005));
}
static char *trial_path(void) { return fmt("%s/w31-displays.trial", getenv("XDG_RUNTIME_DIR") ?: "."); }
int displays_restore(void) { // sem janela: chamado pelo window manager quando aparece um monitor
	struct stat st;
	char *t = trial_path();
	bool trial = stat(t, &st) == 0 && time(NULL) - st.st_mtime < 25; // alguem esta experimentando uma configuracao agora
	free(t);
	if (trial) return 0;
	bool ch = false, any = false;
	no = load(cur);
	for (int i = 0; i < no; i++) { ch |= saved(&cur[i]); any |= cur[i].on; }
	if (!any && no) { cur[0].on = true; ch = true; } // nunca apagar tudo
	int in = -1, ext = 0;
	for (int i = 0; i < no; i++) if (panel(&cur[i])) in = i; else ext += cur[i].on;
	if (in >= 0 && ext && lid_closed()) { // tampa fechada com outro monitor: as janelas vao todas para ele
		char *k = ini_get("displays.ini", cur[in].key, "on");
		if (!k && cur[in].on) save(cur, no); // guarda o arranjo de agora, para voltar igual ao abrir
		free(k);
		ch |= cur[in].on;
		cur[in].on = false;
	}
	return !ch || apply(cur, no) ? 0 : 1;
}
int displays_boot(void) { // o monitor pode estar acordando: nao responder ainda, ou recusar as primeiras tentativas. Insiste por uns 15 s
	if (!cmd_has("wlr-randr")) return 1;
	for (int ms = 250;; ms *= 2) {
		int r = displays_restore();
		if ((no && !r) || ms > 8000) return r;
		usleep(ms * 1000);
	}
}
int displays_lid(const char *what) { // chamado pela barra
	int r = displays_restore();
	if (!strcmp(what, "open")) { execlp("w31-lock", "w31-lock", "--wake", NULL); return 1; }
	for (int i = 0; i < no; i++) if (cur[i].on && !panel(&cur[i])) return r; // ha outro monitor em uso: nada a trancar
	if (!strcmp(what, "lock")) { spawn("exec w31-lock"); usleep(900000); }
	if (lid_closed()) spawn("exec wlopm --off '*'"); // pode ter sido aberta nesse meio tempo
	return r;
}

// ---- dialogo
enum { F_MAP = 10, F_WHICH, F_ON, F_RES, F_HZ, F_SCALE, F_ROT, F_APPLY, F_NIGHT, F_LEFT = 40 };
static struct dlg *dd;
static int sel;
static const double scales[] = { 1, 1.25, 1.5, 1.75, 2, 2.5, 3 };
static struct mode res[128];
static int nres, hzs[128], nhz;

static bool touch(const struct out *a, const struct out *b) {
	int aw, ah, bw, bh;
	lsize(a, &aw, &ah); lsize(b, &bw, &bh);
	return a->x <= b->x + bw && b->x <= a->x + aw && a->y <= b->y + bh && b->y <= a->y + ah
		&& !((a->x == b->x + bw || b->x == a->x + aw) && (a->y == b->y + bh || b->y == a->y + ah)); // so o canto nao vale
}
static bool overlap(const struct out *a, const struct out *b) {
	int aw, ah, bw, bh;
	lsize(a, &aw, &ah); lsize(b, &bw, &bh);
	return a->x < b->x + bw && b->x < a->x + aw && a->y < b->y + bh && b->y < a->y + ah;
}
static int align(int v, int size, int o, int osize) { // encosta pontas ou centros que ficaram perto, e garante contato
	int t[] = { o, o + osize - size, o + (osize - size) / 2 }, near = osize / 12;
	for (int i = 0; i < 3; i++) if (abs(v - t[i]) <= near) return t[i];
	return v < o - size + 40 ? o - size + 40 : v > o + osize - 40 ? o + osize - 40 : v;
}
static void snap(int i, const bool *in) { // leva o monitor i para o encosto livre mais proximo de um dos marcados
	int w, h, bx = cur[i].x, by = cur[i].y;
	double best = 1e18;
	struct out t = cur[i];
	lsize(&t, &w, &h);
	for (int j = 0; j < no; j++) {
		if (j == i || !cur[j].on || !in[j]) continue;
		int ow, oh;
		lsize(&cur[j], &ow, &oh);
		for (int s = 0; s < 4; s++) {
			t.x = s == 0 ? cur[j].x - w : s == 1 ? cur[j].x + ow : align(cur[i].x, w, cur[j].x, ow);
			t.y = s == 2 ? cur[j].y - h : s == 3 ? cur[j].y + oh : align(cur[i].y, h, cur[j].y, oh);
			bool bad = false;
			for (int k = 0; k < no; k++) if (k != i && cur[k].on && in[k] && overlap(&t, &cur[k])) bad = true;
			double d = hypot(t.x - cur[i].x, t.y - cur[i].y);
			if (!bad && d < best) { best = d; bx = t.x; by = t.y; }
		}
	}
	cur[i].x = bx; cur[i].y = by;
}
static void tidy(int moved) { // sem buracos nem sobreposicao, com o canto em 0,0
	bool in[MAXO] = { 0 };
	int left = 0, first = -1, mx = 1 << 30, my = 1 << 30;
	for (int i = 0; i < no; i++) if (cur[i].on) { left++; if (first < 0 && i != moved) first = i; }
	if (first < 0) first = moved;
	if (first >= 0 && left) { in[first] = true; left--; }
	while (left > 0) {
		int pick = -1;
		for (int i = 0; i < no && pick < 0; i++) if (cur[i].on && !in[i] && i != moved) for (int j = 0; j < no; j++) if (in[j] && touch(&cur[i], &cur[j])) pick = i;
		for (int i = 0; i < no && pick < 0; i++) if (cur[i].on && !in[i] && (i != moved || left == 1)) pick = i;
		if (pick < 0) break;
		snap(pick, in);
		in[pick] = true;
		left--;
	}
	for (int i = 0; i < no; i++) if (cur[i].on) { if (cur[i].x < mx) mx = cur[i].x; if (cur[i].y < my) my = cur[i].y; }
	for (int i = 0; i < no; i++) if (cur[i].on) { cur[i].x -= mx; cur[i].y -= my; }
}
static double map_fit(struct ctl *k, double *ox, double *oy) {
	int x1 = 1 << 30, y1 = 1 << 30, x2 = -(1 << 30), y2 = -(1 << 30), w, h;
	for (int i = 0; i < no; i++) if (cur[i].on) {
		lsize(&cur[i], &w, &h);
		if (cur[i].x < x1) x1 = cur[i].x;
		if (cur[i].y < y1) y1 = cur[i].y;
		if (cur[i].x + w > x2) x2 = cur[i].x + w;
		if (cur[i].y + h > y2) y2 = cur[i].y + h;
	}
	if (x2 <= x1) { *ox = *oy = 0; return .05; }
	double s = fmin((k->w - 60.) / (x2 - x1), (k->h - 40.) / (y2 - y1));
	*ox = (k->w - (x2 - x1) * s) / 2 - x1 * s;
	*oy = (k->h - (y2 - y1) * s) / 2 - y1 * s;
	return s;
}
static struct { bool on; double s, ox, oy, gx, gy; } drag;
static void map_draw(struct dlg *d, struct ctl *k, cairo_t *c) {
	double ox, oy, s = map_fit(k, &ox, &oy);
	if (drag.on) { s = drag.s; ox = drag.ox; oy = drag.oy; }
	d_rect(c, COL(WORKSPACE), 0, 0, k->w, k->h);
	d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h);
	cairo_rectangle(c, 1, 1, k->w - 2, k->h - 2);
	cairo_clip(c);
	for (int p = 0; p < 2; p++) for (int i = 0; i < no; i++) {
		int w, h;
		if (!cur[i].on || (i == sel) != p) continue;
		lsize(&cur[i], &w, &h);
		double x = floor(ox + cur[i].x * s), y = floor(oy + cur[i].y * s), W = floor(w * s), H = floor(h * s);
		d_rect(c, COL(FRAME), x, y, W, H);
		d_rect(c, COL(FACE), x + 1, y + 1, W - 2, H - 2);
		d_rect(c, i == sel ? COL(TITLE) : COL(DESKTOP), x + 5, y + 5, W - 10, H - 10);
		d_rgb(c, i == sel ? COL(TITLETEXT) : 0xFFFFFF);
		d_text(c, cur[i].name, FT_BOLD, x + 6, y + 6, W - 12, H - 12, AL_CENTER);
	}
}
static void fill(void);
static void map_mouse(struct dlg *d, struct ctl *k, double x, double y, int ev) {
	double ox, oy, s = map_fit(k, &ox, &oy);
	if (ev == 1) for (int i = no - 1; i >= 0; i--) {
		int w, h;
		if (!cur[i].on) continue;
		lsize(&cur[i], &w, &h);
		if (x < ox + cur[i].x * s || y < oy + cur[i].y * s || x >= ox + (cur[i].x + w) * s || y >= oy + (cur[i].y + h) * s) continue;
		sel = i;
		drag.on = true; drag.s = s; drag.ox = ox; drag.oy = oy;
		drag.gx = (x - ox) / s - cur[i].x; drag.gy = (y - oy) / s - cur[i].y;
		fill();
		break;
	}
	if (ev == 0 && drag.on) { cur[sel].x = (int)((x - drag.ox) / drag.s - drag.gx); cur[sel].y = (int)((y - drag.oy) / drag.s - drag.gy); }
	if (ev == -1 && drag.on) { drag.on = false; tidy(sel); }
	ui_dirty(d->w);
}
static void hz_fill(void) {
	struct out *o = &cur[sel];
	char *v[128];
	int s = 0;
	nhz = 0;
	for (int i = 0; i < o->nm; i++) if (o->m[i].w == o->m[o->cur].w && o->m[i].h == o->m[o->cur].h) { if (i == o->cur) s = nhz; hzs[nhz] = i; v[nhz++] = fmt("%.2f Hz", o->m[i].hz); }
	dlg_items(dd, F_HZ, v, nhz);
	dlg_select(dd, F_HZ, nhz ? s : -1);
	for (int i = 0; i < nhz; i++) free(v[i]);
}
static void fill(void) {
	struct out *o = &cur[sel];
	char *v[128];
	int s = 0, on = 0;
	for (int i = 0; i < no; i++) { v[i] = cur[i].label; on += cur[i].on; }
	dlg_items(dd, F_WHICH, v, no);
	dlg_select(dd, F_WHICH, sel);
	dlg_get(dd, F_ON)->on = o->on;
	dlg_enable(dd, F_ON, !o->on || on > 1);
	nres = 0;
	for (int i = 0; i < o->nm; i++) {
		int k = 0;
		while (k < nres && (res[k].w != o->m[i].w || res[k].h != o->m[i].h)) k++;
		if (k == nres) res[nres++] = o->m[i];
	}
	for (int i = 1; i < nres; i++) for (int j = i; j > 0 && (long)res[j].w * res[j].h > (long)res[j - 1].w * res[j - 1].h; j--) { struct mode t = res[j]; res[j] = res[j - 1]; res[j - 1] = t; }
	for (int i = 0; i < nres; i++) {
		if (o->nm && res[i].w == o->m[o->cur].w && res[i].h == o->m[o->cur].h) s = i;
		v[i] = fmt("%d x %d%s", res[i].w, res[i].h, o->nm && res[i].w == o->m[o->pref].w && res[i].h == o->m[o->pref].h ? _(" (native)", " (nativa)") : "");
	}
	dlg_items(dd, F_RES, v, nres);
	dlg_select(dd, F_RES, nres ? s : -1);
	for (int i = 0; i < nres; i++) free(v[i]);
	hz_fill();
	s = 0;
	for (int i = 0; i < 7; i++) if (fabs(scales[i] - o->scale) < fabs(scales[s] - o->scale)) s = i;
	dlg_select(dd, F_SCALE, s);
	dlg_select(dd, F_ROT, o->tr);
	static const int ids[] = { F_RES, F_HZ, F_SCALE, F_ROT };
	for (int i = 0; i < 4; i++) dlg_enable(dd, ids[i], o->on);
	ui_dirty(dd->w);
}

// ---- "ficou bom?": volta sozinho se ninguem responder (a tela pode ter ficado preta)
static struct dlg *kd;
static int left;
static bool closing;
static void tick(void *x);
static void keep_done(bool ok) {
	char *t = trial_path();
	ui_timer(-1, tick, NULL);
	kd = NULL;
	if (ok) { save(cur, no); memcpy(old, cur, sizeof old); nold = no; }
	else { apply(old, nold); memcpy(cur, old, sizeof cur); no = nold; if (sel >= no) sel = 0; fill(); }
	unlink(t);
	free(t);
	if (ok && closing) { struct dlg *d = dd; dd = NULL; dlg_close(d); }
	closing = false;
}
static void keep_cb(struct dlg *d, int id) { if (id == ID_OK || id == ID_CANCEL) { dlg_close(d); keep_done(id == ID_OK); } }
static void tick(void *x) {
	if (!kd) return;
	if (--left <= 0) { struct dlg *d = kd; dlg_close(d); keep_done(false); return; }
	char *t = fmt(_("Going back to the previous setting in %d seconds.", "Voltando ao que era em %d segundos."), left);
	dlg_settext(kd, F_LEFT, t);
	free(t);
	ui_timer(1000, tick, NULL);
}
static bool changed(void) {
	if (no != nold) return true;
	for (int i = 0; i < no; i++) if (cur[i].on != old[i].on || (cur[i].on && (cur[i].cur != old[i].cur || cur[i].x != old[i].x || cur[i].y != old[i].y || cur[i].tr != old[i].tr || fabs(cur[i].scale - old[i].scale) > .005))) return true;
	return false;
}
static bool try_it(void) { // true: nada a fazer
	if (!changed()) return true;
	char *t = trial_path();
	FILE *f = fopen(t, "we");
	if (f) fclose(f);
	free(t);
	if (!apply(cur, no)) { apply(old, nold); failed(dd->w, _("Displays", "Monitores"), _("The monitor did not accept this setting.", "O monitor não aceitou essa configuração.")); return false; }
	left = 16;
	kd = dlg_open(dd->w, _("Displays", "Monitores"), 400, 110, keep_cb, NULL);
	dlg_add(kd, CT_TEXT, -1, 16, 14, 270, 34, _("Keep this display setting?", "Ficar com esta configuração?"));
	dlg_add(kd, CT_TEXT, F_LEFT, 16, 52, 270, 40, "");
	dlg_add(kd, CT_BUTTON, ID_OK, 302, 14, 84, 26, _("&Keep", "&Ficar"));
	dlg_add(kd, CT_BUTTON, ID_CANCEL, 302, 46, 84, 26, _("&Revert", "&Voltar"));
	kd->focus = 3; // Enter sem ver a tela volta ao que era
	tick(NULL);
	return false;
}

// ---- luz noturna: quem muda a cor da tela e' a barra, lendo night.ini
enum { N_ON = 60, N_FROM, N_TO, N_TEMP, N_ALWAYS };
static void night_test(int temp) {
	char b[32];
	snprintf(b, sizeof b, "%d %ld", temp, (long)time(NULL) + 5);
	ini_set("night.ini", "night", "test", b);
}
static int hhmm(const char *s) { int h = -1, m = 0; return sscanf(s, "%d:%d", &h, &m) >= 1 && h >= 0 && h < 24 && m >= 0 && m < 60 ? h * 60 + m : -1; }
static void n_en(struct dlg *d) {
	bool on = dlg_get(d, N_ON)->on, al = dlg_get(d, N_ALWAYS)->on;
	dlg_enable(d, N_TEMP, on); dlg_enable(d, N_ALWAYS, on);
	dlg_enable(d, N_FROM, on && !al); dlg_enable(d, N_TO, on && !al);
}
static void n_cb(struct dlg *d, int id) {
	if (id == N_ON || id == N_ALWAYS) n_en(d);
	if (id == N_TEMP) night_test(8500 - dlg_get(d, N_TEMP)->val);
	if (id != ID_OK && id != ID_CANCEL) return;
	if (id == ID_OK) {
		const char *a = dlg_get(d, N_FROM)->text, *b = dlg_get(d, N_TO)->text;
		char v[16];
		if (hhmm(a) < 0 || hhmm(b) < 0) { ui_message(d->w, _("Night Light", "Luz Noturna"), _("Type the times as in 20:30.", "Digite as horas como 20:30.")); return; }
		ini_set("night.ini", "night", "from", a);
		ini_set("night.ini", "night", "to", b);
		ini_set("night.ini", "night", "always", dlg_get(d, N_ALWAYS)->on ? "1" : "0");
		snprintf(v, sizeof v, "%d", 8500 - dlg_get(d, N_TEMP)->val);
		ini_set("night.ini", "night", "temp", v);
		ini_set("night.ini", "night", "on", dlg_get(d, N_ON)->on ? "1" : "0");
	}
	ini_set("night.ini", "night", "test", NULL);
	dlg_close(d);
}
static void night_open(struct uiwin *p) {
	struct dlg *d = dlg_open(p, _("Night Light", "Luz Noturna"), 420, 200, n_cb, NULL);
	char *a = get_str("night.ini", "night", "from", "20:00"), *b = get_str("night.ini", "night", "to", "06:00");
	dlg_add(d, CT_CHECK, N_ON, 14, 12, 290, 19, _("&Warmer colors at night", "&Cores mais quentes à noite"))->on = get_int("night.ini", "night", "on", 0);
	dlg_add(d, CT_CHECK, N_ALWAYS, 14, 36, 290, 19, _("&All day long", "O d&ia todo"))->on = get_int("night.ini", "night", "always", 0);
	dlg_add(d, CT_LABEL, N_FROM, 14, 68, 50, 22, _("&From:", "&Das:"));
	dlg_add(d, CT_EDIT, N_FROM, 66, 68, 70, 22, a);
	dlg_add(d, CT_LABEL, N_TO, 154, 68, 40, 22, _("&To:", "&Às:"));
	dlg_add(d, CT_EDIT, N_TO, 196, 68, 70, 22, b);
	dlg_add(d, CT_GROUP, -1, 12, 104, 294, 68, _("&Color", "&Tom"));
	struct ctl *k = dlg_add(d, CT_SCROLL, N_TEMP, 24, 126, 270, 19, "");
	k->min = 2500; k->max = 6500; k->val = 8500 - get_int("night.ini", "night", "temp", 4000);
	dlg_add(d, CT_LABEL, -1, 24, 148, 100, 16, _("Less warm", "Menos quente"));
	dlg_add(d, CT_LABEL, -1, 210, 148, 90, 16, _("Warmer", "Mais quente"));
	dlg_okcancel(d, 322, 14);
	n_en(d);
	free(a); free(b);
}
static void cb(struct dlg *d, int id) {
	struct out *o = &cur[sel];
	int s;
	switch (id) {
	case F_WHICH: sel = dlg_get(d, F_WHICH)->sel; fill(); break;
	case F_ON: o->on = dlg_get(d, F_ON)->on; if (o->on) { o->x = 1 << 20; o->y = 0; } tidy(sel); fill(); break;
	case F_RES:
		s = dlg_get(d, F_RES)->sel;
		for (int i = 0, best = -1; i < o->nm; i++) if (o->m[i].w == res[s].w && o->m[i].h == res[s].h && (best < 0 || o->m[i].hz > o->m[best].hz)) o->cur = best = i;
		hz_fill(); tidy(-1); ui_dirty(d->w);
		break;
	case F_HZ: o->cur = hzs[dlg_get(d, F_HZ)->sel]; break;
	case F_SCALE: o->scale = scales[dlg_get(d, F_SCALE)->sel]; tidy(-1); ui_dirty(d->w); break;
	case F_ROT: o->tr = dlg_get(d, F_ROT)->sel; tidy(-1); ui_dirty(d->w); break;
	case F_NIGHT: night_open(d->w); break;
	case F_APPLY: closing = false; try_it(); break;
	case ID_OK: closing = true; if (!try_it()) break; closing = false; // fallthrough
	case ID_CANCEL: dd = NULL; dlg_close(d); break;
	}
}
void display_open(struct uiwin *p) {
	if (dd) return;
	if (!cmd_has("wlr-randr")) { need(p, "Install the package wlr-randr.", "Instale o pacote wlr-randr."); return; }
	no = load(cur);
	if (!no) { need(p, "No monitor answered.", "Nenhum monitor respondeu."); return; }
	memcpy(old, cur, sizeof old);
	nold = no;
	sel = 0;
	struct dlg *d = dd = dlg_open(p, _("Displays", "Monitores"), 520, 396, cb, NULL);
	struct ctl *k = dlg_add(d, CT_CUSTOM, F_MAP, 14, 14, 390, 180, "");
	k->draw = map_draw; k->mouse = map_mouse;
	dlg_add(d, CT_LABEL, -1, 14, 196, 390, 18, no > 1 ? _("Drag the monitors to match your desk.", "Arraste os monitores como estão na mesa.") : "");
	static const char *const en[] = { "&Monitor:", "&Resolution:", "Re&fresh:", "&Scale:", "R&otation:" }, *const pt[] = { "&Monitor:", "&Resolução:", "&Frequência:", "&Escala:", "Ro&tação:" };
	static const int ids[] = { F_WHICH, F_RES, F_HZ, F_SCALE, F_ROT };
	for (int i = 0; i < 5; i++) {
		dlg_add(d, CT_LABEL, -1, 14, 220 + i * 32 + (i > 0) * 4, 90, 22, _(en[i], pt[i]));
		dlg_add(d, CT_COMBO, ids[i], 106, 220 + i * 32 + (i > 0) * 4, i ? 200 : 298, 22, "");
	}
	dlg_add(d, CT_CHECK, F_ON, 320, 258, 90, 19, _("&In use", "Em &uso"));
	char *sc[] = { "100%", "125%", "150%", "175%", "200%", "250%", "300%" }, *ro[] = { _("None", "Nenhuma"), "90°", "180°", "270°", _("Mirrored", "Espelhado"), _("Mirrored, 90°", "Espelhado, 90°"), _("Mirrored, 180°", "Espelhado, 180°"), _("Mirrored, 270°", "Espelhado, 270°") };
	dlg_items(d, F_SCALE, sc, 7);
	dlg_items(d, F_ROT, ro, 8);
	dlg_okcancel(d, 420, 14);
	dlg_add(d, CT_BUTTON, F_APPLY, 420, 78, 84, 26, _("&Apply", "&Aplicar"));
	dlg_add(d, CT_BUTTON, F_NIGHT, 420, 122, 84, 26, _("&Night...", "&Noite..."));
	fill();
}
