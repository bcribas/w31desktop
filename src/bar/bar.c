#include <errno.h>
#include <locale.h>
#include <math.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include "bar.h"

struct uiwin *bar;
sd_bus *bus;
static sd_bus *sys;

// ---- conversa com o window manager

struct wmwin { char *id, *app, *title, fl[8]; int desk; };
static struct wmwin *wins, *next_wins;
static int nwins, next_n, cur_desk = 1, ndesk = 1, next_cur, next_nd;

static int wm_connect(const char *line) {
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	snprintf(a.sun_path, sizeof a.sun_path, "%s/w31.sock", getenv("XDG_RUNTIME_DIR") ?: "");
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (connect(fd, (void *)&a, sizeof a) < 0 || send(fd, line, strlen(line), MSG_NOSIGNAL) < 0) { close(fd); return -1; }
	return fd;
}
static void wm_cmd(const char *f, const char *arg) {
	char *l = fmt(f, arg);
	int fd = wm_connect(l);
	if (fd >= 0) close(fd);
	free(l);
}
static void wins_free(struct wmwin *w, int n) {
	for (int i = 0; i < n; i++) { free(w[i].id); free(w[i].app); free(w[i].title); }
	free(w);
}
static int nlay; // quantos layouts de teclado
static void vol_step(int dir), vol_mute(bool mic);
static char *front; // o programa da janela ativa
static char lay_code[8], lay_name[96];
static void wm_line(char *l) {
	if (!strncmp(l, "layout ", 7)) {
		char code[32];
		int i, off = 0;
		if (sscanf(l + 7, "%d %d %31s %n", &i, &nlay, code, &off) < 3) return;
		for (i = 0; code[i] && i < 3; i++) lay_code[i] = code[i] >= 'a' && code[i] <= 'z' ? code[i] - 32 : code[i];
		lay_code[i] = 0;
		snprintf(lay_name, sizeof lay_name, "%s", l + 7 + off);
		return;
	}
	if (!strncmp(l, "power ", 6)) { power_key(l[6] == '1'); return; }
	if (!strncmp(l, "locked ", 7)) { idle_locked(l[7] == '1'); return; }
	if (!strncmp(l, "volume ", 7)) { if (!strcmp(l + 7, "mute")) vol_mute(false); else if (!strcmp(l + 7, "mic")) vol_mute(true); else vol_step(!strcmp(l + 7, "up") ? -1 : 1); return; }
	if (!strncmp(l, "brightness ", 11)) { bright_step(!strcmp(l + 11, "up") ? 1 : -1); return; }
	if (!strncmp(l, "desk ", 5)) { sscanf(l + 5, "%d %d", &next_cur, &next_nd); wins_free(next_wins, next_n); next_wins = NULL; next_n = 0; }
	else if (!strncmp(l, "win ", 4)) {
		char id[128], app[256], fl[8];
		int desk, off = 0;
		char *t = strchr(l, '\t');
		if (!t || sscanf(l + 4, "%127s %d %7s %*d %*d %*d %*d %n", id, &desk, fl, &off) < 3 || !off) return;
		snprintf(app, sizeof app, "%.*s", (int)(t - (l + 4 + off)), l + 4 + off);
		next_wins = realloc(next_wins, (next_n + 1) * sizeof *next_wins);
		struct wmwin *w = &next_wins[next_n++];
		*w = (struct wmwin){ .id = strdup(id), .app = strdup(app), .title = strdup(t + 1), .desk = desk };
		strcpy(w->fl, fl);
	} else if (!strcmp(l, "end")) {
		wins_free(wins, nwins);
		wins = next_wins; nwins = next_n; next_wins = NULL; next_n = 0;
		cur_desk = next_cur; ndesk = next_nd;
		const char *f = NULL, *id = "";
		for (int i = 0; i < nwins; i++) if (strchr(wins[i].fl, 'f')) { f = wins[i].app; id = wins[i].id; }
		static char *was;
		if (strcmp(was ? was : "", id)) { setstr(&was, id); setstr(&front, f); if (f) notify_app(f); }
		bar_layout();
	}
}
static void wm_open(void *d);
static void wm_read(int fd, void *d) {
	static char buf[16384];
	static size_t n;
	ssize_t r = recv(fd, buf + n, sizeof buf - 1 - n, 0);
	if (r <= 0) { ui_fd(fd, NULL, NULL); close(fd); n = 0; ui_timer(500, wm_open, NULL); return; } // o WM reiniciou
	n += r;
	buf[n] = 0;
	char *s = buf, *e;
	while ((e = strchr(s, '\n'))) { *e = 0; wm_line(s); s = e + 1; }
	n -= s - buf;
	memmove(buf, s, n);
	if (n == sizeof buf - 1) n = 0;
}
static void wm_open(void *d) {
	int fd = wm_connect("subscribe keys\n");
	if (fd < 0) ui_timer(1000, wm_open, NULL);
	else ui_fd(fd, wm_read, NULL);
}

static const char *last_part(const char *s) { // org.gnome.Ptyxis -> Ptyxis
	const char *r = s;
	for (const char *p = s; *p; p++) if (*p == '.' && p[1]) r = p + 1;
	return r;
}
static bool same_app(const char *a, const char *b) { return !strcasecmp(a, b) || !strcasecmp(last_part(a), last_part(b)); }
bool front_app(const char *id, const char *name) { return front && ((id && same_app(front, id)) || (name && *name && same_app(front, name))); }
static struct wmwin *find_win(const char *id, const char *name) { // a mais recente (a lista vem do fundo para o topo)
	for (int i = nwins - 1; i >= 0; i--) if (!strchr(wins[i].fl, 'd') && ((id && same_app(wins[i].app, id)) || (name && *name && same_app(wins[i].app, name)))) return &wins[i];
	return NULL;
}
void focus_app(const char *id, const char *name) {
	struct wmwin *w = find_win(id, name);
	if (w) wm_cmd("win-focus %s\n", w->id);
}

