// Servidor de notificacoes: avisos em janelinhas 3.1 no canto, com acoes e historico.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "bar.h"

#define N_NAME "org.freedesktop.Notifications"
#define N_PATH "/org/freedesktop/Notifications"
enum { NW = 330, PAD = 10, MAXSHOW = 5, HIST = 15 };

struct note {
	uint32_t id;
	char *app, *desk, *title, *body, *sender;
	char *akey[4], *alabel[4];
	int nact, urgency, timeout;
	bool hush;                 // o programa toca o proprio som
	bool deflt;                // tem acao padrao (clicar no corpo)
	bool passing;              // so de passagem ("transient"): nao vai para a lista
	cairo_surface_t *icon;
	struct uiwin *w;
	uint32_t until;            // 0: fica ate ser fechado
	int body_h, press;
	time_t when;
};
static struct note *live[MAXSHOW + 32]; // os primeiros MAXSHOW aparecem; o resto espera
static int nlive;
// A lista do envelope. Um aviso sai dela sozinho: quando a pessoa o fecha ou clica nele, quando o programa o retira (a mensagem foi lida no
// celular), quando ela vai ate a janela do programa, ou depois de um tempo sem nada disso. O tempo longe do computador nao conta.
static struct hist { uint32_t id, until; char *title, *app, *desk, *sender; bool seen; time_t when; } hist[HIST];
static int nhist;
static double keep = 60; // [notify] keep, em minutos; 0: ate a pessoa limpar
static int away = -1;    // >= 0: ela se afastou, e ate agora ja passou isto
static uint32_t away_at;
static bool quiet;
static uint32_t next_id = 1;
static int show_ms = 7000, corner; // [notify] time e corner (0 sup. direito, 1 sup. esquerdo, 2 inf. direito, 3 inf. esquerdo)
static uint32_t keep_ms(void);
static void hist_wait(void);
static char *mute[128];
static int nmute;
static void conf_cb(const char *sec, const char *k, const char *v) {
	if (!strcmp(sec, "mute")) { if (atoi(v) && nmute < 128) mute[nmute++] = strdup(k); }
	else if (strcmp(sec, "notify")) return;
	else if (!strcmp(k, "quiet")) quiet = atoi(v);
	else if (!strcmp(k, "time")) show_ms = atoi(v) < 1 ? 1000 : atoi(v) * 1000;
	else if (!strcmp(k, "corner")) corner = atoi(v) & 3;
	else if (!strcmp(k, "keep")) keep = CLAMP(g_ascii_strtod(v, NULL), 0, 20160);
}
void notify_conf(void) {
	char *p = config_path("bar.ini");
	while (nmute) free(mute[--nmute]);
	const double was = keep;
	quiet = false; show_ms = 7000; corner = 0; keep = 60;
	ini_read(p, conf_cb);
	free(p);
	if (keep != was) for (int i = 0; i < nhist; i++) hist[i].until = now_ms() + keep_ms();
	idle_away(!keep ? 0 : keep_ms() < 240000 ? keep_ms() / 2 : 120000);
	hist_wait();
}
static bool silent(const struct note *n) {
	for (int i = 0; i < nmute; i++) if ((n->desk && !strcasecmp(n->desk, mute[i])) || !strcasecmp(n->app, mute[i])) return true;
	return false;
}

