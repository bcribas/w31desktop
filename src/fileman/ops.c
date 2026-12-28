// Operacoes com arquivos: uma thread por operacao; perguntas e progresso na thread da interface.
#include <errno.h>
#include <sys/stat.h>
#include "fm.h"

#define NF G_FILE_QUERY_INFO_NOFOLLOW_SYMLINKS
#define ATTR "standard::name,standard::display-name,standard::type,standard::size,standard::is-symlink,time::modified,id::filesystem,id::file,trash::orig-path"
enum ans { A_NONE, A_YES, A_ALL, A_SKIP, A_SKIPALL, A_OTHER, A_CANCEL };
enum ask { Q_FILE = 1, Q_MERGE, Q_ERROR, Q_NOTRASH };
struct op {
	enum opkind k;
	GList *src;
	GFile *dst;               // a pasta de destino
	GList *names;             // destinos exatos, na ordem de src (renomear)
	GCancellable *can;
	GMutex mu; GCond cv;
	// progresso (mu)
	char *now;
	guint64 done, total, files, cur;
	bool scan, over;
	gint64 start;
	// pergunta (mu)
	int q; char *qa, *qb, *qnew; GFile *qsrc, *qdst; enum ans ans;
	enum ans file_all, merge_all, err_all, trash_all; // "para todos"
	GPtrArray *from, *to;     // o que foi feito, para desfazer
	bool undoing, failed;
	struct dlg *d, *ask;
	guint tick;
};
static int running;
bool op_busy(void) { return running > 0; }

// ---- desfazer

struct undo { enum opkind k; bool rename, created; GPtrArray *from, *to; };
static GPtrArray *undos;
static void undo_free(void *p) { struct undo *u = p; g_ptr_array_unref(u->from); g_ptr_array_unref(u->to); g_free(u); }
static void undo_push(struct undo u) {
	if (!undos) undos = g_ptr_array_new_with_free_func(undo_free);
	if (undos->len >= 50) g_ptr_array_remove_index(undos, 0);
	g_ptr_array_add(undos, g_memdup2(&u, sizeof u));
}
void undo_created(GFile *f) {
	struct undo u = { OP_COPY, false, true, g_ptr_array_new_with_free_func(g_object_unref), g_ptr_array_new_with_free_func(g_object_unref) };
	g_ptr_array_add(u.to, g_object_ref(f));
	undo_push(u);
}
const char *undo_label(void) {
	if (!undos || !undos->len) return NULL;
	struct undo *u = undos->pdata[undos->len - 1];
	return u->rename ? _("&Undo Rename", "&Desfazer Renomear") : u->created ? _("&Undo New", "&Desfazer Novo") : u->k == OP_COPY ? _("&Undo Copy", "&Desfazer Copiar") : u->k == OP_MOVE ? _("&Undo Move", "&Desfazer Mover") : u->k == OP_TRASH ? _("&Undo Delete", "&Desfazer Excluir") : _("&Undo", "&Desfazer");
}

// ---- thread: perguntar e esperar

static gboolean show_ask(gpointer p);
static enum ans ask(struct op *o, int q, const char *a, const char *b, GFile *src, GFile *dst) {
	g_mutex_lock(&o->mu);
	o->q = q; o->ans = A_NONE;
	g_free(o->qa); g_free(o->qb); g_free(o->qnew);
	o->qa = g_strdup(a); o->qb = g_strdup(b); o->qnew = NULL;
	o->qsrc = src; o->qdst = dst;
	gint64 t = g_get_monotonic_time();
	g_idle_add(show_ask, o);
	while (o->ans == A_NONE) g_cond_wait(&o->cv, &o->mu);
	o->start += g_get_monotonic_time() - t; // o tempo parado na pergunta nao conta na estimativa
	enum ans r = o->ans;
	g_mutex_unlock(&o->mu);
	if (r == A_CANCEL) g_cancellable_cancel(o->can);
	return r;
}
static bool stop(struct op *o) { return g_cancellable_is_cancelled(o->can); }
static bool oops(struct op *o, GFile *f, GError *e) { // true: tentar de novo
	if (stop(o) || g_error_matches(e, G_IO_ERROR, G_IO_ERROR_CANCELLED)) return false;
	o->failed = true;
	if (o->err_all) return false;
	char *n = path_str(f);
	enum ans r = ask(o, Q_ERROR, n, e->message, NULL, NULL);
	free(n);
	if (r == A_SKIPALL) o->err_all = A_SKIPALL;
	return r == A_YES;
}
static void note(struct op *o, GFile *f, guint64 cur) {
	char *b = g_file_get_basename(f);
	g_mutex_lock(&o->mu);
	g_free(o->now);
	o->now = g_filename_display_name(b);
	o->cur = cur;
	g_mutex_unlock(&o->mu);
	g_free(b);
}
static void log_(struct op *o, GFile *from, GFile *to) { g_ptr_array_add(o->from, g_object_ref(from)); g_ptr_array_add(o->to, g_object_ref(to)); }