static bool program(struct wmwin *w) { return !strchr(w->fl, 'd') && strcmp(w->app, "w31-progman") && strcmp(w->app, "w31-bar-setup"); }
char *windows_open_list(void) {
	char *r = NULL;
	for (int i = 0, n = 0; i < nwins; i++) if (program(&wins[i]) && ++n <= 6) {
		char *t = fmt("%s%s%s", r ? r : "", r ? "\n" : "", n == 6 ? "..." : wins[i].title);
		free(r);
		r = t;
	}
	return r;
}
void windows_close_all(void) { for (int i = 0; i < nwins; i++) if (program(&wins[i])) wm_cmd("win-close %s\n", wins[i].id); }

// ---- atalhos

struct cut { struct app *app; cairo_surface_t *img; };
static struct cut *cuts;
static int ncuts, isz = 16;
static char *clock_fmt;

static void cut_add(const char *id) {
	struct app *a = app_load(id);
	if (!a) return;
	cuts = realloc(cuts, (ncuts + 1) * sizeof *cuts);
	cuts[ncuts] = (struct cut){ a, icon_load(a->icon, zp(isz)) };
	if (!cuts[ncuts].img) cuts[ncuts].img = icon_generic(zp(isz));
	ncuts++;
}
static void cuts_clear(void) {
	for (int i = 0; i < ncuts; i++) { app_free(cuts[i].app); cairo_surface_destroy(cuts[i].img); }
	ncuts = 0;
}
static bool conf_cuts;
static void conf_cb(const char *sec, const char *k, const char *v) {
	if (!strcmp(k, "battery-percent")) battery_conf(atoi(v));
	if (!strcmp(k, "icon-size")) isz = atoi(v) < 16 ? 16 : atoi(v) > 48 ? 48 : atoi(v);
	else if (!strcmp(k, "clock")) setstr(&clock_fmt, v);
	else if (!strcmp(k, "icons-16")) g_vga = atoi(v);
	else if (!strcmp(k, "item")) { conf_cuts = true; if (*v) cut_add(v); }
}
static void conf_save(void) { // reescreve so a lista de atalhos; o resto do arquivo fica como esta
	char *p = config_path("bar.ini"), *t = fmt("%s.novo", p), v[8], *l = NULL;
	snprintf(v, sizeof v, "%d", isz); ini_set("bar.ini", "bar", "icon-size", v);
	ini_set("bar.ini", "bar", "icons-16", g_vga ? "1" : "0");
	FILE *in = fopen(p, "re"), *f = fopen(t, "we");
	size_t cap = 0;
	bool ours = false;
	while (in && f && getline(&l, &cap, in) > 0) {
		const char *q = l + strspn(l, " \t");
		if (*q == '[') ours = !strncmp(q, "[shortcuts]", 11);
		if (!ours) fputs(l, f);
	}
	if (in) fclose(in);
	free(l);
	if (f) {
		fprintf(f, "[shortcuts]\n");
		if (!ncuts) fprintf(f, "item =\n");
		for (int i = 0; i < ncuts; i++) fprintf(f, "item = %s\n", cuts[i].app->id);
		if (fclose(f) == 0) rename(t, p);
	}
	free(p); free(t);
}
static void conf_load(void) {
	setstr(&clock_fmt, "%H:%M");
	conf_cuts = false;
	battery_conf(true);
	char *p = config_path("bar.ini");
	ini_read(p, conf_cb);
	free(p);
	if (conf_cuts) return;
	static const char *const def[] = { "org.gnome.Ptyxis", "org.mozilla.firefox", "firefox", "emacs", "org.telegram.desktop", "com.obsproject.Studio" };
	for (size_t i = 0; i < sizeof def / sizeof *def; i++) cut_add(def[i]);
}

// ---- volume (wpctl + pactl subscribe)

static int volume = -1; // porcentagem; -1: sem audio
static bool muted;
static struct uiwin *vol_win;
static struct { FILE *f; int todo; bool mute, mic, on_mic; } vk; // teclas e roda do mouse: um comando por vez, e o que chegar enquanto isso se soma
static void vol_run(void);
static void vol_beep(void *d) { if (volume >= 0 && !muted) snd_play("volume"); } // ja no volume novo
static void vol_got(int fd, void *f) {
	char l[128];
	const bool key = f == vk.f, mic = key && vk.on_mic;
	if (mic) { // so mostra: a barra nao acompanha o microfone
		if (fgets(l, sizeof l, f)) { char *p = strpbrk(l, "0123456789"); if (p) osd_show(OSD_MIC, (int)(g_ascii_strtod(p, NULL) * 100 + .5), strstr(l, "MUTED")); }
		ui_fd(fd, NULL, NULL);
		fclose(f);
		vk.f = NULL;
		vol_run();
		return;
	}
	int v0 = volume;
	bool m0 = muted;
	if (fgets(l, sizeof l, f)) {
		char *p = strpbrk(l, "0123456789");
		if (p) { volume = atoi(p) * 100; if ((p = strchr(p, '.'))) volume += atoi(p + 1); muted = strstr(l, "MUTED") != NULL; }
	} else volume = -1;
	ui_fd(fd, NULL, NULL);
	fclose(f); // SIGCHLD ignorado: nao ha zumbi para recolher
	if (v0 != volume || m0 != muted) { bar_layout(); if (vol_win) ui_dirty(vol_win); }
	if (!key) return;
	vk.f = NULL;
	if (volume >= 0) { if (!vol_win) osd_show(OSD_VOLUME, volume, muted); if (!vk.todo && !vk.mute) vol_beep(NULL); }
	vol_run();
}
static void vol_run(void) {
	if (vk.f || !(vk.todo || vk.mute || vk.mic)) return;
	const int n = vk.todo;
	vk.on_mic = !n && !vk.mute;
	char *c = n > 0 ? fmt("LC_ALL=C; export LC_ALL; wpctl set-volume -l 1.0 @DEFAULT_AUDIO_SINK@ %d%%+; exec wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null", n * 5)
		: n < 0 ? fmt("LC_ALL=C; export LC_ALL; wpctl set-volume @DEFAULT_AUDIO_SINK@ %d%%-; exec wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null", -n * 5)
		: fmt("LC_ALL=C; export LC_ALL; wpctl set-mute %1$s toggle; exec wpctl get-volume %1$s 2>/dev/null", vk.on_mic ? "@DEFAULT_AUDIO_SOURCE@" : "@DEFAULT_AUDIO_SINK@");
	if (n) vk.todo = 0; else if (vk.mute) vk.mute = false; else vk.mic = false;
	vk.f = popen(c, "re");
	free(c);
	if (vk.f) ui_fd(fileno(vk.f), vol_got, vk.f);
}
static void vol_ask(void *d) {
	FILE *f = popen("LC_ALL=C exec wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null", "re");
	if (f) ui_fd(fileno(f), vol_got, f);
}
static void vol_event(int fd, void *f) {
	char b[4096];
	ssize_t n = read(fd, b, sizeof b - 1);
	if (n <= 0) { ui_fd(fd, NULL, NULL); fclose(f); return; }
	b[n] = 0;
	if (strstr(b, "sink") || strstr(b, "server")) ui_timer(30, vol_ask, NULL);
}
static void vol_init(void) {
	FILE *f = popen("LC_ALL=C exec pactl subscribe 2>/dev/null", "re");
	if (f) ui_fd(fileno(f), vol_event, f);
	vol_ask(NULL);
}
static void vol_step(int dir) { vk.todo -= dir; vol_run(); } // dir como na roda do mouse: negativo sobe
static void vol_mute(bool mic) { if (mic) vk.mic = !vk.mic; else vk.mute = !vk.mute; vol_run(); }

