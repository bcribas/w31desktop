// Dialogos: copiar para, renomear, propriedades, abrir com, procurar, compactar, rede.
#include <fnmatch.h>
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <gio/gdesktopappinfo.h>
#include <sys/stat.h>
#include <unistd.h>
#include "fm.h"

static GFile *parse(GFile *dir, const char *s) { // o que a pessoa digitou: ~, caminho, endereco ou relativo a pasta atual
	if (strstr(s, "://")) return g_file_new_for_uri(s);
	if (*s == '~' && (!s[1] || s[1] == '/')) { char *p = g_strconcat(g_get_home_dir(), s + 1, NULL); GFile *f = g_file_new_for_path(p); g_free(p); return f; }
	return *s == '/' || !dir ? g_file_new_for_path(s) : g_file_resolve_relative_path(dir, s);
}
static bool is_dir(GFile *f) { return g_file_query_file_type(f, 0, NULL) == G_FILE_TYPE_DIRECTORY; }
static char *base(GFile *f) { char *b = g_file_get_basename(f), *n = g_filename_display_name(b); g_free(b); return n; }
static struct ctl *label(struct dlg *d, int x, int y, int w, const char *t) { return dlg_add(d, CT_LABEL, -1, x, y, w, 20, t); }
static void sel_stem(struct ctl *k) { // seleciona o nome sem a extensao
	const char *dot = strrchr(k->text, '.');
	k->mark = 0;
	k->cur = dot && dot != k->text ? (int)(dot - k->text) : (int)strlen(k->text);
}
static GList *chosen(struct fwin *w) { return w->focus == 0 && !w->search && !w->trash ? g_list_append(NULL, g_object_ref(w->dir)) : fm_selected(w); }

// ---- copiar, mover, atalho

struct to { enum opkind k; GList *l; GFile *dir; };
enum { F_TO = 10, F_BROWSE };
static void to_free(struct to *t) { g_list_free_full(t->l, g_object_unref); g_object_unref(t->dir); g_free(t); }
static void to_dir(const char *p, void *d) { dlg_settext(d, F_TO, p); }
static void to_cb(struct dlg *d, int id) {
	struct to *t = d->data;
	if (id == F_BROWSE) { char *p = g_file_get_path(t->dir); dir_open(d->w, _("Browse", "Procurar"), p, to_dir, d); g_free(p); return; }
	if (id == ID_CANCEL) { dlg_close(d); to_free(t); return; }
	if (id != ID_OK || !*dlg_get(d, F_TO)->text) return;
	GFile *f = parse(t->dir, dlg_get(d, F_TO)->text);
	if (is_dir(f)) { op_run(t->k, t->l, f); t->l = NULL; }
	else if (!t->l->next) op_named(t->k, t->l->data, f); // um so: o ultimo pedaco e' o nome novo
	else { ui_message(d->w, _("Copy", "Copiar"), _("That folder does not exist.", "Essa pasta não existe.")); g_object_unref(f); return; }
	g_object_unref(f);
	dlg_close(d);
	to_free(t);
}
void to_open(struct fwin *w, enum opkind k) {
	GList *l = chosen(w);
	if (!l) return;
	struct to *t = g_new0(struct to, 1);
	*t = (struct to){ k, l, g_object_ref(w->dir) };
	int n = g_list_length(l);
	char *b = base(l->data), *from = n == 1 ? strdup(b) : fmt(_("%s and %d more", "%s e mais %d"), b, n - 1), *p = path_str(w->dir), *to = NULL;
	for (int i = md.n - 2; i >= 0 && !to; i--) if (!fw(i)->search && !fw(i)->trash && !g_file_equal(fw(i)->dir, w->dir)) to = path_str(fw(i)->dir); // sugere a outra janela aberta
	struct dlg *d = dlg_open(win, k == OP_COPY ? _("Copy", "Copiar") : k == OP_MOVE ? _("Move", "Mover") : _("Create Shortcut", "Criar Atalho"), 470, 132, to_cb, t);
	label(d, 16, 14, 100, _("Folder:", "Pasta:")); label(d, 90, 14, 270, p);
	label(d, 16, 40, 100, _("From:", "De:")); label(d, 90, 40, 270, from);
	label(d, 16, 68, 70, _("&To:", "&Para:")); dlg_add(d, CT_EDIT, F_TO, 90, 66, 270, 24, to ? to : "");
	dlg_okcancel(d, 374, 12);
	dlg_add(d, CT_BUTTON, F_BROWSE, 374, 88, 84, 26, _("&Browse...", "Pro&curar..."));
	g_free(b); free(from); free(p); free(to);
}

// ---- criar

struct mk { GFile *dir; bool folder; };
static void mk_cb(struct dlg *d, int id) {
	struct mk *m = d->data;
	if (id == ID_OK) {
		const char *s = dlg_get(d, F_TO)->text;
		GError *e = NULL;
		if (!*s) return;
		GFile *f = parse(m->dir, s);
		bool ok;
		if (m->folder) ok = g_file_make_directory_with_parents(f, NULL, &e);
		else { GFileOutputStream *o = g_file_create(f, 0, NULL, &e); ok = o != NULL; if (o) g_object_unref(o); }
		if (!ok) { ui_message(d->w, _("Create", "Criar"), e->message); g_error_free(e); g_object_unref(f); return; }
		undo_created(f);
		char *u = g_file_get_uri(f);
		for (int i = 0; i < md.n; i++) if (g_file_equal(fw(i)->dir, m->dir)) fm_goto(fw(i), m->dir, u);
		g_free(u);
		g_object_unref(f);
	} else if (id != ID_CANCEL) return;
	dlg_close(d);
	g_object_unref(m->dir);
	g_free(m);
}
void new_open(GFile *dir, bool folder) {
	struct mk *m = g_new0(struct mk, 1);
	m->dir = g_object_ref(dir); m->folder = folder;
	struct dlg *d = dlg_open(win, folder ? _("Create Folder", "Criar Pasta") : _("New Text File", "Novo Arquivo de Texto"), 430, 90, mk_cb, m);
	char *p = path_str(dir);
	GFile *f = free_name(dir, folder ? _("New Folder", "Nova Pasta") : _("New File.txt", "Novo Arquivo.txt"), false);
	char *b = base(f);
	label(d, 16, 14, 60, _("Folder:", "Pasta:")); label(d, 76, 14, 250, p);
	label(d, 16, 44, 60, _("&Name:", "&Nome:"));
	sel_stem(dlg_add(d, CT_EDIT, F_TO, 76, 42, 250, 24, b));
	dlg_okcancel(d, 336, 12);
	free(p); g_free(b);
	g_object_unref(f);
}

// ---- renomear: um, ou varios de uma vez