int notify_unread(void) { int n = 0; for (int i = 0; i < nhist; i++) n += !hist[i].seen; return n; }
static uint32_t keep_ms(void) { return (uint32_t)(keep * 60000); }
static void hist_del(int i) {
	free(hist[i].title); free(hist[i].app); free(hist[i].desk); free(hist[i].sender);
	memmove(hist + i, hist + i + 1, (--nhist - i) * sizeof *hist);
}
static bool on_screen(uint32_t id);
static void hist_tick(void *d) {
	uint32_t now = now_ms();
	for (int i = nhist - 1; i >= 0; i--) if (keep && away < 0 && (int)(hist[i].until - now) <= 0 && !on_screen(hist[i].id)) hist_del(i);
	hist_wait();
	bar_layout();
}
static void hist_wait(void) { // um unico alarme, para o primeiro que vencer
	int best = -1;
	uint32_t now = now_ms();
	for (int i = 0; i < nhist && keep && away < 0; i++) {
		int d = (int)(hist[i].until - now) + 20;
		if (on_screen(hist[i].id) && d < 60000) d = 60000; // um urgente, que fica na tela: a lista espera por ele
		if (d < 20) d = 20;
		if (best < 0 || d < best) best = d;
	}
	ui_timer(best, hist_tick, NULL);
}
static void hist_drop(uint32_t id) {
	for (int i = 0; i < nhist; i++) if (hist[i].id == id) { hist_del(i); hist_wait(); bar_layout(); return; }
}
void notify_app(const char *app) { // a janela dele veio para a frente
	bool any = false;
	for (int i = nhist - 1; i >= 0; i--) if (front_app(hist[i].desk, hist[i].app) && !on_screen(hist[i].id)) { hist_del(i); any = true; }
	if (any) { hist_wait(); bar_layout(); }
}
void notify_away(int ms) {
	if (ms >= 0) { away = ms; away_at = now_ms(); }
	else if (away >= 0) {
		for (int i = 0; i < nhist; i++) { // o que chegou no meio conta do instante em que ela voltou
			uint32_t gone = now_ms() - away_at + away, age = hist[i].until - keep_ms(), here = now_ms() - age;
			hist[i].until += here < gone ? here : gone;
		}
		away = -1;
	}
	hist_wait();
}
bool notify_quiet(void) { return quiet; }

static void note_free(struct note *n) {
	free(n->app); free(n->desk); free(n->title); free(n->body); free(n->sender);
	for (int i = 0; i < n->nact; i++) { free(n->akey[i]); free(n->alabel[i]); }
	if (n->icon) cairo_surface_destroy(n->icon);
	free(n);
}
static void show_all(void);
static bool on_screen(uint32_t id) { for (int i = 0; i < nlive; i++) if (live[i]->id == id) return true; return false; }
static void notify_tick(void *d);
static void notify_wait(void);
static void note_close(struct note *n, uint32_t reason) { // 1 expirou, 2 fechado pelo usuario, 3 pelo programa
	int i = 0;
	while (i < nlive && live[i] != n) i++;
	if (i == nlive) return;
	if (reason) sd_bus_emit_signal(bus, N_PATH, N_NAME, "NotificationClosed", "uu", n->id, reason);
	if (n->w) ui_close(n->w);
	memmove(live + i, live + i + 1, (--nlive - i) * sizeof *live);
	if (reason > 1 || (reason && front_app(n->desk, n->app))) hist_drop(n->id); // resolvido, ou venceu com a pessoa no proprio programa
	else hist_wait(); // se o prazo dele na lista ja passou, esperava so por isto
	note_free(n);
	show_all();
}
static void act(struct note *n, const char *key) {
	sd_bus_emit_signal(bus, N_PATH, N_NAME, "ActionInvoked", "us", n->id, key);
	focus_app(n->desk, n->app); // o programa nao consegue se trazer para frente sozinho no Wayland
	note_close(n, 2);
}

// ---- janela do aviso