enum { VW = 74, VH = 168, VT = 24, VB = 124 };
static void vol_draw(struct uiwin *u, cairo_t *c) {
	d_rect(c, COL(WINDOW), 0, 0, u->w, u->h);
	d_box(c, COL(FRAME), 0, 0, u->w, u->h);
	char t[16];
	snprintf(t, sizeof t, "%d%%", volume < 0 ? 0 : volume);
	d_rgb(c, COL(WINDOWTEXT));
	d_text(c, t, FT_BOLD | FT_SMALL, 0, 4, u->w, 14, AL_CENTER);
	d_rect(c, COL(FRAME), u->w / 2 - 2, VT, 4, VB - VT);
	for (int i = 0; i <= 10; i++) d_rect(c, COL(SHADOW), u->w / 2 + 14, VT + i * (VB - VT) / 10, i % 5 ? 4 : 8, 1);
	int v = volume < 0 ? 0 : volume > 100 ? 100 : volume;
	double y = VB - v * (VB - VT) / 100. - 6;
	d_button(c, u->w / 2 - 11, floor(y), 22, 12, "", false, false, false);
	d_check(c, 10, 141, muted);
	d_rgb(c, COL(WINDOWTEXT));
	d_text(c, _("Mute", "Mudo"), FT_BOLD | FT_SMALL, 28, 138, 44, 19, AL_LEFT);
}
static bool vol_drag;
static void vol_set(double y) {
	int v = (int)round((VB - y) * 100 / (VB - VT));
	v = v < 0 ? 0 : v > 100 ? 100 : v;
	if (v == volume) return;
	volume = v;
	char *c = fmt("wpctl set-volume @DEFAULT_AUDIO_SINK@ %d%%", v);
	spawn(c);
	free(c);
	ui_dirty(vol_win);
	bar_layout();
}
static void vol_button(struct uiwin *u, double x, double y, int b, bool down, bool dbl) {
	if (vol_drag && !down) ui_timer(80, vol_beep, NULL);
	vol_drag = down && y < 134;
	if (vol_drag) vol_set(y);
	else if (down) vol_mute(false);
}
static void vol_motion(struct uiwin *u, double x, double y) { if (vol_drag && x >= 0) vol_set(y); }
static void vol_wheel(struct uiwin *u, double x, double y, int dir) { vol_step(dir); }
static void vol_close(struct uiwin *u) { vol_win = NULL; vol_drag = false; ui_close(u); }
static const struct uiops vol_ops = { .draw = vol_draw, .button = vol_button, .motion = vol_motion, .wheel = vol_wheel, .close = vol_close };

// ---- rede (NetworkManager)

static uint32_t net_state;
static char *net_type, *net_name;
static bool net_ok;
static int net_name_got(sd_bus_message *m, void *d, sd_bus_error *e) {
	const char *s;
	if (!sd_bus_message_is_method_error(m, NULL) && sd_bus_message_read(m, "v", "s", &s) >= 0) setstr(&net_name, s);
	return 0;
}
static int net_got(sd_bus_message *m, void *d, sd_bus_error *e) {
	if (sd_bus_message_is_method_error(m, NULL)) { net_ok = false; bar_layout(); return 0; }
	net_ok = true;
	if (sd_bus_message_enter_container(m, 'a', "{sv}") < 0) return 0;
	while (sd_bus_message_enter_container(m, 'e', "sv") > 0) {
		const char *k, *s;
		if (sd_bus_message_read(m, "s", &k) < 0) break;
		if (!strcmp(k, "State")) sd_bus_message_read(m, "v", "u", &net_state);
		else if (!strcmp(k, "PrimaryConnectionType")) { if (sd_bus_message_read(m, "v", "s", &s) >= 0) setstr(&net_type, s); }
		else if (!strcmp(k, "PrimaryConnection")) {
			if (sd_bus_message_read(m, "v", "o", &s) >= 0) {
				setstr(&net_name, NULL);
				if (s[1]) sd_bus_call_method_async(sys, NULL, "org.freedesktop.NetworkManager", s, "org.freedesktop.DBus.Properties", "Get", net_name_got, NULL, "ss", "org.freedesktop.NetworkManager.Connection.Active", "Id");
			}
		} else sd_bus_message_skip(m, "v");
		sd_bus_message_exit_container(m);
	}
	bar_layout();
	return 0;
}
static void net_ask(void *d) {
	sd_bus_call_method_async(sys, NULL, "org.freedesktop.NetworkManager", "/org/freedesktop/NetworkManager", "org.freedesktop.DBus.Properties", "GetAll", net_got, NULL, "s", "org.freedesktop.NetworkManager");
}
static int net_changed(sd_bus_message *m, void *d, sd_bus_error *e) { ui_timer(200, net_ask, NULL); return 0; }
static void net_cb(int id, void *d) {
	if (id == 1) spawn("exec w31-control network");
}
static void net_menu(double x) {
	bool on = net_state >= 60, wifi = net_type && !strcmp(net_type, "802-11-wireless");
	char *t = on ? fmt("%s: %s", wifi ? _("Wi-Fi", "Wi-Fi") : _("Connected", "Conectado"), net_name ?: "") : strdup(net_state == 40 ? _("Connecting...", "Conectando...") : _("Disconnected", "Desconectado"));
	struct mitem m[] = { { t, NULL, 2, MF_OFF }, { 0 }, { _("&Network Settings...", "&Configurar Rede..."), NULL, 1, 0 } };
	ui_menu(bar, x, bar->h, m, 3, net_cb, NULL);
	free(t);
}