enum { F_FROM = 20, F_BYFIND, F_BYFMT, F_FIND, F_REPL, F_FMT, F_START, F_PREV };
static char *part(const char *s, char **ext) { // separa a extensao; devolve o comeco
	const char *dot = strrchr(s, '.');
	if (dot && dot - 4 > s && !strncmp(dot - 4, ".tar", 4)) dot -= 4;
	if (!dot || dot == s) dot = s + strlen(s);
	*ext = g_strdup(dot);
	return g_strndup(s, dot - s);
}
static char *new_name(struct dlg *d, const char *old, int i, int total) {
	if (dlg_get(d, F_BYFIND)->on) {
		const char *f = dlg_get(d, F_FIND)->text;
		if (!*f) return g_strdup(old);
		char **v = g_strsplit(old, f, -1), *r = g_strjoinv(dlg_get(d, F_REPL)->text, v);
		g_strfreev(v);
		return r;
	}
	char *ext, *stem = part(old, &ext), num[16];
	int w = snprintf(NULL, 0, "%d", atoi(dlg_get(d, F_START)->text) + total - 1);
	snprintf(num, sizeof num, "%0*d", w, atoi(dlg_get(d, F_START)->text) + i);
	GString *s = g_string_new(dlg_get(d, F_FMT)->text);
	g_string_replace(s, "[n]", num, 0);
	g_string_replace(s, _("[name]", "[nome]"), stem, 0);
	g_string_append(s, ext);
	g_free(ext); g_free(stem);
	return g_string_free(s, FALSE);
}
static bool batch_names(struct dlg *d, GList **to, bool *clash) {
	GList *l = d->data;
	int n = g_list_length(l), i = 0;
	bool diff = false;
	char **v = calloc(n, sizeof *v);
	GHashTable *seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);
	*clash = false;
	for (GList *k = l; k; k = k->next, i++) {
		char *o = base(k->data), *s = new_name(d, o, i, n);
		GFile *up = g_file_get_parent(k->data);
		diff |= strcmp(o, s) != 0;
		if (!*s || strchr(s, '/') || !g_hash_table_add(seen, g_strdup(s))) *clash = true;
		v[i] = fmt("%s\t%s", o, s);
		if (to) *to = g_list_append(*to, g_file_get_child(up, s));
		g_object_unref(up);
		g_free(o); g_free(s);
	}
	dlg_items(d, F_PREV, v, n);
	for (i = 0; i < n; i++) free(v[i]);
	free(v);
	g_hash_table_destroy(seen);
	return diff;
}
static void batch_cb(struct dlg *d, int id) {
	GList *l = d->data, *to = NULL, *a = NULL, *b = NULL;
	bool clash;
	if (id == ID_CANCEL) { dlg_close(d); g_list_free_full(l, g_object_unref); return; }
	if (id == F_FIND || id == F_REPL) { dlg_get(d, F_BYFIND)->on = true; dlg_get(d, F_BYFMT)->on = false; }
	if (id == F_FMT || id == F_START) { dlg_get(d, F_BYFIND)->on = false; dlg_get(d, F_BYFMT)->on = true; }
	if (id != ID_OK) { bool ok = batch_names(d, NULL, &clash); dlg_enable(d, ID_OK, ok && !clash); ui_dirty(d->w); return; }
	if (!batch_names(d, &to, &clash) || clash) { g_list_free_full(to, g_object_unref); return; }
	for (GList *i = l, *j = to; i; i = i->next, j = j->next) if (!g_file_equal(i->data, j->data)) { a = g_list_append(a, g_object_ref(i->data)); b = g_list_append(b, g_object_ref(j->data)); }
	op_batch(a, b);
	g_list_free_full(l, g_object_unref); g_list_free_full(to, g_object_unref);
	dlg_close(d);
}
static void ren_cb(struct dlg *d, int id) {
	GFile *f = d->data;
	if (id == ID_OK) {
		const char *s = dlg_get(d, F_TO)->text;
		if (!*s) return;
		if (strchr(s, '/')) { ui_message(d->w, _("Rename", "Renomear"), _("A name cannot contain \"/\".", "O nome não pode ter \"/\".")); return; }
		GFile *up = g_file_get_parent(f), *t = g_file_get_child_for_display_name(up, s, NULL);
		if (!t) t = g_file_get_child(up, s);
		if (!g_file_equal(f, t)) {
			char *u = g_file_get_uri(t);
			for (int i = 0; i < md.n; i++) if (g_file_equal(fw(i)->dir, up)) { g_free(fw(i)->want); fw(i)->want = g_strdup(u); }
			g_free(u);
			op_named(OP_MOVE, f, t);
		}
		g_object_unref(up); g_object_unref(t);
	} else if (id != ID_CANCEL) return;
	dlg_close(d);
	g_object_unref(f);
}
void rename_open(struct fwin *w) {
	GList *l = chosen(w);
	if (!l || g_file_has_uri_scheme(l->data, "trash")) { g_list_free_full(l, g_object_unref); return; }
	if (!l->next) {
		GFile *f = g_object_ref(l->data);
		g_list_free_full(l, g_object_unref);
		struct dlg *d = dlg_open(win, _("Rename", "Renomear"), 430, 90, ren_cb, f);
		char *b = base(f);
		label(d, 16, 14, 60, _("From:", "De:")); label(d, 76, 14, 250, b);
		label(d, 16, 44, 60, _("&To:", "&Para:"));
		struct ctl *k = dlg_add(d, CT_EDIT, F_TO, 76, 42, 250, 24, b);
		if (is_dir(f)) { k->mark = 0; k->cur = strlen(k->text); } else sel_stem(k);
		dlg_okcancel(d, 336, 12);
		g_free(b);
		return;
	}
	char *t = fmt(_("Rename %d Files", "Renomear %d Arquivos"), g_list_length(l));
	struct dlg *d = dlg_open(win, t, 560, 380, batch_cb, l);
	free(t);
	dlg_add(d, CT_RADIO, F_BYFIND, 16, 14, 200, 18, _("&Replace text", "&Trocar um texto"))->on = true;
	dlg_add(d, CT_RADIO, F_BYFMT, 16, 72, 200, 18, _("Use a &format", "Usar um &modelo"));
	label(d, 34, 40, 60, _("F&ind:", "&Achar:")); dlg_add(d, CT_EDIT, F_FIND, 90, 38, 140, 24, "");
	label(d, 246, 40, 80, _("Replace &with:", "Trocar &por:")); dlg_add(d, CT_EDIT, F_REPL, 324, 38, 120, 24, "");
	label(d, 34, 98, 60, _("For&mat:", "Mo&delo:")); dlg_add(d, CT_EDIT, F_FMT, 90, 96, 180, 24, _("[name] [n]", "[nome] [n]"));
	label(d, 284, 98, 80, _("&Start at:", "Co&meçar em:")); dlg_add(d, CT_EDIT, F_START, 374, 96, 70, 24, "1");
	dlg_add(d, CT_LIST, F_PREV, 16, 134, 428, 230, "")->tabs[0] = 214;
	dlg_okcancel(d, 460, 12);
	bool clash;
	batch_names(d, NULL, &clash);
	dlg_enable(d, ID_OK, false);
	d->focus = 3;
}

// ---- abrir

static GAppLaunchContext *lctx(void) { // com o ponteiro escolhido no Painel de Controle
	GAppLaunchContext *c = g_app_launch_context_new();
	char *t = ini_get("wm.ini", "", "cursor-theme"), *s = ini_get("wm.ini", "", "cursor-size");
	if (t && *t) g_app_launch_context_setenv(c, "XCURSOR_THEME", t);
	if (s && atoi(s) > 0) g_app_launch_context_setenv(c, "XCURSOR_SIZE", s);
	free(t); free(s);
	return c;
}
static void start(GAppInfo *a, GList *files) {
	GError *e = NULL;
	GAppLaunchContext *c = lctx();
	if (!g_app_info_launch(a, files, c, &e)) { fm_error(_("Open", "Abrir"), e->message); g_error_free(e); }
	g_object_unref(c);
}
static char *type_of(GFile *f) {
	GFileInfo *in = g_file_query_info(f, "standard::content-type", 0, NULL, NULL);
	char *t = in ? g_strdup(g_file_info_get_attribute_string(in, "standard::content-type")) : NULL;
	if (in) g_object_unref(in);
	return t ? t : g_strdup("application/octet-stream");
}
bool is_archive(const char *t) {
	static const char *const v[] = { "application/zip", "application/x-tar", "application/x-compressed-tar", "application/x-xz-compressed-tar", "application/x-bzip-compressed-tar", "application/x-bzip2-compressed-tar", "application/x-zstd-compressed-tar", "application/x-lzma-compressed-tar",
		"application/x-7z-compressed", "application/vnd.rar", "application/x-rar", "application/x-cpio", "application/x-rpm", "application/x-archive", "application/x-java-archive", "application/x-lha", "application/vnd.ms-cab-compressed", "application/x-cd-image", "application/vnd.efi.iso" };
	for (size_t i = 0; t && i < sizeof v / sizeof *v; i++) if (!strcmp(t, v[i])) return true;
	return false;
}
enum { F_RUN = 30, F_RUNTERM, F_SHOW };
static void run_cb(struct dlg *d, int id) {
	GFile *f = d->data;
	if (id == F_RUN || id == F_RUNTERM) {
		char *p = g_file_get_path(f), *q = g_shell_quote(p), *dir = g_path_get_dirname(p);
		app_run(q, dir, id == F_RUNTERM);
		g_free(p); g_free(q); g_free(dir);
	} else if (id == F_SHOW) {
		GAppInfo *a = g_app_info_get_default_for_type("text/plain", FALSE);
		GList l = { f, NULL, NULL };
		if (a) { start(a, &l); g_object_unref(a); } else openwith_open(g_list_append(NULL, g_object_ref(f)), "text/plain");
	} else if (id != ID_CANCEL) return;
	dlg_close(d);
	g_object_unref(f);
}
void launch(GList *files) {
	while (files) { // junta os que abrem com o mesmo programa
		GFile *f = files->data;
		char *t = type_of(f);
		GFileInfo *in = g_file_query_info(f, "access::can-execute", 0, NULL, NULL);
		bool x = in && g_file_info_get_attribute_boolean(in, "access::can-execute") && g_file_is_native(f);
		if (in) g_object_unref(in);
		bool bin = g_content_type_is_a(t, "application/x-executable") || !strcmp(t, "application/x-pie-executable") || !strcmp(t, "application/x-sharedlib") || !strcmp(t, "application/vnd.appimage"), script = !bin && g_content_type_can_be_executable(t) && g_content_type_is_a(t, "text/plain");
		GAppInfo *a = g_app_info_get_default_for_type(t, FALSE);
		files = g_list_remove(files, f);
		if (x && (bin || script)) { // programa: pergunta antes, porque pode ter vindo de qualquer lugar
			struct dlg *d = dlg_open(win, _("Run Program", "Executar Programa"), 420, script ? 134 : 106, run_cb, f);
			char *b = base(f), *s = fmt(_("\"%s\" is a program. Run it?", "\"%s\" é um programa. Executar?"), b);
			dlg_add(d, CT_TEXT, -1, 16, 16, 280, 70, s);
			g_free(b); free(s);
			dlg_add(d, CT_BUTTON, F_RUN, 306, 12, 100, 26, _("&Run", "&Executar"));
			dlg_add(d, CT_BUTTON, F_RUNTERM, 306, 42, 100, 26, _("In &Terminal", "No &Terminal"));
			if (script) dlg_add(d, CT_BUTTON, F_SHOW, 306, 72, 100, 26, _("&Show Text", "&Ver o Texto"));
			dlg_add(d, CT_BUTTON, ID_CANCEL, 306, script ? 102 : 72, 100, 26, _("Cancel", "Cancelar"));
		} else if (a) {
			GList *same = g_list_append(NULL, f);
			for (GList *l = files, *nx; l; l = nx) {
				nx = l->next;
				char *t2 = type_of(l->data);
				GAppInfo *a2 = g_app_info_get_default_for_type(t2, FALSE);
				if (a2 && g_app_info_equal(a, a2)) { same = g_list_append(same, l->data); files = g_list_delete_link(files, l); }
				if (a2) g_object_unref(a2);
				g_free(t2);
			}
			start(a, same);
			g_list_free_full(same, g_object_unref);
		} else if (is_archive(t) && cmd_has("bsdtar")) { GFile *up = g_file_get_parent(f); extract(f, up); g_object_unref(up); g_object_unref(f); }
		else openwith_open(g_list_append(NULL, f), t);
		if (a) g_object_unref(a);
		g_free(t);
	}
}

