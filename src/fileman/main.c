// Gerenciador de Arquivos: janelas, menus, teclado, mouse.
#include <ctype.h>
#include <signal.h>
#include <unistd.h>
#include "fm.h"
#include "cursor-shape-v1-client-protocol.h"

struct uiwin *win;
struct mdi md = { .minw = 220, .minh = 130 };
bool show_hidden, conf_trash, conf_delete = true, conf_mouse = true, conf_replace = true;
static bool save_exit = true, visiting; // visiting: aberto por outro programa numa pasta; nao guarda as janelas
static double mx, my;

// ---- utilidades

char *size_str(guint64 n) {
	static const char *const u[] = { "bytes", "KB", "MB", "GB", "TB", "PB" };
	double v = n;
	int i = 0;
	while (v >= 1000 && i < 5) { v /= 1000; i++; }
	char *s = i == 0 ? fmt("%d %s", (int)n, u[0]) : fmt(v < 10 ? "%.1f %s" : "%.0f %s", v, u[i]), *p;
	if (lang_pt && (p = strchr(s, '.'))) *p = ',';
	return s;
}
char *path_str(GFile *f) {
	char *p = g_file_is_native(f) ? g_file_get_path(f) : NULL, *n = p ? g_filename_display_name(p) : g_file_get_parse_name(f), *r;
	const char *h = g_get_home_dir();
	size_t l = strlen(h);
	if (!strncmp(n, h, l) && (!n[l] || n[l] == '/')) r = fmt("~%s", n + l);
	else r = strdup(n);
	g_free(p); g_free(n);
	return r;
}
bool mime_is(const char *t, const char *up) { return t && g_content_type_is_a(t, up); }
void fm_error(const char *title, const char *text) { ui_alert(win, title, text); }

// ---- janelas

struct fwin *fm_id(int id) { for (int i = 0; i < md.n; i++) if (fw(i)->id == id) return fw(i); return NULL; }
struct fwin *fm_top(void) { return (struct fwin *)mdi_active(&md); }
int fm_nsel(struct fwin *w) { int n = 0; for (int i = 0; i < w->n; i++) n += w->e[i]->sel; return n; }
GList *fm_selected(struct fwin *w) {
	GList *l = NULL;
	for (int i = w->n - 1; i >= 0; i--) if (w->e[i]->sel && !w->e[i]->up) l = g_list_prepend(l, g_object_ref(w->e[i]->f));
	return l;
}
struct ent *fm_one(struct fwin *w) {
	struct ent *r = NULL;
	for (int i = 0; i < w->n; i++) if (w->e[i]->sel) { if (r) return NULL; r = w->e[i]; }
	return r;
}
void fm_title(struct fwin *w) {
	char *p = path_str(w->dir), *t;
	if (w->search) return;
	struct drive *d = drive_of(w);
	if (d && d->kind >= D_RECENT && g_file_equal(d->root, w->dir)) t = strdup(d->name);
	else if (!g_file_is_native(w->dir)) t = d ? fmt("%s: %s", d->name, p) : strdup(p);
	else t = fmt("%s%s%s", p, p[0] && p[strlen(p) - 1] == '/' ? "" : "/", w->pat ? w->pat : "*.*");
	setstr(&w->name, t);
	free(t); free(p);
	ui_dirty(win);
}
static gboolean again(gpointer p) {
	struct fwin *w = fm_id(GPOINTER_TO_INT(p));
	if (w) { w->again = 0; list_load(w); }
	return G_SOURCE_REMOVE;
}
void fm_reload(struct fwin *w) {
	if (w->search || w->again) return;
	int ms = 200 + (int)(w->took / 1000 * 3); // pasta enorme sendo mexida: reler com calma
	w->again = g_timeout_add(ms > 5000 ? 5000 : ms, again, GINT_TO_POINTER(w->id));
}
void fm_changed(GFile *dir) {
	for (int i = 0; i < md.n; i++) {
		struct fwin *w = fw(i);
		if (w->search) { // tira os que sumiram
			int k = 0;
			for (int j = 0; j < w->n; j++) { if (g_file_has_parent(w->e[j]->f, dir) && !g_file_query_exists(w->e[j]->f, NULL)) ent_free(w->e[j]); else w->e[k++] = w->e[j]; }
			if (k != w->n) { struct ent **v = w->e; w->e = NULL; w->n = 0; for (int j = 0; j < k; j++) list_add(w, v[j]); free(v); if (w->cur >= w->n) w->cur = w->n - 1; view_clamp(w); ui_dirty(win); }
			continue;
		}
		if (g_file_equal(w->dir, dir) || (w->trash && g_file_has_uri_scheme(dir, "trash"))) fm_reload(w);
		else { struct node *n = w->tree ? tree_find(w, dir) : NULL; if (n && n->loaded) tree_load(w, n); }
	}
}
static void monitored(GFileMonitor *m, GFile *a, GFile *b, GFileMonitorEvent e, gpointer p) {
	struct fwin *w = fm_id(GPOINTER_TO_INT(p));
	if (!w || e == G_FILE_MONITOR_EVENT_CHANGED) return; // conteudo mudando: o fim (CHANGES_DONE) basta
	if ((e == G_FILE_MONITOR_EVENT_DELETED || e == G_FILE_MONITOR_EVENT_UNMOUNTED) && g_file_equal(a, w->dir)) { // a propria pasta sumiu: sobe ate uma que exista
		GFile *up = g_object_ref(w->dir);
		while (up && !g_file_query_exists(up, NULL)) { GFile *u = g_file_get_parent(up); g_object_unref(up); up = u; }
		if (up) { fm_goto(w, up, NULL); g_object_unref(up); }
		return;
	}
	fm_reload(w);
}
static GFile *root_for(GFile *dir) { // a unidade que contem a pasta: a mais especifica
	GFile *best = NULL;
	size_t bl = 0;
	for (int i = 0; i < ndrv; i++) if (drv[i].root && drv[i].kind != D_FAV && in_dir(dir, drv[i].root)) {
		char *u = g_file_get_uri(drv[i].root);
		if (strlen(u) > bl) { bl = strlen(u); best = drv[i].root; }
		g_free(u);
	}
	return g_object_ref(best ? best : dir);
}
static void set_dir(struct fwin *w, GFile *dir, const char *select) {
	GFile *old = w->dir;
	w->dir = g_object_ref(dir);
	if (old) g_object_unref(old);
	if (!w->root || !in_dir(dir, w->root)) { if (w->root) g_object_unref(w->root); w->root = root_for(dir); }
	w->trash = g_file_has_uri_scheme(dir, "trash") || g_file_has_uri_scheme(dir, "recent") || g_file_has_uri_scheme(dir, "network");
	list_clear(w);
	thumb_forget();
	w->cur = w->anchor = -1; w->top = 0;
	g_free(w->want);
	w->want = g_strdup(select);
	g_clear_pointer(&w->err, g_free);
	g_clear_object(&w->mon);
	w->mon = g_file_monitor_directory(dir, G_FILE_MONITOR_WATCH_MOVES, NULL, NULL);
	if (w->mon) g_signal_connect(w->mon, "changed", G_CALLBACK(monitored), GINT_TO_POINTER(w->id));
	if (w->trash) { tree_free(w->tree); w->tree = NULL; tree_flat(w); } else tree_to(w);
	list_load(w);
	fm_title(w);
}
void fm_goto(struct fwin *w, GFile *dir, const char *select) {
	if (w->search) { fm_open(dir, select); return; }
	if (w->dir && g_file_equal(w->dir, dir)) { g_free(w->want); w->want = g_strdup(select); list_load(w); tree_to(w); return; }
	static gint64 last;
	gint64 now = g_get_monotonic_time();
	bool walking = w->focus == 0 && now - last < 700000; // andando pela arvore com as setas: so a ultima parada entra no historico
	last = now;
	if (!w->hist) w->hist = g_ptr_array_new_with_free_func(g_object_unref);
	if (w->hist->len > (guint)w->at + 1) g_ptr_array_remove_range(w->hist, w->at + 1, w->hist->len - w->at - 1);
	if (walking && w->hist->len > 1) g_ptr_array_remove_index(w->hist, w->hist->len - 1);
	g_ptr_array_add(w->hist, g_object_ref(dir));
	w->at = w->hist->len - 1;
	set_dir(w, dir, select);
}
static struct fwin *win_new(void) {
	static int ids;
	struct fwin *w = calloc(1, sizeof *w), *t = fm_top();
	w->id = ++ids;
	w->types = T_ALL;
	w->focus = 1;
	w->split = 220;
	w->view = t ? t->view : V_NAME; w->sort = t ? t->sort : SB_NAME; w->desc = t && t->desc; w->panes = t ? t->panes : P_BOTH;
	double H = mdi_height(&md);
	int k = md.n % 6;
	w->w = floor(win->w * .82); w->h = floor(H * .8);
	w->x = k * 24 + 8; w->y = k * 24 + 8;
	w->st = mdi_maximized(&md) ? MDI_MAX : MDI_NORMAL;
	setstr(&w->name, "");
	mdi_add(&md, &w->m);
	mdi_raise(&md, &w->m);
	return w;
}
struct fwin *fm_open(GFile *dir, const char *select) {
	struct fwin *w = win_new();
	fm_goto(w, dir, select);
	mdi_clamp(&md, &w->m);
	return w;
}
static void win_close(struct fwin *w) {
	if (md.n == 1) { act(A_EXIT); return; }
	bool max = w->st == MDI_MAX;
	mdi_remove(&md, &w->m);
	if (max && mdi_active(&md)) mdi_active(&md)->st = MDI_MAX;
	if (w->can) { g_cancellable_cancel(w->can); g_object_unref(w->can); }
	if (w->mon) g_object_unref(w->mon);
	if (w->again) g_source_remove(w->again);
	list_clear(w);
	tree_free(w->tree);
	free(w->row);
	if (w->hist) g_ptr_array_unref(w->hist);
	if (w->root) g_object_unref(w->root);
	g_object_unref(w->dir);
	g_free(w->want); g_free(w->err); free(w->pat); free(w->name);
	free(w);
	mdi_arrange_icons(&md);
	ui_dirty(win);
}

// ---- montar

