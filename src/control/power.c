// Energia: bloqueio, descanso da tela, suspensao, brilho, perfil e bateria.
#include <dirent.h>
#include "control.h"

enum { F_LOCKS = 10, F_OFF, F_SAC, F_SBAT, F_LAC, F_LBAT, F_BTN, F_SLOCK, F_BRI, F_BPCT, F_PROF, F_BAT, F_NOW };
static const int mins[] = { 0, 1, 2, 3, 5, 10, 15, 20, 30, 45, 60, 90, 120, 180 };
enum { NM = sizeof mins / sizeof *mins };
static char *bl; // nome da luz de fundo em /sys/class/backlight
static int bl_max;

static int num(const char *f, ...) {
	char p[512];
	va_list a;
	va_start(a, f); vsnprintf(p, sizeof p, f, a); va_end(a);
	char *l = read_line(p);
	int v = l ? atoi(l) : -1;
	free(l);
	return v;
}
static char *first(const char *dir) {
	DIR *d = opendir(dir);
	struct dirent *e;
	char *r = NULL;
	while (d && !r && (e = readdir(d))) if (*e->d_name != '.') r = strdup(e->d_name);
	if (d) closedir(d);
	return r;
}
static const char *const pp[][3] = { // o nome mudou de dono: tenta o novo e o antigo
	{ "org.freedesktop.UPower.PowerProfiles", "/org/freedesktop/UPower/PowerProfiles", "org.freedesktop.UPower.PowerProfiles" },
	{ "net.hadess.PowerProfiles", "/net/hadess/PowerProfiles", "net.hadess.PowerProfiles" } };