struct ow { GList *files; char *type; GPtrArray *apps; };
enum { F_APPS = 40, F_ALWAYS, F_CMD };
static void ow_cb(struct dlg *d, int id) {
	struct ow *o = d->data;
	struct ctl *l = dlg_get(d, F_APPS);
	if (id == F_APPS) { dlg_settext(d, F_CMD, ""); return; }
	if (id == ID_OK || id == (F_APPS | ID_DBL)) {
		const char *c = dlg_get(d, F_CMD)->text;
		if (*c && id == ID_OK) {
			GString *s = g_string_new(c);
			for (GList *i = o->files; i; i = i->next) { char *p = g_file_get_path(i->data), *u = p ? NULL : g_file_get_uri(i->data), *q = g_shell_quote(p ? p : u); g_string_append_printf(s, " %s", q); g_free(p); g_free(u); g_free(q); }
			spawn(s->str);
			g_string_free(s, TRUE);
		} else {
			if (l->sel < 0 || l->sel >= (int)o->apps->len) return;
			GAppInfo *a = o->apps->pdata[l->sel];
			if (dlg_get(d, F_ALWAYS)->on && g_app_info_get_id(a)) ini_set("../w31-mimeapps.list", "Default Applications", o->type, g_app_info_get_id(a)); // so nesta sessao; o GNOME continua como esta
			start(a, o->files);
		}
	} else if (id != ID_CANCEL) return;
	dlg_close(d);
	g_list_free_full(o->files, g_object_unref);
	g_ptr_array_unref(o->apps);
	g_free(o->type);
	g_free(o);
}
static int app_by(const void *a, const void *b) { return g_utf8_collate(g_app_info_get_display_name(*(GAppInfo *const *)a), g_app_info_get_display_name(*(GAppInfo *const *)b)); }
void openwith_open(GList *files, const char *type) {
	struct ow *o = g_new0(struct ow, 1);
	o->files = files;
	o->type = type ? g_strdup(type) : type_of(files->data);
	o->apps = g_ptr_array_new_with_free_func(g_object_unref);
	GList *rec = g_app_info_get_all_for_type(o->type), *all = g_app_info_get_all();
	for (GList *i = rec; i; i = i->next) g_ptr_array_add(o->apps, g_object_ref(i->data));
	guint nrec = o->apps->len;
	for (GList *i = all; i; i = i->next) {
		bool had = false;
		for (guint k = 0; k < nrec && !had; k++) had = g_app_info_equal(o->apps->pdata[k], i->data);
		if (!had && g_app_info_should_show(i->data)) g_ptr_array_add(o->apps, g_object_ref(i->data));
	}
	if (o->apps->len > nrec) qsort(o->apps->pdata + nrec, o->apps->len - nrec, sizeof(void *), app_by);
	g_list_free_full(rec, g_object_unref); g_list_free_full(all, g_object_unref);
	char **v = calloc(o->apps->len + 1, sizeof *v), *b = base(files->data), *ds = g_content_type_get_description(o->type), *t = files->next ? fmt(_("%d files (%s)", "%d arquivos (%s)"), g_list_length(files), ds) : fmt("%s (%s)", b, ds);
	for (guint i = 0; i < o->apps->len; i++) v[i] = (char *)g_app_info_get_display_name(o->apps->pdata[i]);
	struct dlg *d = dlg_open(win, _("Open With", "Abrir Com"), 440, 316, ow_cb, o);
	label(d, 16, 12, 310, t);
	dlg_add(d, CT_LIST, F_APPS, 16, 36, 310, 190, "");
	dlg_items(d, F_APPS, v, o->apps->len);
	dlg_select(d, F_APPS, o->apps->len ? 0 : -1);
	dlg_add(d, CT_CHECK, F_ALWAYS, 16, 236, 310, 18, _("&Always use it for this type", "&Sempre usar para este tipo"));
	label(d, 16, 268, 100, _("Or &command:", "Ou co&mando:"));
	dlg_add(d, CT_EDIT, F_CMD, 110, 266, 216, 24, "");
	dlg_okcancel(d, 340, 12);
	d->focus = 1;
	free(v); g_free(b); g_free(ds); free(t);
}

// ---- propriedades