static int note_h(struct note *n) { return FR_T + 1 + 10 + (n->body_h + 20 > 40 ? n->body_h + 20 : 40) + (n->nact ? 32 : 0) + 8; }
static struct rect2 { double x, y, w, h; } act_rect(struct note *n, int i) {
	double w = (NW - 20 - 6 * (n->nact - 1)) / (double)n->nact;
	return (struct rect2){ 10 + i * (int)(w + 6), note_h(n) - 34, (int)w, 24 };
}
static void body_draw(cairo_t *c, const char *s, double x, double y, double w) { // ate 4 linhas
	char *t = strdup(s), *sv;
	for (char *l = strtok_r(t, "\n", &sv); l; l = strtok_r(NULL, "\n", &sv)) {
		int h;
		d_text_size(l, FT_SMALL | FT_WRAP2, w, NULL, &h);
		d_text(c, l, FT_SMALL | FT_WRAP2, x, y, w, h, AL_LEFT);
		y += h;
	}
	free(t);
}
static int body_height(const char *s, double w) {
	char *t = strdup(s), *sv;
	int sum = 0;
	for (char *l = strtok_r(t, "\n", &sv); l; l = strtok_r(NULL, "\n", &sv)) { int h; d_text_size(l, FT_SMALL | FT_WRAP2, w, NULL, &h); sum += h; }
	free(t);
	return sum;
}
static void draw(struct uiwin *u, cairo_t *c) {
	struct note *n = u->data;
	bool crit = n->urgency == 2;
	d_rect(c, COL(WINDOW), 0, 0, u->w, u->h);
	d_box(c, COL(FRAME), 0, 0, u->w, u->h);
	d_rect(c, crit ? 0x800000 : COL(TITLE), 1, 1, u->w - 2, FR_S);
	d_rect(c, COL(FRAME), 1, FR_T, u->w - 2, 1);
	d_rect(c, COL(FACE), 1, 1, FR_S, FR_S);
	d_rect(c, COL(FRAME), FR_T, 1, 1, FR_S);
	d_rect(c, COL(SHADOW), 5, 9, 12, 3);
	d_rect(c, COL(FRAME), 4, 8, 12, 3);
	d_rect(c, COL(LIGHT), 5, 9, 10, 1);
	d_rgb(c, COL(TITLETEXT));
	d_text(c, n->app, FT_BOLD, 24, 1, u->w - 48, FR_S, AL_CENTER);
	d_icon(c, n->icon, PAD, FR_T + 11, 32);
	d_rgb(c, COL(WINDOWTEXT));
	d_text(c, n->title, FT_BOLD, PAD + 42, FR_T + 9, u->w - 2 * PAD - 42, 18, AL_LEFT);
	body_draw(c, n->body, PAD + 42, FR_T + 28, u->w - 2 * PAD - 42);
	for (int i = 0; i < n->nact; i++) { struct rect2 r = act_rect(n, i); d_button(c, r.x, r.y, r.w, r.h, n->alabel[i], n->press == i + 1, false, false); }
}
static int act_at(struct note *n, double x, double y) {
	for (int i = 0; i < n->nact; i++) { struct rect2 r = act_rect(n, i); if (x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) return i + 1; }
	return 0;
}
static void button(struct uiwin *u, double x, double y, int b, bool down, bool dbl) {
	struct note *n = u->data;
	int a = act_at(n, x, y);
	if (down) { n->press = a; ui_dirty(u); return; }
	int was = n->press;
	n->press = 0;
	ui_dirty(u);
	if (b != 1 || (x < FR_T && y < FR_T)) { note_close(n, 2); return; }
	if (a && a == was) act(n, n->akey[a - 1]);
	else if (!a && !was) act(n, "default");
}
static void motion(struct uiwin *u, double x, double y) { // com o ponteiro em cima, nao expira
	struct note *n = u->data;
	if (n->timeout) n->until = x < 0 ? now_ms() + 3000 : 0;
	notify_wait();
}
static void show_all(void);
static void again(void *d) { show_all(); }
static void come_back(void) { ui_timer(100, again, NULL); }
static void gone(struct uiwin *u) { ((struct note *)u->data)->w = NULL; ui_close(u); come_back(); } // o monitor sumiu: o aviso continua, e volta com ele ou noutro
static const struct uiops ops = { .draw = draw, .button = button, .motion = motion, .close = gone };