struct mnt { int id; GFile *f; };
static void mounted(GObject *o, GAsyncResult *r, gpointer p) {
	struct mnt *m = p;
	GError *e = NULL;
	struct fwin *w = fm_id(m->id);
	GFile *go = m->f ? g_object_ref(m->f) : NULL;
	bool ok;
	if (G_IS_VOLUME(o)) {
		ok = g_volume_mount_finish(G_VOLUME(o), r, &e);
		GMount *mt = g_volume_get_mount(G_VOLUME(o));
		if (mt) { go = g_mount_get_default_location(mt); g_object_unref(mt); ok = true; }
	} else ok = g_file_mount_enclosing_volume_finish(G_FILE(o), r, &e);
	if (g_error_matches(e, G_IO_ERROR, G_IO_ERROR_ALREADY_MOUNTED)) ok = true;
	if (ok && go) { if (w) { if (w->dir && g_file_equal(w->dir, go)) { g_clear_pointer(&w->err, g_free); g_clear_object(&w->root); set_dir(w, go, NULL); } else fm_goto(w, go, NULL); } else fm_open(go, NULL); }
	else if (!ok) {
		if (w) { g_free(w->err); w->err = g_strdup(e->message); ui_dirty(win); }
		if (!g_error_matches(e, G_IO_ERROR, G_IO_ERROR_FAILED_HANDLED)) fm_error(_("Connect", "Conectar"), e->message);
	}
	g_clear_error(&e);
	if (go) g_object_unref(go);
	if (m->f) g_object_unref(m->f);
	g_free(m);
}
void fm_mount(struct fwin *w, GVolume *v, GFile *f) {
	struct mnt *m = g_new0(struct mnt, 1);
	GMountOperation *op = mount_op();
	m->id = w ? w->id : 0;
	m->f = f ? g_object_ref(f) : NULL;
	if (v) g_volume_mount(v, 0, op, NULL, mounted, m);
	else g_file_mount_enclosing_volume(f, 0, op, NULL, mounted, m);
	g_object_unref(op);
}
static void ejected(GObject *o, GAsyncResult *r, gpointer how) {
	GError *e = NULL;
	char *n = g_mount_get_name(G_MOUNT(o));
	bool ok = how ? g_mount_eject_with_operation_finish(G_MOUNT(o), r, &e) : g_mount_unmount_with_operation_finish(G_MOUNT(o), r, &e);
	if (ok) { char *t = fmt(_("%s can be removed now.", "%s já pode ser retirado."), n); fm_error(_("Eject", "Ejetar"), t); free(t); }
	else { if (!g_error_matches(e, G_IO_ERROR, G_IO_ERROR_FAILED_HANDLED)) fm_error(_("Eject", "Ejetar"), e->message); g_error_free(e); }
	g_free(n);
}
static void eject(GMount *m) {
	GMountOperation *op = mount_op();
	if (g_mount_can_eject(m)) g_mount_eject_with_operation(m, 0, op, NULL, ejected, GINT_TO_POINTER(1));
	else g_mount_unmount_with_operation(m, 0, op, NULL, ejected, NULL);
	g_object_unref(op);
}
static void drive_go(struct fwin *w, int i) {
	struct drive *d = &drv[i];
	if (d->kind == D_VOLUME) { fm_mount(w, d->vol, NULL); return; }
	GFile *f = g_object_ref(d->root);
	if (w->root) g_object_unref(w->root);
	w->root = g_object_ref(f); // um favorito vira a raiz da arvore, como um SUBST
	tree_free(w->tree); w->tree = NULL;
	w->focus = 1;
	if (g_file_equal(w->dir, f)) { tree_to(w); fm_title(w); list_load(w); } else fm_goto(w, f, NULL);
	g_object_unref(f);
}

// ---- area de transferencia

static void clip_put(struct fwin *w, bool cut) {
	GList *l = fm_selected(w);
	if (!l) return;
	GString *g = g_string_new(cut ? "cut" : "copy"), *u = g_string_new(NULL), *t = g_string_new(NULL);
	if (cutset) g_hash_table_destroy(cutset);
	cutset = cut ? g_hash_table_new_full(g_file_hash, (GEqualFunc)g_file_equal, g_object_unref, NULL) : NULL;
	for (GList *i = l; i; i = i->next) {
		char *s = g_file_get_uri(i->data), *p = g_file_get_parse_name(i->data);
		g_string_append_printf(g, "\n%s", s);
		g_string_append_printf(u, "%s\r\n", s);
		g_string_append_printf(t, "%s%s", t->len ? "\n" : "", p);
		if (cut) g_hash_table_add(cutset, g_object_ref(i->data));
		g_free(s); g_free(p);
	}
	ui_copy((struct clip[]){ { "x-special/gnome-copied-files", g->str }, { "text/uri-list", u->str }, { "text/plain;charset=utf-8", t->str }, { "text/plain", t->str }, { "UTF8_STRING", t->str } }, 5);
	g_string_free(g, TRUE); g_string_free(u, TRUE); g_string_free(t, TRUE);
	g_list_free_full(l, g_object_unref);
	ui_dirty(win);
}
static GList *uris(const char *s) {
	GList *l = NULL;
	char **v = g_strsplit(s, "\n", -1);
	for (int i = 0; v[i]; i++) { g_strstrip(v[i]); if (*v[i] && *v[i] != '#' && strstr(v[i], ":/")) l = g_list_append(l, g_file_new_for_uri(v[i])); }
	g_strfreev(v);
	return l;
}
static GFile *paste_to;
static void pasted(const char *s, void *d) {
	GFile *to = paste_to;
	paste_to = NULL;
	if (s && to) {
		bool cut = g_str_has_prefix(s, "cut\n");
		GList *l = uris(s);
		if (l) op_run(cut ? OP_MOVE : OP_COPY, l, to);
		if (cut && cutset) { g_hash_table_destroy(cutset); cutset = NULL; ui_copy((struct clip[]){ { "text/plain", "" } }, 1); } // ja foi movido: colar de novo nao faz sentido
	}
	if (to) g_object_unref(to);
}
static void paste(GFile *dir) {
	if (paste_to) g_object_unref(paste_to);
	paste_to = g_object_ref(dir);
	if (ui_clip_has("x-special/gnome-copied-files")) ui_paste_as("x-special/gnome-copied-files", pasted, NULL);
	else if (ui_clip_has("text/uri-list")) ui_paste_as("text/uri-list", pasted, NULL);
}
static bool can_paste(void) { return ui_clip_has("x-special/gnome-copied-files") || ui_clip_has("text/uri-list"); }

// ---- abrir

static void open_ent(struct fwin *w, struct ent *e, bool fresh) {
	if (e->dir) {
		char *back = e->up ? g_file_get_uri(w->dir) : NULL;
		if (fresh || w->search) fm_open(e->f, back); else fm_goto(w, e->f, back);
		g_free(back);
		return;
	}
	if (w->trash && g_file_has_uri_scheme(e->f, "trash")) { props_open(w); return; }
	launch(g_list_append(NULL, g_object_ref(e->f)));
}
static void open_sel(struct fwin *w, bool fresh) {
	if (w->focus == 0 && !w->search) { struct node *n = tree_find(w, w->dir); if (fresh) fm_open(w->dir, NULL); else if (n) { if (n->open) { n->open = false; tree_flat(w); } else tree_open(w, n, 0); } return; }
	struct ent *e = fm_one(w);
	if (!e && !fm_nsel(w) && w->cur >= 0 && w->cur < w->n) e = w->e[w->cur];
	if (e) { open_ent(w, e, fresh); return; }
	GList *f = NULL, *dirs = NULL;
	for (int i = 0; i < w->n; i++) if (w->e[i]->sel && !w->e[i]->up) { if (w->e[i]->dir) dirs = g_list_append(dirs, g_object_ref(w->e[i]->f)); else f = g_list_append(f, g_object_ref(w->e[i]->f)); }
	if (f) launch(f);
	int k = 0;
	for (GList *l = dirs; l && k < 10; l = l->next, k++) fm_open(l->data, NULL);
	g_list_free_full(dirs, g_object_unref);
}
static void go_hist(struct fwin *w, int d) {
	if (!w->hist || w->at + d < 0 || w->at + d >= (int)w->hist->len) return;
	char *from = g_file_get_uri(w->dir);
	w->at += d;
	GFile *f = g_object_ref(w->hist->pdata[w->at]);
	set_dir(w, f, from);
	g_object_unref(f);
	g_free(from);
}

// ---- apagar

static struct { GList *l; bool wipe; } del;
static void del_yes(void *d) { GList *l = del.l; del.l = NULL; op_run(del.wipe ? OP_DELETE : OP_TRASH, l, NULL); }
static void delete_sel(struct fwin *w, bool wipe) {
	GList *l = NULL;
	if (w->focus == 0 && !w->search && !w->trash) { if (g_file_equal(w->dir, w->root)) return; l = g_list_append(NULL, g_object_ref(w->dir)); }
	else l = fm_selected(w);
	if (!l) return;
	if (g_file_has_uri_scheme(l->data, "trash")) wipe = true;
	if (del.l) g_list_free_full(del.l, g_object_unref);
	del.l = l; del.wipe = wipe;
	if (!(wipe ? conf_delete : conf_trash)) { del_yes(NULL); return; }
	int n = g_list_length(l);
	char *b = g_file_get_basename(l->data), *q;
	if (n == 1) q = fmt(wipe ? _("Permanently delete \"%s\"? This cannot be undone.", "Apagar \"%s\" de vez? Isto não pode ser desfeito.") : _("Move \"%s\" to the trash?", "Mandar \"%s\" para a lixeira?"), b);
	else q = fmt(wipe ? _("Permanently delete these %d items? This cannot be undone.", "Apagar estes %d itens de vez? Isto não pode ser desfeito.") : _("Move these %d items to the trash?", "Mandar estes %d itens para a lixeira?"), n);
	ui_ask(win, _("Delete", "Excluir"), q, del_yes, NULL);
	g_free(b); free(q);
}
static void empty_yes(void *d) {
	GFile *t = g_file_new_for_uri("trash:///"), *k;
	GFileEnumerator *en = g_file_enumerate_children(t, "standard::name", 0, NULL, NULL);
	GList *l = NULL;
	while (en && g_file_enumerator_iterate(en, NULL, &k, NULL, NULL) && k) l = g_list_prepend(l, g_object_ref(k));
	if (en) g_object_unref(en);
	g_object_unref(t);
	op_run(OP_DELETE, l, NULL);
}

