// O que as janelas mostram: pastas lidas em threads, a arvore, as unidades e os favoritos.
#include <dirent.h>
#include <fnmatch.h>
#include "fm.h"

bool in_dir(GFile *f, GFile *dir) { return f && dir && (g_file_equal(f, dir) || g_file_has_prefix(f, dir)); }

// ---- unidades: a barra de discos

struct drive *drv; int ndrv;
static GVolumeMonitor *vm;
static bool trash_full;
static char *fav_path(void) { return g_build_filename(g_get_user_config_dir(), "gtk-3.0", "bookmarks", NULL); } // os mesmos do Nautilus
static char **favs(void) {
	char *p = fav_path(), *s = NULL, **v;
	g_file_get_contents(p, &s, NULL, NULL);
	v = g_strsplit(s ? s : "", "\n", -1);
	g_free(p); g_free(s);
	return v;
}
static GFile *fav_file(const char *line) { char *u = g_strndup(line, strcspn(line, " ")); GFile *f = g_file_new_for_uri(u); g_free(u); return f; }
bool fav_has(GFile *f) { for (int i = 0; i < ndrv; i++) if (drv[i].kind == D_FAV && g_file_equal(drv[i].root, f)) return true; return false; }
static void drives_load(void);
void fav_toggle(GFile *f) {
	char **v = favs(), *p = fav_path(), *d = g_path_get_dirname(p);
	GString *s = g_string_new(NULL);
	bool had = false;
	for (int i = 0; v[i]; i++) {
		if (!*v[i]) continue;
		GFile *k = fav_file(v[i]);
		if (g_file_equal(k, f)) had = true;
		else g_string_append_printf(s, "%s\n", v[i]);
		g_object_unref(k);
	}
	if (!had) { char *u = g_file_get_uri(f); g_string_append_printf(s, "%s\n", u); g_free(u); }
	GError *e = NULL;
	g_mkdir_with_parents(d, 0700);
	if (!g_file_set_contents(p, s->str, -1, &e)) { fm_error(_("Favorites", "Favoritos"), e->message); g_error_free(e); }
	g_string_free(s, TRUE);
	g_strfreev(v); g_free(p); g_free(d);
	drives_load();
}
static struct drive *drive_add(int kind, const char *name, const char *icon, GFile *root) {
	drv = realloc(drv, (ndrv + 1) * sizeof *drv);
	drv[ndrv] = (struct drive){ kind, strdup(name), icon, root };
	return &drv[ndrv++];
}
static const char *mount_icon(GMount *m, GFile *root) {
	char *s = g_file_get_uri_scheme(root);
	const char *r = "d-disk";
	GIcon *ic = g_mount_get_icon(m);
	char *n = ic ? g_icon_to_string(ic) : NULL;
	GDrive *d = g_mount_get_drive(m);
	if (s && (!strcmp(s, "mtp") || !strcmp(s, "gphoto2") || !strcmp(s, "afc"))) r = "d-phone";
	else if ((s && !strcmp(s, "cdda")) || (n && strstr(n, "optical"))) r = "d-cd";
	else if (!g_file_is_native(root)) r = "d-net";
	else if ((d && g_drive_is_removable(d)) || g_mount_can_eject(m)) r = "d-usb";
	g_free(s); g_free(n);
	if (ic) g_object_unref(ic);
	if (d) g_object_unref(d);
	return r;
}
static void drives_load(void) {
	for (int i = 0; i < ndrv; i++) { free(drv[i].name); if (drv[i].root) g_object_unref(drv[i].root); if (drv[i].mount) g_object_unref(drv[i].mount); if (drv[i].vol) g_object_unref(drv[i].vol); }
	ndrv = 0;
	drive_add(D_HOME, _("Home", "Pessoal"), "d-home", g_file_new_for_path(g_get_home_dir()));
	drive_add(D_ROOT, "/", "d-disk", g_file_new_for_path("/"));
	GList *l = g_volume_monitor_get_mounts(vm);
	for (GList *i = l; i; i = i->next) {
		GMount *m = i->data;
		if (g_mount_is_shadowed(m)) continue;
		char *n = g_mount_get_name(m);
		GFile *r = g_mount_get_root(m);
		drive_add(D_MOUNT, n, mount_icon(m, r), r)->mount = g_object_ref(m);
		g_free(n);
	}
	g_list_free_full(l, g_object_unref);
	l = g_volume_monitor_get_volumes(vm);
	for (GList *i = l; i; i = i->next) {
		GMount *m = g_volume_get_mount(i->data);
		if (m) { g_object_unref(m); continue; }
		char *n = g_volume_get_name(i->data);
		drive_add(D_VOLUME, n, "d-usb", NULL)->vol = g_object_ref(i->data);
		g_free(n);
	}
	g_list_free_full(l, g_object_unref);
	char **v = favs();
	for (int i = 0; v[i]; i++) if (*v[i]) {
		GFile *f = fav_file(v[i]);
		char *sp = strchr(v[i], ' '), *b = g_file_get_basename(f), *n = sp && sp[1] ? g_strdup(sp + 1) : g_filename_display_name(b ? b : "?");
		if (g_file_is_native(f) && !g_file_query_exists(f, NULL)) g_object_unref(f);
		else drive_add(D_FAV, n, "f-dir", f);
		g_free(b); g_free(n);
	}
	g_strfreev(v);
	const char *const *sch = g_vfs_get_supported_uri_schemes(g_vfs_get_default());
	if (g_strv_contains(sch, "recent")) drive_add(D_RECENT, _("Recent", "Recentes"), "d-recent", g_file_new_for_uri("recent:///"));
	if (g_strv_contains(sch, "network")) drive_add(D_NET, _("Network", "Rede"), "d-net", g_file_new_for_uri("network:///"));
	if (g_strv_contains(sch, "trash")) drive_add(D_TRASH, _("Trash", "Lixeira"), trash_full ? "d-full" : "d-trash", g_file_new_for_uri("trash:///"));
	if (win) ui_dirty(win);
}
static void trash_got(GObject *o, GAsyncResult *r, gpointer d) {
	GFileInfo *in = g_file_query_info_finish(G_FILE(o), r, NULL);
	if (!in) return;
	trash_full = g_file_info_get_attribute_uint32(in, "trash::item-count") > 0;
	g_object_unref(in);
	for (int i = 0; i < ndrv; i++) if (drv[i].kind == D_TRASH) drv[i].icon = trash_full ? "d-full" : "d-trash";
	ui_dirty(win);
}
static void trash_look(void) {
	GFile *f = g_file_new_for_uri("trash:///");
	g_file_query_info_async(f, "trash::item-count", 0, G_PRIORITY_LOW, NULL, trash_got, NULL);
	g_object_unref(f);
}
static void trash_ev(GFileMonitor *m, GFile *a, GFile *b, GFileMonitorEvent e, gpointer d) { trash_look(); }
static void gone(GVolumeMonitor *v, GMount *m, gpointer d) { // desmontado: quem estava la volta para a pasta pessoal
	GFile *r = g_mount_get_root(m), *home = g_file_new_for_path(g_get_home_dir());
	drives_load();
	for (int i = 0; i < md.n; i++) if (!fw(i)->search && in_dir(fw(i)->dir, r)) fm_goto(fw(i), home, NULL);
	g_object_unref(r); g_object_unref(home);
}
static void about(GVolumeMonitor *v, GMount *m, gpointer d) { // vai ejetar: solta a pasta, senao o disco fica ocupado
	GFile *r = g_mount_get_root(m);
	for (int i = 0; i < md.n; i++) if (in_dir(fw(i)->dir, r)) { if (fw(i)->can) g_cancellable_cancel(fw(i)->can); g_clear_object(&fw(i)->mon); }
	g_object_unref(r);
}
void drives_init(void) {
	static const char *const sig[] = { "mount-added", "mount-changed", "volume-added", "volume-removed", "volume-changed" };
	vm = g_volume_monitor_get();
	for (int i = 0; i < 5; i++) g_signal_connect_swapped(vm, sig[i], G_CALLBACK(drives_load), NULL);
	g_signal_connect(vm, "mount-removed", G_CALLBACK(gone), NULL);
	g_signal_connect(vm, "mount-pre-unmount", G_CALLBACK(about), NULL);
	char *p = fav_path();
	GFile *f = g_file_new_for_path(p), *t = g_file_new_for_uri("trash:///");
	GFileMonitor *m = g_file_monitor_file(f, 0, NULL, NULL);
	if (m) g_signal_connect_swapped(m, "changed", G_CALLBACK(drives_load), NULL);
	if ((m = g_file_monitor_directory(t, 0, NULL, NULL))) g_signal_connect(m, "changed", G_CALLBACK(trash_ev), NULL);
	g_free(p);
	g_object_unref(f); g_object_unref(t);
	drives_load();
	trash_look();
}
struct drive *drive_of(struct fwin *w) {
	for (int i = 0; i < ndrv && w->root && !w->search; i++) if (drv[i].root && g_file_equal(drv[i].root, w->root)) return &drv[i];
	return NULL;
}