// ---- thread: o trabalho

GFile *free_name(GFile *dir, const char *name, bool copy) { // "foto.jpg" -> "foto (2).jpg"; copy: "foto (copy).jpg" primeiro
	const char *dot = strrchr(name, '.');
	if (dot && dot > name + 4 && !strncmp(dot - 4, ".tar", 4)) dot -= 4;
	if (!dot || dot == name) dot = name + strlen(name);
	for (int i = copy ? 1 : 0; i < 10000; i++) {
		char *n = i == 0 ? g_strdup(name) : i == 1 ? g_strdup_printf("%.*s (%s)%s", (int)(dot - name), name, _("copy", "cópia"), dot) : g_strdup_printf("%.*s (%d)%s", (int)(dot - name), name, i, dot);
		if (i == 1 && !copy) { g_free(n); continue; }
		GFile *f = g_file_get_child(dir, n);
		GFileInfo *in = g_file_query_info(f, "standard::type", NF, NULL, NULL);
		g_free(n);
		if (!in) return f;
		g_object_unref(in);
		g_object_unref(f);
	}
	return g_file_get_child(dir, name);
}
static void scan(struct op *o, GFile *f) {
	GFileInfo *in = stop(o) ? NULL : g_file_query_info(f, "standard::type,standard::size", NF, o->can, NULL);
	if (!in) return;
	g_mutex_lock(&o->mu);
	o->total += g_file_info_get_size(in) + 4096;
	o->files++;
	g_mutex_unlock(&o->mu);
	if (g_file_info_get_file_type(in) == G_FILE_TYPE_DIRECTORY) {
		GFileEnumerator *en = g_file_enumerate_children(f, "standard::name", NF, o->can, NULL);
		GFile *k;
		while (en && g_file_enumerator_iterate(en, NULL, &k, o->can, NULL) && k) scan(o, k);
		if (en) g_object_unref(en);
	}
	g_object_unref(in);
}
static void step(struct op *o, guint64 n) { g_mutex_lock(&o->mu); o->done += n + 4096; o->cur = 0; g_mutex_unlock(&o->mu); }
static void progress(goffset cur, goffset total, gpointer p) { struct op *o = p; g_mutex_lock(&o->mu); o->cur = cur; g_mutex_unlock(&o->mu); }

