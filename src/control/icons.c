// Icones: troca os nossos, um a um, ou todos pelos do Windows 3.1 que o usuario trouxe. Fica em ~/.config/w31/icons.ini.
#include "control.h"

enum { F_LIST = 10, F_CHANGE, F_RESET, F_BRING, F_PREV, F_ALL };
static const struct { const char *id, *en, *pt; } progs[] = {
	{ "w31-progman", "Program Manager", "Gerenciador de Programas" }, { "w31-control", "Control Panel", "Painel de Controle" },
	{ "w31-fileman", "File Manager", "Gerenciador de Arquivos" }, { "w31-mines", "Minefield", "Campo Minado" } };
enum { NPROG = sizeof progs / sizeof *progs };
static struct dlg *id_;
static cairo_surface_t *prev;

static const char *target(int i) { return i < NPROG ? progs[i].id : applets[i - NPROG].id; }
static cairo_surface_t *load(int i) { // os programas usam o tema de icones; os assuntos do Painel, a nossa pasta
	cairo_surface_t *s = i < NPROG ? icon_load(progs[i].id, zp(32)) : NULL;
	return s ? s : icon_own(target(i), zp(32));
}
static void show(void) {
	int i = dlg_get(id_, F_LIST)->sel;
	if (prev) cairo_surface_destroy(prev);
	prev = i < 0 ? NULL : load(i);
	for (int k = 0; k < id_->n; k++) if (id_->c[k].t == CT_ICON) id_->c[k].icon = prev;
	char *m = i < 0 ? NULL : icon_mapped(target(i));
	dlg_enable(id_, F_RESET, m != NULL);
	free(m);
}
static void applied(void *x) { // tambem depois de trazer do Windows 3.1
	icons_reload();
	wm_do("reload");
	if (id_) { show(); dlg_focus(id_, F_LIST); }
}
static void picked(const char *name, void *x) {
	int i = id_ ? dlg_get(id_, F_LIST)->sel : -1;
	if (i < 0) return;
	ini_set("icons.ini", "icons", target(i), name);
	applied(NULL);
}
static void reset_all(void *x) {
	for (int i = 0; i < NPROG + napplets; i++) ini_set("icons.ini", "icons", target(i), NULL);
	win31_drop_icons();
	applied(NULL);
}
static void cb(struct dlg *d, int id) {
	int i = dlg_get(d, F_LIST)->sel;
	if (id == F_LIST) show();
	else if ((id == F_CHANGE || id == (F_LIST | ID_DBL)) && i >= 0) { char *m = icon_mapped(target(i)); icon_pick(d->w, m, picked, NULL); free(m); }
	else if (id == F_RESET && i >= 0) { ini_set("icons.ini", "icons", target(i), NULL); applied(NULL); }
	else if (id == F_ALL) ui_ask(d->w, _("Icons", "Ícones"), _("Go back to the W31 icons everywhere?", "Voltar aos ícones do W31 em tudo?"), reset_all, NULL);
	else if (id == F_BRING) win31_open(d->w, applied, NULL);
	else if (id == ID_OK || id == ID_CANCEL) {
		if (prev) cairo_surface_destroy(prev);
		prev = NULL;
		id_ = NULL;
		dlg_close(d);
	}
}
void icons_open(struct uiwin *p) {
	if (id_) return;
	struct dlg *d = id_ = dlg_open(p, _("Icons", "Ícones"), 460, 290, cb, NULL);
	dlg_add(d, CT_LABEL, -1, 14, 10, 200, 18, _("&Icon of:", "&Ícone de:"));
	dlg_add(d, CT_LIST, F_LIST, 14, 30, 220, 15 * 16 + 2, "");
	char *v[64];
	for (int i = 0; i < NPROG + napplets; i++) v[i] = (char *)(i < NPROG ? _(progs[i].en, progs[i].pt) : _(applets[i - NPROG].en, applets[i - NPROG].pt));
	dlg_items(d, F_LIST, v, NPROG + napplets);
	dlg_add(d, CT_ICON, F_PREV, 252, 34, 32, 32, "");
	dlg_add(d, CT_BUTTON, F_CHANGE, 300, 30, 146, 26, _("&Change Icon...", "&Mudar Ícone..."));
	dlg_add(d, CT_BUTTON, F_RESET, 300, 64, 146, 26, _("Go &Back to W31's", "&Voltar ao do W31"));
	dlg_add(d, CT_BUTTON, F_ALL, 300, 98, 146, 26, _("All Back to &W31's", "&Todos do W31"));
	dlg_add(d, CT_BUTTON, F_BRING, 250, 156, 196, 26, _("Bring from Windows &3.1...", "Trazer do Windows &3.1..."));
	dlg_add(d, CT_TEXT, -1, 252, 190, 196, 50, _("Other programs: Properties, in the Program Manager.", "Outros programas: Propriedades, no Gerenciador de Programas."));
	dlg_add(d, CT_BUTTON, ID_OK, 362, 250, 84, 26, _("Close", "Fechar"));
	dlg_select(d, F_LIST, 0);
	show();
}