// ---- calendario

static struct uiwin *cal_win;
static int cal_y, cal_m;
enum { CAL_W = 7 * 26 + 20, CAL_H = 24 + 20 + 6 * 20 + 12 };
static void cal_draw(struct uiwin *u, cairo_t *c) {
	time_t now = time(NULL);
	struct tm today, t = { .tm_year = cal_y, .tm_mon = cal_m, .tm_mday = 1, .tm_hour = 12, .tm_isdst = -1 };
	localtime_r(&now, &today);
	mktime(&t);
	d_rect(c, COL(WINDOW), 0, 0, u->w, u->h);
	d_box(c, COL(FRAME), 0, 0, u->w, u->h);
	d_rect(c, COL(TITLE), 1, 1, u->w - 2, 20);
	char b[64];
	strftime(b, sizeof b, "%B %Y", &t);
	d_rgb(c, COL(TITLETEXT));
	d_text(c, b, FT_BOLD, 20, 1, u->w - 40, 20, AL_CENTER);
	d_arrow(c, COL(TITLETEXT), 11.5, 11.5, 5, 'l');
	d_arrow(c, COL(TITLETEXT), u->w - 11.5, 11.5, 5, 'r');
	for (int i = 0; i < 7; i++) {
		struct tm w = { .tm_wday = i };
		strftime(b, sizeof b, "%a", &w);
		b[g_utf8_offset_to_pointer(b, g_utf8_strlen(b, -1) < 3 ? g_utf8_strlen(b, -1) : 3) - b] = 0;
		d_rgb(c, COL(GRAYTEXT));
		d_text(c, b, FT_SMALL | FT_BOLD, 10 + i * 26, 24, 26, 18, AL_CENTER);
	}
	int first = t.tm_wday;
	for (int d = 1; d <= 31; d++) {
		struct tm x = { .tm_year = cal_y, .tm_mon = cal_m, .tm_mday = d, .tm_hour = 12, .tm_isdst = -1 };
		mktime(&x);
		if (x.tm_mon != t.tm_mon) break;
		int p = first + d - 1;
		double cx = 10 + p % 7 * 26, cy = 44 + p / 7 * 20;
		bool td = x.tm_year == today.tm_year && x.tm_yday == today.tm_yday;
		if (td) d_rect(c, COL(HILITE), cx + 2, cy, 22, 18);
		d_rgb(c, td ? COL(HILITETEXT) : p % 7 ? COL(WINDOWTEXT) : 0x800000);
		snprintf(b, sizeof b, "%d", d);
		d_text(c, b, FT_BOLD | FT_SMALL, cx, cy, 26, 18, AL_CENTER);
	}
}
static void cal_step(int dir) {
	struct tm t = { .tm_year = cal_y, .tm_mon = cal_m + dir, .tm_mday = 1, .tm_hour = 12, .tm_isdst = -1 };
	mktime(&t);
	cal_y = t.tm_year; cal_m = t.tm_mon;
	ui_dirty(cal_win);
}
static void cal_button(struct uiwin *u, double x, double y, int b, bool down, bool dbl) { if (down && y < 21) cal_step(x < u->w / 2 ? -1 : 1); }
static void cal_wheel(struct uiwin *u, double x, double y, int dir) { cal_step(dir); }
static void cal_close(struct uiwin *u) { cal_win = NULL; ui_close(u); }
static const struct uiops cal_ops = { .draw = cal_draw, .button = cal_button, .wheel = cal_wheel, .close = cal_close };

// ---- arte 16x16

static uint32_t px_at(const void *a, int i, int j) {
	uint32_t v;
		switch (((const char *)a)[j * 16 + i]) {
		case 'k': v = C_BLACK; break; case 'w': v = C_WHITE; break; case 'g': v = C_GRAY; break; case 'd': v = C_DARK; break;
		case 'n': v = C_NAVY; break; case 't': v = C_TEAL; break; case 'y': v = 0xFFFF00; break; case 'o': v = 0x808000; break;
		case 'r': v = 0xFF0000; break; case 'c': v = 0x00FFFF; break;
		default: return 0;
		}
	return 0xFF000000 | v;
}
const char *px16(cairo_t *c, double x, double y, const char *a) { d_art(c, x, y, 16, 16, px_at, a); return a; }
static const char art_mail[] =
	"................" "................" "................" ".kkkkkkkkkkkkkk." ".kwwwwwwwwwwwwk." ".kkwwwwwwwwwwkk." ".kwkwwwwwwwwkwk." ".kwwkwwwwwwkwwk."
	".kwwwkwwwwkwwwk." ".kwwkwkwwkwkwwk." ".kwkwwwkkwwwkwk." ".kkwwwwwwwwwwkk." ".kwwwwwwwwwwwwk." ".kkkkkkkkkkkkkk." "................" "................";
static const char art_spk[] =
	"................" "................" ".......k........" "......kk........" ".....kyk........" "....kyyk........" ".kkkkyyk........" ".kookyyk........"
	".kookyyk........" ".kookyyk........" ".kkkkyyk........" "....kyyk........" ".....kyk........" "......kk........" ".......k........" "................";
static const char art_net[] =
	"................" ".kkkkkkkkk......" ".kgggggggk......" ".kgcccccgk......" ".kgcccccgk......" ".kgcccccgk......" ".kgggkkkkkkkkk.." ".kkkkkgggggggk.."
	"...kdkgcccccgk.." "..kkkkgcccccgk.." "......gcccccgk.." ".....kgggggggk.." ".....kkkkkkkkk.." "........kdk....." "......kkkkkkk..." "................";

// ---- composicao da barra