// ---- arrastar e soltar

static struct { bool on, maybe; double x, y; int i, src; } press; // src: 1 lista, 2 arvore
static GList *dragging;
static uint32_t drag_act;
static int split_w = -1; // janela cujo divisor esta sendo puxado
static struct { struct fwin *w; bool tree; double off; } sbar; // rolagem em arrasto
static void drag_icon(cairo_t *c, double w, double h, void *d) {
	bool many = dragging && dragging->next;
	if (many) d_icon(c, ic("f-doc", 32), 8, 0, 32);
	d_icon(c, ic(press.src == 2 ? "f-dir" : "f-doc", 32), 0, many ? 6 : 0, 32);
}
static void drag_done(uint32_t a, void *d) {
	g_list_free_full(dragging, g_object_unref);
	dragging = NULL;
	drop = (struct dropat){ 0 };
	ui_dirty(win);
}
static void drag_start(struct fwin *w) {
	GList *l = press.src == 2 ? g_list_append(NULL, g_object_ref(w->dir)) : fm_selected(w);
	press.on = false;
	if (!l) return;
	GString *u = g_string_new(NULL), *t = g_string_new(NULL);
	for (GList *i = l; i; i = i->next) { char *s = g_file_get_uri(i->data), *p = g_file_get_parse_name(i->data); g_string_append_printf(u, "%s\r\n", s); g_string_append_printf(t, "%s%s", t->len ? "\n" : "", p); g_free(s); g_free(p); }
	dragging = l;
	drag_act = ui_mods & UM_CTRL ? DA_COPY : ui_mods & UM_SHIFT ? DA_MOVE : ui_mods & UM_ALT ? DA_ASK : 0;
	if (!ui_drag(win, (struct clip[]){ { "text/uri-list", u->str }, { "text/plain;charset=utf-8", t->str }, { "text/plain", t->str } }, 3, DA_COPY | DA_MOVE | DA_ASK, drag_icon, 44, 44, drag_done, NULL)) drag_done(0, NULL);
	g_string_free(u, TRUE); g_string_free(t, TRUE);
}
static GFile *drop_find(double x, double y) { // a pasta sob o ponteiro; marca o destino em "drop"
	int z, i;
	struct fwin *w = (struct fwin *)mdi_at(&md, x, y, &z);
	drop = (struct dropat){ 0 };
	if (!w || z != Z_NONE) return NULL;
	if (w->st == MDI_MIN) return w->search ? NULL : w->dir;
	if ((i = drive_at(w, x, y)) >= 0) { if (!drv[i].root || drv[i].kind == D_RECENT || drv[i].kind == D_NET) return NULL; drop = (struct dropat){ w, 1, i }; return drv[i].root; }
	if ((i = row_at(w, x, y)) >= 0) { drop = (struct dropat){ w, 2, i }; return w->row[i]->f; }
	if ((i = item_at(w, x, y)) >= 0 && w->e[i]->dir && !w->trash) { drop = (struct dropat){ w, 3, i }; return w->e[i]->f; }
	if (w->search || (w->trash && !g_file_has_uri_scheme(w->dir, "trash"))) return NULL;
	struct geo g = geo_of(w);
	if (g.list && x >= g.lx && y >= g.ly) { drop = (struct dropat){ w, 4, 0 }; return w->dir; }
	return NULL;
}
static char *fsid(GFile *f) {
	static GFile *lf; static char *li; // o ponteiro passa muitas vezes pelo mesmo lugar
	if (lf && g_file_equal(lf, f)) return li;
	GFileInfo *in = g_file_is_native(f) ? g_file_query_info(f, "id::filesystem", 0, NULL, NULL) : NULL;
	if (lf) g_object_unref(lf);
	g_free(li);
	lf = g_object_ref(f);
	li = in ? g_strdup(g_file_info_get_attribute_string(in, "id::filesystem")) : NULL;
	if (in) g_object_unref(in);
	return li;
}
static uint32_t drag_over(struct uiwin *u, double x, double y, uint32_t can) {
	struct dropat was = drop;
	uint32_t a = 0;
	static uint32_t scrolled;
	if (x < 0) { drop = (struct dropat){ 0 }; ui_dirty(u); return 0; }
	GFile *to = drop_find(x, y);
	if (to) {
		for (GList *l = dragging; l; l = l->next) { // nao faz sentido soltar em si mesmo nem na propria pasta
			GFile *up = g_file_get_parent(l->data);
			bool no = g_file_equal(l->data, to) || g_file_has_prefix(to, l->data) || (up && g_file_equal(up, to) && drag_act != DA_COPY);
			if (up) g_object_unref(up);
			if (no) { to = NULL; drop = (struct dropat){ 0 }; break; }
		}
	}
	if (to) {
		if (g_file_has_uri_scheme(to, "trash")) a = DA_MOVE;
		else if (dragging && drag_act) a = drag_act;
		else if (dragging) { // no mesmo disco move; para outro copia
			char *s = g_strdup(fsid(dragging->data)), *t = fsid(to);
			a = s && t && !strcmp(s, t) ? DA_MOVE : DA_COPY;
			g_free(s);
		} else a = ui_mods & UM_SHIFT ? DA_MOVE : ui_mods & UM_ALT ? DA_ASK : DA_COPY;
		if (!(can & a)) a = can & DA_COPY ? DA_COPY : can & DA_MOVE;
	}
	int z;
	struct fwin *w = (struct fwin *)mdi_at(&md, x, y, &z);
	if (w && w->st != MDI_MIN && now_ms() - scrolled > 120) { // perto da borda: rola
		struct geo g = geo_of(w);
		bool t = g.tree && x < g.tx + g.tw;
		int d = y > g.ly && y < g.ly + 16 ? -1 : y > g.ly + g.lh - 16 ? 1 : 0;
		if (d && (t || w->view != V_NAME)) { scrolled = now_ms(); if (t) w->ttop += d; else w->top += d * (w->view == V_ICON ? 30 : 1); view_clamp(w); ui_dirty(u); }
	}
	if (memcmp(&was, &drop, sizeof drop)) ui_dirty(u);
	return a;
}
static struct { GList *l; GFile *to; enum opkind k; } dropq;
static void drop_go(void *d) {
	GList *l = dropq.l;
	dropq.l = NULL;
	if (l) op_run(dropq.k, l, dropq.k == OP_TRASH ? NULL : dropq.to);
}
static void drop_ask(enum opkind k) {
	dropq.k = k;
	if (!conf_mouse || !dropq.l) { drop_go(NULL); return; }
	int n = g_list_length(dropq.l);
	char *b = g_file_get_basename(dropq.l->data), *t = path_str(dropq.to), *what = n == 1 ? fmt("\"%s\"", b) : fmt(_("%d items", "%d itens"), n);
	char *q = k == OP_TRASH ? fmt(_("Move %s to the trash?", "Mandar %s para a lixeira?"), what) : fmt(k == OP_MOVE ? _("Move %s to %s?", "Mover %s para %s?") : k == OP_COPY ? _("Copy %s to %s?", "Copiar %s para %s?") : _("Create a shortcut to %s in %s?", "Criar atalho de %s em %s?"), what, t);
	ui_ask(win, _("Confirm Mouse Operation", "Confirmar Operação com o Mouse"), q, drop_go, NULL);
	g_free(b); free(t); free(what); free(q);
}
static void drop_menu(int id, void *d) { if (id >= 1 && id <= 3) drop_ask((enum opkind[]){ OP_MOVE, OP_COPY, OP_LINK }[id - 1]); }
static void dropped(struct uiwin *u, double x, double y, uint32_t a, const char *s) {
	GFile *to = drop_find(x, y);
	drop = (struct dropat){ 0 };
	ui_dirty(u);
	if (!to) return;
	if (dropq.l) g_list_free_full(dropq.l, g_object_unref);
	if (dropq.to) g_object_unref(dropq.to);
	dropq.l = uris(s);
	dropq.to = g_object_ref(to);
	if (!dropq.l) return;
	if (g_file_has_uri_scheme(to, "trash")) { drop_ask(OP_TRASH); return; }
	if (a == DA_ASK) ui_menu(win, x, y, (struct mitem[]){ { _("&Move Here", "&Mover para Cá"), NULL, 1 }, { _("&Copy Here", "&Copiar para Cá"), NULL, 2 }, { _("Create &Shortcut Here", "Criar &Atalho Aqui"), NULL, 3 }, { NULL }, { _("Cancel", "Cancelar"), NULL, 9 } }, 5, drop_menu, NULL);
	else drop_ask(a == DA_MOVE ? OP_MOVE : OP_COPY);
}

// ---- acoes