static void notify_tick(void *d) {
	uint32_t now = now_ms();
	for (int i = 0; i < nlive && i < MAXSHOW; i++) if (live[i]->until && (int)(live[i]->until - now) <= 0) { note_close(live[i], 1); i = -1; }
	notify_wait();
}
static void notify_wait(void) { // acorda uma vez so, quando o primeiro vencer; os que ficam ate alguem ver nao acordam ninguem
	int best = -1;
	uint32_t now = now_ms();
	for (int i = 0; i < nlive && i < MAXSHOW; i++) if (live[i]->until) {
		int d = (int)(live[i]->until - now) + 5;
		if (d < 5) d = 5;
		if (best < 0 || d < best) best = d;
	}
	ui_timer(best, notify_tick, NULL);
}
static void show_all(void) {
	int y = 8;
	uint32_t an = (corner & 2 ? 2 : 1) | (corner & 1 ? 4 : 8);
	for (int i = 0; i < nlive && i < MAXSHOW; i++) { // empilhados a partir do canto; em cima, abaixo da barra
		struct note *n = live[i];
		int h = note_h(n);
		if (!n->w) {
			n->w = ui_layer(&ops, n, "w31-notify", NW, h, an, zi(y + 40), zi(8), zi(y), zi(8));
			if (n->timeout && !n->until) n->until = now_ms() + n->timeout; // o prazo corre mesmo sem monitor: quem volta nao encontra a noite inteira na tela, so na lista
		} else { ui_resize(n->w, NW, h); ui_layer_margin(n->w, zi(y + 40), zi(8), zi(y), zi(8)); }
		y += h + 6;
	}
	notify_wait();
}

// ---- D-Bus

static char *plain(const char *s) { // tira marcacao HTML e entidades do corpo
	char *o = malloc(strlen(s) + 1), *p = o;
	static const struct { const char *e; char c; } ent[] = { { "&lt;", '<' }, { "&gt;", '>' }, { "&amp;", '&' }, { "&quot;", '"' }, { "&apos;", '\'' }, { "&#39;", '\'' }, { "&nbsp;", ' ' } };
	while (*s) {
		if (*s == '<') {
			const char *e = strchr(s, '>');
			if (e && (s[1] == '/' || (s[1] | 32) == 'b' || (s[1] | 32) == 'i' || (s[1] | 32) == 'u' || (s[1] | 32) == 'a')) { if (!strncmp(s, "<br", 3)) *p++ = '\n'; s = e + 1; continue; }
		}
		if (*s == '&') {
			size_t k = 0;
			for (; k < sizeof ent / sizeof *ent; k++) if (!strncmp(s, ent[k].e, strlen(ent[k].e))) break;
			if (k < sizeof ent / sizeof *ent) { *p++ = ent[k].c; s += strlen(ent[k].e); continue; }
		}
		*p++ = *s++;
	}
	*p = 0;
	return o;
}