enum seg_t { S_GRIP, S_CUT, S_SEP, S_DESK, S_MAIL, S_TRAY, S_VOL, S_NET, S_BAT, S_KEYB, S_CLOCK };
static struct seg { enum seg_t t; int i; int x, w; } seg[80];
static int nseg, press = -1;
static char clock_txt[64];
static double bh(void) { return isz == 16 ? FR_T + 1 : isz + 6; } // pequena: a altura de uma barra de titulo
double bar_q(void) { return bh() / (FR_T + 1); } // bandeja, relogio e o resto sao desenhados para a barra pequena e crescem junto com ela

static void seg_add(enum seg_t t, int i, int w) {
	if (nseg == 80) return;
	if (t != S_CUT && t != S_GRIP) w = (int)ceil(w * bar_q());
	int x = nseg ? seg[nseg - 1].x + seg[nseg - 1].w : 1;
	seg[nseg++] = (struct seg){ t, i, x, w };
}
void bar_layout(void) {
	if (!bar) return;
	nseg = 0;
	seg_add(S_GRIP, 0, 10);
	for (int i = 0; i < ncuts; i++) seg_add(S_CUT, i, isz + 6);
	const double dens = g_dens;
	g_dens *= bar_q(); // os textos sao medidos no tamanho em que vao aparecer
	seg_add(S_SEP, 0, 6);
	seg_add(S_DESK, 0, 30);
	seg_add(S_MAIL, 0, notify_unread() ? 34 : 22);
	for (int i = 0; i < tray_count(); i++) seg_add(S_TRAY, i, 22);
	if (volume >= 0) seg_add(S_VOL, 0, 22);
	if (net_ok) seg_add(S_NET, 0, 22);
	if (battery_here()) seg_add(S_BAT, 0, battery_width());
	if (nlay > 1) seg_add(S_KEYB, 0, 26);
	time_t now = time(NULL);
	struct tm t;
	strftime(clock_txt, sizeof clock_txt, clock_fmt, localtime_r(&now, &t));
	int w;
	d_text_size(clock_txt, FT_BOLD, 0, &w, NULL);
	seg_add(S_CLOCK, 0, w + 16);
	g_dens = dens;
	if (press >= nseg) press = -1;
	ui_resize(bar, seg[nseg - 1].x + seg[nseg - 1].w + 1, bh());
	ui_dirty(bar);
}
static void draw(struct uiwin *u, cairo_t *c) {
	d_rect(c, COL(FACE), 0, 0, u->w, u->h);
	d_box(c, COL(FRAME), 0, 0, u->w, u->h);
	const double q = bar_q();
	for (int i = 0; i < nseg; i++) {
		struct seg *s = &seg[i];
		const bool own = s->t == S_GRIP || s->t == S_CUT; // estes sabem o proprio tamanho; os outros crescem inteiros
		const double x = own ? s->x : 0, h = own ? u->h : FR_T + 1, iy = 2, sw = own ? s->w : s->w / q;
		cairo_save(c);
		if (!own) { cairo_translate(c, s->x, 0); cairo_scale(c, q, q); }
		bool dn = press == i;
		char t[16];
		switch (s->t) {
		case S_GRIP:
			d_rect(c, COL(TITLE), x, 1, s->w - 1, h - 2);
			d_vline(c, COL(FRAME), x + s->w - 1, 1, h - 2);
			for (int k = 0; k < 3; k++) d_rect(c, COL(TITLETEXT), x + 3, floor(h / 2) - 5 + k * 4, 3, 2);
			break;
		case S_CUT: // botao em relevo, como os da barra do Office
			d_relief(c, dn ? COL(SHADOW) : COL(LIGHT), dn ? COL(FACE) : COL(SHADOW), x, 1, s->w - 1, h - 2);
			d_vline(c, COL(FRAME), x + s->w - 1, 1, h - 2);
			d_icon(c, cuts[s->i].img, x + 2 + dn, floor((h - isz) / 2) + dn, isz);
			break;
		case S_SEP: break;
		case S_DESK: // monitorzinho com o numero do desktop
			d_rect(c, COL(FRAME), x + 3, iy, 24, 16);
			d_rect(c, dn ? COL(HILITE) : COL(DESKTOP), x + 4, iy + 1, 22, 14);
			snprintf(t, sizeof t, "%d", cur_desk);
			d_rgb(c, C_WHITE);
			d_text(c, t, FT_BOLD | FT_SMALL, x + 4, iy + 1, 22, 14, AL_CENTER);
			break;
		case S_MAIL:
			px16(c, x + 3, iy, art_mail);
			if (notify_quiet()) for (int k = 0; k < 14; k++) d_rect(c, 0xFF0000, x + 4 + k, iy + 14 - k, 2, 1);
			if (notify_unread()) { snprintf(t, sizeof t, "%d", notify_unread() > 99 ? 99 : notify_unread()); d_rgb(c, 0x800000); d_text(c, t, FT_BOLD | FT_SMALL, x + 19, 0, 15, h, AL_LEFT); }
			break;
		case S_TRAY: tray_draw(c, s->i, x + 3, iy); break;
		case S_VOL:
			px16(c, x + 2, iy, art_spk);
			if (muted) for (int k = 0; k < 5; k++) { d_rect(c, 0xFF0000, x + 12 + k, iy + 6 + k, 2, 1); d_rect(c, 0xFF0000, x + 16 - k, iy + 6 + k, 2, 1); }
			else for (int k = 0; k < 3; k++) if (volume > k * 33) d_rect(c, C_BLACK, x + 12 + k * 2, iy + 7 - k * 2, 1, 2 + k * 4);
			break;
		case S_NET:
			px16(c, x + 4, iy, art_net);
			if (net_state < 60) for (int k = 0; k < 8; k++) { d_rect(c, 0xFF0000, x + 7 + k, iy + 4 + k, 2, 1); d_rect(c, 0xFF0000, x + 14 - k, iy + 4 + k, 2, 1); }
			break;
		case S_BAT: battery_draw(c, x, iy, h); break;
		case S_KEYB: // layout do teclado, como uma tecla
			d_rect(c, COL(FRAME), x + 2, iy, 22, 16);
			d_rect(c, COL(WINDOW), x + 3, iy + 1, 20, 14);
			d_rgb(c, COL(WINDOWTEXT));
			d_text(c, lay_code, FT_BOLD | FT_SMALL, x + 2, iy + 1, 22, 14, AL_CENTER);
			break;
		case S_CLOCK: // campo afundado
			d_relief(c, COL(SHADOW), COL(LIGHT), x + 2, 2, sw - 4, h - 4);
			d_rgb(c, COL(BTNTEXT));
			d_text(c, clock_txt, FT_BOLD, x + 3, 0, sw - 6, h, AL_CENTER);
			break;
		}
		cairo_restore(c);
	}
}
static void clock_tick(void *d) {
	bar_layout();
	ui_timer((60 - time(NULL) % 60) * 1000 + 50, clock_tick, NULL);
}