static bool wipe(struct op *o, GFile *f) { // apaga de verdade, com tudo dentro
	bool ok = true;
	if (stop(o)) return false;
	note(o, f, 0);
	if (!g_file_has_uri_scheme(f, "trash") && g_file_query_file_type(f, NF, o->can) == G_FILE_TYPE_DIRECTORY) {
		GFileEnumerator *en = g_file_enumerate_children(f, "standard::name", NF, o->can, NULL);
		GPtrArray *ks = g_ptr_array_new_with_free_func(g_object_unref);
		GFile *k;
		while (en && g_file_enumerator_iterate(en, NULL, &k, o->can, NULL) && k) g_ptr_array_add(ks, g_object_ref(k));
		if (en) g_object_unref(en);
		for (guint i = 0; i < ks->len; i++) ok &= wipe(o, ks->pdata[i]);
		g_ptr_array_unref(ks);
	}
	while (ok) {
		GError *e = NULL;
		if (g_file_delete(f, o->can, &e)) { step(o, 0); return true; }
		bool again = oops(o, f, e);
		g_error_free(e);
		if (!again) return false;
	}
	return false;
}
static bool copy_one(struct op *o, GFile *src, GFile *dst, GFileInfo *in, bool over) { // arquivo ou arvore, para um destino livre (ou arquivo a substituir)
	if (stop(o)) return false;
	note(o, src, 0);
	bool ok = true;
	if (g_file_info_get_file_type(in) == G_FILE_TYPE_DIRECTORY) {
		for (;;) {
			GError *e = NULL;
			if (g_file_make_directory(dst, o->can, &e)) break;
			bool again = oops(o, dst, e);
			g_error_free(e);
			if (!again) return false;
		}
		GError *e = NULL;
		GFileEnumerator *en = g_file_enumerate_children(src, ATTR, NF, o->can, &e);
		if (!en) { oops(o, src, e); g_error_free(e); return false; }
		GFileInfo *ki;
		GFile *k;
		while (!stop(o) && g_file_enumerator_iterate(en, &ki, &k, o->can, NULL) && k) {
			GFile *t = g_file_get_child(dst, g_file_info_get_name(ki));
			ok &= copy_one(o, k, t, ki, false);
			g_object_unref(t);
		}
		g_object_unref(en);
		g_file_copy_attributes(src, dst, G_FILE_COPY_NOFOLLOW_SYMLINKS | G_FILE_COPY_ALL_METADATA, o->can, NULL); // depois do conteudo: a data da pasta
		step(o, g_file_info_get_size(in));
		return ok && !stop(o);
	}
	for (;;) {
		GError *e = NULL;
		if (g_file_copy(src, dst, G_FILE_COPY_NOFOLLOW_SYMLINKS | G_FILE_COPY_ALL_METADATA | (over ? G_FILE_COPY_OVERWRITE : 0), o->can, progress, o, &e)) { step(o, g_file_info_get_size(in)); return true; }
		if (stop(o) && !over) g_file_delete(dst, NULL, NULL); // cancelado no meio: nao deixar um pedaco com cara de inteiro
		bool again = oops(o, src, e);
		g_error_free(e);
		if (!again) { step(o, g_file_info_get_size(in)); return false; }
	}
}
static bool same_file(GFileInfo *a, GFileInfo *b) {
	const char *x = g_file_info_get_attribute_string(a, "id::file"), *y = g_file_info_get_attribute_string(b, "id::file");
	return x && y && !strcmp(x, y);
}
static bool transfer(struct op *o, GFile *src, GFile *dst, bool exact) {
	GError *e = NULL;
	if (stop(o)) return false;
	note(o, src, 0);
	GFileInfo *in = g_file_query_info(src, ATTR, NF, o->can, &e), *old;
	if (!in) { oops(o, src, e); g_error_free(e); return false; }
	bool dir = g_file_info_get_file_type(in) == G_FILE_TYPE_DIRECTORY, over = false, ok = false;
	GFile *to = g_object_ref(dst), *up = g_file_get_parent(dst);
	if (dir && (g_file_equal(src, up ? up : dst) || g_file_has_prefix(dst, src))) {
		e = g_error_new_literal(G_IO_ERROR, G_IO_ERROR_FAILED, _("A folder cannot go inside itself.", "Uma pasta não cabe dentro dela mesma."));
		if (o->k != OP_LINK) { oops(o, src, e); g_error_free(e); goto out; }
		g_clear_error(&e);
	}
	if ((old = g_file_query_info(to, ATTR, NF, o->can, NULL))) {
		bool odir = g_file_info_get_file_type(old) == G_FILE_TYPE_DIRECTORY, same = g_file_equal(src, to) || (same_file(in, old) && !exact);
		enum ans a = A_OTHER;
		if (same && o->k == OP_MOVE) { g_object_unref(old); ok = true; goto out; }
		if (exact && same_file(in, old)) { g_object_unref(old); goto go; } // so maiusculas: "Foto" -> "foto" num disco FAT
		if (!same) {
			enum ans *all = dir && odir ? &o->merge_all : &o->file_all;
			char *b = g_file_get_basename(to);
			a = *all ? *all : conf_replace || dir != odir ? ask(o, dir && odir ? Q_MERGE : Q_FILE, b, dir == odir ? "" : "!", src, to) : A_YES;
			g_free(b);
			if (a == A_ALL) a = *all = A_YES;
			if (a == A_SKIPALL) a = *all = A_SKIP;
			if (a == A_YES && dir != odir) a = A_OTHER; // pasta no lugar de arquivo (ou o contrario): nunca substituir
		}
		if (a == A_YES && dir && odir) { // junta as pastas
			GFileEnumerator *en = g_file_enumerate_children(src, "standard::name", NF, o->can, NULL);
			GPtrArray *ks = g_ptr_array_new_with_free_func(g_object_unref);
			GFile *k;
			while (en && g_file_enumerator_iterate(en, NULL, &k, o->can, NULL) && k) g_ptr_array_add(ks, g_object_ref(k));
			if (en) g_object_unref(en);
			ok = true;
			for (guint i = 0; i < ks->len; i++) {
				char *b = g_file_get_basename(ks->pdata[i]);
				GFile *t = g_file_get_child(to, b);
				ok &= transfer(o, ks->pdata[i], t, false);
				g_object_unref(t);
				g_free(b);
			}
			g_ptr_array_unref(ks);
			if (ok && o->k == OP_MOVE && !stop(o)) g_file_delete(src, NULL, NULL); // so sai se ficou vazia
			g_object_unref(old);
			goto out;
		}
		g_object_unref(old);
		if (a == A_SKIP || a == A_CANCEL) { step(o, g_file_info_get_size(in)); goto out; }
		if (a == A_OTHER) {
			char *b = o->qnew && !same ? g_strdup(o->qnew) : g_file_get_basename(to);
			GFile *n = up ? free_name(up, b, same) : g_object_ref(to);
			g_free(b);
			g_object_unref(to);
			to = n;
		} else over = true;
	}
go:
	if (o->k == OP_LINK) {
		char *p = g_file_get_path(src);
		while (p && !ok) {
			if (g_file_make_symbolic_link(to, p, o->can, &e)) ok = true;
			else { bool again = oops(o, to, e); g_clear_error(&e); if (!again) break; }
		}
		g_free(p);
	} else if (o->k == OP_MOVE || o->k == OP_RESTORE) {
		for (;;) {
			if (g_file_move(src, to, G_FILE_COPY_NOFOLLOW_SYMLINKS | G_FILE_COPY_ALL_METADATA | G_FILE_COPY_NO_FALLBACK_FOR_MOVE | (over ? G_FILE_COPY_OVERWRITE : 0), o->can, NULL, NULL, &e)) { ok = true; step(o, g_file_info_get_size(in)); break; }
			if (e->domain == G_IO_ERROR && (e->code == G_IO_ERROR_NOT_SUPPORTED || e->code == G_IO_ERROR_WOULD_RECURSE)) { // outro disco: copia e depois apaga
				g_clear_error(&e);
				ok = copy_one(o, src, to, in, over);
				if (ok) { enum opkind k = o->k; ok = wipe(o, src); o->k = k; }
				break;
			}
			bool again = oops(o, src, e);
			g_clear_error(&e);
			if (!again) break;
		}
	} else ok = copy_one(o, src, to, in, over);
	if (ok && !over) log_(o, src, to); // substituido nao volta: nao entra no desfazer
out:
	g_object_unref(in);
	g_object_unref(to);
	if (up) g_object_unref(up);
	return ok;
}
static void trash(struct op *o, GFile *f) {
	GError *e = NULL;
	if (stop(o)) return;
	note(o, f, 0);
	if (g_file_trash(f, o->can, &e)) { log_(o, f, f); step(o, 0); return; }
	bool ns = g_error_matches(e, G_IO_ERROR, G_IO_ERROR_NOT_SUPPORTED);
	if (ns) { // pendrive ou rede sem lixeira
		char *n = path_str(f);
		enum ans a = o->trash_all ? o->trash_all : ask(o, Q_NOTRASH, n, "", NULL, NULL);
		free(n);
		if (a == A_ALL) a = o->trash_all = A_YES;
		if (a == A_YES) wipe(o, f);
	} else if (oops(o, f, e)) trash(o, f);
	g_error_free(e);
}
static void restore(struct op *o, GFile *f) {
	GFileInfo *in = g_file_query_info(f, "trash::orig-path", NF, o->can, NULL);
	const char *p = in ? g_file_info_get_attribute_byte_string(in, "trash::orig-path") : NULL;
	if (p) {
		GFile *t = g_file_new_for_path(p), *up = g_file_get_parent(t);
		if (up) { g_file_make_directory_with_parents(up, NULL, NULL); g_object_unref(up); }
		transfer(o, f, t, false);
		g_object_unref(t);
	}
	if (in) g_object_unref(in);
}
static char *fsid(GFile *f) {
	GFileInfo *in = g_file_query_info(f, "id::filesystem", 0, NULL, NULL);
	char *r = in ? g_strdup(g_file_info_get_attribute_string(in, "id::filesystem")) : NULL;
	if (in) g_object_unref(in);
	return r;
}
static gboolean finished(gpointer p);
static gpointer work(gpointer p) {
	struct op *o = p;
	bool count = o->k == OP_COPY || o->k == OP_DELETE;
	if (o->k == OP_MOVE && o->src && o->dst) { // entre discos: vale medir antes
		GFile *up = g_file_get_parent(o->src->data);
		char *a = up ? fsid(up) : NULL, *b = fsid(o->dst);
		count = !a || !b || strcmp(a, b);
		g_free(a); g_free(b);
		if (up) g_object_unref(up);
	}
	if (count) { o->scan = true; for (GList *l = o->src; l; l = l->next) scan(o, l->data); o->scan = false; }
	else o->total = g_list_length(o->src) * 4096;
	o->start = g_get_monotonic_time();
	GList *nm = o->names;
	for (GList *l = o->src; l && !stop(o); l = l->next) {
		if (o->k == OP_TRASH) trash(o, l->data);
		else if (o->k == OP_DELETE) wipe(o, l->data);
		else if (o->k == OP_RESTORE) restore(o, l->data);
		else if (nm) { transfer(o, l->data, nm->data, true); nm = nm->next; }
		else {
			char *b = g_file_get_basename(l->data);
			if (!g_file_is_native(l->data) && g_file_is_native(o->dst)) { // na rede o nome interno pode nao ser o que se ve
				GFileInfo *in = g_file_query_info(l->data, "standard::copy-name", NF, NULL, NULL);
				const char *cn = in ? g_file_info_get_attribute_string(in, "standard::copy-name") : NULL;
				if (cn && *cn && !strchr(cn, '/')) { g_free(b); b = g_strdup(cn); }
				if (in) g_object_unref(in);
			}
			GFile *t = g_file_get_child(o->dst, b);
			transfer(o, l->data, t, false);
			g_object_unref(t);
			g_free(b);
		}
	}
	g_idle_add(finished, o);
	return NULL;
}

