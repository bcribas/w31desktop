// Programas padrao desta sessao: ~/.config/w31-mimeapps.list (o do GNOME continua como esta).
#include <gio/gdesktopappinfo.h>
#include "control.h"

#define LIST "../w31-mimeapps.list" // relativo a ~/.config/w31
static const struct { const char *en, *pt, *types; } cats[] = {
	{ "&Web browser:", "&Navegador:", "x-scheme-handler/http x-scheme-handler/https text/html application/xhtml+xml" },
	{ "&Mail:", "&Correio:", "x-scheme-handler/mailto" },
	{ "&Files:", "&Arquivos:", "inode/directory" },
	{ "Te&xt:", "&Texto:", "text/plain" },
	{ "&PDF:", "&PDF:", "application/pdf" },
	{ "P&hotos:", "&Fotos:", "image/jpeg image/png image/gif image/webp image/bmp image/tiff image/svg+xml image/avif image/heif" },
	{ "M&usic:", "&Música:", "audio/mpeg audio/flac audio/ogg audio/x-vorbis+ogg audio/x-opus+ogg audio/mp4 audio/x-wav audio/aac" },
	{ "&Video:", "&Vídeo:", "video/mp4 video/x-matroska video/webm video/mpeg video/quicktime video/x-msvideo video/ogg" },
	{ "Ca&lendar:", "A&genda:", "text/calendar" },
	{ "Comp&ressed files:", "C&ompactados:", "application/zip application/x-compressed-tar application/x-tar application/x-7z-compressed application/vnd.rar application/x-xz-compressed-tar application/x-zstd-compressed-tar" },
};
enum { NC = sizeof cats / sizeof *cats, F_CAT = 10, F_TERM = 30, F_RESET };
static GAppInfo **apps[NC];
static int na[NC], dflt[NC];
static char *terms[32];
static int nt, term0;