static void opt(const char *k, bool v) { ini_set("fileman.ini", "settings", k, v ? "1" : "0"); }
static void bars(void) {
	md.top = MB_H + (show_tools ? BAR : 0);
	md.bottom = show_status ? STAT : 0;
	mdi_resized(&md);
	for (int i = 0; i < md.n; i++) view_clamp(fw(i));
	ui_dirty(win);
}
static void remember(void) { // as janelas abertas, para a proxima vez
	if (visiting || !save_exit) return;
	char *s = fmt("%dx%d", (int)win->w, (int)win->h);
	ini_set("fileman.ini", "settings", "size", s);
	free(s);
	int k = 0;
	for (int i = 0; i < md.n && k < 20; i++) {
		struct fwin *w = fw(i);
		if (w->search) continue;
		char *u = g_file_get_uri(w->dir), key[12], *v = fmt("%s|%d|%d|%d|%d|%d|%d|%d|%d|%d|%d", u, w->view, w->sort, w->desc, w->panes, (int)w->split, (int)w->x, (int)w->y, (int)w->w, (int)w->h, w->st);
		snprintf(key, sizeof key, "%d", ++k);
		ini_set("fileman.ini", "windows", key, v);
		g_free(u); free(v);
	}
	for (int j = k + 1; j <= 20; j++) { char key[12]; snprintf(key, sizeof key, "%d", j); ini_set("fileman.ini", "windows", key, NULL); }
}
static void quit_yes(void *d) { remember(); ui_quit(); }
static void select_all(struct fwin *w, int how) { for (int i = 0; i < w->n; i++) if (!w->e[i]->up) w->e[i]->sel = how == 2 ? !w->e[i]->sel : how; ui_dirty(win); }
static void keys_help(void) {
	fm_error(_("Keyboard", "Teclado"), _(
		"F2 rename   F5 refresh   F7 move   F8 copy   Del trash   Shift+Del delete\n"
		"Ctrl+C, X, V, Z copy, cut, paste, undo   Ctrl+A all   Ctrl+S select by pattern\n"
		"Ctrl+F search   Ctrl+L go to folder   Ctrl+H hidden files   Ctrl+Shift+N new folder\n"
		"Ctrl+1, 2, 3 names, details, icons   Ctrl+T terminal   Tab tree/files\n"
		"Backspace or Alt+Up parent   Alt+Left, Right back, forward   Alt+Enter properties\n"
		"+ - * expand, collapse, expand branch   Ctrl+N new window   Ctrl+Tab next window",
		"F2 renomear   F5 atualizar   F7 mover   F8 copiar   Del lixeira   Shift+Del apagar\n"
		"Ctrl+C, X, V, Z copiar, recortar, colar, desfazer   Ctrl+A tudo   Ctrl+S escolher por padrão\n"
		"Ctrl+F procurar   Ctrl+L ir para pasta   Ctrl+H ocultos   Ctrl+Shift+N criar pasta\n"
		"Ctrl+1, 2, 3 nomes, detalhes, ícones   Ctrl+T terminal   Tab árvore/arquivos\n"
		"Backspace ou Alt+Cima sobe   Alt+Esquerda, Direita volta, avança   Alt+Enter propriedades\n"
		"+ - * expandir, recolher, expandir ramo   Ctrl+N nova janela   Ctrl+Tab próxima janela"));
}
static void term_here(GFile *dir) {
	char *p = g_file_get_path(dir), *t = ini_get("wm.ini", "", "terminal");
	if (!p) return;
	char *q = g_shell_quote(p), *c = fmt("cd %s && { %s; }", q, t && *t ? t : "ptyxis --new-window -d . || foot || xterm");
	spawn(c);
	g_free(p); g_free(q); free(c); free(t);
}
static void sort_by(struct fwin *w, enum sortby s) { if (w->sort == s) w->desc = !w->desc; else { w->sort = s; w->desc = false; } list_sort(w); view_show(w, w->cur); }
static struct node *here(struct fwin *w) { return w->tree ? tree_find(w, w->dir) : NULL; }
void act(int id) {
	struct fwin *w = fm_top();
	if (id >= A_WIN) { if (id - A_WIN < md.n) mdi_activate(&md, md.v[md.n - 1 - (id - A_WIN)]); ui_dirty(win); return; }
	if (id >= A_DRIVE) { if (w && id - A_DRIVE < ndrv) { if (w->search) { if (drv[id - A_DRIVE].root) fm_open(drv[id - A_DRIVE].root, NULL); } else drive_go(w, id - A_DRIVE); } return; }
	struct node *n = w ? here(w) : NULL;
	GFile *home;
	switch (id) {
	case A_CONNECT: connect_open(); return;
	case A_EXIT: if (op_busy()) ui_ask(win, _("File Manager", "Gerenciador de Arquivos"), _("Files are still being copied. Stop and quit?", "Ainda há arquivos sendo copiados. Parar e sair?"), quit_yes, NULL); else quit_yes(NULL); return;
	case A_UNDO: undo_run(); return;
	case A_NEWWIN: if (w && !w->search) fm_open(w->dir, NULL); else { home = g_file_new_for_path(g_get_home_dir()); fm_open(home, NULL); g_object_unref(home); } return;
	case A_EMPTY: ui_ask(win, _("Empty Trash", "Esvaziar Lixeira"), _("Permanently delete everything in the trash?", "Apagar de vez tudo o que está na lixeira?"), empty_yes, NULL); return;
	case A_CONFIRM: confirm_open(); return;
	case A_TOOLS: show_tools = !show_tools; opt("toolbar", show_tools); bars(); return;
	case A_STATUS: show_status = !show_status; opt("status", show_status); bars(); return;
	case A_DRIVES: show_drives = !show_drives; opt("drives", show_drives); bars(); return;
	case A_SAVE: save_exit = !save_exit; opt("save", save_exit); return;
	case A_HIDDEN: show_hidden = !show_hidden; opt("hidden", show_hidden); for (int i = 0; i < md.n; i++) if (!fw(i)->search) { list_load(fw(i)); tree_flat(fw(i)); } return;
	case A_CASCADE: mdi_cascade(&md); return;
	case A_TILEH: mdi_tile(&md, true); return;
	case A_TILEV: mdi_tile(&md, false); return;
	case A_ARRANGE: mdi_arrange_icons(&md); ui_dirty(win); return;
	case A_NEXT: mdi_next(&md, 1); return;
	case A_KEYS: keys_help(); return;
	case A_ABOUT: { char *t = fmt(_("File Manager\nw31 %s\n\nIn the spirit of Windows 3.11, over GIO.", "Gerenciador de Arquivos\nw31 %s\n\nNo espírito do Windows 3.11, sobre o GIO."), W31_VERSION); fm_error(_("About File Manager", "Sobre o Gerenciador de Arquivos"), t); free(t); return; }
	case A_DISKS: spawn("gnome-disks || w31-control system"); return;
	case A_RUN: spawn("w31-progman --run"); return;
	}
	if (!w) return;
	switch (id) {
	case A_OPEN: open_sel(w, false); break;
	case A_OPENNEW: open_sel(w, true); break;
	case A_OPENWITH: { struct ent *e = fm_one(w); GList *l = fm_selected(w); if (l) openwith_open(l, e && !e->dir ? NULL : e ? "inode/directory" : NULL); break; }
	case A_MOVE: to_open(w, OP_MOVE); break;
	case A_COPY: to_open(w, OP_COPY); break;
	case A_LINK: to_open(w, OP_LINK); break;
	case A_DELETE: delete_sel(w, false); break;
	case A_WIPE: delete_sel(w, true); break;
	case A_RESTORE: { GList *l = fm_selected(w); if (l) op_run(OP_RESTORE, l, NULL); break; }
	case A_RENAME: rename_open(w); break;
	case A_PROPS: props_open(w); break;
	case A_COMPRESS: compress_open(w); break;
	case A_EXTRACT: { struct ent *e = fm_one(w); if (e && is_archive(e->type)) { GFile *up = g_file_get_parent(e->f); extract(e->f, up); g_object_unref(up); } break; }
	case A_TERM: { struct ent *e = w->focus ? fm_one(w) : NULL; term_here(e && e->dir && !e->up ? e->f : w->dir); break; }
	case A_NEWDIR: if (!w->search && !w->trash) new_open(w->dir, true); break;
	case A_NEWFILE: if (!w->search && !w->trash) new_open(w->dir, false); break;
	case A_SEARCH: search_open(w); break;
	case A_SELECT: select_open(w); break;
	case A_CUT: clip_put(w, true); break;
	case A_CLIP: clip_put(w, false); break;
	case A_PASTE: if (!w->search && !w->trash) paste(w->dir); break;
	case A_ALLSEL: w->focus = 1; select_all(w, 1); break;
	case A_INVERT: select_all(w, 2); break;
	case A_COPYPATH: {
		GList *l = w->focus ? fm_selected(w) : NULL;
		if (!l) l = g_list_append(NULL, g_object_ref(w->dir));
		GString *t = g_string_new(NULL);
		for (GList *i = l; i; i = i->next) { char *p = g_file_get_parse_name(i->data); g_string_append_printf(t, "%s%s", t->len ? "\n" : "", p); g_free(p); }
		ui_copy((struct clip[]){ { "text/plain;charset=utf-8", t->str }, { "text/plain", t->str }, { "UTF8_STRING", t->str } }, 3);
		g_string_free(t, TRUE);
		g_list_free_full(l, g_object_unref);
		break;
	}
	case A_EJECT: { struct drive *d = drive_of(w); if (d && d->mount) eject(d->mount); break; }
	case A_FAV: { struct ent *e = w->focus ? fm_one(w) : NULL; fav_toggle(e && e->dir && !e->up ? e->f : w->dir); bars(); break; }
	case A_GOTO: goto_open(w); break;
	case A_XONE: if (n) tree_open(w, n, 0); break;
	case A_XBRANCH: if (n) tree_open(w, n, 99); break;
	case A_XALL: if (w->tree) tree_open(w, w->tree, 99); break;
	case A_COLLAPSE: if (n) { n->open = false; tree_flat(w); } break;
	case A_MOREMARK: show_more = !show_more; opt("expandable", show_more); break;
	case A_BOTH: case A_TREE: case A_DIR: w->panes = id - A_BOTH; w->focus = w->panes == P_TREE ? 0 : 1; view_clamp(w); break;
	case A_SPLIT: { struct geo g = geo_of(w); if (g.tree && g.list) split_w = w->id; break; }
	case A_VNAME: case A_VDETAIL: case A_VICON: w->view = id - A_VNAME; w->top = 0; w->colw = 0; thumb_forget(); view_show(w, w->cur); break;
	case A_BYNAME: case A_BYTYPE: case A_BYSIZE: case A_BYDATE: sort_by(w, id - A_BYNAME); break;
	case A_DESC: w->desc = !w->desc; list_sort(w); break;
	case A_FILTER: filter_open(w); break;
	case A_REFRESH: if (!w->search) { list_load(w); if (w->tree) { for (int i = 0; i < w->nrow; i++) if (w->row[i]->open) w->row[i]->loaded = false; tree_to(w); } } break;
	case A_UP: if (!w->search) { GFile *up = g_file_get_parent(w->dir); if (up) { char *u = g_file_get_uri(w->dir); fm_goto(w, up, u); g_free(u); g_object_unref(up); } } break;
	case A_BACK: go_hist(w, -1); break;
	case A_FWD: go_hist(w, 1); break;
	case A_WRESTORE: mdi_state(&md, &w->m, MDI_NORMAL); break;
	case A_WMIN: mdi_state(&md, &w->m, MDI_MIN); break;
	case A_WMAX: mdi_state(&md, &w->m, MDI_MAX); break;
	case A_WCLOSE: win_close(w); break;
	}
	ui_dirty(win);
}