// ---- a lista

void ent_free(struct ent *e) {
	if (e->f) g_object_unref(e->f);
	g_free(e->name); g_free(e->key); g_free(e->type); g_free(e->where);
	if (e->img) cairo_surface_destroy(e->img);
	g_free(e);
}
static char *nice_dir(GFile *f) { char *s = f ? path_str(f) : NULL, *r = g_strdup(s ? s : ""); free(s); return r; }
struct ent *ent_new(GFile *f, GFileInfo *in) {
	struct ent *e = g_new0(struct ent, 1);
	const char *to = g_file_has_uri_scheme(f, "trash") ? NULL : g_file_info_get_attribute_string(in, "standard::target-uri"), // o da lixeira aponta para o arquivo escondido
		*op = g_file_info_get_attribute_byte_string(in, "trash::orig-path");
	GFileType t = g_file_info_get_file_type(in);
	e->f = to ? g_file_new_for_uri(to) : g_object_ref(f);
	e->name = g_strdup(g_file_info_get_display_name(in));
	e->key = g_utf8_collate_key_for_filename(e->name, -1);
	e->type = g_strdup(g_file_info_get_attribute_string(in, "standard::fast-content-type"));
	e->size = g_file_info_get_size(in);
	e->mode = g_file_info_get_attribute_uint32(in, "unix::mode");
	e->mtime = g_file_info_get_attribute_uint64(in, "time::modified");
	e->mount = t == G_FILE_TYPE_SHORTCUT || t == G_FILE_TYPE_MOUNTABLE;
	e->dir = t == G_FILE_TYPE_DIRECTORY || e->mount;
	e->link = g_file_info_get_attribute_boolean(in, "standard::is-symlink");
	e->hidden = g_file_info_get_attribute_boolean(in, "standard::is-hidden") || g_file_info_get_attribute_boolean(in, "standard::is-backup");
	e->exec = !e->dir && (e->mode & 0111) && g_file_info_get_attribute_boolean(in, "access::can-execute");
	if (e->dir) e->size = 0;
	if (op) { GFile *o = g_file_new_for_path(op), *up = g_file_get_parent(o); e->where = nice_dir(up); if (up) g_object_unref(up); g_object_unref(o); }
	else if (to && !e->mount) { GFile *up = g_file_get_parent(e->f); e->where = nice_dir(up); if (up) g_object_unref(up); }
	return e;
}
static const char *ext_of(struct ent *e) { const char *d = strrchr(e->name, '.'); return d && d != e->name ? d + 1 : ""; }
static int by(const void *a, const void *b, void *d) {
	const struct ent *x = *(struct ent *const *)a, *y = *(struct ent *const *)b;
	struct fwin *w = d;
	int r = 0;
	if (x->up != y->up) return x->up ? -1 : 1;
	if (x->dir != y->dir) return x->dir ? -1 : 1;
	if (w->sort == SB_TYPE && !x->dir) r = strcasecmp(ext_of((void *)x), ext_of((void *)y));
	if (w->sort == SB_SIZE) r = x->size < y->size ? 1 : x->size > y->size ? -1 : 0; // os maiores primeiro, como no original
	if (w->sort == SB_DATE) r = x->mtime < y->mtime ? 1 : x->mtime > y->mtime ? -1 : 0;
	if (!r) r = strcmp(x->key, y->key);
	return w->desc ? -r : r;
}
void list_sort(struct fwin *w) {
	struct ent *c = w->cur >= 0 && w->cur < w->n ? w->e[w->cur] : NULL;
	if (w->n) qsort_r(w->e, w->n, sizeof *w->e, by, w);
	for (int i = 0; i < w->n; i++) if (w->e[i] == c) w->cur = w->anchor = i;
	w->colw = 0;
	ui_dirty(win);
}
void list_clear(struct fwin *w) {
	for (int i = 0; i < w->n; i++) ent_free(w->e[i]);
	free(w->e);
	w->e = NULL; w->n = 0; w->colw = 0;
}
void list_add(struct fwin *w, struct ent *e) {
	if (!(w->n & 255)) w->e = realloc(w->e, (w->n + 256) * sizeof *w->e);
	w->e[w->n++] = e;
	w->colw = 0;
}