// ---- personalizar

enum { C_ALL = 10, C_BAR, C_ADD, C_DEL, C_UP, C_DOWN, C_SIZE };
static struct app **all;
static int nall;
static struct dlg *cust;
static void cust_fill(int sel) {
	char **v = malloc((ncuts + 1) * sizeof *v);
	for (int i = 0; i < ncuts; i++) v[i] = cuts[i].app->name;
	dlg_items(cust, C_BAR, v, ncuts);
	free(v);
	dlg_get(cust, C_BAR)->sel = sel >= ncuts ? ncuts - 1 : sel;
	bar_layout();
}
static void cust_cb(struct dlg *d, int id) {
	int a = dlg_get(d, C_ALL)->sel, b = dlg_get(d, C_BAR)->sel;
	if ((id == C_ADD || id == (C_ALL | ID_DBL)) && a >= 0) { cut_add(all[a]->id); cust_fill(ncuts - 1); }
	else if ((id == C_DEL || id == (C_BAR | ID_DBL)) && b >= 0) {
		app_free(cuts[b].app);
		cairo_surface_destroy(cuts[b].img);
		memmove(cuts + b, cuts + b + 1, (--ncuts - b) * sizeof *cuts);
		cust_fill(b);
	} else if ((id == C_UP && b > 0) || (id == C_DOWN && b >= 0 && b < ncuts - 1)) {
		int o = id == C_UP ? b - 1 : b + 1;
		struct cut t = cuts[b]; cuts[b] = cuts[o]; cuts[o] = t;
		cust_fill(o);
	} else if (id == ID_OK || id == ID_CANCEL) {
		conf_save();
		for (int i = 0; i < nall; i++) app_free(all[i]);
		free(all);
		all = NULL;
		cust = NULL;
		dlg_close(d);
	}
}
static void customize(void) {
	if (cust) return;
	cust = dlg_open(NULL, _("Customize", "Personalizar"), 520, 280, cust_cb, NULL);
	dlg_add(cust, CT_LABEL, -1, 14, 12, 180, 18, _("&Programs:", "&Programas:"));
	dlg_add(cust, CT_LIST, C_ALL, 14, 32, 180, 13 * 16 + 2, "");
	dlg_add(cust, CT_BUTTON, C_ADD, 204, 60, 96, 26, _("&Add >>", "&Incluir >>"));
	dlg_add(cust, CT_BUTTON, C_DEL, 204, 94, 96, 26, _("<< &Remove", "<< &Tirar"));
	dlg_add(cust, CT_BUTTON, C_UP, 204, 144, 96, 26, _("Move &Left", "Para &Esquerda"));
	dlg_add(cust, CT_BUTTON, C_DOWN, 204, 178, 96, 26, _("Move Ri&ght", "Para &Direita"));
	dlg_add(cust, CT_LABEL, -1, 310, 12, 180, 18, _("On the &Bar:", "Na &Barra:"));
	dlg_add(cust, CT_LIST, C_BAR, 310, 32, 196, 13 * 16 + 2, "");
	dlg_add(cust, CT_BUTTON, ID_OK, 410, 248, 96, 26, _("Close", "Fechar"));
	nall = apps_scan(&all);
	char **v = malloc((nall + 1) * sizeof *v);
	for (int i = 0; i < nall; i++) v[i] = all[i]->name;
	dlg_items(cust, C_ALL, v, nall);
	free(v);
	cust_fill(0);
}

// ---- interacao

static void bar_menu_cb(int id, void *d) {
	switch (id) {
	case 1: wm_cmd("progman%s\n", ""); break;
	case 2: wm_cmd("tasks%s\n", ""); break;
	case 3: customize(); break;
	case 4: spawn("w31-lock"); break;
	case 5: wm_cmd("quit%s\n", ""); break;
	case 7: spawn("exec w31-control"); break;
	case 8: spawn("exec w31-fileman"); break;
	case 9: spawn("exec w31-control datetime"); break;
	case 10: power_ask(); break;
	case 6: isz = isz == 16 ? 24 : isz == 24 ? 32 : 16; conf_save(); cuts_clear(); conf_load(); bar_layout(); tray_reload(); break;
	}
}
static void bar_menu(double x) {
	struct mitem m[] = { { _("&Program Manager", "Gerenciador de &Programas"), "Super+P", 1, 0 }, { _("&File Manager", "Gerenciador de &Arquivos"), "Super+E", 8, 0 }, { _("C&ontrol Panel", "Painel de &Controle"), "Super+I", 7, 0 }, { _("&Task List...", "&Lista de Tarefas..."), "Ctrl+Esc", 2, 0 }, { 0 },
		{ _("&Customize...", "Perso&nalizar..."), NULL, 3, 0 }, { _("Change Bar &Size", "Mudar o &Tamanho da Barra"), NULL, 6, 0 }, { _("&Date/Time...", "&Data/Hora..."), NULL, 9, 0 }, { 0 },
		{ _("&Lock Screen", "&Bloquear a Tela"), "Super+L", 4, 0 }, { _("E&xit Session...", "Encerrar a &Sessão..."), NULL, 5, 0 }, { _("S&hut Down...", "Desli&gar..."), NULL, 10, 0 } };
	ui_menu(bar, x, bar->h, m, sizeof m / sizeof *m, bar_menu_cb, NULL);
}
static void desk_cb(int id, void *d) { if (id == 1000) wm_cmd("desktop %s\n", "insert"); else if (id > 0) { char *n = fmt("%d", id); wm_cmd("desktop %s\n", n); free(n); } }
static void desk_menu(double x) { // desktops com o titulo da janela de cima de cada um
	struct mitem m[40] = { 0 };
	char *t[40];
	int n = 0;
	for (int k = 1; k <= ndesk && n < 36; k++, n++) {
		const char *top = NULL;
		for (int i = nwins - 1; i >= 0 && !top; i--) if (wins[i].desk == k) top = wins[i].title;
		char *cut = top && g_utf8_strlen(top, -1) > 44 ? g_utf8_substring(top, 0, 44) : g_strdup(top ? top : k == ndesk ? _("(new)", "(novo)") : "");
		for (char *p = cut; *p; p++) if (*p == '&') *p = '+';
		t[n] = fmt(k < 10 ? "&%d  %s" : "%d  %s", k, cut);
		g_free(cut);
		m[n] = (struct mitem){ t[n], NULL, k, k == cur_desk ? MF_CHECK : 0 };
	}
	const int nt = n;
	m[n++] = (struct mitem){ 0 };
	m[n++] = (struct mitem){ _("&Insert One After This", "&Inserir Um Depois Deste"), "Super+N", 1000, 0 };
	ui_menu(bar, x, bar->h, m, n, desk_cb, NULL);
	for (int i = 0; i < nt; i++) free(t[i]);
}
static int seg_at(double x) {
	for (int i = 0; i < nseg; i++) if (x >= seg[i].x && x < seg[i].x + seg[i].w) return i;
	return -1;
}
static struct uiwin *tip;
static int tip_seg = -1;
static void tip_show(void *d);
static void tip_close(void) { ui_timer(-1, tip_show, NULL); if (tip) { ui_close(tip); tip = NULL; } tip_seg = -1; }

