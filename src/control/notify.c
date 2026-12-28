// Avisos: quem os mostra e' a barra, que rele bar.ini sozinha.
#include <gio/gdesktopappinfo.h>
#include "control.h"

enum { F_QUIET = 10, F_TIME, F_SECS, F_CORNER, F_LIST, F_MUTE, F_TRY, F_BIG, F_KEEP };
static const int keeps[] = { 10, 30, 60, 240, 1440, 0 }; // minutos na lista do envelope
enum { NK = sizeof keeps / sizeof *keeps };
static char **ids, **names;
static bool *muted, *was;
static int n;

static void list(struct dlg *d, int sel) {
	char **v = malloc((n + 1) * sizeof *v);
	for (int i = 0; i < n; i++) v[i] = fmt("%s\t%s", names[i], muted[i] ? _("silent", "mudo") : _("shown", "aparece"));
	dlg_items(d, F_LIST, v, n);
	dlg_select(d, F_LIST, sel);
	for (int i = 0; i < n; i++) free(v[i]);
	free(v);
}
static void add(const char *id, const char *name) {
	char *k = strdup(id), *dot = strstr(k, ".desktop");
	if (dot && !dot[8]) *dot = 0;
	for (int i = 0; i < n; i++) if (!strcmp(ids[i], k)) { free(k); return; }
	ids = realloc(ids, (n + 1) * sizeof *ids); names = realloc(names, (n + 1) * sizeof *names);
	muted = realloc(muted, n + 1); was = realloc(was, n + 1);
	ids[n] = k; names[n] = strdup(name);
	char *m = ini_get("bar.ini", "mute", k);
	was[n] = muted[n] = m && atoi(m);
	free(m);
	n++;
}
static void muted_cb(const char *sec, const char *k, const char *v) { if (!strcmp(sec, "mute")) add(k, k); }
static void secs(struct dlg *d) { char *t = fmt("%d s", dlg_get(d, F_TIME)->val); setstr(&dlg_get(d, F_SECS)->text, t); free(t); ui_dirty(d->w); }
static void cb(struct dlg *d, int id) {
	int s = dlg_get(d, F_LIST)->sel;
	if (id == F_TIME) secs(d);
	else if (id == F_LIST && s >= 0) { dlg_get(d, F_MUTE)->on = muted[s]; dlg_enable(d, F_MUTE, true); ui_dirty(d->w); }
	else if ((id == F_MUTE || id == (F_LIST | ID_DBL)) && s >= 0) { muted[s] = !muted[s]; dlg_get(d, F_MUTE)->on = muted[s]; list(d, s); }
	else if (id == F_TRY) spawn(_("notify-send -a 'Control Panel' 'Test' 'This is how messages appear.'", "notify-send -a 'Painel de Controle' 'Teste' 'É assim que os avisos aparecem.'"));
	else if (id == ID_OK || id == ID_CANCEL) {
		if (id == ID_OK) {
			char b[8];
			ini_set("bar.ini", "notify", "quiet", dlg_get(d, F_QUIET)->on ? "1" : "0");
			snprintf(b, sizeof b, "%d", dlg_get(d, F_TIME)->val);
			ini_set("bar.ini", "notify", "time", b);
			snprintf(b, sizeof b, "%d", dlg_get(d, F_CORNER)->sel);
			ini_set("bar.ini", "notify", "corner", b);
			snprintf(b, sizeof b, "%d", keeps[dlg_get(d, F_KEEP)->sel]);
			ini_set("bar.ini", "notify", "keep", b);
			for (int i = 0; i < n; i++) if (muted[i] != was[i]) ini_set("bar.ini", "mute", ids[i], muted[i] ? "1" : NULL);
		}
		dlg_close(d);
	}
}
void notify_open(struct uiwin *p) {
	while (n) { free(ids[--n]); free(names[n]); }
	GList *l = g_app_info_get_all();
	for (GList *i = l; i; i = i->next) if (G_IS_DESKTOP_APP_INFO(i->data) && g_desktop_app_info_get_boolean(i->data, "X-GNOME-UsesNotifications")) add(g_app_info_get_id(i->data), g_app_info_get_display_name(i->data));
	g_list_free_full(l, g_object_unref);
	char *f = config_path("bar.ini");
	ini_read(f, muted_cb);
	free(f);
	for (int i = 1; i < n; i++) for (int j = i; j > 0 && strcoll(names[j], names[j - 1]) < 0; j--) {
		char *t = names[j]; names[j] = names[j - 1]; names[j - 1] = t;
		t = ids[j]; ids[j] = ids[j - 1]; ids[j - 1] = t;
		bool m = muted[j]; muted[j] = muted[j - 1]; muted[j - 1] = m;
		m = was[j]; was[j] = was[j - 1]; was[j - 1] = m;
	}
	struct dlg *d = dlg_open(p, _("Notifications", "Notificações"), 460, 362, cb, NULL);
	dlg_add(d, CT_CHECK, F_QUIET, 14, 12, 320, 19, _("&Do not disturb (only urgent ones appear)", "&Não perturbe (só os urgentes aparecem)"))->on = get_int("bar.ini", "notify", "quiet", 0);
	dlg_add(d, CT_LABEL, -1, 14, 42, 130, 19, _("&Show for:", "&Mostrar por:"));
	struct ctl *k = dlg_add(d, CT_SCROLL, F_TIME, 146, 42, 150, 19, "");
	k->min = 2; k->max = 30; k->val = get_int("bar.ini", "notify", "time", 7);
	dlg_add(d, CT_LABEL, F_SECS, 304, 42, 40, 19, "");
	dlg_add(d, CT_LABEL, -1, 14, 72, 130, 22, _("&Corner:", "&Canto da tela:"));
	dlg_add(d, CT_COMBO, F_CORNER, 146, 72, 190, 22, "");
	char *c[] = { _("Top right", "Superior direito"), _("Top left", "Superior esquerdo"), _("Bottom right", "Inferior direito"), _("Bottom left", "Inferior esquerdo") };
	dlg_items(d, F_CORNER, c, 4);
	int s = get_int("bar.ini", "notify", "corner", 0);
	dlg_select(d, F_CORNER, s < 0 || s > 3 ? 0 : s);
	dlg_add(d, CT_LABEL, -1, 14, 102, 130, 22, _("K&eep in the list:", "&Guardar na lista:"));
	dlg_add(d, CT_COMBO, F_KEEP, 146, 102, 190, 22, "");
	char *g[] = { _("10 minutes", "10 minutos"), _("30 minutes", "30 minutos"), _("1 hour", "1 hora"), _("4 hours", "4 horas"), _("1 day", "1 dia"), _("Until I clear it", "Até eu limpar") };
	dlg_items(d, F_KEEP, g, NK);
	int kp = get_int("bar.ini", "notify", "keep", 60), at = NK - 1;
	for (int i = NK - 2; kp > 0 && i >= 0; i--) if (keeps[i] >= kp || at == NK - 1) at = i;
	dlg_select(d, F_KEEP, at);
	dlg_add(d, CT_LABEL, -1, 14, 140, 320, 16, _("&Programs:", "&Programas:"));
	dlg_add(d, CT_LIST, F_LIST, 14, 158, 322, 10 * 16 + 2, "")->tabs[0] = 236;
	dlg_add(d, CT_CHECK, F_MUTE, 14, 330, 320, 19, _("&Keep this program silent", "&Este programa fica mudo"))->dis = true;
	dlg_okcancel(d, 360, 14);
	dlg_add(d, CT_BUTTON, F_TRY, 360, 86, 86, 26, _("&Test", "&Testar"));
	list(d, -1);
	secs(d);
}