struct props { GList *l, *next; GFile *one; GCancellable *can; guint64 bytes, files, dirs; struct dlg *d; guint32 mode; bool dir, was_open; char *name; };
enum { F_NAME = 50, F_SIZE, F_DEEP, F_OPENW, F_P0 = 60 }; // F_P0+i: os nove bits
static void props_size(struct props *p) {
	char *s = size_str(p->bytes), *t = p->dir || p->l->next ? fmt(_("%s (%lu files, %lu folders)%s", "%s (%lu arquivos, %lu pastas)%s"), s, (unsigned long)p->files, (unsigned long)p->dirs, p->next ? "..." : "") : fmt("%s (%lu bytes)", s, (unsigned long)p->bytes);
	dlg_settext(p->d, F_SIZE, t);
	free(s); free(t);
}
static void props_next(struct props *p);
static void props_free(struct props *p) { g_list_free_full(p->l, g_object_unref); g_object_unref(p->can); g_free(p->name); g_free(p); }
static void measured(GObject *o, GAsyncResult *r, gpointer d) {
	struct props *p = d;
	guint64 b = 0, nd = 0, nf = 0;
	bool ok = g_file_measure_disk_usage_finish(G_FILE(o), r, &b, &nd, &nf, NULL);
	if (g_cancellable_is_cancelled(p->can)) { props_free(p); return; } // o dialogo ja fechou
	if (ok) { p->bytes += b; p->files += nf; p->dirs += nd; if (is_dir(G_FILE(o)) && p->dirs) p->dirs--; }
	p->next = p->next->next;
	props_size(p);
	props_next(p);
}
static void props_next(struct props *p) {
	if (p->next) g_file_measure_disk_usage_async(p->next->data, G_FILE_MEASURE_APPARENT_SIZE, G_PRIORITY_LOW, p->can, NULL, NULL, measured, p);
}
static void props_close(struct props *p) {
	dlg_close(p->d);
	if (p->next) g_cancellable_cancel(p->can); // measured() libera
	else props_free(p);
}
static void chmodded(struct dlg *d, int st, char *out, char *err, void *data) { if (st) fm_error(_("Permissions", "Permissões"), err); }
static void props_cb(struct dlg *d, int id) {
	struct props *p = d->data;
	if (id == F_OPENW) { GList *l = NULL; for (GList *i = p->l; i; i = i->next) l = g_list_append(l, g_object_ref(i->data)); openwith_open(l, NULL); return; }
	if (id == ID_OK) {
		if (p->mode && dlg_get(d, F_P0)) {
			guint32 m = p->mode & ~0777u;
			for (int i = 0; i < 9; i++) if (dlg_get(d, F_P0 + i)->on) m |= 0400 >> i;
			bool deep = p->dir && dlg_get(d, F_DEEP) && dlg_get(d, F_DEEP)->on;
			char *path = g_file_get_path(p->one);
			if (deep && path) { // dentro: "x" so em pastas e no que ja era executavel (o X do chmod)
				char spec[40];
				int k = 0;
				for (int i = 0; i < 3; i++) k += snprintf(spec + k, sizeof spec - k, "%s%c=%s%s%s", i ? "," : "", "ugo"[i], m & 0400 >> i * 3 ? "r" : "", m & 0200 >> i * 3 ? "w" : "", m & 0100 >> i * 3 ? "X" : "");
				cmd_run(NULL, (const char *const[]){ "chmod", "-R", spec, "--", path, NULL }, NULL, chmodded, NULL);
			} else if (path && m != p->mode && chmod(path, m & 07777)) { ui_message(d->w, _("Permissions", "Permissões"), g_strerror(errno)); g_free(path); return; }
			g_free(path);
			GFile *up = g_file_get_parent(p->one);
			if (up) { fm_changed(up); g_object_unref(up); }
		}
		struct ctl *k = dlg_get(d, F_NAME);
		if (k && p->one && *k->text && strcmp(k->text, p->name) && !strchr(k->text, '/')) {
			GFile *up = g_file_get_parent(p->one), *t = up ? g_file_get_child(up, k->text) : NULL;
			if (t) { op_named(OP_MOVE, p->one, t); g_object_unref(t); }
			if (up) g_object_unref(up);
		}
	} else if (id != ID_CANCEL) return;
	props_close(p);
}
static char *date_str(GFileInfo *in, const char *a) {
	guint64 t = g_file_info_get_attribute_uint64(in, a);
	GDateTime *g = t ? g_date_time_new_from_unix_local(t) : NULL;
	char *s = g ? g_date_time_format(g, "%x  %X") : NULL;
	if (g) g_date_time_unref(g);
	return s;
}
static int row(struct dlg *d, int y, const char *l, const char *v) { if (!v || !*v) return y; label(d, 16, y, 90, l); label(d, 110, y, 300, v); return y + 21; }
void props_open(struct fwin *w) {
	GList *l = w->focus == 0 && !w->search ? NULL : fm_selected(w);
	if (!l) l = g_list_append(NULL, g_object_ref(w->dir));
	struct props *p = g_new0(struct props, 1);
	p->l = p->next = l;
	p->can = g_cancellable_new();
	struct dlg *d;
	int y = 16;
	if (l->next) {
		char *t = fmt(_("%d items", "%d itens"), g_list_length(l)), *in = path_str(w->dir);
		d = p->d = dlg_open(win, _("Properties", "Propriedades"), 420, 130, props_cb, p);
		y = row(d, y, _("Selected:", "Escolhidos:"), t);
		y = row(d, y, _("Location:", "Local:"), in);
		free(t); free(in);
	} else {
		GFile *f = p->one = l->data;
		GFileInfo *in = g_file_query_info(f, "standard::*,time::*,unix::*,owner::*,access::*,trash::*", G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, NULL, NULL);
		if (!in) { props_free(p); return; }
		p->dir = g_file_info_get_file_type(in) == G_FILE_TYPE_DIRECTORY;
		p->mode = g_file_info_get_file_type(in) == G_FILE_TYPE_SYMBOLIC_LINK ? 0 : g_file_info_get_attribute_uint32(in, "unix::mode");
		const char *ct = g_file_info_get_attribute_string(in, "standard::content-type"), *own = g_file_info_get_attribute_string(in, "owner::user"), *ow2 = g_file_info_get_attribute_string(in, "owner::user-real"), *grp = g_file_info_get_attribute_string(in, "owner::group");
		bool perm = p->mode && g_file_is_native(f), tr = g_file_has_uri_scheme(f, "trash");
		char *ds = ct ? g_content_type_get_description(ct) : NULL, *kind = ds ? fmt("%s (%s)", ds, ct) : strdup(""), *m = date_str(in, "time::modified"), *a = date_str(in, "time::access"), *c = date_str(in, "time::created");
		GFile *up = g_file_get_parent(f);
		char *loc = up ? path_str(up) : NULL, *img = NULL, *os = own ? fmt("%s%s%s%s, %s %s", own, ow2 && *ow2 ? " (" : "", ow2 && *ow2 ? ow2 : "", ow2 && *ow2 ? ")" : "", _("group", "grupo"), grp ? grp : "") : NULL;
		if (ct && !strncmp(ct, "image/", 6) && g_file_is_native(f)) { int iw, ih; char *path = g_file_get_path(f); if (gdk_pixbuf_get_file_info(path, &iw, &ih)) img = fmt("%d x %d pixels", iw, ih); g_free(path); }
		p->name = g_strdup(g_file_info_get_display_name(in));
		char *t = fmt(_("Properties for %s", "Propriedades de %s"), p->name);
		d = p->d = dlg_open(win, t, 520, perm ? 440 : 280, props_cb, p);
		free(t);
		label(d, 16, y, 90, _("&Name:", "&Nome:"));
		struct ctl *k = dlg_add(d, CT_EDIT, F_NAME, 108, y - 2, 296, 24, p->name);
		k->dis = !up || tr || !g_file_info_get_attribute_boolean(in, "access::can-rename");
		y += 30;
		y = row(d, y, _("Type:", "Tipo:"), kind);
		y = row(d, y, _("Location:", "Local:"), loc);
		y = row(d, y, _("Points to:", "Aponta para:"), g_file_info_get_attribute_byte_string(in, "standard::symlink-target"));
		y = row(d, y, _("Was in:", "Estava em:"), g_file_info_get_attribute_byte_string(in, "trash::orig-path"));
		y = row(d, y, _("Image:", "Imagem:"), img);
		p->bytes = p->dir ? 0 : g_file_info_get_size(in);
		if (!p->dir) p->next = NULL;
		label(d, 16, y, 90, _("Size:", "Tamanho:")); dlg_add(d, CT_LABEL, F_SIZE, 110, y, 300, 20, ""); y += 21;
		y = row(d, y, _("Modified:", "Modificado:"), m);
		y = row(d, y, _("Accessed:", "Acessado:"), a);
		y = row(d, y, _("Created:", "Criado:"), c);
		y = row(d, y, _("Owner:", "Dono:"), os);
		if (perm) {
			bool mine = g_file_info_get_attribute_uint32(in, "unix::uid") == geteuid();
			const char *who[] = { _("Owner", "Dono"), _("Group", "Grupo"), _("Others", "Outros") }, *what[] = { p->dir ? _("List", "Listar") : _("Read", "Ler"), p->dir ? _("Create and delete", "Criar e apagar") : _("Write", "Gravar"), p->dir ? _("Enter", "Entrar") : _("Run", "Executar") };
			y += 4;
			dlg_add(d, CT_GROUP, -1, 16, y, 390, p->dir ? 116 : 92, _("Permissions", "Permissões"));
			for (int i = 0; i < 3; i++) {
				label(d, 28, y + 20 + i * 22, 70, who[i]);
				for (int j = 0; j < 3; j++) { struct ctl *b = dlg_add(d, CT_CHECK, F_P0 + i * 3 + j, (int[]){ 96, 176, 306 }[j], y + 20 + i * 22, 126, 18, what[j]); b->on = p->mode & 0400 >> (i * 3 + j); b->dis = !mine; }
			}
			if (p->dir) dlg_add(d, CT_CHECK, F_DEEP, 28, y + 90, 360, 18, _("&Apply to everything inside", "&Aplicar a tudo que está dentro"))->dis = !mine;
			y += p->dir ? 116 : 92;
		}
		g_free(ds); free(kind); g_free(m); g_free(a); g_free(c); free(loc); free(img); free(os);
		if (up) g_object_unref(up);
		g_object_unref(in);
		ui_resize(d->w, 520, y + 14 < 130 ? 130 : y + 14); // so agora se sabe quantas linhas tem
		dlg_okcancel(d, 420, 12);
		if (!p->dir && !tr) dlg_add(d, CT_BUTTON, F_OPENW, 420, 88, 86, 26, _("Open &With", "Abrir &Com"));
	}
	if (l->next) { label(d, 16, y, 90, _("Size:", "Tamanho:")); dlg_add(d, CT_LABEL, F_SIZE, 110, y, 210, 20, ""); dlg_okcancel(d, 326, 12); }
	props_size(p);
	props_next(p);
}

// ---- procurar