// Os menus precisam do teclado, mas a barra normalmente nunca recebe foco: pede ao WM, espera chegar e so entao abre.
static struct { bool on; int seg, b; uint32_t t; } want = { .seg = -1 };
static void open_popup(void *d) {
	int i = want.seg, b = want.b;
	want.seg = -1;
	ui_timer(-1, open_popup, NULL);
	if (i < 0 || i >= nseg || ui_menu_open()) return;
	double sx = seg[i].x;
	time_t now = time(NULL);
	struct tm t;
	if (b == 3 && seg[i].t == S_DESK) desk_menu(sx);
	else if (seg[i].t == S_TRAY) tray_click(seg[i].i, 3, sx);
	else if (seg[i].t == S_MAIL) notify_history(sx);
	else if (seg[i].t == S_NET) net_menu(sx);
	else if (seg[i].t == S_BAT) battery_menu(sx);
	else if (seg[i].t == S_VOL) { if (!vol_win) vol_win = ui_popup(bar, &vol_ops, NULL, sx - VW / 2 + 11, bar->h, VW, VH, false, true); }
	else if (seg[i].t == S_CLOCK && b != 3) {
		if (cal_win) return;
		localtime_r(&now, &t);
		cal_y = t.tm_year; cal_m = t.tm_mon;
		cal_win = ui_popup(bar, &cal_ops, NULL, sx + seg[i].w - CAL_W, bar->h, CAL_W, CAL_H, false, true);
	} else bar_menu(sx);
}
static void ask_popup(int i, int b) {
	want.seg = i; want.b = b; want.t = now_ms();
	if (!want.on) wm_cmd("bar-keys %s\n", "1");
	want.on = true;
	ui_timer(150, open_popup, NULL); // se o WM nao responder, abre assim mesmo, so com o mouse
}
static void got_focus(struct uiwin *u) { if (u == bar && want.seg >= 0) open_popup(NULL); }
static void wake(void *d) {}
static void give_back(void) { // fechou tudo: devolve o teclado (o menu da bandeja chega pelo D-Bus, dai a folga)
	if (!want.on || want.seg >= 0 || ui_menu_open() || vol_win || cal_win) return;
	uint32_t e = now_ms() - want.t;
	if (e < 400) { ui_timer(410 - e, wake, NULL); return; }
	want.on = false;
	wm_cmd("bar-keys %s\n", "0");
}
static void keyed(struct uiwin *u, uint32_t sym, uint32_t mods, const char *utf) { // calendario e volume abertos
	bool up = sym == XKB_KEY_Up || sym == XKB_KEY_Right || sym == XKB_KEY_Page_Up;
	bool dn = sym == XKB_KEY_Down || sym == XKB_KEY_Left || sym == XKB_KEY_Page_Down;
	if (sym == XKB_KEY_Escape || sym == XKB_KEY_Return) { if (cal_win) cal_close(cal_win); if (vol_win) vol_close(vol_win); }
	else if (cal_win && (up || dn)) cal_step(sym == XKB_KEY_Page_Up || sym == XKB_KEY_Left ? -1 : sym == XKB_KEY_Page_Down || sym == XKB_KEY_Right ? 1 : 0);
	else if (vol_win && (up || dn)) vol_step(up ? -1 : 1);
}

static bool many(const struct app *a) { return a->categories && strstr(a->categories, "TerminalEmulator"); } // terminais: cada clique abre mais um, como o Super+Enter
static void button(struct uiwin *u, double x, double y, int b, bool down, bool dbl) {
	int i = seg_at(x);
	tip_close();
	if (!down) {
		int was = press;
		press = -1;
		ui_dirty(u);
		if (was < 0 || was != i) return;
		if (seg[i].t == S_CUT) {
			struct app *a = cuts[seg[i].i].app;
			struct wmwin *w = b == 1 && !(ui_mods & UM_CTRL) && !many(a) ? find_win(a->id, NULL) : NULL;
			if (w) wm_cmd("win-focus %s\n", w->id); // ja aberto: vai ate ele; Ctrl ou botao do meio abre outro
			else app_run(a->more && find_win(a->id, NULL) ? a->more : a->exec, a->path, a->terminal);
		} else if (seg[i].t == S_DESK) wm_cmd("overview%s\n", "");
		else if (seg[i].t == S_TRAY) tray_click(seg[i].i, b, seg[i].x);
		return;
	}
	if (i < 0) return;
	switch (seg[i].t) {
	case S_GRIP: case S_SEP:
		if (b == 3) ask_popup(i, b);
		else if (dbl) wm_cmd("progman%s\n", "");
		else if (b == 1) ui_move(u);
		break;
	case S_CUT: if (b == 3) ask_popup(i, b); else { press = i; ui_dirty(u); } break;
	case S_DESK: if (b == 3) ask_popup(i, b); else { press = i; ui_dirty(u); } break;
	case S_TRAY: if (b == 3) ask_popup(i, b); else press = i; break;
	case S_VOL:
		if (b == 2) vol_mute(false);
		else if (b == 3) spawn("exec w31-control sound");
		else ask_popup(i, b);
		break;
	case S_KEYB: if (b == 3) spawn("exec w31-control keyboard"); else wm_cmd("layout %s\n", "next"); break;
	case S_BAT: if (b == 3) spawn("exec w31-control power"); else ask_popup(i, b); break;
	case S_MAIL: case S_NET: case S_CLOCK: ask_popup(i, b); break;
	}
}
static void wheel(struct uiwin *u, double x, double y, int dir) {
	int i = seg_at(x);
	if (i < 0) return;
	if (seg[i].t == S_VOL) vol_step(dir);
	else if (seg[i].t == S_TRAY) tray_scroll(seg[i].i, dir);
	else if (seg[i].t == S_DESK) wm_cmd("desktop %s\n", dir > 0 ? "next" : "prev");
}

