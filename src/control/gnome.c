// O que so o GNOME Settings sabe mexer e vale tambem aqui (contas, usuarios, cores ICC...), sem duplicar.
#include "control.h"

static const struct { const char *args, *en, *pt; } panels[] = {
	{ "online-accounts", "Online accounts", "Contas online" }, { "system users", "Users and passwords", "Usuários e senhas" }, { "sharing", "Sharing", "Compartilhamento" },
	{ "system remote-desktop", "Remote desktop", "Área de trabalho remota" }, { "color", "Color profiles (ICC)", "Perfis de cor (ICC)" }, { "wacom", "Graphics tablet", "Mesa digitalizadora" }, { "wwan", "Mobile broadband", "Rede celular" },
	{ "privacy", "Privacy and security", "Privacidade e segurança" }, { "applications", "Application permissions", "Permissões dos aplicativos" }, { "search", "Search", "Busca" },
};
enum { NP = sizeof panels / sizeof *panels, F_LIST = 10, F_ALL };
static void cb(struct dlg *d, int id) {
	int s = dlg_get(d, F_LIST)->sel;
	if ((id == ID_OK || id == (F_LIST | ID_DBL)) && s >= 0) { char *c = fmt("XDG_CURRENT_DESKTOP=GNOME exec gnome-control-center %s", panels[s].args); spawn(c); free(c); }
	else if (id == F_ALL) spawn("XDG_CURRENT_DESKTOP=GNOME exec gnome-control-center");
	else if (id == ID_CANCEL) dlg_close(d);
}
void gnome_open(struct uiwin *p) {
	if (!cmd_has("gnome-control-center")) { need(p, "GNOME Settings is not installed.", "O GNOME Settings não está instalado."); return; }
	struct dlg *d = dlg_open(p, _("More Settings", "Mais Ajustes"), 420, 216, cb, NULL);
	char *v[NP];
	for (int i = 0; i < NP; i++) v[i] = (char *)_(panels[i].en, panels[i].pt);
	dlg_add(d, CT_LABEL, -1, 14, 10, 280, 16, _("&Open in GNOME Settings:", "&Abrir no GNOME Settings:"));
	dlg_add(d, CT_LIST, F_LIST, 14, 28, 290, 11 * 16 + 2, "");
	dlg_items(d, F_LIST, v, NP);
	dlg_select(d, F_LIST, 0);
	dlg_add(d, CT_BUTTON, ID_OK, 318, 28, 88, 26, _("Open", "Abrir"));
	dlg_add(d, CT_BUTTON, ID_CANCEL, 318, 60, 88, 26, _("Close", "Fechar"));
	dlg_add(d, CT_BUTTON, F_ALL, 318, 104, 88, 26, _("&Everything", "&Tudo"));
}