struct req { int id; GFile *dir; GPtrArray *v; guint64 free, total; gint64 t0; };
static void req_free(void *p) { struct req *r = p; g_object_unref(r->dir); if (r->v) g_ptr_array_unref(r->v); g_free(r); }
static void read_dir(GTask *t, gpointer src, gpointer data, GCancellable *can) {
	struct req *r = data;
	GError *e = NULL;
	GFileEnumerator *en = g_file_enumerate_children(r->dir, ENT_ATTR, 0, can, &e);
	GFileInfo *in;
	GFile *k;
	r->v = g_ptr_array_new();
	while (en && g_file_enumerator_iterate(en, &in, &k, can, &e) && in) g_ptr_array_add(r->v, ent_new(k, in));
	if (en) g_object_unref(en);
	if (!e && (in = g_file_query_filesystem_info(r->dir, "filesystem::free,filesystem::size", can, NULL))) {
		r->free = g_file_info_get_attribute_uint64(in, "filesystem::free");
		r->total = g_file_info_get_attribute_uint64(in, "filesystem::size");
		g_object_unref(in);
	}
	if (e) g_task_return_error(t, e); else g_task_return_boolean(t, TRUE);
}
static bool fits(struct fwin *w, struct ent *e) {
	if (e->hidden && !show_hidden && !w->trash) return false;
	if (w->types != T_ALL) {
		int k = e->dir ? T_DIR : e->exec ? T_PROG : e->type && strcmp(e->type, "application/octet-stream") ? T_DOC : T_OTHER;
		if (!(w->types & k)) return false;
	}
	if (e->dir || !w->pat || !*w->pat || !strcmp(w->pat, "*")) return true;
	char **v = g_strsplit(w->pat, ";", -1);
	bool ok = false;
	for (int i = 0; v[i] && !ok; i++) ok = !fnmatch(g_strstrip(v[i]), e->name, FNM_CASEFOLD) || !strcmp(v[i], "*.*");
	g_strfreev(v);
	return ok;
}
static void got_list(GObject *src, GAsyncResult *res, gpointer p) {
	struct req *r = g_task_get_task_data(G_TASK(res));
	struct fwin *w = fm_id(r->id);
	GError *err = NULL;
	bool ok = g_task_propagate_boolean(G_TASK(res), &err), mine = w && w->can == g_task_get_cancellable(G_TASK(res)) && !g_error_matches(err, G_IO_ERROR, G_IO_ERROR_CANCELLED);
	if (!mine) { for (guint i = 0; r->v && i < r->v->len; i++) ent_free(r->v->pdata[i]); g_clear_error(&err); return; }
	w->loading = false;
	w->took = g_get_monotonic_time() - r->t0;
	g_clear_pointer(&w->err, g_free);
	if (g_error_matches(err, G_IO_ERROR, G_IO_ERROR_NOT_MOUNTED)) { g_error_free(err); w->err = g_strdup(_("Connecting...", "Conectando...")); fm_mount(w, NULL, w->dir); return; }
	if (err) { w->err = g_strdup(err->message); g_error_free(err); }
	// guarda a escolha e o cursor, que valem depois de reler
	GHashTable *sel = g_hash_table_new_full(g_file_hash, (GEqualFunc)g_file_equal, g_object_unref, NULL);
	GHashTable *img = g_hash_table_new(g_file_hash, (GEqualFunc)g_file_equal);
	GFile *cur = w->cur >= 0 && w->cur < w->n && w->e[w->cur]->f ? g_object_ref(w->e[w->cur]->f) : NULL;
	int was = w->cur, n0 = w->n;
	struct ent **old = w->e;
	for (int i = 0; i < n0; i++) { if (old[i]->sel) g_hash_table_add(sel, g_object_ref(old[i]->f)); if (old[i]->img) g_hash_table_insert(img, old[i]->f, old[i]); }
	w->e = NULL; w->n = 0; w->colw = 0;
	if (!w->trash && ok) { struct node *nd = w->tree ? tree_find(w, w->dir) : NULL; if (nd) tree_load(w, nd); }
	GFile *up = w->root && !g_file_equal(w->dir, w->root) ? g_file_get_parent(w->dir) : NULL;
	if (up) { struct ent *e = g_new0(struct ent, 1); e->f = up; e->up = e->dir = true; e->name = g_strdup("[..]"); e->key = g_strdup(""); list_add(w, e); }
	for (guint i = 0; i < r->v->len; i++) {
		struct ent *e = r->v->pdata[i], *o;
		if (!fits(w, e)) { ent_free(e); continue; }
		e->sel = g_hash_table_contains(sel, e->f);
		if ((o = g_hash_table_lookup(img, e->f)) && o->mtime == e->mtime && o->size == e->size) { e->img = cairo_surface_reference(o->img); e->img_tried = o->img_tried; }
		list_add(w, e);
	}
	for (int i = 0; i < n0; i++) ent_free(old[i]);
	free(old);
	w->cur = -1;
	list_sort(w);
	GFile *want = w->want ? g_file_new_for_uri(w->want) : NULL;
	bool found = false;
	for (int i = 0; i < w->n && !found; i++) if (want ? g_file_equal(w->e[i]->f, want) && !w->e[i]->up : cur && g_file_equal(w->e[i]->f, cur)) { w->cur = w->anchor = i; found = true; }
	if (want) { if (found) { for (int i = 0; i < w->n; i++) w->e[i]->sel = i == w->cur; view_show(w, w->cur); } g_object_unref(want); }
	if (!found) w->cur = w->anchor = was < 0 ? 0 : was >= w->n ? w->n - 1 : was;
	g_clear_pointer(&w->want, g_free);
	g_hash_table_destroy(sel); g_hash_table_destroy(img);
	if (cur) g_object_unref(cur);
	w->dfree = r->free; w->dtotal = r->total;
	view_clamp(w);
	ui_dirty(win);
}
void list_load(struct fwin *w) {
	if (w->can) { g_cancellable_cancel(w->can); g_object_unref(w->can); }
	w->can = g_cancellable_new();
	w->loading = true;
	struct req *r = g_new0(struct req, 1);
	*r = (struct req){ .id = w->id, .dir = g_object_ref(w->dir), .t0 = g_get_monotonic_time() };
	GTask *t = g_task_new(NULL, w->can, got_list, NULL);
	g_task_set_task_data(t, r, req_free);
	g_task_run_in_thread(t, read_dir);
	g_object_unref(t);
}

