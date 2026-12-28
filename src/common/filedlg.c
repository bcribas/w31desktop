#include <dirent.h>
#include <fnmatch.h>
#include <gio/gio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "filedlg.h"

enum { F_NAME = 10, F_FILES, F_DIRS, F_TYPE, F_PLACES, F_PATH };
enum { M_OPEN, M_DIR, M_SAVE };
struct fd { int mode; char *dir, *mask; void (*cb)(const char *, void *); void *data; char *places[40]; int np; };

static int by_coll(const void *a, const void *b) { return strcoll(*(char *const *)a, *(char *const *)b); }
static bool match(const char *mask, const char *n) { // "*.png;*.jpg"
	char *m = strdup(mask), *sv;
	bool ok = false;
	for (char *t = strtok_r(m, ";", &sv); t && !ok; t = strtok_r(NULL, ";", &sv)) ok = !fnmatch(t, n, FNM_CASEFOLD);
	free(m);
	return ok;
}
static void fill(struct dlg *d) {
	struct fd *f = d->data;
	char **fs = NULL, **ds = NULL;
	int nf = 0, nd = 0;
	DIR *h = opendir(f->dir);
	struct dirent *e;
	const char *mask = f->mask && dlg_get(d, F_TYPE)->sel == 0 ? f->mask : "*";
	if (strcmp(f->dir, "/")) { ds = malloc(sizeof *ds); ds[nd++] = strdup(".."); }
	while (h && (e = readdir(h))) {
		if (*e->d_name == '.') continue;
		char *p = fmt("%s/%s", f->dir, e->d_name);
		struct stat s;
		bool ok = stat(p, &s) == 0, dir = ok && S_ISDIR(s.st_mode);
		free(p);
		if (dir) { ds = realloc(ds, (nd + 1) * sizeof *ds); ds[nd++] = strdup(e->d_name); }
		else if (ok && match(mask, e->d_name)) { fs = realloc(fs, (nf + 1) * sizeof *fs); fs[nf++] = strdup(e->d_name); }
	}
	if (h) closedir(h);
	if (nf) qsort(fs, nf, sizeof *fs, by_coll);
	int up = strcmp(f->dir, "/") != 0;
	if (nd > up) qsort(ds + up, nd - up, sizeof *ds, by_coll);
	dlg_items(d, F_FILES, fs, nf);
	dlg_items(d, F_DIRS, ds, nd);
	setstr(&dlg_get(d, F_PATH)->text, f->dir);
	while (nf) free(fs[--nf]);
	while (nd) free(ds[--nd]);
	free(fs); free(ds);
}
static void go(struct dlg *d, const char *to) {
	struct fd *f = d->data;
	char *p = *to == '/' ? strdup(to) : fmt("%s/%s", f->dir, to), *r = realpath(p, NULL);
	free(p);
	if (!r) return;
	free(f->dir);
	f->dir = r;
	fill(d);
}
static struct dlg *asking;
static void finish(struct dlg *d, const char *path) {
	struct fd *f = d->data, k = *f;
	char *p = path ? strdup(path) : NULL;
	d->data = NULL;
	for (int i = 0; i < f->np; i++) free(f->places[i]);
	free(f);
	dlg_close(d);
	if (p) k.cb(p, k.data);
	free(p); free(k.dir); free(k.mask);
}
static char *over; // arquivo que ja existe, a espera da confirmacao
static void overwrite(void *x) { if (asking) finish(asking, over); }
static void cb(struct dlg *d, int id) {
	struct fd *f = d->data;
	struct ctl *n = dlg_get(d, F_NAME), *fl = dlg_get(d, F_FILES), *dl = dlg_get(d, F_DIRS);
	if (id == F_FILES && fl->sel >= 0 && f->mode != M_DIR) dlg_settext(d, F_NAME, fl->items[fl->sel]);
	else if (id == (F_DIRS | ID_DBL) && dl->sel >= 0) { char *t = strdup(dl->items[dl->sel]); go(d, t); free(t); }
	else if (id == F_TYPE) fill(d);
	else if (id == F_PLACES) go(d, f->places[dlg_get(d, F_PLACES)->sel]);
	else if (id == ID_CANCEL) finish(d, NULL);
	else if (id == ID_OK || id == (F_FILES | ID_DBL)) {
		if (id == ID_OK && d->focus >= 0 && &d->c[d->focus] == dl && dl->sel >= 0) { cb(d, F_DIRS | ID_DBL); return; }
		char *t = *n->text == '~' ? fmt("%s%s", getenv("HOME") ?: "", n->text + 1) : *n->text == '/' ? strdup(n->text) : *n->text ? fmt("%s/%s", strcmp(f->dir, "/") ? f->dir : "", n->text) : strdup(f->dir);
		struct stat s;
		bool ok = stat(t, &s) == 0, dir = ok && S_ISDIR(s.st_mode);
		if (f->mode == M_DIR && dir) finish(d, t);
		else if (dir) { go(d, t); dlg_settext(d, F_NAME, ""); }
		else if (f->mode == M_SAVE && !ok && *n->text) finish(d, t);
		else if (f->mode == M_SAVE && ok) { asking = d; setstr(&over, t); ui_ask(d->w, d->w ? _("Save As", "Salvar Como") : "", _("The file already exists. Replace it?", "O arquivo já existe. Substituir?"), overwrite, NULL); }
		else if (f->mode == M_OPEN && ok) finish(d, t);
		else ui_message(d->w, _("Browse", "Procurar"), _("File not found.", "Arquivo não encontrado."));
		free(t);
	}
}
static void place(struct fd *f, char **names, const char *name, const char *path) {
	if (f->np >= 40 || !path) return;
	names[f->np] = strdup(name);
	f->places[f->np++] = strdup(path);
}
static void open_dlg(struct uiwin *parent, const char *title, const char *start, const char *tname, const char *mask, int mode, void (*done)(const char *, void *), void *data) {
	struct fd *f = calloc(1, sizeof *f);
	*f = (struct fd){ .mode = mode, .cb = done, .data = data, .mask = mask ? strdup(mask) : NULL };
	char *name = NULL, *names[40], *s = start ? realpath(start, NULL) : NULL;
	struct stat st;
	if (!s && start && *start == '/' && strrchr(start, '/') != start) { char *up = strndup(start, strrchr(start, '/') - start); s = realpath(up, NULL); name = strdup(strrchr(start, '/') + 1); free(up); }
	if (s && !name && stat(s, &st) == 0 && !S_ISDIR(st.st_mode)) { char *sl = strrchr(s, '/'); name = strdup(sl + 1); sl[sl == s] = 0; }
	f->dir = s ? s : strdup(getenv("HOME") ?: "/");
	struct dlg *d = dlg_open(parent, title, 500, 292, cb, f);
	dlg_add(d, CT_LABEL, -1, 14, 10, 180, 16, mode == M_DIR ? _("&Directory:", "&Pasta:") : _("File &Name:", "&Nome do Arquivo:"));
	dlg_add(d, CT_EDIT, F_NAME, 14, 28, 182, 22, name ? name : "");
	dlg_add(d, CT_LIST, F_FILES, 14, 56, 182, 10 * 16 + 2, "")->dis = mode == M_DIR;
	dlg_add(d, CT_LABEL, -1, 14, 226, 182, 16, _("List Files of &Type:", "&Tipo de Arquivo:"));
	dlg_add(d, CT_COMBO, F_TYPE, 14, 246, 182, 22, "");
	char *ty[] = { (char *)(mask ? tname : _("All Files (*)", "Todos os Arquivos (*)")), _("All Files (*)", "Todos os Arquivos (*)") };
	dlg_items(d, F_TYPE, ty, mask ? 2 : 1);
	dlg_select(d, F_TYPE, 0);
	dlg_add(d, CT_LABEL, -1, 212, 10, 180, 16, mode == M_DIR ? _("Director&ies:", "Past&as:") : _("&Directories:", "&Pastas:"));
	dlg_add(d, CT_LABEL, F_PATH, 212, 30, 184, 18, "");
	dlg_add(d, CT_LIST, F_DIRS, 212, 56, 182, 10 * 16 + 2, "");
	dlg_add(d, CT_LABEL, -1, 212, 226, 182, 16, _("P&laces:", "&Locais:"));
	dlg_add(d, CT_COMBO, F_PLACES, 212, 246, 182, 22, "");
	place(f, names, _("Home", "Pasta Pessoal"), getenv("HOME"));
	for (int i = 0; i < G_USER_N_DIRECTORIES; i++) {
		const char *p = g_get_user_special_dir(i);
		if (p && strcmp(p, getenv("HOME") ?: "") && i != G_USER_DIRECTORY_PUBLIC_SHARE && i != G_USER_DIRECTORY_TEMPLATES) place(f, names, strrchr(p, '/') + 1, p);
	}
	place(f, names, _("Computer", "Computador"), "/");
	GVolumeMonitor *vm = g_volume_monitor_get();
	GList *ms = g_volume_monitor_get_mounts(vm);
	for (GList *l = ms; l; l = l->next) {
		GFile *r = g_mount_get_root(l->data);
		char *p = g_file_get_path(r), *n = g_mount_get_name(l->data);
		place(f, names, n, p);
		g_free(p); g_free(n);
		g_object_unref(r);
	}
	g_list_free_full(ms, g_object_unref);
	g_object_unref(vm);
	dlg_items(d, F_PLACES, names, f->np);
	for (int i = 0; i < f->np; i++) { if (!strcmp(f->places[i], f->dir)) dlg_select(d, F_PLACES, i); free(names[i]); }
	dlg_okcancel(d, 408, 14);
	free(name);
	fill(d);
}
void file_open(struct uiwin *p, const char *title, const char *start, const char *tn, const char *mask, void (*done)(const char *, void *), void *d) { open_dlg(p, title, start, tn, mask, M_OPEN, done, d); }
void dir_open(struct uiwin *p, const char *title, const char *start, void (*done)(const char *, void *), void *d) { open_dlg(p, title, start, NULL, NULL, M_DIR, done, d); }
void file_save(struct uiwin *p, const char *title, const char *start, void (*done)(const char *, void *), void *d) { open_dlg(p, title, start, NULL, NULL, M_SAVE, done, d); }