static int read_hints(sd_bus_message *m, struct note *n, char **image) {
	int r = sd_bus_message_enter_container(m, 'a', "{sv}");
	if (r < 0) return r;
	while ((r = sd_bus_message_enter_container(m, 'e', "sv")) > 0) {
		const char *k, *sig, *s;
		if ((r = sd_bus_message_read(m, "s", &k)) < 0 || (r = sd_bus_message_peek_type(m, NULL, &sig)) < 0 || (r = sd_bus_message_enter_container(m, 'v', sig)) < 0) return r;
		if (!strcmp(k, "urgency") && !strcmp(sig, "y")) {
			uint8_t u;
			r = sd_bus_message_read(m, "y", &u);
			n->urgency = u;
		} else if (!strcmp(k, "suppress-sound") && !strcmp(sig, "b")) {
			int b = 0;
			r = sd_bus_message_read(m, "b", &b);
			n->hush |= b;
		} else if (!strcmp(k, "transient") && !strcmp(sig, "b")) {
			int b = 0;
			r = sd_bus_message_read(m, "b", &b);
			n->passing = b;
		} else if (!strcmp(k, "sound-file") || !strcmp(k, "sound-name")) {
			n->hush = true;
			r = sd_bus_message_skip(m, sig);
		} else if (!strcmp(sig, "s") && (!strcmp(k, "desktop-entry") || !strcmp(k, "image-path") || !strcmp(k, "image_path"))) {
			r = sd_bus_message_read(m, "s", &s);
			if (r >= 0) setstr(*k == 'd' ? &n->desk : image, s);
		} else if (!strcmp(sig, "(iiibiiay)") && !n->icon && (!strcmp(k, "image-data") || !strcmp(k, "image_data") || !strcmp(k, "icon_data"))) {
			int w, h, st, al, bits, ch;
			const void *d;
			size_t len;
			if ((r = sd_bus_message_enter_container(m, 'r', "iiibiiay")) < 0 || (r = sd_bus_message_read(m, "iiibii", &w, &h, &st, &al, &bits, &ch)) < 0 || (r = sd_bus_message_read_array(m, 'y', &d, &len)) < 0) return r;
			sd_bus_message_exit_container(m);
			bool ok = w > 0 && h > 0 && w <= 2048 && h <= 2048 && bits == 8 && ch == (al ? 4 : 3) && st >= w * ch && len >= (size_t)st * (h - 1) + w * ch;
			if (ok) n->icon = pixmap_surface(d, w, h, st, ch, al, false, zp(32));
		} else r = sd_bus_message_skip(m, sig);
		if (r < 0) return r;
		sd_bus_message_exit_container(m);
		sd_bus_message_exit_container(m);
	}
	return r < 0 ? r : sd_bus_message_exit_container(m);
}

static uint32_t post(struct note *n, uint32_t replaces) {
	n->when = time(NULL);
	n->body_h = body_height(n->body, NW - 2 * PAD - 42);
	int at = -1;
	for (int i = 0; i < nlive; i++) if (replaces && live[i]->id == replaces && !strcmp(live[i]->sender, n->sender)) at = i;
	int h = -1; // o que esta trocando pode ja ter saido da tela e estar so na lista
	for (int i = 0; i < nhist; i++) if (replaces && hist[i].id == replaces && !strcmp(hist[i].sender, n->sender)) h = i;
	n->id = at >= 0 || h >= 0 ? replaces : next_id++;
	if (!next_id) next_id = 1;
	// historico
	if (h >= 0) hist_del(h);
	if (!n->passing) {
		if (nhist == HIST) hist_del(HIST - 1);
		memmove(hist + 1, hist, nhist++ * sizeof *hist);
		hist[0] = (struct hist){ .id = n->id, .until = now_ms() + keep_ms(), .title = strdup(n->title), .app = strdup(n->app), .desk = n->desk ? strdup(n->desk) : NULL, .sender = strdup(n->sender), .when = n->when };
	}
	hist_wait();
	uint32_t id = n->id;
	if ((quiet && n->urgency < 2) || silent(n)) { // nao perturbe: so entra no historico
		sd_bus_emit_signal(bus, N_PATH, N_NAME, "NotificationClosed", "uu", id, 1);
		note_free(n);
		bar_layout();
		return id;
	}
	if (at >= 0) {
		n->w = live[at]->w;
		if (n->w) { n->w->data = n; ui_dirty(n->w); if (n->timeout) n->until = now_ms() + n->timeout; }
		note_free(live[at]);
		live[at] = n;
	} else if (nlive < (int)(sizeof live / sizeof *live)) live[nlive++] = n;
	else { note_free(n); return id; }
	if (at < 0 && !n->hush && *n->sender != 'w') snd_play("notify");
	show_all();
	bar_layout();
	return id;
}