// ---- interface: progresso e perguntas

enum { F_NOW = 10, F_BAR, F_LEFT, F_NEW = 20, F_REPLACE, F_ALLB, F_SKIP, F_SKIPALL, F_REN };
static void answer(struct op *o, enum ans a) {
	g_mutex_lock(&o->mu);
	o->ans = a;
	g_cond_signal(&o->cv);
	g_mutex_unlock(&o->mu);
}
static void prog_cb(struct dlg *d, int id) {
	struct op *o = d->data;
	if (id == ID_CANCEL) { g_cancellable_cancel(o->can); dlg_settext(d, F_LEFT, _("Stopping...", "Parando...")); dlg_enable(d, ID_CANCEL, false); }
}
static void prog_open(struct op *o) {
	static const char *const en[] = { "Copying", "Moving", "Creating Shortcuts", "Deleting", "Deleting", "Restoring" }, *const pt[] = { "Copiando", "Movendo", "Criando Atalhos", "Excluindo", "Apagando", "Restaurando" };
	struct dlg *d = o->d = dlg_open(win, _(en[o->k], pt[o->k]), 420, 128, prog_cb, o);
	dlg_add(d, CT_LABEL, F_NOW, 16, 14, 388, 18, "");
	struct ctl *k = dlg_add(d, CT_PROGRESS, F_BAR, 16, 38, 388, 22, "");
	k->max = 1000;
	dlg_add(d, CT_LABEL, F_LEFT, 16, 66, 388, 18, "");
	dlg_add(d, CT_BUTTON, ID_CANCEL, 168, 92, 84, 26, _("Cancel", "Cancelar"));
}
static gboolean tick(gpointer p) {
	struct op *o = p;
	g_mutex_lock(&o->mu);
	bool asking = o->q && o->ans == A_NONE;
	g_mutex_unlock(&o->mu);
	if (asking) return G_SOURCE_CONTINUE;
	if (!o->d) prog_open(o); // so aparece se demorar mais que um instante
	g_mutex_lock(&o->mu);
	char *a = size_str(o->done + o->cur), *b = size_str(o->total), *t;
	double part = o->total ? (double)(o->done + o->cur) / o->total : 0, s = (g_get_monotonic_time() - o->start) / 1e6;
	if (part > 1) part = 1;
	if (o->scan) t = fmt(_("Preparing: %lu files, %s", "Preparando: %lu arquivos, %s"), (unsigned long)o->files, b);
	else if (o->k == OP_TRASH || o->k == OP_RESTORE || o->k == OP_LINK) t = strdup("");
	else {
		int left = part > .02 && s > 2 ? (int)(s / part - s) + 1 : 0;
		char *sp = size_str((guint64)(s > .5 ? (o->done + o->cur) / s : 0));
		t = !left ? fmt(_("%s of %s", "%s de %s"), a, b) : left < 90 ? fmt(_("%s of %s, %s/s, about %d s left", "%s de %s, %s/s, faltam uns %d s"), a, b, sp, left) : fmt(_("%s of %s, %s/s, about %d min left", "%s de %s, %s/s, faltam uns %d min"), a, b, sp, (left + 30) / 60);
		free(sp);
	}
	setstr(&dlg_get(o->d, F_NOW)->text, o->now ? o->now : "");
	dlg_get(o->d, F_BAR)->val = (int)(part * 1000);
	if (!g_cancellable_is_cancelled(o->can)) setstr(&dlg_get(o->d, F_LEFT)->text, t);
	g_mutex_unlock(&o->mu);
	free(a); free(b); free(t);
	ui_dirty(o->d->w);
	return G_SOURCE_CONTINUE;
}
static void ask_cb(struct dlg *d, int id) {
	struct op *o = d->data;
	static const struct { int id; enum ans a; } m[] = { { F_REPLACE, A_YES }, { ID_OK, A_YES }, { F_ALLB, A_ALL }, { F_SKIP, A_SKIP }, { F_SKIPALL, A_SKIPALL }, { F_REN, A_OTHER }, { ID_CANCEL, A_CANCEL } };
	for (size_t i = 0; i < sizeof m / sizeof *m; i++) if (m[i].id == id) {
		if (id == ID_OK && !dlg_get(d, ID_OK)) { // Enter num dialogo sem OK: o botao em foco ja responde; no campo de nome, renomeia
			if (!dlg_get(d, F_REN)) return;
			ask_cb(d, F_REN);
			return;
		}
		if (id == F_REN) {
			char *n = dlg_get(d, F_NEW)->text;
			if (!*n || strchr(n, '/')) return;
			o->qnew = g_strdup(n); // a thread esta parada esperando
		}
		o->ask = NULL;
		dlg_close(d);
		answer(o, m[i].a);
		return;
	}
}
static char *brief(GFile *f) {
	GFileInfo *in = g_file_query_info(f, "standard::size,standard::type,time::modified", NF, NULL, NULL);
	if (!in) return strdup("");
	GDateTime *t = g_file_info_get_modification_date_time(in), *l = t ? g_date_time_to_local(t) : NULL;
	char *s = size_str(g_file_info_get_size(in)), *w = l ? g_date_time_format(l, "%x %X") : g_strdup(""), *r = g_file_info_get_file_type(in) == G_FILE_TYPE_DIRECTORY ? strdup(w) : fmt("%s, %s", s, w);
	free(s); g_free(w);
	if (t) g_date_time_unref(t);
	if (l) g_date_time_unref(l);
	g_object_unref(in);
	return r;
}
static gboolean show_ask(gpointer p) {
	struct op *o = p;
	char *t;
	struct uiwin *over = o->d ? o->d->w : win;
	struct dlg *d;
	if (o->q == Q_ERROR) {
		d = dlg_open(over, _("Error", "Erro"), 440, 150, ask_cb, o);
		dlg_add(d, CT_LABEL, -1, 16, 12, 310, 18, o->qa);
		dlg_add(d, CT_TEXT, -1, 16, 36, 310, 100, o->qb);
		dlg_add(d, CT_BUTTON, ID_OK, 340, 12, 86, 26, _("&Retry", "&Repetir"));
		dlg_add(d, CT_BUTTON, F_SKIP, 340, 42, 86, 26, _("&Skip", "&Pular"));
		dlg_add(d, CT_BUTTON, F_SKIPALL, 340, 72, 86, 26, _("S&kip All", "Pular &Tudo"));
		dlg_add(d, CT_BUTTON, ID_CANCEL, 340, 102, 86, 26, _("Cancel", "Cancelar"));
	} else if (o->q == Q_NOTRASH) {
		d = dlg_open(over, _("Delete", "Excluir"), 440, 140, ask_cb, o);
		dlg_add(d, CT_LABEL, -1, 16, 12, 310, 18, o->qa);
		dlg_add(d, CT_TEXT, -1, 16, 40, 310, 80, _("This disk has no trash. Delete permanently?", "Este disco não tem lixeira. Apagar de vez?"));
		dlg_add(d, CT_BUTTON, F_REPLACE, 340, 12, 86, 26, _("&Delete", "&Apagar"));
		dlg_add(d, CT_BUTTON, F_ALLB, 340, 42, 86, 26, _("Delete &All", "Apagar &Tudo"));
		dlg_add(d, CT_BUTTON, F_SKIP, 340, 72, 86, 26, _("&Skip", "&Pular"));
		dlg_add(d, CT_BUTTON, ID_CANCEL, 340, 102, 86, 26, _("Cancel", "Cancelar"));
		d->focus = 5;
	} else {
		bool merge = o->q == Q_MERGE, mixed = *o->qb == '!';
		d = dlg_open(over, merge ? _("Folder Already There", "A Pasta Já Existe") : _("File Already There", "O Arquivo Já Existe"), 480, 230, ask_cb, o);
		GFile *up = g_file_get_parent(o->qdst);
		char *w = up ? path_str(up) : strdup("");
		t = fmt(merge ? _("\"%s\" already exists in %s. Put the files together?", "\"%s\" já existe em %s. Juntar os arquivos das duas?") : _("\"%s\" already exists in %s.", "\"%s\" já existe em %s."), o->qa, w);
		dlg_add(d, CT_TEXT, -1, 16, 12, 330, 50, t);
		free(t); free(w);
		if (up) g_object_unref(up);
		char *a = brief(o->qdst), *b = brief(o->qsrc);
		dlg_add(d, CT_LABEL, -1, 16, 66, 90, 18, _("Existing:", "O que está lá:"));
		dlg_add(d, CT_LABEL, -1, 112, 66, 240, 18, a);
		dlg_add(d, CT_LABEL, -1, 16, 86, 90, 18, _("New:", "O que chega:"));
		dlg_add(d, CT_LABEL, -1, 112, 86, 240, 18, b);
		free(a); free(b);
		dlg_add(d, CT_LABEL, -1, 16, 128, 90, 22, _("Ne&w name:", "&Outro nome:"));
		char *sug = NULL;
		if ((up = g_file_get_parent(o->qdst))) { GFile *f = free_name(up, o->qa, false); sug = g_file_get_basename(f); g_object_unref(f); g_object_unref(up); }
		dlg_add(d, CT_EDIT, F_NEW, 112, 128, 236, 22, sug ? sug : o->qa);
		g_free(sug);
		dlg_add(d, CT_BUTTON, F_REPLACE, 362, 12, 104, 26, merge ? _("&Merge", "&Juntar") : _("&Replace", "&Substituir"))->dis = mixed;
		dlg_add(d, CT_BUTTON, F_ALLB, 362, 42, 104, 26, merge ? _("Merge &All", "Juntar &Todas") : _("Replace &All", "Substituir &Todos"))->dis = mixed;
		dlg_add(d, CT_BUTTON, F_SKIP, 362, 78, 104, 26, _("&Skip", "&Pular"));
		dlg_add(d, CT_BUTTON, F_SKIPALL, 362, 108, 104, 26, _("S&kip All", "Pular To&dos"));
		dlg_add(d, CT_BUTTON, F_REN, 362, 144, 104, 26, _("Re&name", "&Renomear"));
		dlg_add(d, CT_BUTTON, ID_CANCEL, 362, 190, 104, 26, _("Cancel", "Cancelar"));
	}
	o->ask = d;
	return G_SOURCE_REMOVE;
}
static void touched(GPtrArray *a) { // as pastas dos arquivos mexidos
	GHashTable *seen = g_hash_table_new_full(g_file_hash, (GEqualFunc)g_file_equal, g_object_unref, NULL);
	for (guint i = 0; i < a->len; i++) { GFile *up = g_file_get_parent(a->pdata[i]); if (up && !g_hash_table_contains(seen, up)) { g_hash_table_add(seen, up); fm_changed(up); } else if (up) g_object_unref(up); }
	g_hash_table_destroy(seen);
}
static gboolean finished(gpointer p) {
	struct op *o = p;
	g_source_remove(o->tick);
	if (o->d) dlg_close(o->d);
	touched(o->from);
	touched(o->to);
	if (o->dst) fm_changed(o->dst);
	for (GList *l = o->src; l; l = l->next) { GFile *up = g_file_get_parent(l->data); if (up) { fm_changed(up); g_object_unref(up); } if (o->k == OP_DELETE && l == o->src && !up) break; }
	if (o->from->len && !o->undoing && o->k != OP_DELETE && o->k != OP_RESTORE) undo_push((struct undo){ o->k == OP_LINK ? OP_COPY : o->k, o->names != NULL && o->k == OP_MOVE, false, g_ptr_array_ref(o->from), g_ptr_array_ref(o->to) });
	g_ptr_array_unref(o->from); g_ptr_array_unref(o->to);
	g_list_free_full(o->src, g_object_unref);
	g_list_free_full(o->names, g_object_unref);
	if (o->dst) g_object_unref(o->dst);
	g_object_unref(o->can);
	g_free(o->now); g_free(o->qa); g_free(o->qb); g_free(o->qnew);
	g_mutex_clear(&o->mu); g_cond_clear(&o->cv);
	g_free(o);
	running--;
	ui_dirty(win);
	return G_SOURCE_REMOVE;
}
static void start(enum opkind k, GList *src, GFile *dst, GList *names, bool undoing) {
	if (!src) return;
	struct op *o = g_new0(struct op, 1);
	*o = (struct op){ .k = k, .src = src, .dst = dst ? g_object_ref(dst) : NULL, .names = names, .can = g_cancellable_new(), .undoing = undoing,
		.from = g_ptr_array_new_with_free_func(g_object_unref), .to = g_ptr_array_new_with_free_func(g_object_unref), .start = g_get_monotonic_time() };
	g_mutex_init(&o->mu); g_cond_init(&o->cv);
	running++;
	o->tick = g_timeout_add(400, tick, o);
	g_thread_unref(g_thread_new("op", work, o));
}
void op_run(enum opkind k, GList *src, GFile *dst) { start(k, src, dst, NULL, false); }
void op_named(enum opkind k, GFile *src, GFile *dst) { start(k, g_list_append(NULL, g_object_ref(src)), NULL, g_list_append(NULL, g_object_ref(dst)), false); }
void op_batch(GList *src, GList *dst) { start(OP_MOVE, src, NULL, dst, false); }