// ---- menus

static struct mbar mb;
#define MI(...) it[k++] = (struct mitem){ __VA_ARGS__ }
#define SEP MI(NULL)
static const char *bar_label(int i) {
	static const char *const en[] = { "&File", "&Edit", "&Disk", "&Tree", "&View", "&Options", "&Window", "&Help" }, *const pt[] = { "&Arquivo", "&Editar", "&Disco", "Ár&vore", "E&xibir", "&Opções", "&Janela", "Aj&uda" };
	return _(en[i], pt[i]);
}
static int fill(int m, struct mitem *it) {
	struct fwin *w = fm_top();
	int k = 0, sel = w ? fm_nsel(w) : 0, no = w ? 0 : MF_OFF;
	struct ent *e = w ? fm_one(w) : NULL;
	bool real = w && !w->search && !w->trash, tr = w && w->trash && g_file_has_uri_scheme(w->dir, "trash"), tree = w && w->focus == 0;
	int need = sel || tree ? 0 : MF_OFF, ns = sel ? 0 : MF_OFF, nr = real ? 0 : MF_OFF;
	switch (m) {
	case 0:
		MI(_("&Open", "&Abrir"), "Enter", A_OPEN, need);
		MI(_("Open &With...", "Abrir &Com..."), NULL, A_OPENWITH, ns | (tr ? MF_OFF : 0));
		MI(_("Open in New W&indow", "Abrir em &Nova Janela"), "Shift+Enter", A_OPENNEW, need);
		SEP;
		MI(_("&Move...", "&Mover..."), "F7", A_MOVE, need); MI(_("&Copy...", "Co&piar..."), "F8", A_COPY, need); MI(_("Create Shortcut...", "Criar A&talho..."), NULL, A_LINK, need | (tr ? MF_OFF : 0));
		if (tr) MI(_("&Restore", "&Restaurar"), NULL, A_RESTORE, ns);
		MI(tr ? _("&Delete Permanently", "&Excluir de Vez") : _("&Delete", "&Excluir"), "Del", A_DELETE, need); MI(_("Re&name...", "Ren&omear..."), "F2", A_RENAME, need | (tr ? MF_OFF : 0));
		MI(_("Proper&ties...", "Propr&iedades..."), "Alt+Enter", A_PROPS, no);
		SEP;
		MI(_("Compre&ss...", "Compactar..."), NULL, A_COMPRESS, ns | (tr ? MF_OFF : 0)); MI(_("E&xtract Here", "Extrair A&qui"), NULL, A_EXTRACT, e && !tr && is_archive(e->type) ? 0 : MF_OFF);
		SEP;
		MI(_("Cr&eate Folder...", "Criar Pa&sta..."), "Ctrl+Shift+N", A_NEWDIR, nr); MI(_("New Text File...", "Novo Arquivo de Texto..."), NULL, A_NEWFILE, nr);
		SEP;
		MI(_("Searc&h...", "Procurar (&buscar)..."), "Ctrl+F", A_SEARCH, no); MI(_("Se&lect Files...", "Esco&lher Arquivos..."), "Ctrl+S", A_SELECT, no);
		MI(_("Terminal Here", "Terminal Aqui"), "Ctrl+T", A_TERM, no); MI(_("R&un...", "Executar..."), NULL, A_RUN);
		SEP;
		MI(_("Exit", "Sair"), NULL, A_EXIT);
		return k;
	case 1:
		MI(undo_label() ? undo_label() : _("&Undo", "&Desfazer"), "Ctrl+Z", A_UNDO, undo_label() ? 0 : MF_OFF);
		SEP;
		MI(_("Cu&t", "&Recortar"), "Ctrl+X", A_CUT, ns); MI(_("&Copy", "&Copiar"), "Ctrl+C", A_CLIP, ns); MI(_("&Paste", "Co&lar"), "Ctrl+V", A_PASTE, nr | (can_paste() ? 0 : MF_OFF));
		MI(_("Copy Pat&h", "Copiar o Ca&minho"), NULL, A_COPYPATH, no);
		SEP;
		MI(_("Select &All", "Escolher &Tudo"), "Ctrl+A", A_ALLSEL, no); MI(_("&Invert Selection", "&Inverter Escolha"), NULL, A_INVERT, no);
		return k;
	case 2: {
		struct drive *d = w ? drive_of(w) : NULL;
		MI(_("Connect &Network Drive...", "Conectar Unidade de &Rede..."), NULL, A_CONNECT); MI(_("&Eject or Disconnect", "&Ejetar ou Desconectar"), NULL, A_EJECT, d && d->mount ? 0 : MF_OFF);
		MI(_("Empty &Trash...", "Esvaziar &Lixeira..."), NULL, A_EMPTY); MI(_("&Format and Partition...", "&Formatar e Particionar..."), NULL, A_DISKS);
		SEP;
		MI(_("&Go To...", "&Ir Para..."), "Ctrl+L", A_GOTO, no);
		GFile *f = !w ? NULL : w->focus && e && e->dir && !e->up ? e->f : w->dir;
		MI(f && fav_has(f) ? _("Remove from F&avorites", "Tirar dos F&avoritos") : _("Add to F&avorites", "Pôr nos F&avoritos"), "Ctrl+D", A_FAV, no | (w && w->search ? MF_OFF : 0));
		SEP;
		for (int i = 0; i < ndrv && k < 60; i++) MI(mbar_tmp(&mb, fmt(i < 9 ? "&%d %s" : "%d %s", i + 1, drv[i].name)), NULL, A_DRIVE + i, d == &drv[i] ? MF_CHECK : 0);
		return k;
	}
	case 3: {
		int t = w && w->tree ? 0 : MF_OFF;
		MI(_("E&xpand One Level", "E&xpandir Um Nível"), "+", A_XONE, t); MI(_("Expand &Branch", "Expandir &Ramo"), "*", A_XBRANCH, t); MI(_("Expand &All", "Expandir &Tudo"), "Ctrl+*", A_XALL, t); MI(_("&Collapse Branch", "Re&colher Ramo"), "-", A_COLLAPSE, t);
		SEP;
		MI(_("&Indicate Expandable Branches", "&Indicar Ramos Expansíveis"), NULL, A_MOREMARK, show_more ? MF_CHECK : 0);
		return k;
	}
	case 4:
		MI(_("T&ree and Directory", "Ár&vore e Pasta"), NULL, A_BOTH, no | (w && w->panes == P_BOTH ? MF_CHECK : 0)); MI(_("Tr&ee Only", "Só a Árvor&e"), NULL, A_TREE, no | (w && w->panes == P_TREE ? MF_CHECK : 0)); MI(_("Directory &Only", "Só a &Pasta"), NULL, A_DIR, no | (w && w->panes == P_DIR ? MF_CHECK : 0));
		SEP;
		MI(_("S&plit", "&Dividir"), NULL, A_SPLIT, no);
		SEP;
		MI(_("&Name", "&Nome"), "Ctrl+1", A_VNAME, no | (w && w->view == V_NAME ? MF_CHECK : 0)); MI(_("&All File Details", "&Todos os Detalhes"), "Ctrl+2", A_VDETAIL, no | (w && w->view == V_DETAIL ? MF_CHECK : 0)); MI(_("&Icons and Thumbnails", "Í&cones e Miniaturas"), "Ctrl+3", A_VICON, no | (w && w->view == V_ICON ? MF_CHECK : 0));
		SEP;
#define BY(en, pt, i) MI(_(en, pt), NULL, i, no | (w && (int)w->sort == i - A_BYNAME ? MF_CHECK : 0))
		BY("&Sort by Name", "Ordenar por N&ome", A_BYNAME); BY("Sort &by Type", "Ordenar por T&ipo", A_BYTYPE); BY("Sort by Si&ze", "Ordenar por Ta&manho", A_BYSIZE); BY("Sort by &Date", "Ordenar por D&ata", A_BYDATE);
		MI(_("Re&verse Order", "Ordem Inve&rsa"), NULL, A_DESC, no | (w && w->desc ? MF_CHECK : 0));
		SEP;
		MI(_("By &File Type...", "Por Tipo de Arquivo (&filtro)..."), NULL, A_FILTER, no | (w && (w->pat || w->types != T_ALL) ? MF_CHECK : 0)); MI(_("&Hidden Files", "Arquivos Oc&ultos"), "Ctrl+H", A_HIDDEN, show_hidden ? MF_CHECK : 0);
		return k;
	case 5:
		MI(_("&Confirmation...", "&Confirmação..."), NULL, A_CONFIRM);
		SEP;
		MI(_("&Toolbar", "Barra de &Ferramentas"), NULL, A_TOOLS, show_tools ? MF_CHECK : 0); MI(_("&Drivebar", "Barra de &Unidades"), NULL, A_DRIVES, show_drives ? MF_CHECK : 0); MI(_("&Status Bar", "Barra de S&tatus"), NULL, A_STATUS, show_status ? MF_CHECK : 0);
		SEP;
		MI(_("Save Settings on &Exit", "&Salvar Configurações ao Sair"), NULL, A_SAVE, save_exit ? MF_CHECK : 0);
		return k;
	case 6:
		MI(_("&New Window", "&Nova Janela"), "Ctrl+N", A_NEWWIN); MI(_("&Cascade", "Em &Cascata"), "Shift+F5", A_CASCADE); MI(_("Tile &Horizontally", "Lado a Lado &Horizontal"), NULL, A_TILEH); MI(_("&Tile Vertically", "&Lado a Lado Vertical"), "Shift+F4", A_TILEV);
		MI(_("&Arrange Icons", "&Organizar Ícones"), NULL, A_ARRANGE); MI(_("&Refresh", "&Atualizar"), "F5", A_REFRESH);
		SEP;
		for (int i = md.n - 1, j = 0; i >= 0 && k < 60; i--, j++) MI(mbar_tmp(&mb, fmt(j < 9 ? "&%d %s" : "%d %s", j + 1, md.v[i]->name)), NULL, A_WIN + j, j == 0 && w ? MF_CHECK : 0);
		return k;
	}
	MI(_("&Keyboard...", "&Teclado..."), "F1", A_KEYS); SEP; MI(_("&About File Manager...", "&Sobre o Gerenciador de Arquivos..."), NULL, A_ABOUT);
	return k;
}
static struct mbar mb = { .n = 8, .label = bar_label, .fill = fill, .pick = act, .open = -1, .x0 = 3 };
static void picked(int id, void *d) { if (id > 0) act(id); }
static void ctl_menu(struct mdi_win *g, double x, double y) {
	mdi_raise(&md, g);
	ui_menu(win, x, y, (struct mitem[]){ { _("&Restore", "&Restaurar"), NULL, A_WRESTORE, g->st == MDI_NORMAL ? MF_OFF : 0 }, { _("Mi&nimize", "Mi&nimizar"), NULL, A_WMIN, g->st == MDI_MIN ? MF_OFF : 0 }, { _("Ma&ximize", "Ma&ximizar"), NULL, A_WMAX, g->st == MDI_MAX ? MF_OFF : 0 }, { NULL },
		{ _("&Close", "&Fechar"), "Ctrl+F4", A_WCLOSE }, { NULL }, { _("Nex&t", "&Próxima"), "Ctrl+Tab", A_NEXT } }, 7, picked, NULL);
}
static void context(struct fwin *w, double x, double y) { // botao direito
	struct mitem it[24];
	int k = 0, n = fm_nsel(w);
	struct ent *e = fm_one(w);
	bool tr = g_file_has_uri_scheme(w->dir, "trash") && w->trash, tree = w->focus == 0 && !w->search;
	if (!n && !tree) {
		int nr = w->search || w->trash ? MF_OFF : 0;
		if (tr) MI(_("Empty &Trash...", "Esvaziar &Lixeira..."), NULL, A_EMPTY, w->n ? 0 : MF_OFF);
		else { MI(_("Cr&eate Folder...", "Criar Pa&sta..."), NULL, A_NEWDIR, nr); MI(_("New Text File...", "Novo Arquivo de Texto..."), NULL, A_NEWFILE, nr); }
		SEP;
		MI(_("&Paste", "Co&lar"), "Ctrl+V", A_PASTE, nr | (can_paste() ? 0 : MF_OFF)); MI(_("Select &All", "Escolher &Tudo"), "Ctrl+A", A_ALLSEL);
		SEP;
		MI(_("Terminal Here", "Terminal Aqui"), "Ctrl+T", A_TERM, g_file_is_native(w->dir) ? 0 : MF_OFF); MI(fav_has(w->dir) ? _("Remove from Fa&vorites", "Tirar dos Fa&voritos") : _("Add to Fa&vorites", "Pôr nos Fa&voritos"), NULL, A_FAV, nr);
		SEP;
		MI(_("Proper&ties...", "Propr&iedades..."), NULL, A_PROPS, nr);
	} else if (tr) {
		MI(_("&Restore", "&Restaurar"), NULL, A_RESTORE); MI(_("&Delete Permanently", "&Excluir de Vez"), "Del", A_DELETE);
		SEP;
		MI(_("Proper&ties...", "Propr&iedades..."), NULL, A_PROPS);
	} else {
		bool dir = tree || (e && e->dir);
		MI(_("&Open", "&Abrir"), "Enter", A_OPEN); if (!tree) MI(_("Open &With...", "Abrir Co&m..."), NULL, A_OPENWITH);
		if (dir) MI(_("Open in New W&indow", "Abrir em &Nova Janela"), NULL, A_OPENNEW);
		SEP;
		if (!tree) { MI(_("Cu&t", "&Recortar"), "Ctrl+X", A_CUT); MI(_("&Copy", "&Copiar"), "Ctrl+C", A_CLIP); }
		MI(_("Move to...", "Mover para..."), "F7", A_MOVE); MI(_("Copy to...", "Copiar para..."), "F8", A_COPY);
		SEP;
		MI(_("Re&name...", "Ren&omear..."), "F2", A_RENAME); MI(_("&Delete", "&Excluir"), "Del", A_DELETE);
		SEP;
		if (e && is_archive(e->type)) MI(_("E&xtract Here", "Extrair A&qui"), NULL, A_EXTRACT);
		if (!tree) MI(_("Compre&ss...", "Com&pactar..."), NULL, A_COMPRESS);
		if (dir) { MI(_("Terminal Here", "Terminal Aqui"), NULL, A_TERM); MI(fav_has(tree ? w->dir : e->f) ? _("Remove from Fa&vorites", "Tirar dos Fa&voritos") : _("Add to Fa&vorites", "Pôr nos Fa&voritos"), NULL, A_FAV); }
		MI(_("Copy Pat&h", "Copiar o Camin&ho"), NULL, A_COPYPATH);
		SEP;
		MI(_("P&roperties...", "Propr&iedades..."), "Alt+Enter", A_PROPS);
	}
	ui_menu(win, x, y, it, k, picked, NULL);
}