static int m_notify(sd_bus_message *m, void *d, sd_bus_error *e) {
	const char *app, *icon, *title, *body, *k, *l;
	uint32_t rep;
	int to, r;
	struct note *n = calloc(1, sizeof *n);
	char *image = NULL;
	n->urgency = 1;
	if ((r = sd_bus_message_read(m, "susss", &app, &rep, &icon, &title, &body)) < 0 || (r = sd_bus_message_enter_container(m, 'a', "s")) < 0) goto bad;
	while ((r = sd_bus_message_read(m, "s", &k)) > 0 && (r = sd_bus_message_read(m, "s", &l)) > 0) {
		if (!strcmp(k, "default")) n->deflt = true;
		else if (n->nact < 3) { n->akey[n->nact] = strdup(k); n->alabel[n->nact++] = strdup(l); }
	}
	if (r < 0) goto bad;
	sd_bus_message_exit_container(m);
	if ((r = read_hints(m, n, &image)) < 0 || (r = sd_bus_message_read(m, "i", &to)) < 0) goto bad;
	n->app = strdup(*app ? app : _("Notification", "Aviso"));
	n->title = strdup(title);
	n->body = plain(body);
	n->sender = strdup(sd_bus_message_get_sender(m) ?: "");
	n->timeout = n->urgency == 2 ? 0 : to > 0 ? (to < 2000 ? 2000 : to) : show_ms;
	const char *cand[] = { image, icon, n->desk };
	for (int i = 0; i < 3 && !n->icon; i++) if (cand[i] && *cand[i]) n->icon = icon_load(!strncmp(cand[i], "file://", 7) ? cand[i] + 7 : cand[i], zp(32));
	if (!n->icon) n->icon = cairo_surface_reference(icon_for_app(n->desk ? n->desk : app));
	free(image);
	return sd_bus_reply_method_return(m, "u", post(n, rep));
bad:
	free(image);
	note_free(n);
	return r;
}
void notify_own(const char *tag, const char *title, const char *body, const char *icon, int urgency) {
	struct note *n = calloc(1, sizeof *n);
	uint32_t old = 0;
	char *me = fmt("w31:%s", tag); // marca no lugar de quem mandou: nenhum programa do D-Bus tem ":" assim
	for (int i = 0; i < nhist; i++) if (!strcmp(hist[i].sender, me)) old = hist[i].id;
	for (int i = 0; i < nlive; i++) if (!strcmp(live[i]->sender, me)) old = live[i]->id;
	n->app = strdup("W31"); n->title = strdup(title); n->body = strdup(body); n->sender = me;
	n->timeout = urgency == 2 ? 0 : 5000; n->urgency = urgency;
	n->icon = icon ? icon_own(icon, zp(32)) : icon_generic(zp(32));
	post(n, old);
}
void notify_gone(const char *tag) {
	char *me = fmt("w31:%s", tag);
	for (int i = nlive - 1; i >= 0; i--) if (!strcmp(live[i]->sender, me)) note_close(live[i], 3);
	for (int i = nhist - 1; i >= 0; i--) if (!strcmp(hist[i].sender, me)) hist_drop(hist[i].id);
	free(me);
}