struct find { int id; GFile *dir; char *pat, *text; bool sub, hidden, name_only; int type; gint64 since; GCancellable *can; GMutex mu; GPtrArray *got; bool idle, over; int refs; };
enum { F_PAT = 70, F_DIR, F_SUB, F_TEXT, F_TYPE, F_SINCE, F_FBROWSE };
static bool type_ok(struct find *f, GFileInfo *in) {
	const char *t = g_file_info_get_attribute_string(in, "standard::fast-content-type");
	bool dir = g_file_info_get_file_type(in) == G_FILE_TYPE_DIRECTORY;
	if (!t) t = "";
	switch (f->type) {
	case 1: return dir;
	case 2: return !dir && (!strncmp(t, "text/", 5) || strstr(t, "document") || strstr(t, "pdf") || strstr(t, "msword") || strstr(t, "sheet") || strstr(t, "excel") || strstr(t, "presentation") || strstr(t, "epub"));
	case 3: return !strncmp(t, "image/", 6);
	case 4: return !strncmp(t, "audio/", 6);
	case 5: return !strncmp(t, "video/", 6);
	case 6: return is_archive(t);
	}
	return true;
}
static bool has_text(GFile *f, const char *text, goffset size) {
	char *s, *p = g_file_get_path(f);
	gsize n;
	bool r = false;
	if (p && size < (32 << 20) && g_file_get_contents(p, &s, &n, NULL)) { r = !memchr(s, 0, n < 1024 ? n : 1024) && strcasestr(s, text); g_free(s); }
	g_free(p);
	return r;
}
static gboolean find_show(gpointer p) {
	struct find *f = p;
	struct fwin *w = fm_id(f->id);
	g_mutex_lock(&f->mu);
	GPtrArray *v = f->got;
	f->got = g_ptr_array_new();
	f->idle = false;
	bool over = f->over;
	g_mutex_unlock(&f->mu);
	for (guint i = 0; i < v->len; i++) if (w) list_add(w, v->pdata[i]); else ent_free(v->pdata[i]);
	if (w && v->len) { list_sort(w); view_clamp(w); if (w->cur < 0) w->cur = 0; }
	if (w && over) {
		w->finder = NULL; w->loading = false;
		char *t = fmt(_("Search Results: %s (%d)", "Resultado da Busca: %s (%d)"), f->pat, w->n);
		setstr(&w->name, t);
		free(t);
		if (!w->n) w->err = g_strdup(_("No matching files were found.", "Nenhum arquivo encontrado."));
	}
	g_ptr_array_unref(v);
	ui_dirty(win);
	if (over) { g_object_unref(f->dir); g_object_unref(f->can); g_ptr_array_unref(f->got); g_free(f->pat); g_free(f->text); g_mutex_clear(&f->mu); g_free(f); }
	return G_SOURCE_REMOVE;
}
static void find_put(struct find *f, struct ent *e, bool over) {
	g_mutex_lock(&f->mu);
	if (e) g_ptr_array_add(f->got, e);
	if (over) f->over = true;
	if (!f->idle) { f->idle = true; g_timeout_add(over ? 0 : 150, find_show, f); }
	g_mutex_unlock(&f->mu);
}
static void find_in(struct find *f, GFile *dir, const char *pat, bool wild) {
	GFileEnumerator *en = g_file_enumerate_children(dir, ENT_ATTR, G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS, f->can, NULL);
	GFileInfo *in;
	GFile *k;
	while (en && g_file_enumerator_iterate(en, &in, &k, f->can, NULL) && in) {
		const char *n = g_file_info_get_display_name(in);
		bool d = g_file_info_get_file_type(in) == G_FILE_TYPE_DIRECTORY, hit;
		if (!f->hidden && *n == '.') continue;
		if (wild) hit = !fnmatch(f->pat, n, FNM_CASEFOLD);
		else { char *a = g_str_to_ascii(n, "C"), *l = g_ascii_strdown(a, -1); hit = strstr(l, pat) != NULL; g_free(a); g_free(l); }
		if (hit && type_ok(f, in) && (!f->since || (gint64)g_file_info_get_attribute_uint64(in, "time::modified") >= f->since) && (!*f->text || (!d && has_text(k, f->text, g_file_info_get_size(in))))) {
			struct ent *e = ent_new(k, in);
			char *p = path_str(dir);
			g_free(e->where);
			e->where = g_strdup(p);
			free(p);
			find_put(f, e, false);
		}
		if (d && f->sub) find_in(f, k, pat, wild);
	}
	if (en) g_object_unref(en);
}
static gpointer find_thread(gpointer p) {
	struct find *f = p;
	char *a = g_str_to_ascii(f->pat, "C"), *l = g_ascii_strdown(a, -1);
	find_in(f, f->dir, l, strpbrk(f->pat, "*?[") != NULL);
	g_free(a); g_free(l);
	for (;;) { // o ultimo aviso precisa ir depois de esvaziar
		g_mutex_lock(&f->mu);
		bool idle = f->idle;
		g_mutex_unlock(&f->mu);
		if (!idle) break;
		g_usleep(20000);
	}
	find_put(f, NULL, true);
	return NULL;
}
static void find_dir(const char *p, void *d) { dlg_settext(d, F_DIR, p); }
static void find_cb(struct dlg *d, int id) {
	if (id == F_FBROWSE) { dir_open(d->w, _("Search From", "Procurar a Partir De"), NULL, find_dir, d); return; }
	if (id == ID_CANCEL) { dlg_close(d); return; }
	if (id != ID_OK) return;
	const char *pat = dlg_get(d, F_PAT)->text, *text = dlg_get(d, F_TEXT)->text;
	if (!*pat && !*text && !dlg_get(d, F_TYPE)->sel && !dlg_get(d, F_SINCE)->sel) return;
	GFile *dir = parse(NULL, dlg_get(d, F_DIR)->text);
	if (!is_dir(dir)) { ui_message(d->w, _("Search", "Procurar"), _("That folder does not exist.", "Essa pasta não existe.")); g_object_unref(dir); return; }
	static const int days[] = { 0, 1, 7, 30, 365 };
	int s = dlg_get(d, F_SINCE)->sel;
	struct find *f = g_new0(struct find, 1);
	*f = (struct find){ .dir = dir, .pat = g_strdup(*pat ? pat : "*"), .text = g_strdup(text), .sub = dlg_get(d, F_SUB)->on, .hidden = show_hidden, .type = dlg_get(d, F_TYPE)->sel, .since = s > 0 ? g_get_real_time() / 1000000 - days[s] * 86400 : 0, .got = g_ptr_array_new(), .can = g_cancellable_new() };
	g_mutex_init(&f->mu);
	struct fwin *w = fm_open(dir, NULL); // a janela dos resultados: uma lista que nao e' pasta
	if (w->can) { g_cancellable_cancel(w->can); g_object_unref(w->can); }
	g_clear_object(&w->mon);
	list_clear(w);
	w->search = w->loading = true;
	w->view = V_DETAIL;
	w->can = g_object_ref(f->can);
	f->id = w->id;
	char *t = fmt(_("Search Results: %s", "Resultado da Busca: %s"), f->pat);
	setstr(&w->name, t);
	free(t);
	w->finder = g_thread_new("find", find_thread, f);
	g_thread_unref(w->finder);
	dlg_close(d);
}
void search_open(struct fwin *w) {
	struct dlg *d = dlg_open(win, _("Search", "Procurar"), 480, 234, find_cb, NULL);
	char *p = path_str(w->search || w->trash ? w->root : w->dir);
	const char *ty[] = { _("Any", "Qualquer"), _("Folders", "Pastas"), _("Documents", "Documentos"), _("Pictures", "Imagens"), _("Music", "Música"), _("Videos", "Vídeos"), _("Archives", "Compactados") };
	const char *si[] = { _("Any time", "Qualquer data"), _("Last 24 hours", "Últimas 24 horas"), _("Last week", "Última semana"), _("Last month", "Último mês"), _("Last year", "Último ano") };
	label(d, 16, 16, 100, _("Search &For:", "Procurar &por:")); dlg_add(d, CT_EDIT, F_PAT, 120, 14, 240, 24, "");
	label(d, 16, 46, 100, _("&Start From:", "&A partir de:")); dlg_add(d, CT_EDIT, F_DIR, 120, 44, 240, 24, !strncmp(p, "trash", 5) ? "~" : p);
	dlg_add(d, CT_CHECK, F_SUB, 120, 76, 240, 18, _("Search All Su&bfolders", "Procurar nas su&bpastas"))->on = true;
	label(d, 16, 106, 100, _("&Containing:", "&Com o texto:")); dlg_add(d, CT_EDIT, F_TEXT, 120, 104, 240, 24, "");
	label(d, 16, 138, 100, _("&Type:", "&Tipo:")); dlg_add(d, CT_COMBO, F_TYPE, 120, 136, 240, 24, ""); dlg_items(d, F_TYPE, (char **)ty, 7); dlg_select(d, F_TYPE, 0);
	label(d, 16, 170, 100, _("&Modified:", "&Modificado:")); dlg_add(d, CT_COMBO, F_SINCE, 120, 168, 240, 24, ""); dlg_items(d, F_SINCE, (char **)si, 5); dlg_select(d, F_SINCE, 0);
	label(d, 16, 204, 400, _("Part of the name, or a pattern such as *.txt", "Parte do nome, ou um padrão como *.txt"));
	dlg_okcancel(d, 380, 12);
	dlg_add(d, CT_BUTTON, F_FBROWSE, 380, 88, 86, 26, _("Bro&wse...", "Pa&sta..."));
	free(p);
}

// ---- filtro, escolher por padrao, confirmacoes