// ---- mouse

static void pick(struct fwin *w, int i, int mods) { // Shift estende, Ctrl alterna
	if (mods & UM_SHIFT && w->anchor >= 0) {
		int a = w->anchor < i ? w->anchor : i, b = w->anchor < i ? i : w->anchor;
		for (int k = 0; k < w->n; k++) { bool in = k >= a && k <= b; if (in || !(mods & UM_CTRL)) w->e[k]->sel = in && !w->e[k]->up; }
	} else {
		if (!(mods & UM_CTRL)) for (int k = 0; k < w->n; k++) w->e[k]->sel = false;
		if (!w->e[i]->up || !(mods & UM_CTRL)) w->e[i]->sel = !(mods & UM_CTRL) || !w->e[i]->sel;
		w->anchor = i;
	}
	w->cur = i;
	ui_dirty(win);
}
static bool *band_was;
static void band_pick(struct fwin *w) { // o laco: escolhe os que toca, somando aos que ja estavam com Ctrl
	double a = fmin(band.x, band.x1), b = fmax(band.x, band.x1), c = fmin(band.y, band.y1), d = fmax(band.y, band.y1), x, y, iw, ih;
	for (int i = 0; i < w->n; i++) if (item_rect(w, i, &x, &y, &iw, &ih)) w->e[i]->sel = !w->e[i]->up && ((x < b && x + iw - 12 > a && y < d && y + ih > c) != (band_was && band_was[i]));
}
static bool bar_hit(struct fwin *w, double x, double y, bool down) { // barras de rolagem; true: tratado
	struct geo g = geo_of(w);
	struct lay l = lay_of(w);
	int page = (int)(g.th / ROW), total, *pos, pg, one;
	double at, len;
	if (g.tree && w->nrow > page && x >= g.tx + g.tw - 17 && x < g.tx + g.tw && y >= g.ty) { at = y - g.ty; len = g.th; total = w->nrow; pos = &w->ttop; pg = page; one = 1; }
	else if (g.list && l.sb && w->view == V_NAME && x >= g.lx && y >= g.ly + g.lh - 17) { at = x - g.lx; len = g.lw; total = l.total; pos = &w->top; pg = l.page; one = 1; }
	else if (g.list && l.sb && w->view != V_NAME && x >= g.lx + g.lw - 17 && y >= g.ly) { at = y - g.ly; len = g.lh; total = l.total; pos = &w->top; pg = l.page; one = w->view == V_ICON ? CELLH / 2 : 1; }
	else return false;
	double track = len - 3 * 17 - 2, th = 18 + floor(track * *pos / (total - pg));
	if (at < 17) *pos -= one;
	else if (at > len - 17) *pos += one;
	else if (at < th) *pos -= pg;
	else if (at > th + 17) *pos += pg;
	else { sbar.w = w; sbar.tree = pos == &w->ttop; sbar.off = at - th; }
	view_clamp(w);
	ui_dirty(win);
	return true;
}
static void bar_drag(double x, double y) {
	struct fwin *w = sbar.w;
	struct geo g = geo_of(w);
	struct lay l = lay_of(w);
	bool h = !sbar.tree && w->view == V_NAME;
	double at = h ? x - g.lx : y - (sbar.tree ? g.ty : g.ly), len = h ? g.lw : sbar.tree ? g.th : g.lh, track = len - 53;
	int total = sbar.tree ? w->nrow : l.total, page = sbar.tree ? (int)(g.th / ROW) : l.page, v = (int)round((at - sbar.off - 18) / (track > 1 ? track : 1) * (total - page));
	if (sbar.tree) w->ttop = v; else w->top = v;
	view_clamp(w);
	ui_dirty(win);
}
static void motion(struct uiwin *u, double x, double y) {
	bool out = x < 0 && y < 0;
	int t = out ? 0 : tool_at(x, y);
	if (t != hover) { hover = t; ui_dirty(u); }
	if (out && !press.on && !md.drag.kind && !band.on) return;
	mx = x; my = y;
	mbar_motion(&mb, x, y);
	struct fwin *w = fm_top();
	if (split_w >= 0 && w && w->id == split_w) { struct geo g = geo_of(w); w->split = fmin(fmax(x - g.x, 60), g.w - 90); w->top = w->view == V_ICON ? w->top : 0; view_clamp(w); ui_cursor(26); ui_dirty(u); return; }
	if (sbar.w) { bar_drag(x, y); return; }
	if (band.on && w) {
		struct geo g = geo_of(w);
		int was = w->top;
		if (w->view != V_NAME) { if (y > g.ly + g.lh - 8) w->top += w->view == V_ICON ? 20 : 1; else if (y < g.ly + 4) w->top -= w->view == V_ICON ? 20 : 1; view_clamp(w); band.y -= (w->top - was) * (w->view == V_ICON ? 1 : ROW); }
		band.x1 = x; band.y1 = y;
		band_pick(w);
		ui_dirty(u);
		return;
	}
	if (press.on) { if (w && hypot(x - press.x, y - press.y) > 4) drag_start(w); return; }
	if (mdi_motion(&md, x, y)) return;
	int z;
	struct fwin *o = (struct fwin *)mdi_at(&md, x, y, &z);
	if (o && o->st != MDI_MIN) { struct geo g = geo_of(o); if (g.tree && g.list && x >= g.tx + g.tw - 1 && x < g.lx + 1 && y >= g.ty) ui_cursor(26); } // WP col-resize
}
static void button(struct uiwin *u, double x, double y, int b, bool down, bool dbl) {
	mx = x; my = y;
	if (!down) {
		if (tool_down) { int id = tool_down; tool_down = 0; ui_dirty(u); if (tool_at(x, y) == id) act(id); return; }
		struct fwin *w = fm_top();
		if (press.on) { press.on = false; if (press.maybe && w && press.i < w->n) pick(w, press.i, 0); return; }
		if (band.on) { band.on = false; free(band_was); band_was = NULL; ui_dirty(u); return; }
		split_w = -1; sbar.w = NULL;
		mdi_button(&md, x, y, b, false, false);
		return;
	}
	if (split_w >= 0) { split_w = -1; return; } // Exibir > Dividir: o clique fixa
	if (b == 1 && !(mdi_maximized(&md) && (x < 19 || x > u->w - 19)) && mbar_button(&mb, x, y)) return;
	if (y >= MB_H && y < md.top) {
		int t = tool_at(x, y);
		if (b != 1 || !t) return;
		if (t == -1) act(A_GOTO); else { tool_down = t; ui_dirty(u); }
		return;
	}
	if (mdi_button(&md, x, y, b, true, dbl) || y < MB_H) return;
	int z, i;
	struct fwin *w = (struct fwin *)mdi_at(&md, x, y, &z);
	if (b > 3) { act(b == 4 ? A_BACK : A_FWD); return; }
	if (!w) { if (dbl) act(A_NEWWIN); return; }
	struct geo g = geo_of(w);
	if ((i = drive_at(w, x, y)) >= 0) {
		if (b == 2 && drv[i].root) fm_open(drv[i].root, NULL); else if (b == 1 && !dbl) drive_go(w, i);
		else if (b == 3) { drive_go(w, i); mbar_open(&mb, 2); }
		return;
	}
	if (y < g.ty) return;
	if (g.tree && g.list && b == 1 && x >= g.tx + g.tw - 1 && x < g.lx + 1) { split_w = w->id; return; }
	if (b == 1 && bar_hit(w, x, y, true)) return;
	if (g.tree && x < g.tx + g.tw) {
		if ((i = row_at(w, x, y)) < 0) return;
		w->focus = 0;
		struct node *n = w->row[i];
		GFile *f = g_object_ref(n->f);
		if (b == 2) fm_open(f, NULL);
		else if (dbl) { if (n->open) { n->open = false; tree_flat(w); } else tree_open(w, n, 0); }
		else {
			if (!g_file_equal(f, w->dir)) fm_goto(w, f, NULL);
			if (b == 3) context(w, x, y);
			else { press.on = true; press.maybe = false; press.src = 2; press.x = x; press.y = y; }
		}
		g_object_unref(f);
		ui_dirty(u);
		return;
	}
	w->focus = 1;
	ui_dirty(u);
	if (b == 1 && (i = head_at(w, x, y)) >= 0) { sort_by(w, i); return; }
	i = item_at(w, x, y);
	if (i < 0) {
		if (!(ui_mods & (UM_CTRL | UM_SHIFT)) || b == 3) select_all(w, 0);
		if (b == 3) { context(w, x, y); return; }
		if (b != 1) return;
		band = (struct band){ true, x, y, x, y };
		band_was = calloc(w->n + 1, 1);
		for (int k = 0; k < w->n; k++) band_was[k] = w->e[k]->sel;
		return;
	}
	struct ent *e = w->e[i];
	if (b == 2) { if (e->dir) fm_open(e->f, NULL); return; }
	if (b == 3) { if (!e->sel) pick(w, i, 0); w->cur = i; context(w, x, y); return; }
	if (dbl && !(ui_mods & UM_CTRL)) { open_ent(w, e, ui_mods & UM_SHIFT); return; }
	press.maybe = e->sel && !ui_mods; // clicar num dos escolhidos: talvez seja para arrastar todos
	if (!press.maybe) pick(w, i, ui_mods & (UM_CTRL | UM_SHIFT));
	if (!e->up && e->sel) { press.on = true; press.src = 1; press.i = i; press.x = x; press.y = y; }
}
static void wheel(struct uiwin *u, double x, double y, int dir) {
	int z;
	struct fwin *w = (struct fwin *)mdi_at(&md, x, y, &z);
	if (!w || w->st == MDI_MIN) return;
	struct geo g = geo_of(w);
	if (g.tree && x < g.tx + g.tw) w->ttop += dir * ui_line;
	else w->top += dir * (w->view == V_NAME ? 1 : w->view == V_ICON ? 40 : ui_line);
	view_clamp(w);
	ui_dirty(u);
}