static GList *listed(GPtrArray *a, bool rev) { GList *l = NULL; for (guint i = 0; i < a->len; i++) l = g_list_prepend(l, g_object_ref(a->pdata[i])); return rev ? l : g_list_reverse(l); }
static void untrash(GPtrArray *orig) { // o mais recente da lixeira com aquele caminho de origem
	GFile *t = g_file_new_for_uri("trash:///");
	GFileEnumerator *en = g_file_enumerate_children(t, "standard::name,trash::orig-path,trash::deletion-date", NF, NULL, NULL);
	GHashTable *best = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_object_unref);
	GFileInfo *in;
	GFile *k;
	while (en && g_file_enumerator_iterate(en, &in, &k, NULL, NULL) && in) {
		const char *p = g_file_info_get_attribute_byte_string(in, "trash::orig-path"), *d = g_file_info_get_attribute_string(in, "trash::deletion-date");
		GFile *b = p ? g_hash_table_lookup(best, p) : NULL;
		if (!p || (b && g_strcmp0(g_object_get_data(G_OBJECT(b), "d"), d) >= 0)) continue;
		g_object_set_data_full(G_OBJECT(k), "d", g_strdup(d), g_free);
		g_hash_table_replace(best, g_strdup(p), g_object_ref(k));
	}
	if (en) g_object_unref(en);
	GList *l = NULL;
	for (guint i = 0; i < orig->len; i++) {
		char *p = g_file_get_path(orig->pdata[i]);
		GFile *f = p ? g_hash_table_lookup(best, p) : NULL;
		if (f) l = g_list_prepend(l, g_object_ref(f));
		g_free(p);
	}
	g_hash_table_destroy(best);
	g_object_unref(t);
	if (l) start(OP_RESTORE, l, NULL, NULL, true);
	else fm_error(_("Undo", "Desfazer"), _("The files are no longer in the trash.", "Os arquivos não estão mais na lixeira."));
}
void undo_run(void) {
	if (!undos || !undos->len) return;
	struct undo *u = g_ptr_array_steal_index(undos, undos->len - 1);
	if (u->k == OP_COPY) start(OP_TRASH, listed(u->to, true), NULL, NULL, true); // vai para a lixeira: se foi engano, ainda da para achar
	else if (u->k == OP_MOVE) start(OP_MOVE, listed(u->to, true), NULL, listed(u->from, true), true);
	else if (u->k == OP_TRASH) untrash(u->from);
	undo_free(u);
}