enum { F_MASK = 80, F_T1, F_T2, F_T3, F_T4, F_HID, F_SEL, F_UNSEL, F_C1, F_C2, F_C3, F_C4 };
static void filt_cb(struct dlg *d, int id) {
	struct fwin *w = fm_id(GPOINTER_TO_INT(d->data));
	if (id == ID_OK && w) {
		const char *m = dlg_get(d, F_MASK)->text;
		bool all = !*m || !strcmp(m, "*") || !strcmp(m, "*.*");
		setstr(&w->pat, all ? "" : m);
		if (all) { free(w->pat); w->pat = NULL; }
		w->types = 0;
		for (int i = 0; i < 4; i++) if (dlg_get(d, F_T1 + i)->on) w->types |= 1 << i;
		if (!w->types) w->types = T_ALL;
		if (dlg_get(d, F_HID)->on != show_hidden) act(A_HIDDEN);
		if (!w->search) list_load(w);
		fm_title(w);
	} else if (id != ID_CANCEL) return;
	dlg_close(d);
}
void filter_open(struct fwin *w) {
	struct dlg *d = dlg_open(win, _("By File Type", "Por Tipo de Arquivo"), 380, 196, filt_cb, GINT_TO_POINTER(w->id));
	label(d, 16, 16, 60, _("&Name:", "&Nome:")); dlg_add(d, CT_EDIT, F_MASK, 76, 14, 190, 24, w->pat ? w->pat : "*.*");
	dlg_add(d, CT_GROUP, -1, 16, 48, 250, 104, _("File Type", "Tipo de Arquivo"));
	const char *t[] = { _("&Folders", "&Pastas"), _("&Programs", "P&rogramas"), _("&Documents", "&Documentos"), _("&Other Files", "&Outros Arquivos") };
	for (int i = 0; i < 4; i++) dlg_add(d, CT_CHECK, F_T1 + i, 30, 68 + i * 20, 200, 18, t[i])->on = w->types & 1 << i;
	dlg_add(d, CT_CHECK, F_HID, 16, 164, 280, 18, _("Show &Hidden Files", "Mostrar Arquivos Oc&ultos"))->on = show_hidden;
	dlg_okcancel(d, 280, 12);
}
static void sel_cb(struct dlg *d, int id) {
	struct fwin *w = fm_id(GPOINTER_TO_INT(d->data));
	if (id == ID_CANCEL || !w) { dlg_close(d); return; }
	if (id == ID_OK) id = F_SEL;
	if (id != F_SEL && id != F_UNSEL) return;
	const char *m = dlg_get(d, F_MASK)->text;
	for (int i = 0; i < w->n; i++) if (!w->e[i]->up && (!fnmatch(m, w->e[i]->name, FNM_CASEFOLD) || !strcmp(m, "*.*"))) w->e[i]->sel = id == F_SEL;
	ui_dirty(win);
}
void select_open(struct fwin *w) {
	struct dlg *d = dlg_open(win, _("Select Files", "Escolher Arquivos"), 360, 106, sel_cb, GINT_TO_POINTER(w->id));
	label(d, 16, 16, 60, _("&File(s):", "&Arquivos:")); dlg_add(d, CT_EDIT, F_MASK, 80, 14, 170, 24, "*.*");
	dlg_add(d, CT_BUTTON, F_SEL, 262, 12, 86, 26, _("&Select", "&Escolher"));
	dlg_add(d, CT_BUTTON, F_UNSEL, 262, 42, 86, 26, _("&Deselect", "&Desmarcar"));
	dlg_add(d, CT_BUTTON, ID_CANCEL, 262, 72, 86, 26, _("Close", "Fechar"));
}
static void conf_cb(struct dlg *d, int id) {
	bool *v[] = { &conf_trash, &conf_delete, &conf_replace, &conf_mouse };
	const char *k[] = { "confirm-trash", "confirm-delete", "confirm-replace", "confirm-mouse" };
	if (id == ID_OK) for (int i = 0; i < 4; i++) { bool on = dlg_get(d, F_C1 + i)->on; if (on != *v[i]) { *v[i] = on; ini_set("fileman.ini", "settings", k[i], on ? "1" : "0"); } }
	if (id == ID_OK || id == ID_CANCEL) dlg_close(d);
}
void confirm_open(void) {
	struct dlg *d = dlg_open(win, _("Confirmation", "Confirmação"), 400, 128, conf_cb, NULL);
	const char *t[] = { _("Moving to the &Trash", "Mandar para a &Lixeira"), _("&Permanent Delete", "&Apagar de Vez"), _("File &Replace", "&Substituir Arquivo"), _("&Mouse Action", "Operação com o &Mouse") };
	bool v[] = { conf_trash, conf_delete, conf_replace, conf_mouse };
	label(d, 16, 12, 270, _("Confirm On", "Pedir confirmação ao"));
	for (int i = 0; i < 4; i++) dlg_add(d, CT_CHECK, F_C1 + i, 24, 36 + i * 21, 260, 18, t[i])->on = v[i];
	dlg_okcancel(d, 300, 12);
}

// ---- ir para uma pasta, com as sugestoes enquanto se digita

enum { F_PATH = 100, F_HINTS };
static void hints(struct dlg *d) {
	const char *s = dlg_get(d, F_PATH)->text, *sl = strrchr(s, '/');
	char *v[60], *up = g_strndup(s, sl ? sl - s + 1 : 0);
	int n = 0;
	struct fwin *w = fm_id(GPOINTER_TO_INT(d->data));
	if (!strstr(s, "://") && w) {
		GFile *dir = parse(w->dir, *up ? up : ".");
		char *p = g_file_get_path(dir);
		GDir *g = p ? g_dir_open(p, 0, NULL) : NULL;
		const char *k, *q = sl ? sl + 1 : s;
		while (g && n < 60 && (k = g_dir_read_name(g))) {
			if ((*k == '.' && *q != '.' && !show_hidden) || strncasecmp(k, q, strlen(q))) continue;
			char *full = g_build_filename(p, k, NULL);
			if (g_file_test(full, G_FILE_TEST_IS_DIR)) v[n++] = g_strconcat(up, k, "/", NULL);
			g_free(full);
		}
		if (g) g_dir_close(g);
		g_free(p);
		g_object_unref(dir);
	}
	for (int i = 1; i < n; i++) for (int j = i; j > 0 && g_utf8_collate(v[j - 1], v[j]) > 0; j--) { char *t = v[j]; v[j] = v[j - 1]; v[j - 1] = t; }
	dlg_items(d, F_HINTS, v, n);
	dlg_select(d, F_HINTS, -1);
	for (int i = 0; i < n; i++) g_free(v[i]);
	g_free(up);
}
static void goto_cb(struct dlg *d, int id) {
	struct ctl *l = dlg_get(d, F_HINTS);
	struct fwin *w = fm_id(GPOINTER_TO_INT(d->data));
	if (id == F_PATH) { hints(d); return; }
	if (id == F_HINTS || id == (F_HINTS | ID_DBL)) {
		if (l->sel < 0 || l->sel >= l->n) return;
		char *t = strdup(l->items[l->sel]);
		dlg_settext(d, F_PATH, t);
		free(t);
		if (id == F_HINTS) return;
		id = ID_OK;
	}
	if (id == ID_OK && w) {
		const char *s = dlg_get(d, F_PATH)->text;
		if (!*s) return;
		GFile *f = parse(w->dir, s);
		if (g_file_is_native(f) && !g_file_query_exists(f, NULL)) { ui_message(d->w, _("Go To", "Ir Para"), _("That folder does not exist.", "Essa pasta não existe.")); g_object_unref(f); return; }
		w->focus = 1;
		if (g_file_is_native(f) && !is_dir(f)) { GFile *up = g_file_get_parent(f); char *u = g_file_get_uri(f); fm_goto(w, up, u); g_object_unref(up); g_free(u); }
		else fm_goto(w, f, NULL);
		g_object_unref(f);
	} else if (id != ID_CANCEL) return;
	dlg_close(d);
}
void goto_open(struct fwin *w) {
	struct dlg *d = dlg_open(win, _("Go To", "Ir Para"), 480, 240, goto_cb, GINT_TO_POINTER(w->id));
	char *p = path_str(w->dir), *t = fmt("%s%s", p, p[0] && p[strlen(p) - 1] == '/' ? "" : "/");
	label(d, 16, 16, 60, _("&Folder:", "&Pasta:"));
	struct ctl *k = dlg_add(d, CT_EDIT, F_PATH, 76, 14, 300, 24, t);
	k->mark = 0; k->cur = strlen(k->text);
	dlg_add(d, CT_LIST, F_HINTS, 76, 44, 300, 180, "");
	dlg_okcancel(d, 386, 12);
	free(p); free(t);
	hints(d);
}

// ---- rede