static int m_close(sd_bus_message *m, void *d, sd_bus_error *e) {
	uint32_t id;
	int r = sd_bus_message_read(m, "u", &id);
	if (r < 0) return r;
	for (int i = 0; i < nlive; i++) if (live[i]->id == id) { note_close(live[i], 3); break; }
	hist_drop(id); // ja tinha saido da tela
	return sd_bus_reply_method_return(m, "");
}
static int m_caps(sd_bus_message *m, void *d, sd_bus_error *e) { return sd_bus_reply_method_return(m, "as", 6, "body", "actions", "icon-static", "persistence", "body-markup", "desktop-entry"); }
static int m_info(sd_bus_message *m, void *d, sd_bus_error *e) { return sd_bus_reply_method_return(m, "ssss", "w31", "w31", "0.1", "1.2"); }
static int m_list(sd_bus_message *m, void *d, sd_bus_error *e) { // o que esta na lista do envelope; so nosso, para scripts e para os testes
	sd_bus_message *r;
	int k = sd_bus_message_new_method_return(m, &r);
	if (k < 0) return k;
	sd_bus_message_open_container(r, 'a', "s");
	for (int i = 0; i < nhist; i++) sd_bus_message_append(r, "s", hist[i].title);
	sd_bus_message_close_container(r);
	k = sd_bus_send(bus, r, NULL);
	sd_bus_message_unref(r);
	return k;
}
static const sd_bus_vtable own[] = { SD_BUS_VTABLE_START(0), SD_BUS_METHOD("List", "", "as", m_list, SD_BUS_VTABLE_UNPRIVILEGED), SD_BUS_VTABLE_END };
static const sd_bus_vtable vt[] = {
	SD_BUS_VTABLE_START(0),
	SD_BUS_METHOD("Notify", "susssasa{sv}i", "u", m_notify, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("CloseNotification", "u", "", m_close, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("GetCapabilities", "", "as", m_caps, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("GetServerInformation", "", "ssss", m_info, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_SIGNAL("NotificationClosed", "uu", 0),
	SD_BUS_SIGNAL("ActionInvoked", "us", 0),
	SD_BUS_VTABLE_END
};
void notify_init(void) {
	notify_conf();
	ui_on_output(come_back);
	sd_bus_add_object_vtable(bus, NULL, N_PATH, N_NAME, vt, NULL);
	sd_bus_add_object_vtable(bus, NULL, N_PATH, "org.w31.Notifications", own, NULL);
	int r = sd_bus_request_name(bus, N_NAME, SD_BUS_NAME_REPLACE_EXISTING | SD_BUS_NAME_QUEUE);
	if (r < 0) fprintf(stderr, "w31-bar: notificacoes: %s (outro servidor ativo?)\n", strerror(-r));
}

// ---- historico

static void hist_cb(int id, void *d) {
	if (id == 1) { quiet = !quiet; ini_set("bar.ini", "notify", "quiet", quiet ? "1" : "0"); }
	else if (id == 4) spawn("exec w31-control notifications");
	else if (id == 2) { while (nlive) note_close(live[0], 2); while (nhist) hist_del(nhist - 1); hist_wait(); }
	else if (id >= 10) for (int i = 0; i < nhist; i++) if (hist[i].id == (uint32_t)(id - 10)) { // a lista pode ter mudado com o menu aberto
		uint32_t n = hist[i].id;
		focus_app(hist[i].desk, hist[i].app);
		for (int k = 0; k < nlive; k++) if (live[k]->id == n) { note_close(live[k], 2); break; }
		hist_drop(n);
		break;
	}
	bar_layout();
}
void notify_history(double x) {
	struct mitem m[HIST + 5];
	char *tmp[HIST], hm[HIST][8];
	int n = 0;
	for (int i = 0; i < nhist; i++) {
		struct tm t;
		strftime(hm[i], sizeof hm[i], "%H:%M", localtime_r(&hist[i].when, &t));
		char *s = g_utf8_strlen(hist[i].title, -1) > 48 ? g_utf8_substring(hist[i].title, 0, 48) : g_strdup(hist[i].title);
		tmp[i] = fmt("%s: %s", hist[i].app, s);
		for (char *p = tmp[i]; *p; p++) if (*p == '&' || *p == '\n') *p = ' ';
		g_free(s);
		m[n++] = (struct mitem){ tmp[i], hm[i], 10 + (int)hist[i].id, 0 };
	}
	if (!nhist) m[n++] = (struct mitem){ _("No notifications", "Nenhum aviso"), NULL, 3, MF_OFF };
	m[n++] = (struct mitem){ 0 };
	m[n++] = (struct mitem){ _("&Do Not Disturb", "&Não Perturbe"), NULL, 1, quiet ? MF_CHECK : 0 };
	m[n++] = (struct mitem){ _("&Clear All", "&Limpar Tudo"), NULL, 2, nhist ? 0 : MF_OFF };
	m[n++] = (struct mitem){ _("&Settings...", "&Configurar..."), NULL, 4, 0 };
	for (int i = 0; i < nhist; i++) hist[i].seen = true;
	ui_menu(bar, x, bar->h, m, n, hist_cb, NULL);
	for (int i = 0; i < nhist; i++) free(tmp[i]);
	bar_layout();
}