// ---- a arvore

bool show_more = true;
void tree_free(struct node *n) {
	if (!n) return;
	for (int i = 0; i < n->n; i++) tree_free(n->kid[i]);
	free(n->kid);
	g_object_unref(n->f);
	g_free(n->name); g_free(n->key);
	g_free(n);
}
static struct node *node_new(struct node *up, GFile *f, const char *name) {
	struct node *n = g_new0(struct node, 1);
	n->f = g_object_ref(f);
	n->up = up;
	n->name = g_strdup(name);
	n->key = g_utf8_collate_key_for_filename(name, -1);
	n->hidden = *name == '.';
	return n;
}
static int node_by(const void *a, const void *b) { return strcmp((*(struct node *const *)a)->key, (*(struct node *const *)b)->key); }
static void node_put(struct node *up, struct node *k) {
	up->kid = realloc(up->kid, (up->n + 1) * sizeof *up->kid);
	up->kid[up->n++] = k;
}
struct node *tree_find(struct fwin *w, GFile *f) {
	struct node *n = w->tree;
	while (n && !g_file_equal(n->f, f)) {
		struct node *k = NULL;
		for (int i = 0; i < n->n && !k; i++) if (in_dir(f, n->kid[i]->f)) k = n->kid[i];
		n = k;
	}
	return n;
}
static void flat(struct fwin *w, struct node *n, int depth) {
	n->depth = depth;
	w->row = realloc(w->row, (w->nrow + 1) * sizeof *w->row);
	w->row[w->nrow++] = n;
	struct node *last = NULL;
	if (n->open) for (int i = 0; i < n->n; i++) {
		struct node *k = n->kid[i];
		if (k->hidden && !show_hidden && !in_dir(w->dir, k->f)) continue;
		k->last = false;
		last = k;
		flat(w, k, depth + 1);
	}
	if (last) last->last = true;
}
void tree_flat(struct fwin *w) {
	free(w->row);
	w->row = NULL; w->nrow = 0;
	if (w->tree) flat(w, w->tree, 0);
	view_clamp(w);
	if (win) ui_dirty(win);
}
static bool has_sub(const char *path) { // tem alguma pasta (visivel) dentro? sem ler mais que o necessario
	DIR *d = opendir(path);
	struct dirent *e;
	bool r = false;
	for (int i = 0; d && !r && i < 3000 && (e = readdir(d)); i++) r = e->d_type == DT_DIR && (e->d_name[0] != '.' || (show_hidden && strcmp(e->d_name, ".") && strcmp(e->d_name, "..")));
	if (d) closedir(d);
	return r;
}
static void read_subs(GTask *t, gpointer src, gpointer data, GCancellable *can) {
	struct req *r = data;
	GFileEnumerator *en = g_file_enumerate_children(r->dir, ENT_ATTR, 0, NULL, NULL);
	GFileInfo *in;
	GFile *k;
	r->v = g_ptr_array_new_with_free_func((GDestroyNotify)ent_free);
	while (en && g_file_enumerator_iterate(en, &in, &k, NULL, NULL) && in) if (g_file_info_get_file_type(in) == G_FILE_TYPE_DIRECTORY) {
		struct ent *e = ent_new(k, in);
		char *p = g_file_is_native(k) ? g_file_get_path(k) : NULL;
		e->exec = p && has_sub(p); // reaproveitado: "tem subpastas"
		g_free(p);
		g_ptr_array_add(r->v, e);
	}
	if (en) g_object_unref(en);
	g_task_return_boolean(t, TRUE);
}
static int budget; // quantas pastas ainda abrir num "expandir tudo"
static void tree_sync(struct fwin *w, struct node *n, GPtrArray *v) { // os filhos de n passam a ser as pastas de v
	struct node **old = n->kid;
	int n0 = n->n;
	n->kid = NULL; n->n = 0; n->loaded = true;
	for (guint i = 0; i < v->len; i++) {
		struct ent *e = v->pdata[i];
		if (!e->dir) continue;
		struct node *k = NULL;
		for (int j = 0; j < n0 && !k; j++) if (old[j] && g_file_equal(old[j]->f, e->f)) { k = old[j]; old[j] = NULL; }
		if (!k) k = node_new(n, e->f, e->name);
		k->more = e->exec;
		k->hidden = e->hidden; k->link = e->link;
		node_put(n, k);
	}
	for (int j = 0; j < n0; j++) if (old[j]) { if (in_dir(w->dir, old[j]->f)) node_put(n, old[j]); else tree_free(old[j]); }
	free(old);
	if (n->n) qsort(n->kid, n->n, sizeof *n->kid, node_by);
	n->more = false;
	for (int i = 0; i < n->n; i++) n->more |= !n->kid[i]->hidden || show_hidden;
	if (n->deep) for (int i = 0; i < n->n; i++) if (!n->kid[i]->link && (!n->kid[i]->hidden || show_hidden) && n->kid[i]->more && budget-- > 0) { n->kid[i]->open = true; n->kid[i]->deep = n->deep - 1; tree_load(w, n->kid[i]); }
	n->deep = 0;
	tree_flat(w);
}
static void got_subs(GObject *src, GAsyncResult *res, gpointer p) {
	struct req *r = g_task_get_task_data(G_TASK(res));
	struct fwin *w = fm_id(r->id);
	struct node *n = w && w->tree ? tree_find(w, r->dir) : NULL;
	if (!n) return;
	n->loading = false;
	tree_sync(w, n, r->v);
}
void tree_load(struct fwin *w, struct node *n) {
	if (n->loading) return;
	n->loading = true;
	struct req *r = g_new0(struct req, 1);
	*r = (struct req){ .id = w->id, .dir = g_object_ref(n->f) };
	GTask *t = g_task_new(NULL, NULL, got_subs, NULL);
	g_task_set_task_data(t, r, req_free);
	g_task_run_in_thread(t, read_subs);
	g_object_unref(t);
}
void tree_open(struct fwin *w, struct node *n, int deep) {
	n->open = true;
	n->deep = deep;
	budget = 3000; // expandir "/" inteiro nao pode travar a maquina
	if (!n->loaded || deep) tree_load(w, n);
	tree_flat(w);
}
void tree_to(struct fwin *w) {
	if (w->tree && !g_file_equal(w->tree->f, w->root)) { tree_free(w->tree); w->tree = NULL; w->ttop = 0; }
	if (!w->tree) {
		struct drive *d = drive_of(w);
		char *b = g_file_get_basename(w->root);
		w->tree = node_new(NULL, w->root, d ? d->name : b ? b : "/");
		w->tree->hidden = false;
		w->tree->open = true;
		g_free(b);
	}
	GSList *way = NULL;
	for (GFile *f = g_object_ref(w->dir); f; ) { // da pasta ate a raiz
		way = g_slist_prepend(way, f);
		if (g_file_equal(f, w->root)) break;
		f = g_file_get_parent(f);
	}
	struct node *n = w->tree;
	for (GSList *l = way ? way->next : NULL; l; l = l->next) {
		struct node *k = NULL;
		n->open = true;
		for (int i = 0; i < n->n && !k; i++) if (g_file_equal(n->kid[i]->f, l->data)) k = n->kid[i];
		if (!k) {
			char *b = g_file_get_basename(l->data), *s = g_filename_display_name(b);
			k = node_new(n, l->data, s);
			node_put(n, k);
			qsort(n->kid, n->n, sizeof *n->kid, node_by);
			g_free(b); g_free(s);
		}
		if (!n->loaded) tree_load(w, n);
		n = k;
	}
	if (!n->loaded && n == w->tree) tree_load(w, n);
	g_slist_free_full(way, g_object_unref);
	tree_flat(w);
	view_tree_show(w);
}