enum { F_ADDR = 110, F_OLD };
static char *old[8]; static int nold;
static void old_cb(const char *s, const char *k, const char *v) { if (!strcmp(s, "servers") && nold < 8 && *v) old[nold++] = strdup(v); }
static void conn_cb(struct dlg *d, int id) {
	struct ctl *l = dlg_get(d, F_OLD);
	if ((id == F_OLD || id == (F_OLD | ID_DBL)) && l->sel >= 0 && l->sel < l->n) { char *t = strdup(l->items[l->sel]); dlg_settext(d, F_ADDR, t); free(t); if (id == F_OLD) return; id = ID_OK; }
	if (id == ID_CANCEL) { dlg_close(d); return; }
	if (id != ID_OK || !*dlg_get(d, F_ADDR)->text) return;
	char *s = g_strstrip(g_strdup(dlg_get(d, F_ADDR)->text)), *u;
	for (char *c = s; *c; c++) if (*c == '\\') *c = '/'; // \\servidor\pasta, como no Windows
	if (!strncmp(s, "//", 2)) u = g_strconcat("smb:", s, NULL); else u = strstr(s, "://") ? g_strdup(s) : g_strconcat("smb://", s, NULL);
	int k = 1;
	char key[4] = "1";
	ini_set("fileman.ini", "servers", key, u);
	for (int i = 0; i < nold && k < 8; i++) if (strcmp(old[i], u)) { snprintf(key, sizeof key, "%d", ++k); ini_set("fileman.ini", "servers", key, old[i]); }
	GFile *f = g_file_new_for_uri(u);
	fm_mount(NULL, NULL, f);
	g_object_unref(f);
	g_free(s); g_free(u);
	dlg_close(d);
}
void connect_open(void) {
	struct dlg *d = dlg_open(win, _("Connect Network Drive", "Conectar Unidade de Rede"), 470, 236, conn_cb, NULL);
	while (nold) free(old[--nold]);
	char *p = config_path("fileman.ini");
	ini_read(p, old_cb);
	free(p);
	label(d, 16, 16, 60, _("&Path:", "&Caminho:")); dlg_add(d, CT_EDIT, F_ADDR, 80, 14, 280, 24, "");
	dlg_add(d, CT_TEXT, -1, 80, 44, 280, 54, _("\\\\server\\folder, smb://server/folder, sftp://user@server/, ftp://server/, davs://server/", "\\\\servidor\\pasta, smb://servidor/pasta, sftp://usuario@servidor/, ftp://servidor/, davs://servidor/"));
	label(d, 16, 100, 60, _("&Recent:", "&Recentes:")); dlg_add(d, CT_LIST, F_OLD, 80, 100, 280, 120, "");
	dlg_items(d, F_OLD, old, nold);
	dlg_select(d, F_OLD, -1);
	dlg_okcancel(d, 372, 12);
}

struct mq { GMountOperation *op; GAskPasswordFlags fl; bool answered; };
enum { F_USER = 120, F_DOMAIN, F_PASS, F_KEEP, F_ANON, F_CH0 = 130 };
static void pw_cb(struct dlg *d, int id) {
	struct mq *q = d->data;
	if (id == ID_OK) {
		if (dlg_get(d, F_USER)) g_mount_operation_set_username(q->op, dlg_get(d, F_USER)->text);
		if (dlg_get(d, F_DOMAIN)) g_mount_operation_set_domain(q->op, dlg_get(d, F_DOMAIN)->text);
		if (dlg_get(d, F_PASS)) g_mount_operation_set_password(q->op, dlg_get(d, F_PASS)->text);
		if (dlg_get(d, F_KEEP)) g_mount_operation_set_password_save(q->op, dlg_get(d, F_KEEP)->on ? G_PASSWORD_SAVE_PERMANENTLY : G_PASSWORD_SAVE_FOR_SESSION);
		g_mount_operation_reply(q->op, G_MOUNT_OPERATION_HANDLED);
	} else if (id == F_ANON) { g_mount_operation_set_anonymous(q->op, TRUE); g_mount_operation_reply(q->op, G_MOUNT_OPERATION_HANDLED); }
	else if (id == ID_CANCEL) g_mount_operation_reply(q->op, G_MOUNT_OPERATION_ABORTED);
	else return;
	dlg_close(d);
	g_object_unref(q->op);
	g_free(q);
}
static void ask_pw(GMountOperation *op, const char *msg, const char *user, const char *dom, GAskPasswordFlags fl, gpointer x) {
	struct mq *q = g_new0(struct mq, 1);
	q->op = g_object_ref(op); q->fl = fl;
	int y = 78;
	struct dlg *d = dlg_open(win, _("Enter Network Password", "Senha da Rede"), 450, 220, pw_cb, q);
	dlg_add(d, CT_TEXT, -1, 16, 12, 320, 60, msg);
	if (fl & G_ASK_PASSWORD_NEED_USERNAME) { label(d, 16, y + 2, 90, _("&User:", "&Usuário:")); dlg_add(d, CT_EDIT, F_USER, 110, y, 220, 24, user ? user : ""); y += 30; }
	if (fl & G_ASK_PASSWORD_NEED_DOMAIN) { label(d, 16, y + 2, 90, _("&Domain:", "&Domínio:")); dlg_add(d, CT_EDIT, F_DOMAIN, 110, y, 220, 24, dom ? dom : ""); y += 30; }
	if (fl & G_ASK_PASSWORD_NEED_PASSWORD) { label(d, 16, y + 2, 90, _("&Password:", "&Senha:")); dlg_add(d, CT_EDIT, F_PASS, 110, y, 220, 24, "")->secret = true; y += 30; }
	if (fl & G_ASK_PASSWORD_SAVING_SUPPORTED) dlg_add(d, CT_CHECK, F_KEEP, 110, y, 220, 18, _("&Remember password", "&Lembrar a senha"));
	dlg_okcancel(d, 350, 12);
	if (fl & G_ASK_PASSWORD_ANONYMOUS_SUPPORTED) dlg_add(d, CT_BUTTON, F_ANON, 350, 88, 86, 26, _("&Guest", "&Visitante"));
	g_signal_stop_emission_by_name(op, "ask-password");
}
static void ch_cb(struct dlg *d, int id) {
	struct mq *q = d->data;
	if (id >= F_CH0) { g_mount_operation_set_choice(q->op, id - F_CH0); g_mount_operation_reply(q->op, G_MOUNT_OPERATION_HANDLED); }
	else if (id == ID_CANCEL) g_mount_operation_reply(q->op, G_MOUNT_OPERATION_ABORTED);
	else return;
	dlg_close(d);
	g_object_unref(q->op);
	g_free(q);
}
static void ask_choice(GMountOperation *op, const char *msg, char **ch) {
	struct mq *q = g_new0(struct mq, 1);
	q->op = g_object_ref(op);
	int n = g_strv_length(ch), h = 40 + n * 30 < 160 ? 160 : 40 + n * 30;
	struct dlg *d = dlg_open(win, _("Disk", "Disco"), 520, h, ch_cb, q);
	dlg_add(d, CT_TEXT, -1, 16, 14, 320, h - 28, msg);
	for (int i = 0; i < n; i++) dlg_add(d, CT_BUTTON, F_CH0 + i, 350, 12 + i * 30, 156, 26, ch[i]);
	dlg_add(d, CT_BUTTON, ID_CANCEL, 350, 12 + n * 30, 156, 26, _("Cancel", "Cancelar"));
}
static void ask_q(GMountOperation *op, const char *msg, char **ch, gpointer x) { ask_choice(op, msg, ch); g_signal_stop_emission_by_name(op, "ask-question"); }
static void procs(GMountOperation *op, const char *msg, GArray *pids, char **ch, gpointer x) { // disco em uso: quem esta usando
	GString *s = g_string_new(msg);
	for (guint i = 0; i < pids->len && i < 5; i++) { char *p = fmt("/proc/%d/comm", (int)g_array_index(pids, GPid, i)), *n = read_line(p); g_string_append_printf(s, "\n- %s", n ? n : "?"); free(p); free(n); }
	ask_choice(op, s->str, ch);
	g_string_free(s, TRUE);
	g_signal_stop_emission_by_name(op, "show-processes");
}
GMountOperation *mount_op(void) {
	GMountOperation *op = g_mount_operation_new();
	g_signal_connect(op, "ask-password", G_CALLBACK(ask_pw), NULL);
	g_signal_connect(op, "ask-question", G_CALLBACK(ask_q), NULL);
	g_signal_connect(op, "show-processes", G_CALLBACK(procs), NULL);
	return op;
}

// ---- compactar e extrair, com o bsdtar (zip, 7z, tar.*, iso, rar...)