static int pp_i;
static char *prof[8];
static int nprof;
static GVariant *pp_get(GDBusConnection *b, int i, const char *k) {
	GVariant *v = g_dbus_connection_call_sync(b, pp[i][0], pp[i][1], "org.freedesktop.DBus.Properties", "Get", g_variant_new("(ss)", pp[i][2], k), G_VARIANT_TYPE("(v)"), 0, 1500, NULL, NULL), *r = NULL;
	if (v) { g_variant_get(v, "(v)", &r); g_variant_unref(v); }
	return r;
}
static int profiles(void) { // preenche prof[]; devolve o ativo
	GDBusConnection *b = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL);
	int act = -1;
	while (nprof) free(prof[--nprof]);
	for (pp_i = 0; b && pp_i < 2; pp_i++) {
		GVariant *l = pp_get(b, pp_i, "Profiles"), *a = l ? pp_get(b, pp_i, "ActiveProfile") : NULL, *it;
		if (!l) continue;
		GVariantIter i;
		g_variant_iter_init(&i, l);
		while ((it = g_variant_iter_next_value(&i))) {
			const char *n;
			if (nprof < 8 && g_variant_lookup(it, "Profile", "&s", &n)) { if (a && !strcmp(n, g_variant_get_string(a, NULL))) act = nprof; prof[nprof++] = strdup(n); }
			g_variant_unref(it);
		}
		g_variant_unref(l);
		if (a) g_variant_unref(a);
		break;
	}
	if (b) g_object_unref(b);
	return act;
}
static void set_prof(const char *n) {
	GDBusConnection *b = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL);
	if (!b || pp_i > 1) return;
	g_dbus_connection_call(b, pp[pp_i][0], pp[pp_i][1], "org.freedesktop.DBus.Properties", "Set", g_variant_new("(ssv)", pp[pp_i][2], "ActiveProfile", g_variant_new_string(n)), NULL, 0, -1, NULL, NULL, NULL);
	g_object_unref(b);
}
static void bright(int pct) { // o logind deixa a sessao ativa mudar o brilho sem senha
	GDBusConnection *b = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL);
	if (!b) return;
	int v = bl_max * pct / 100;
	g_dbus_connection_call(b, "org.freedesktop.login1", "/org/freedesktop/login1/session/auto", "org.freedesktop.login1.Session", "SetBrightness", g_variant_new("(ssu)", "backlight", bl, v < 1 ? 1 : v), NULL, 0, -1, NULL, NULL, NULL);
	g_object_unref(b);
}
static void pct(struct dlg *d) { char t[8]; snprintf(t, sizeof t, "%d%%", dlg_get(d, F_BRI)->val); setstr(&dlg_get(d, F_BPCT)->text, t); }
static const char *const keys[] = { "lock", "screen-off", "suspend-ac", "suspend-battery" };
static const char *const lkeys[] = { "lid-ac", "lid-battery" }, *const lacts[] = { "suspend", "lock", "off" }; // a barra cuida (src/bar/lid.c)
static const char *const bacts[] = { "ask", "suspend", "off", "none" }; // power-button (src/bar/power.c)
static bool has_lid;
static bool lid_find(void) { // algum dispositivo com o interruptor SW_LID
	DIR *d = opendir("/sys/class/input");
	struct dirent *e;
	bool r = false;
	while (d && !r && (e = readdir(d))) {
		if (strncmp(e->d_name, "input", 5)) continue;
		char *p = fmt("/sys/class/input/%s/capabilities/sw", e->d_name), *l = read_line(p), *last = l ? strrchr(l, ' ') : NULL;
		r = l && strtoul(last ? last + 1 : l, NULL, 16) & 1;
		free(p); free(l);
	}
	if (d) closedir(d);
	return r;
}
static void cb(struct dlg *d, int id) {
	if (id == F_BRI) { bright(dlg_get(d, F_BRI)->val); pct(d); ui_dirty(d->w); }
	else if (id == F_PROF) set_prof(prof[dlg_get(d, F_PROF)->sel]);
	else if (id == F_NOW) spawn("w31-lock");
	else if (id == ID_OK || id == ID_CANCEL) {
		if (id == ID_OK) {
			char b[8];
			for (int i = 0; i < 4; i++) { snprintf(b, sizeof b, "%d", mins[dlg_get(d, F_LOCKS + i)->sel]); ini_set("power.ini", "", keys[i], b); }
			for (int i = 0; has_lid && i < 2; i++) ini_set("power.ini", "", lkeys[i], lacts[dlg_get(d, F_LAC + i)->sel]);
			ini_set("power.ini", "", "power-button", bacts[dlg_get(d, F_BTN)->sel]);
			ini_set("power.ini", "", "lock-on-suspend", dlg_get(d, F_SLOCK)->on ? "1" : "0");
			spawn("exec w31-idle"); // troca o que estava valendo
		}
		dlg_close(d);
	}
}
void power_open(struct uiwin *p) {
	struct battery B;
	char *bt = battery_read(&B) ? battery_text(&B) : NULL, *bat = bt && B.health > 0 ? fmt(_("%s  (health %d%%)", "%s  (saúde %d%%)"), bt, B.health) : bt ? strdup(bt) : NULL;
	free(bt);
	free(bl);
	bl = first("/sys/class/backlight");
	bl_max = bl ? num("/sys/class/backlight/%s/max_brightness", bl) : 0;
	has_lid = lid_find();
	int act = profiles(), lid = 34 + (has_lid ? 94 : 0), y = 200 + lid, extra = (bl_max > 0) * 34 + (nprof > 0) * 34 + (bat != NULL) * 28;
	struct dlg *d = dlg_open(p, _("Power", "Energia"), 460, 196 + lid + (extra ? extra + 8 : 0), cb, NULL);
	static const char *const en[] = { "&Lock the screen after:", "Turn the screen &off after:", "&Suspend when plugged in:", "Suspend on &battery:" }, *const pt[] = { "&Bloquear a tela depois de:", "&Apagar a tela depois de:", "&Suspender na tomada:", "Suspender na ba&teria:" };
	char *v[NM];
	for (int i = 0; i < NM; i++) v[i] = !mins[i] ? strdup(_("Never", "Nunca")) : mins[i] < 60 ? fmt(mins[i] == 1 ? _("%d minute", "%d minuto") : _("%d minutes", "%d minutos"), mins[i]) : mins[i] % 60 ? fmt("%d h %d min", mins[i] / 60, mins[i] % 60) : fmt(mins[i] == 60 ? _("%d hour", "%d hora") : _("%d hours", "%d horas"), mins[i] / 60);
	int idle = atoi(getenv("W31_IDLE") ?: "900") / 60, dflt[] = { idle, idle ? idle + 5 : 0, 0, 0 };
	for (int i = 0; i < 4; i++) {
		int m = get_int("power.ini", "", keys[i], dflt[i]), s = 0;
		dlg_add(d, CT_LABEL, -1, 14, 14 + i * 34, 180, 22, _(en[i], pt[i]));
		dlg_add(d, CT_COMBO, F_LOCKS + i, 200, 14 + i * 34, 140, 22, "");
		dlg_items(d, F_LOCKS + i, v, NM);
		for (int k = 1; k < NM; k++) if (abs(mins[k] - m) < abs(mins[s] - m) || (m > 0 && !s)) s = k;
		dlg_select(d, F_LOCKS + i, m ? s : 0);
	}
	for (int i = 0; i < NM; i++) free(v[i]);
	dlg_enable(d, F_SBAT, bat != NULL);
	for (int i = 0; has_lid && i < 2; i++) {
		static const char *const len[] = { "Closing the li&d, plugged in:", "Closin&g the lid, on battery:" }, *const lpt[] = { "Fechar a ta&mpa, na tomada:", "&Fechar a tampa, na bateria:" };
		char *o[] = { (char *)_("Suspend", "Suspender"), (char *)_("Lock the screen", "Bloquear a tela"), (char *)_("Screen off only", "Só apagar a tela") }, *v = get_str("power.ini", "", lkeys[i], "suspend");
		dlg_add(d, CT_LABEL, -1, 14, 150 + i * 34, 180, 22, _(len[i], lpt[i]));
		dlg_add(d, CT_COMBO, F_LAC + i, 200, 150 + i * 34, 140, 22, "");
		dlg_items(d, F_LAC + i, o, 3);
		dlg_select(d, F_LAC + i, !strcmp(v, "lock") ? 1 : !strcmp(v, "off") ? 2 : 0);
		free(v);
	}
	{
		char *o[] = { (char *)_("Ask what to do", "Perguntar"), (char *)_("Suspend", "Suspender"), (char *)_("Shut down", "Desligar"), (char *)_("Do nothing", "Não fazer nada") }, *v = get_str("power.ini", "", "power-button", "ask");
		int y = 150 + lid - 34, s = 0;
		dlg_add(d, CT_LABEL, -1, 14, y, 180, 22, _("Po&wer button:", "B&otão de ligar:"));
		dlg_add(d, CT_COMBO, F_BTN, 200, y, 140, 22, "");
		dlg_items(d, F_BTN, o, 4);
		for (int i = 0; i < 4; i++) if (!strcmp(v, bacts[i])) s = i;
		dlg_select(d, F_BTN, s);
		free(v);
	}
	if (has_lid) dlg_add(d, CT_LABEL, -1, 14, 216, 430, 20, _("With another monitor in use, the lid only turns off the built-in screen.", "Com outro monitor em uso, a tampa só apaga a tela do laptop."));
	dlg_add(d, CT_CHECK, F_SLOCK, 14, 154 + lid, 320, 19, _("Ask for the &password after suspending", "Pedir a sen&ha depois de suspender"))->on = get_int("power.ini", "", "lock-on-suspend", 1);
	if (bl_max > 0) {
		dlg_add(d, CT_LABEL, -1, 14, y, 180, 19, _("Screen b&rightness:", "B&rilho da tela:"));
		struct ctl *k = dlg_add(d, CT_SCROLL, F_BRI, 200, y, 140, 19, "");
		k->min = 1; k->val = (num("/sys/class/backlight/%s/brightness", bl) * 100 + bl_max / 2) / bl_max;
		dlg_add(d, CT_LABEL, F_BPCT, 346, y, 44, 19, "");
		pct(d);
		y += 34;
	}
	if (nprof) {
		char *n[8];
		for (int i = 0; i < nprof; i++) n[i] = !strcmp(prof[i], "power-saver") ? _("Save energy", "Economizar") : !strcmp(prof[i], "balanced") ? _("Balanced", "Equilibrado") : !strcmp(prof[i], "performance") ? _("Performance", "Desempenho") : prof[i];
		dlg_add(d, CT_LABEL, -1, 14, y, 180, 22, _("Power pro&file:", "P&erfil de energia:"));
		dlg_add(d, CT_COMBO, F_PROF, 200, y, 140, 22, "");
		dlg_items(d, F_PROF, n, nprof);
		dlg_select(d, F_PROF, act < 0 ? 0 : act);
		y += 34;
	}
	if (bat) { char *t = fmt(_("Battery: %s", "Bateria: %s"), bat); dlg_add(d, CT_LABEL, F_BAT, 14, y, 420, 20, t); free(t); }
	dlg_okcancel(d, 360, 14);
	dlg_add(d, CT_BUTTON, F_NOW, 360, 86, 86, 26, _("Lock &Now", "Bloquear &Já"));
	free(bat);
}