// ---- teclado

static char typed[48]; // nome sendo digitado; qualquer outra tecla recomeca
static bool type_ahead(const char *utf) { // acumula o que foi digitado; true: e' continuacao
	static uint32_t at;
	uint32_t now = now_ms();
	bool more = now - at <= 900 && *typed;
	if (!more) *typed = 0;
	at = now;
	if (strlen(typed) + strlen(utf) < sizeof typed) strcat(typed, utf);
	return more;
}
static bool starts(const char *name, const char *typed) { // sem ligar para maiusculas e acentos
	char *a = g_str_to_ascii(name, "C"), *b = g_str_to_ascii(typed, "C");
	bool r = !g_ascii_strncasecmp(a, b, strlen(b));
	g_free(a); g_free(b);
	return r;
}
static void tree_key(struct fwin *w, uint32_t sym, const char *utf) {
	int i = 0, page = (int)(geo_of(w).th / ROW);
	while (i < w->nrow && !g_file_equal(w->row[i]->f, w->dir)) i++;
	if (i >= w->nrow) i = 0;
	if (!w->nrow) return;
	struct node *n = w->row[i];
	int s = i;
	if (sym == XKB_KEY_Up) s--;
	else if (sym == XKB_KEY_Down) s++;
	else if (sym == XKB_KEY_Prior) s -= page;
	else if (sym == XKB_KEY_Next) s += page;
	else if (sym == XKB_KEY_Home) s = 0;
	else if (sym == XKB_KEY_End) s = w->nrow - 1;
	else if (sym == XKB_KEY_Right) { if (!n->open) { tree_open(w, n, 0); return; } s++; }
	else if (sym == XKB_KEY_Left) { if (n->open && n->n) { n->open = false; tree_flat(w); return; } while (s > 0 && w->row[s] != n->up) s--; }
	else if (utf && *utf && (unsigned char)*utf > ' ') {
		bool more = type_ahead(utf);
		for (int k = more ? 0 : 1; k <= w->nrow; k++) if (starts(w->row[(i + k) % w->nrow]->name, typed)) { s = (i + k) % w->nrow; break; }
	} else return;
	s = s < 0 ? 0 : s >= w->nrow ? w->nrow - 1 : s;
	if (s != i) { GFile *f = g_object_ref(w->row[s]->f); fm_goto(w, f, NULL); g_object_unref(f); }
}
static void list_key(struct fwin *w, uint32_t sym, uint32_t m, const char *utf) {
	if (!w->n) return;
	struct lay l = lay_of(w);
	int s = w->cur < 0 ? 0 : w->cur, side = w->view == V_NAME ? l.rows : w->view == V_ICON ? 1 : 0, down = w->view == V_ICON ? l.cols : 1, page = w->view == V_NAME ? l.rows * l.page : w->view == V_ICON ? l.cols * (l.page / CELLH > 0 ? l.page / CELLH : 1) : l.page;
	if (sym == XKB_KEY_Up) s -= s >= down ? down : 0;
	else if (sym == XKB_KEY_Down) s += s + down < w->n ? down : 0;
	else if (sym == XKB_KEY_Left && side) s -= s >= side ? side : 0;
	else if (sym == XKB_KEY_Right && side) s = s + side < w->n ? s + side : w->view == V_NAME && s / l.rows < (w->n - 1) / l.rows ? w->n - 1 : s;
	else if (sym == XKB_KEY_Prior) s -= page;
	else if (sym == XKB_KEY_Next) s += page;
	else if (sym == XKB_KEY_Home) s = 0;
	else if (sym == XKB_KEY_End) s = w->n - 1;
	else if (sym == XKB_KEY_space && (m & UM_CTRL || !*typed || fm_nsel(w) > 1)) { if (w->cur >= 0 && !w->e[w->cur]->up) { w->e[w->cur]->sel = !w->e[w->cur]->sel; w->anchor = w->cur; ui_dirty(win); } return; }
	else if (!(m & UM_CTRL) && utf && *utf && (unsigned char)*utf >= ' ') {
		bool more = type_ahead(utf);
		int k = more ? 0 : 1;
		for (; k <= w->n; k++) if (starts(w->e[(s + k) % w->n]->name, typed)) { s = (s + k) % w->n; break; }
		if (k > w->n) return;
		m &= ~UM_SHIFT;
	} else return;
	s = s < 0 ? 0 : s >= w->n ? w->n - 1 : s;
	if (m & UM_CTRL && !(m & UM_SHIFT)) { w->cur = s; ui_dirty(win); } // Ctrl+setas anda sem mudar a escolha
	else pick(w, s, m & UM_SHIFT);
	view_show(w, s);
}
static void key(struct uiwin *u, uint32_t sym, uint32_t m, const char *utf) {
	struct fwin *w = fm_top();
	uint32_t s = sym < 128 ? (uint32_t)tolower(sym) : sym;
	bool shift = sym >= XKB_KEY_Shift_L && sym <= XKB_KEY_Hyper_R;
	if (!shift && (m & (UM_CTRL | UM_ALT) || !utf || (unsigned char)*utf < ' ' || *utf == 127)) *typed = 0;
	static const struct { uint32_t mods, sym; int id; } keys[] = {
		{ 0, XKB_KEY_F1, A_KEYS }, { 0, XKB_KEY_F2, A_RENAME }, { 0, XKB_KEY_F5, A_REFRESH }, { 0, XKB_KEY_F7, A_MOVE }, { 0, XKB_KEY_F8, A_COPY }, { 0, XKB_KEY_Delete, A_DELETE }, { UM_SHIFT, XKB_KEY_Delete, A_WIPE }, { 0, XKB_KEY_BackSpace, A_UP },
		{ 0, XKB_KEY_Return, A_OPEN }, { 0, XKB_KEY_KP_Enter, A_OPEN }, { UM_SHIFT, XKB_KEY_Return, A_OPENNEW }, { UM_SHIFT, XKB_KEY_F5, A_CASCADE }, { UM_SHIFT, XKB_KEY_F4, A_TILEV },
		{ UM_CTRL, 'c', A_CLIP }, { UM_CTRL, 'x', A_CUT }, { UM_CTRL, 'v', A_PASTE }, { UM_CTRL, 'z', A_UNDO }, { UM_CTRL, 'a', A_ALLSEL }, { UM_CTRL, '/', A_ALLSEL }, { UM_CTRL, 's', A_SELECT }, { UM_CTRL, 'f', A_SEARCH }, { UM_CTRL, 'l', A_GOTO },
		{ UM_CTRL, 'h', A_HIDDEN }, { UM_CTRL, 'd', A_FAV }, { UM_CTRL, 'n', A_NEWWIN }, { UM_CTRL, 't', A_TERM }, { UM_CTRL, 'w', A_WCLOSE }, { UM_CTRL, 'r', A_REFRESH }, { UM_CTRL, 'q', A_EXIT }, { UM_CTRL | UM_SHIFT, 'n', A_NEWDIR }, { UM_CTRL | UM_SHIFT, 'i', A_INVERT }, { UM_CTRL, '1', A_VNAME }, { UM_CTRL, '2', A_VDETAIL }, { UM_CTRL, '3', A_VICON },
		{ UM_CTRL, XKB_KEY_F4, A_WCLOSE }, { UM_CTRL, XKB_KEY_F6, A_NEXT }, { UM_CTRL, XKB_KEY_Tab, A_NEXT },
		{ UM_ALT, XKB_KEY_Return, A_PROPS }, { UM_ALT, XKB_KEY_Up, A_UP }, { UM_ALT, XKB_KEY_Left, A_BACK }, { UM_ALT, XKB_KEY_Right, A_FWD } };
	for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) if (keys[i].mods == (m & (UM_SHIFT | UM_CTRL | UM_ALT)) && keys[i].sym == s) { act(keys[i].id); return; }
	if (m & UM_ALT) { if (sym == XKB_KEY_minus && w) { double x, y, W, H; mdi_area(&md, &w->m, &x, &y, &W, &H); ctl_menu(&w->m, x, y); return; } mbar_key(&mb, sym, m); return; }
	if (sym == XKB_KEY_F10 && m & UM_SHIFT ? w != NULL : sym == XKB_KEY_Menu && w) {
		double x = 0, y = 0, iw, ih;
		struct geo g = geo_of(w);
		if (w->focus == 0 || w->cur < 0 || !item_rect(w, w->cur, &x, &y, &iw, &ih)) { x = g.x + 30; y = g.ty + 20; } else y += ih > ROW ? THUMB : ROW;
		context(w, x, y);
		return;
	}
	if (sym == XKB_KEY_F10) { mbar_open(&mb, 0); return; }
	if (!w) return;
	if (sym == XKB_KEY_Escape) {
		split_w = -1;
		if (w->finder && w->can) g_cancellable_cancel(w->can);
		else if (cutset) { g_hash_table_destroy(cutset); cutset = NULL; ui_copy((struct clip[]){ { "text/plain", "" } }, 1); }
		else select_all(w, 0);
		ui_dirty(u);
		return;
	}
	struct geo g = geo_of(w);
	if (sym == XKB_KEY_Tab || sym == XKB_KEY_ISO_Left_Tab) { if (g.tree && g.list) w->focus = !w->focus; if (w->focus && w->n && !fm_nsel(w)) pick(w, w->cur < 0 ? 0 : w->cur, 0); ui_dirty(u); return; }
	if (w->focus == 0 && g.tree) {
		if (sym == XKB_KEY_plus || sym == XKB_KEY_KP_Add) act(A_XONE);
		else if (sym == XKB_KEY_minus || sym == XKB_KEY_KP_Subtract) act(A_COLLAPSE);
		else if (sym == XKB_KEY_asterisk || sym == XKB_KEY_KP_Multiply) act(m & UM_CTRL ? A_XALL : A_XBRANCH);
		else if (!(m & UM_CTRL)) tree_key(w, sym, utf);
		return;
	}
	list_key(w, sym, m, utf);
}