struct zip { GSubprocess *p; struct dlg *d; GFile *dir, *arc; char *tmp, *final; bool out, stop; };
enum { F_ZNAME = 140, F_ZFMT, F_ZPW };
static void zip_free(struct zip *z) { if (z->p) g_object_unref(z->p); g_object_unref(z->dir); if (z->arc) g_object_unref(z->arc); g_free(z->tmp); g_free(z->final); g_free(z); }
static void zip_cancel(struct dlg *d, int id) { struct zip *z = d->data; if (id == ID_CANCEL) { z->stop = true; if (z->p) g_subprocess_force_exit(z->p); } }
static void rm(const char *path) { cmd_run(NULL, (const char *const[]){ "rm", "-rf", "--", path, NULL }, NULL, NULL, NULL); }
static void unpack(GFile *arc, GFile *dir, const char *pw);
static void zpw_cb(struct dlg *d, int id) {
	struct zip *z = d->data;
	if (id == ID_OK) unpack(z->arc, z->dir, dlg_get(d, F_ZPW)->text);
	else if (id != ID_CANCEL) return;
	dlg_close(d);
	zip_free(z);
}
static void place(struct zip *z) { // extraido numa pasta provisoria: um item so sobe; varios ficam numa pasta com o nome do arquivo
	GDir *g = g_dir_open(z->tmp, 0, NULL);
	const char *a = g ? g_dir_read_name(g) : NULL;
	char *one = a ? g_strdup(a) : NULL, *ext, *b = g_file_get_basename(z->arc), *stem = part(b, &ext);
	bool single = one && !g_dir_read_name(g);
	if (g) g_dir_close(g);
	GFile *to = free_name(z->dir, single ? one : stem, false);
	char *src = single ? g_build_filename(z->tmp, one, NULL) : g_strdup(z->tmp), *dst = g_file_get_path(to);
	chmod(z->tmp, 0755);
	if (rename(src, dst)) fm_error(_("Extract", "Extrair"), g_strerror(errno));
	else {
		undo_created(to);
		char *u = g_file_get_uri(to);
		for (int i = 0; i < md.n; i++) if (g_file_equal(fw(i)->dir, z->dir)) { g_free(fw(i)->want); fw(i)->want = g_strdup(u); }
		g_free(u);
	}
	if (single) rmdir(z->tmp);
	g_free(one); g_free(ext); g_free(b); g_free(stem); g_free(src); g_free(dst);
	g_object_unref(to);
}
static void zipped(GObject *o, GAsyncResult *r, gpointer data) {
	struct zip *z = data;
	GBytes *eb = NULL;
	bool ok = g_subprocess_communicate_finish(z->p, r, NULL, &eb, NULL) && g_subprocess_get_if_exited(z->p) && g_subprocess_get_exit_status(z->p) == 0;
	gsize n = 0;
	const char *e = eb ? g_bytes_get_data(eb, &n) : NULL;
	char *err = g_utf8_make_valid(e ? e : "", n);
	if (eb) g_bytes_unref(eb);
	dlg_close(z->d);
	if (ok && z->out) place(z);
	else if (ok) {
		GFile *t = g_file_new_for_path(z->final);
		if (rename(z->tmp, z->final)) fm_error(_("Compress", "Compactar"), g_strerror(errno));
		else {
			undo_created(t);
			char *u = g_file_get_uri(t);
			for (int i = 0; i < md.n; i++) if (g_file_equal(fw(i)->dir, z->dir)) { g_free(fw(i)->want); fw(i)->want = g_strdup(u); }
			g_free(u);
		}
		g_object_unref(t);
	} else {
		rm(z->tmp);
		if (!z->stop && z->out && (strcasestr(err, "passphrase") || strcasestr(err, "encrypt"))) { // protegido: pede a senha e tenta de novo
			struct dlg *d = dlg_open(win, _("Password", "Senha"), 400, 90, zpw_cb, z);
			char *b = base(z->arc), *t = fmt(_("%s is protected.", "%s está protegido."), b);
			label(d, 16, 14, 280, t);
			label(d, 16, 44, 70, _("&Password:", "&Senha:"));
			dlg_add(d, CT_EDIT, F_ZPW, 90, 42, 200, 24, "")->secret = true;
			dlg_okcancel(d, 302, 12);
			g_free(b); free(t); g_free(err);
			return;
		}
		char *nl = strchr(err, '\n');
		if (nl) nl = strchr(nl + 1, '\n');
		if (nl) *nl = 0;
		if (!z->stop) fm_error(z->out ? _("Extract", "Extrair") : _("Compress", "Compactar"), *err ? err : _("It did not work.", "Não deu certo."));
	}
	g_free(err);
	fm_changed(z->dir);
	zip_free(z);
}
static void zip_run(struct zip *z, GPtrArray *a, const char *cwd, const char *title, const char *name) {
	GError *e = NULL;
	g_ptr_array_add(a, NULL);
	GSubprocessLauncher *l = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_SILENCE | G_SUBPROCESS_FLAGS_STDERR_PIPE);
	g_subprocess_launcher_set_cwd(l, cwd);
	z->p = g_subprocess_launcher_spawnv(l, (const char *const *)a->pdata, &e);
	g_object_unref(l);
	g_ptr_array_unref(a);
	if (!z->p) { fm_error(title, _("The bsdtar program is needed (sudo dnf install bsdtar).", "Falta o programa bsdtar (sudo dnf install bsdtar).")); g_error_free(e); if (z->out) rmdir(z->tmp); zip_free(z); return; }
	z->d = dlg_open(win, title, 380, 90, zip_cancel, z);
	label(z->d, 16, 16, 340, name);
	dlg_add(z->d, CT_BUTTON, ID_CANCEL, 148, 52, 84, 26, _("Cancel", "Cancelar"));
	g_subprocess_communicate_async(z->p, NULL, NULL, zipped, z);
}
#define ARG(s) g_ptr_array_add(a, g_strdup(s))
static void unpack(GFile *arc, GFile *dir, const char *pw) {
	char *p = g_file_get_path(arc), *d = g_file_get_path(dir);
	if (!p || !d) { fm_error(_("Extract", "Extrair"), _("Copy the file to this computer first.", "Copie o arquivo para este computador primeiro.")); g_free(p); g_free(d); return; }
	struct zip *z = g_new0(struct zip, 1);
	z->out = true; z->dir = g_object_ref(dir); z->arc = g_object_ref(arc);
	z->tmp = g_build_filename(d, ".extraindo-XXXXXX", NULL);
	if (!mkdtemp(z->tmp)) { fm_error(_("Extract", "Extrair"), g_strerror(errno)); zip_free(z); g_free(p); g_free(d); return; }
	GPtrArray *a = g_ptr_array_new_with_free_func(g_free);
	char *b = base(arc);
	ARG("bsdtar"); ARG("-x"); ARG("-f"); ARG(p); ARG("-C"); ARG(z->tmp);
	ARG("--passphrase"); ARG(pw && *pw ? pw : "-"); // sem uma qualquer ele perguntaria no terminal; vazia ele recusa
	zip_run(z, a, d, _("Extracting", "Extraindo"), b);
	g_free(b); g_free(p); g_free(d);
}
void extract(GFile *arc, GFile *dir) { unpack(arc, dir, NULL); }

static const char *const zext[] = { ".zip", ".tar.gz", ".tar.xz", ".tar.zst", ".7z" };
struct pk { GList *l; GFile *dir; };
static void pk_cb(struct dlg *d, int id) {
	struct pk *k = d->data;
	if (id == ID_OK) {
		const char *n = dlg_get(d, F_ZNAME)->text, *x = zext[dlg_get(d, F_ZFMT)->sel];
		if (!*n || strchr(n, '/')) return;
		char *full = g_str_has_suffix(n, x) ? g_strdup(n) : g_strconcat(n, x, NULL), *cwd = g_file_get_path(k->dir);
		GFile *t = free_name(k->dir, full, false);
		struct zip *z = g_new0(struct zip, 1);
		z->dir = g_object_ref(k->dir);
		z->final = g_file_get_path(t);
		z->tmp = g_strdup_printf("%s/.compactando-%d%s", cwd, (int)getpid(), x); // so ganha o nome quando estiver inteiro
		GPtrArray *a = g_ptr_array_new_with_free_func(g_free);
		ARG("bsdtar"); ARG("-a"); ARG("-c"); ARG("-f"); ARG(z->tmp);
		for (GList *l = k->l; l; l = l->next) {
			char *r = g_file_get_relative_path(k->dir, l->data), *p = r ? NULL : g_file_get_path(l->data);
			if (r) g_ptr_array_add(a, *r == '-' || *r == '@' ? g_strconcat("./", r, NULL) : g_strdup(r)); // "@x" e "-x" tem outro sentido para o bsdtar
			else if (p) { char *up = g_path_get_dirname(p), *b = g_path_get_basename(p); ARG("-C"); ARG(up); g_ptr_array_add(a, g_strconcat("./", b, NULL)); g_free(up); g_free(b); } // achado numa busca
			g_free(r); g_free(p);
		}
		zip_run(z, a, cwd, _("Compressing", "Compactando"), full);
		g_object_unref(t);
		g_free(full); g_free(cwd);
	} else if (id != ID_CANCEL) return;
	dlg_close(d);
	g_list_free_full(k->l, g_object_unref);
	g_object_unref(k->dir);
	g_free(k);
}
void compress_open(struct fwin *w) {
	GList *l = fm_selected(w);
	if (!l) return;
	if (!g_file_is_native(w->dir)) { fm_error(_("Compress", "Compactar"), _("Copy the files to this computer first.", "Copie os arquivos para este computador primeiro.")); g_list_free_full(l, g_object_unref); return; }
	struct pk *k = g_new0(struct pk, 1);
	k->l = l; k->dir = g_object_ref(w->dir);
	char *b = base(l->next ? w->dir : l->data), *ext, *stem = part(b, &ext);
	struct dlg *d = dlg_open(win, _("Compress", "Compactar"), 420, 96, pk_cb, k);
	label(d, 16, 16, 60, _("&Name:", "&Nome:"));
	struct ctl *c = dlg_add(d, CT_EDIT, F_ZNAME, 80, 14, 230, 24, !l->next && is_dir(l->data) ? b : stem);
	c->mark = 0; c->cur = strlen(c->text);
	label(d, 16, 50, 60, _("&Format:", "&Formato:"));
	dlg_add(d, CT_COMBO, F_ZFMT, 80, 48, 120, 24, "");
	dlg_items(d, F_ZFMT, (char **)zext, 5);
	dlg_select(d, F_ZFMT, 0);
	dlg_okcancel(d, 322, 12);
	g_free(b); g_free(ext); g_free(stem);
}
