// Data e hora, fuso e formato do relogio da barra. O sistema muda pelo timedatectl (que pede a senha pelo polkit).
#include <math.h>
#include <time.h>
#include "control.h"

enum { F_FACE = 10, F_DAY, F_MONTH, F_YEAR, F_HOUR, F_MIN, F_NTP, F_ZONE, F_ZFIND, F_CLOCK, F_WHEN };
static struct dlg *dd;
static char **zones, *zone;
static int nz, *zhit, nzh;
static bool ntp, edited;
static const char *const fmts[] = { "%H:%M", "%I:%M %p", "%a %H:%M", "%d/%m %H:%M", "%a %d/%m %H:%M", "%d/%m/%Y %H:%M", "%b %d, %I:%M %p", "%Y-%m-%d %H:%M" };
enum { NF = sizeof fmts / sizeof *fmts };

static struct tm now_tm(void) { struct tm t; time_t n = time(NULL); localtime_r(&n, &t); return t; }
static void hand(cairo_t *c, double cx, double cy, double a, double len, double w) {
	cairo_move_to(c, cx - sin(a) * len * .15, cy + cos(a) * len * .15);
	cairo_line_to(c, cx + sin(a) * len, cy - cos(a) * len);
	cairo_set_line_width(c, w);
	cairo_stroke(c);
}
static void face(struct dlg *d, struct ctl *k, cairo_t *c) { // relogio de ponteiros
	struct tm t = now_tm();
	double cx = k->w / 2., cy = k->h / 2., r = fmin(cx, cy) - 4;
	d_rect(c, COL(WINDOW), 0, 0, k->w, k->h);
	d_box(c, COL(WINDOWTEXT), 0, 0, k->w, k->h);
	for (int i = 0; i < 60; i++) {
		double a = i * G_PI / 30, x = floor(cx + sin(a) * r), y = floor(cy - cos(a) * r);
		if (i % 5) d_rect(c, COL(WINDOWTEXT), x, y, 1, 1);
		else { d_rect(c, COL(SHADOW), x - 1, y - 1, 4, 4); d_rect(c, COL(TITLE), x - 1, y - 1, 3, 3); }
	}
	d_rgb(c, COL(TITLE));
	hand(c, cx, cy, (t.tm_hour % 12 + t.tm_min / 60.) * G_PI / 6, r * .55, 4);
	hand(c, cx, cy, (t.tm_min + t.tm_sec / 60.) * G_PI / 30, r * .82, 3);
	d_rgb(c, COL(WINDOWTEXT));
	hand(c, cx, cy, t.tm_sec * G_PI / 30, r * .85, 1);
}
static void clock_fill(void) {
	struct tm t = now_tm();
	if (!edited) {
		static const int id[] = { F_DAY, F_MONTH, F_YEAR, F_HOUR, F_MIN };
		int v[] = { t.tm_mday, t.tm_mon + 1, t.tm_year + 1900, t.tm_hour, t.tm_min };
		for (int i = 0; i < 5; i++) { char b[16]; snprintf(b, sizeof b, i == 2 ? "%d" : "%02d", v[i]); setstr(&dlg_get(dd, id[i])->text, b); }
	}
	char *z = fmt("%s (UTC%+03ld:%02ld)", zone ? zone : "", t.tm_gmtoff / 3600, labs(t.tm_gmtoff) / 60 % 60);
	setstr(&dlg_get(dd, F_WHEN)->text, z);
	free(z);
	ui_dirty(dd->w);
}
static void tick(void *x) { if (!dd) return; clock_fill(); ui_timer(1000 - (int)(g_get_real_time() / 1000 % 1000) + 5, tick, NULL); }
static void enable(void) { for (int i = F_DAY; i <= F_MIN; i++) dlg_enable(dd, i, !dlg_get(dd, F_NTP)->on); }
static void zfill(bool here) {
	char *q = g_utf8_casefold(dlg_get(dd, F_ZFIND)->text, -1);
	char **v = malloc((nz + 1) * sizeof *v);
	int s = 0;
	g_strdelimit(q, " ", '_');
	nzh = 0;
	for (int i = 0; i < nz; i++) {
		char *f = g_utf8_casefold(zones[i], -1);
		if (!*q || strstr(f, q)) { if (zone && !strcmp(zones[i], zone)) s = nzh; zhit[nzh] = i; v[nzh++] = zones[i]; }
		g_free(f);
	}
	g_free(q);
	dlg_items(dd, F_ZONE, v, nzh);
	dlg_select(dd, F_ZONE, nzh ? s : -1);
	free(v);
}
static void zones_got(struct dlg *d, int st, char *out, char *err, void *data) {
	char *l[1024];
	int n = cmd_lines(out, l, 1024);
	g_strfreev(zones);
	zones = g_new0(char *, n + 1);
	for (int i = 0; i < n; i++) zones[i] = g_strdup(l[i]);
	nz = n;
	zhit = realloc(zhit, (n + 1) * sizeof *zhit);
	zfill(true);
}
static void set_done(struct dlg *d, int st, char *out, char *err, void *last) {
	if (st) { failed(d->w, _("Date/Time", "Data/Hora"), err); return; }
	dd = NULL;
	dlg_close(d);
}
static void ok(struct dlg *d) {
	GString *c = g_string_new("set -e\n");
	bool on = dlg_get(d, F_NTP)->on;
	int z = dlg_get(d, F_ZONE)->sel, f = dlg_get(d, F_CLOCK)->sel, v[5];
	if (f >= 0) ini_set("bar.ini", "bar", "clock", fmts[f]);
	if (z >= 0 && z < nzh && (!zone || strcmp(zones[zhit[z]], zone))) { char *q = shq(zones[zhit[z]]); g_string_append_printf(c, "timedatectl set-timezone %s\n", q); free(q); }
	if (on != ntp) g_string_append_printf(c, "timedatectl set-ntp %d\n", on);
	if (!on && edited) {
		for (int i = 0; i < 5; i++) v[i] = atoi(dlg_get(d, F_DAY + i)->text);
		if (!g_date_valid_dmy(v[0] > 0 ? v[0] : 0, v[1] > 0 ? v[1] : 0, v[2] > 0 ? v[2] : 0) || v[2] < 1970 || v[2] > 2200 || v[3] < 0 || v[3] > 23 || v[4] < 0 || v[4] > 59) {
			ui_message(d->w, _("Date/Time", "Data/Hora"), _("This date or time does not exist.", "Essa data ou hora não existe."));
			g_string_free(c, TRUE);
			return;
		}
		if (on != ntp) g_string_append(c, "for i in 1 2 3 4 5 6 7 8; do timedatectl show -p NTP --value | grep -q no && break; sleep .3; done\n"); // o set-time so aceita depois que o NTP parou
		g_string_append_printf(c, "timedatectl set-time '%04d-%02d-%02d %02d:%02d:00'\n", v[2], v[1], v[0], v[3], v[4]);
	}
	const char *a[] = { "sh", "-c", c->str, NULL };
	cmd_run(d, a, NULL, set_done, NULL);
	g_string_free(c, TRUE);
}
static void cb(struct dlg *d, int id) {
	if (id == F_NTP) { edited = false; enable(); }
	else if (id >= F_DAY && id <= F_MIN) edited = true;
	else if (id == F_ZFIND) zfill(false);
	else if (id == ID_OK) ok(d);
	else if (id == ID_CANCEL) { dd = NULL; dlg_close(d); }
}
void datetime_open(struct uiwin *p) {
	if (dd) return;
	struct dlg *d = dd = dlg_open(p, _("Date & Time", "Data e Hora"), 540, 384, cb, NULL);
	char *s = cmd_out("timedatectl show 2>/dev/null"), *l[32], *v[NF], *cur = get_str("bar.ini", "bar", "clock", "%H:%M");
	int n = cmd_lines(s, l, 32), sel = -1;
	ntp = false;
	for (int i = 0; i < n; i++) { if (!strncmp(l[i], "Timezone=", 9)) setstr(&zone, l[i] + 9); if (!strcmp(l[i], "NTP=yes")) ntp = true; }
	free(s);
	edited = false;
	dlg_add(d, CT_CUSTOM, F_FACE, 14, 14, 130, 130, "")->draw = face;
	dlg_add(d, CT_CHECK, F_NTP, 158, 14, 270, 19, _("Set from the &internet", "Acertar pela &internet"))->on = ntp;
	dlg_add(d, CT_LABEL, F_DAY, 158, 46, 56, 22, _("&Date:", "&Data:"));
	dlg_add(d, CT_EDIT, F_DAY, 216, 46, 36, 22, "");
	dlg_add(d, CT_LABEL, -1, 256, 46, 8, 22, "/");
	dlg_add(d, CT_EDIT, F_MONTH, 268, 46, 36, 22, "");
	dlg_add(d, CT_LABEL, -1, 308, 46, 8, 22, "/");
	dlg_add(d, CT_EDIT, F_YEAR, 320, 46, 56, 22, "");
	dlg_add(d, CT_LABEL, F_HOUR, 158, 76, 56, 22, _("&Time:", "&Hora:"));
	dlg_add(d, CT_EDIT, F_HOUR, 216, 76, 36, 22, "");
	dlg_add(d, CT_LABEL, -1, 256, 76, 8, 22, ":");
	dlg_add(d, CT_EDIT, F_MIN, 268, 76, 36, 22, "");
	dlg_add(d, CT_LABEL, F_WHEN, 158, 106, 270, 18, "");
	dlg_add(d, CT_LABEL, -1, 14, 160, 110, 22, _("Time &zone:", "F&uso horário:"));
	dlg_add(d, CT_EDIT, F_ZFIND, 128, 160, 300, 22, "");
	dlg_add(d, CT_LIST, F_ZONE, 128, 188, 300, 8 * 16 + 2, "");
	dlg_add(d, CT_LABEL, -1, 14, 336, 110, 22, _("&Clock on the bar:", "&Relógio da barra:"));
	dlg_add(d, CT_COMBO, F_CLOCK, 128, 336, 300, 22, "");
	struct tm t = now_tm();
	for (int i = 0; i < NF; i++) { char b[64]; strftime(b, sizeof b, fmts[i], &t); v[i] = strdup(b); if (!strcmp(cur, fmts[i])) sel = i; }
	dlg_items(d, F_CLOCK, v, NF);
	dlg_select(d, F_CLOCK, sel);
	for (int i = 0; i < NF; i++) free(v[i]);
	free(cur);
	dlg_okcancel(d, 442, 14);
	enable();
	tick(NULL);
	static const char *const a[] = { "timedatectl", "list-timezones", NULL };
	cmd_run(d, a, NULL, zones_got, NULL);
}