// ---- janela

static void draw(struct uiwin *u, cairo_t *c) {
	static char *last;
	struct fwin *w = fm_top();
	const char *fm = _("File Manager", "Gerenciador de Arquivos");
	char *t = mdi_maximized(&md) && w ? fmt("%s - [%s]", fm, w->name) : strdup(fm);
	if (!last || strcmp(t, last)) { ui_title(win, t); setstr(&last, t); }
	free(t);
	mb.x0 = mdi_maximized(&md) ? 21 : 3;
	mbar_draw(&mb, c);
	mdi_draw_box(&md, c);
	if (show_tools) tools_draw(c);
	mdi_draw(&md, c);
	if (show_status) status_draw(c);
}
static void resized(struct uiwin *u) { if (win) { mdi_resized(&md); for (int i = 0; i < md.n; i++) view_clamp(fw(i)); } }
static void closed(struct uiwin *u) { act(A_EXIT); }
static void sized(struct mdi_win *g) { view_clamp((struct fwin *)g); }
static void changed(void) { ui_dirty(win); }
static const struct uiops ops = { .draw = draw, .button = button, .motion = motion, .wheel = wheel, .key = key, .close = closed, .resized = resized, .drag_over = drag_over, .dropped = dropped };

static int W0 = 860, H0 = 580;
static char *wins[20];
static int nwins;
static void conf_cb(const char *s, const char *k, const char *v) {
	bool on = atoi(v);
	if (!strcmp(s, "windows")) { if (nwins < 20) wins[nwins++] = strdup(v); return; }
	if (strcmp(s, "settings")) return;
	if (!strcmp(k, "toolbar")) show_tools = on; else if (!strcmp(k, "status")) show_status = on; else if (!strcmp(k, "drives")) show_drives = on; else if (!strcmp(k, "hidden")) show_hidden = on; else if (!strcmp(k, "save")) save_exit = on; else if (!strcmp(k, "expandable")) show_more = on;
	else if (!strcmp(k, "confirm-trash")) conf_trash = on; else if (!strcmp(k, "confirm-delete")) conf_delete = on; else if (!strcmp(k, "confirm-mouse")) conf_mouse = on; else if (!strcmp(k, "confirm-replace")) conf_replace = on;
	else if (!strcmp(k, "size")) { int a, b; if (sscanf(v, "%dx%d", &a, &b) == 2 && a >= 300 && b >= 200 && a < 16000 && b < 16000) { W0 = a; H0 = b; } }
}
static void restore(char *s) {
	int v[10], n = 0;
	char *p = strchr(s, '|');
	if (!p) return;
	*p++ = 0;
	while (n < 10 && p) { v[n++] = atoi(p); p = strchr(p, '|'); if (p) p++; }
	if (n < 10) return;
	GFile *f = g_file_new_for_uri(s);
	if (g_file_is_native(f) && !g_file_query_exists(f, NULL)) { g_object_unref(f); return; }
	struct fwin *w = win_new();
	w->view = v[0] > 2 || v[0] < 0 ? 0 : v[0]; w->sort = v[1] > 3 || v[1] < 0 ? 0 : v[1]; w->desc = v[2]; w->panes = v[3] > 2 || v[3] < 0 ? 0 : v[3]; w->split = v[4];
	w->x = v[5]; w->y = v[6]; w->w = v[7]; w->h = v[8]; w->st = v[9] < 0 || v[9] > 2 ? 0 : v[9];
	w->focus = w->panes == P_TREE ? 0 : 1;
	fm_goto(w, f, NULL);
	mdi_clamp(&md, &w->m);
	g_object_unref(f);
}
static void reconf(const char *f) { if (win) { for (int i = 0; i < md.n; i++) fw(i)->colw = 0; ui_dirty(win); } }

int main(int argc, char **argv) {
	if (argc == 5 && !strcmp(argv[1], "--thumb")) return thumb_make(argv[2], argv[3], atoi(argv[4]));
	bool select = false, props = false;
	int a = 1;
	if (argc > 1 && !strcmp(argv[1], "--select")) { select = true; a++; }
	else if (argc > 1 && !strcmp(argv[1], "--props")) { select = props = true; a++; }
	else if (argc > 1 && !strncmp(argv[1], "--", 2)) { fprintf(stderr, "uso: w31-fileman [--select | --props] [pasta ou arquivo...]\n"); return 2; }
	if (!ui_init("w31-fileman")) return 1;
	signal(SIGCHLD, SIG_DFL); // o GSubprocess espera pelos filhos
	char *p = config_path("fileman.ini");
	ini_read(p, conf_cb);
	free(p);
	drives_init();
	win = ui_open(&ops, NULL, _("File Manager", "Gerenciador de Arquivos"), W0, H0, NULL, false);
	md.win = mb.w = win;
	md.draw = view_draw; md.icon = view_icon; md.menu = ctl_menu; md.sized = sized; md.changed = changed;
	md.sort_icons = true;
	bars();
	ui_on_config(reconf);
	visiting = a < argc;
	for (; a < argc; a++) {
		GFile *f = g_file_new_for_commandline_arg(argv[a]);
		bool dir = !g_file_is_native(f) || g_file_query_file_type(f, 0, NULL) == G_FILE_TYPE_DIRECTORY;
		GFile *up = select || !dir ? g_file_get_parent(f) : NULL;
		char *u = g_file_get_uri(f);
		struct fwin *w = fm_open(up ? up : f, up ? u : NULL);
		if (argc - a == 1 && md.n == 1) w->st = MDI_MAX;
		g_free(u);
		if (up) g_object_unref(up);
		g_object_unref(f);
	}
	if (!visiting && save_exit) for (int i = 0; i < nwins; i++) restore(wins[i]);
	if (!md.n) { GFile *h = g_file_new_for_path(g_get_home_dir()); fm_open(h, NULL); g_object_unref(h); }
	mdi_arrange_icons(&md);
	if (props) g_timeout_add(400, (GSourceFunc)(void (*)(void))act, GINT_TO_POINTER(A_PROPS));
	ui_run();
	return 0;
}