static bool supports(GAppInfo *a, const char *type) {
	const char **t = g_app_info_get_supported_types(a);
	for (int i = 0; t && t[i]; i++) if (!strcmp(t[i], type)) return true;
	return false;
}
static void load(int c) {
	char *t = strndup(cats[c].types, strcspn(cats[c].types, " "));
	GList *l = g_app_info_get_all_for_type(t);
	GAppInfo *d = g_app_info_get_default_for_type(t, FALSE);
	for (int i = 0; i < na[c]; i++) g_object_unref(apps[c][i]);
	free(apps[c]);
	apps[c] = calloc(g_list_length(l) + 2, sizeof **apps);
	na[c] = 0;
	dflt[c] = -1;
	for (GList *i = l; i; i = i->next) { if (d && g_app_info_equal(d, i->data)) dflt[c] = na[c]; apps[c][na[c]++] = i->data; }
	g_list_free(l);
	if (d && dflt[c] < 0) { dflt[c] = na[c]; apps[c][na[c]++] = g_object_ref(d); } // o cache de tipos do sistema pode estar velho
	if (d) g_object_unref(d);
	free(t);
}
// Texto vale para codigo tambem: o sistema costuma fixar cada linguagem (text/x-csrc...) no editor do GNOME, uma por uma.
static void sources(const char *was, const char *id) { // was: o editor de antes; id NULL: desfaz
	GList *l = g_content_types_get_registered();
	for (GList *i = l; i; i = i->next) {
		const char *t = i->data;
		if (!strcmp(t, "text/plain") || !g_content_type_is_a(t, "text/plain")) continue;
		if (!id) {
			char *v = ini_get(LIST, "Default Applications", t);
			if (v) ini_set(LIST, "Default Applications", t, NULL);
			free(v);
			continue;
		}
		GAppInfo *a = g_app_info_get_default_for_type(t, FALSE);
		const char *c = a && G_IS_DESKTOP_APP_INFO(a) ? g_desktop_app_info_get_categories(G_DESKTOP_APP_INFO(a)) : NULL;
		const char *now = a ? g_app_info_get_id(a) : NULL;
		if (now && strcmp(now, id) && ((c && strstr(c, "TextEditor")) || !g_strcmp0(now, was))) ini_set(LIST, "Default Applications", t, id); // so o que hoje abre noutro editor de texto
		if (a) g_object_unref(a);
	}
	g_list_free_full(l, g_free);
}
static void show(struct dlg *d) {
	for (int c = 0; c < NC; c++) {
		load(c);
		char **v = malloc((na[c] + 1) * sizeof *v);
		for (int i = 0; i < na[c]; i++) v[i] = (char *)g_app_info_get_display_name(apps[c][i]);
		dlg_items(d, F_CAT + c, v, na[c]);
		dlg_select(d, F_CAT + c, dflt[c]);
		dlg_enable(d, F_CAT + c, na[c] > 0);
		free(v);
	}
}
static void cb(struct dlg *d, int id) {
	if (id == F_RESET) { // sem o nosso arquivo valem as escolhas do GNOME
		sources(NULL, NULL);
		for (int c = 0; c < NC; c++) { char **t = g_strsplit(cats[c].types, " ", 0); for (int i = 0; t[i]; i++) ini_set(LIST, "Default Applications", t[i], NULL); g_strfreev(t); }
		show(d);
	}
	if (id == ID_OK) {
		for (int c = 0; c < NC; c++) {
			int s = dlg_get(d, F_CAT + c)->sel;
			if (s < 0 || s == dflt[c]) continue;
			char **t = g_strsplit(cats[c].types, " ", 0);
			for (int i = 0; t[i]; i++) if (!i || supports(apps[c][s], t[i])) ini_set(LIST, "Default Applications", t[i], g_app_info_get_id(apps[c][s]));
			g_strfreev(t);
			if (!strcmp(cats[c].types, "text/plain")) sources(dflt[c] < 0 ? NULL : g_app_info_get_id(apps[c][dflt[c]]), g_app_info_get_id(apps[c][s]));
		}
		int s = dlg_get(d, F_TERM)->sel;
		if (s >= 0 && s != term0) { set_wm("", "terminal", s ? terms[s] : NULL); wm_do("reload"); }
	}
	if (id == ID_OK || id == ID_CANCEL) dlg_close(d);
}
void defapps_open(struct uiwin *p) {
	struct dlg *d = dlg_open(p, _("Default Programs", "Programas Padrão"), 470, 380, cb, NULL);
	for (int c = 0; c < NC; c++) {
		dlg_add(d, CT_LABEL, -1, 14, 14 + c * 32, 120, 22, _(cats[c].en, cats[c].pt));
		dlg_add(d, CT_COMBO, F_CAT + c, 138, 14 + c * 32, 214, 22, "");
	}
	show(d);
	dlg_add(d, CT_LABEL, -1, 14, 14 + NC * 32, 120, 22, _("T&erminal:", "T&erminal:"));
	dlg_add(d, CT_COMBO, F_TERM, 138, 14 + NC * 32, 214, 22, "");
	struct app **all;
	int n = apps_scan(&all);
	char *cur = ini_get("wm.ini", "", "terminal"), *names[32];
	while (nt) free(terms[--nt]);
	term0 = cur ? -1 : 0;
	names[0] = strdup(_("(automatic)", "(automático)"));
	terms[nt++] = strdup("");
	for (int i = 0; i < n; i++) {
		if (nt < 31 && all[i]->categories && strstr(all[i]->categories, "TerminalEmulator")) {
			char *x = strdup(all[i]->exec), *pc = strstr(x, " %"); // sem os %u do .desktop
			if (pc) *pc = 0;
			if (cur && !strcmp(cur, x)) term0 = nt;
			names[nt] = strdup(all[i]->name);
			terms[nt++] = x;
		}
		app_free(all[i]);
	}
	free(all);
	if (cur && term0 < 0) { term0 = nt; names[nt] = strdup(cur); terms[nt++] = strdup(cur); }
	dlg_items(d, F_TERM, names, nt);
	dlg_select(d, F_TERM, term0);
	for (int i = 0; i < nt; i++) free(names[i]);
	free(cur);
	dlg_okcancel(d, 370, 14);
	dlg_add(d, CT_BUTTON, F_RESET, 370, 86, 86, 26, _("As in &GNOME", "&Do GNOME"));
}