// ---- dicas

static char *tip_text(int i) {
	time_t now = time(NULL);
	struct tm t;
	char b[96];
	switch (seg[i].t) {
	case S_CUT: return strdup(cuts[seg[i].i].app->name);
	case S_DESK: return fmt(_("Desktop %d of %d", "Desktop %d de %d"), cur_desk, ndesk);
	case S_MAIL: return strdup(_("Notifications", "Avisos"));
	case S_TRAY: return strdup(tray_title(seg[i].i));
	case S_VOL: return muted ? strdup(_("Muted", "Mudo")) : fmt("Volume: %d%%", volume);
	case S_NET: return strdup(net_state >= 60 && net_name ? net_name : _("Disconnected", "Desconectado"));
	case S_BAT: return battery_tip();
	case S_KEYB: return strdup(lay_name);
	case S_CLOCK: strftime(b, sizeof b, "%A, %x", localtime_r(&now, &t)); return strdup(b);
	default: return NULL;
	}
}
static void tip_draw(struct uiwin *u, cairo_t *c) {
	d_rect(c, 0xFFFFC0, 0, 0, u->w, u->h);
	d_box(c, COL(FRAME), 0, 0, u->w, u->h);
	d_rgb(c, COL(WINDOWTEXT));
	d_text(c, u->data, FT_SMALL, 5, 0, u->w - 8, u->h, AL_LEFT);
}
static void tip_gone(struct uiwin *u) { if (tip == u) tip = NULL; ui_close(u); }
static const struct uiops tip_ops = { .draw = tip_draw, .close = tip_gone };
static void tip_show(void *d) {
	static char *txt;
	if (tip || tip_seg < 0 || tip_seg >= nseg || ui_menu_open() || vol_win || cal_win) return;
	free(txt);
	txt = tip_text(tip_seg);
	if (!txt || !*txt) return;
	int w;
	d_text_size(txt, FT_SMALL, 0, &w, NULL);
	tip = ui_popup(bar, &tip_ops, txt, seg[tip_seg].x, bar->h, w + 10, 18, false, false);
}
static void motion(struct uiwin *u, double x, double y) {
	int i = x < 0 ? -1 : seg_at(x);
	if (i == tip_seg) return;
	bool had = tip != NULL;
	if (tip) { ui_close(tip); tip = NULL; }
	tip_seg = i;
	ui_timer(i < 0 ? -1 : had ? 60 : 600, tip_show, NULL);
}
static void closed(struct uiwin *u) {}
static const struct uiops ops = { .draw = draw, .key = keyed, .button = button, .motion = motion, .wheel = wheel, .close = closed };

static void recut(void *d) { if (!cust) { cuts_clear(); conf_load(); bar_layout(); } tray_reload(); }
static void conf_changed(const char *f) {
	if (!strcmp(f, "night.ini")) night_load();
	if (!strcmp(f, "power.ini")) { lid_load(); power_load(); }
	if (!strcmp(f, "icons.ini")) ui_timer(200, recut, NULL); // costuma mudar varias vezes seguidas
	if (strcmp(f, "bar.ini")) { bar_layout(); return; }
	const int was = isz;
	if (!cust) { cuts_clear(); conf_load(); } // personalizando: a lista na tela e' a mais nova
	if (isz != was) tray_reload();
	notify_conf();
	bar_layout();
}

// ---- D-Bus no laco de eventos

static void pump(void) {
	give_back();
	sd_bus *b[] = { bus, sys };
	for (int i = 0; i < 2; i++) if (b[i]) {
		while (sd_bus_process(b[i], NULL) > 0) ;
		sd_bus_flush(b[i]);
	}
}
static void bus_ready(int fd, void *d) {} // o trabalho e feito em pump()

int main(int argc, char **argv) {
	if (!ui_init("w31-bar")) return 1;
	conf_load();
	if (sd_bus_open_user(&bus) < 0) { fprintf(stderr, "w31-bar: sem D-Bus de sessao\n"); return 1; }
	ui_fd(sd_bus_get_fd(bus), bus_ready, NULL);
	bar = ui_open(&ops, NULL, "w31-bar", 200, bh(), NULL, true);
	ui_app_id("w31-bar-setup"); // so uma janela e a barra, para o window manager
	tray_init();
	notify_init();
	files_init();
	idle_init();
	if (sd_bus_open_system(&sys) >= 0) {
		ui_fd(sd_bus_get_fd(sys), bus_ready, NULL);
		sd_bus_match_signal_async(sys, NULL, "org.freedesktop.NetworkManager", "/org/freedesktop/NetworkManager", "org.freedesktop.DBus.Properties", "PropertiesChanged", net_changed, NULL, NULL);
		net_ask(NULL);
		lid_init(sys);
		power_init(sys);
	} else sys = NULL;
	battery_init(sys);
	ui_hook(pump);
	ui_on_focus(got_focus);
	ui_on_config(conf_changed);
	night_init();
	wm_open(NULL);
	vol_init();
	clock_tick(NULL);
	ui_run();
	return 0;
}
