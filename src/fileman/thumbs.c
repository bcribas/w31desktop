// Miniaturas no cache comum do freedesktop (~/.cache/thumbnails), o mesmo do Nautilus.
// Quem abre os arquivos sao processos a parte: imagens pelo gdk-pixbuf; o resto pelos thumbnailers instalados, dentro do bwrap.
#include <gdk-pixbuf/gdk-pixbuf.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>
#include "fm.h"
#include "png.h"

enum { JOBS = 3, KEEP = 600 };
struct job { char *uri, *path, *out, *tmp, *type; gint64 mtime; int px; };
static GQueue queue = G_QUEUE_INIT;
static int running;
static GHashTable *bad;      // uri: falhou nesta sessao
static GHashTable *busy;     // uri: na fila ou sendo feita
static GHashTable *mem;      // uri:mtime:px -> cairo_surface_t*
static GHashTable *makers;   // tipo MIME -> Exec do thumbnailer

static void job_free(struct job *j) { g_free(j->uri); g_free(j->path); g_free(j->out); g_free(j->tmp); g_free(j->type); g_free(j); }
void thumb_forget(void) { struct job *j; while ((j = g_queue_pop_head(&queue))) { g_hash_table_remove(busy, j->uri); job_free(j); } }

static void makers_load(void) {
	makers = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
	GDir *d = g_dir_open("/usr/share/thumbnailers", 0, NULL);
	const char *n;
	while (d && (n = g_dir_read_name(d))) {
		char *p = g_build_filename("/usr/share/thumbnailers", n, NULL);
		GKeyFile *k = g_key_file_new();
		if (g_str_has_suffix(n, ".thumbnailer") && g_key_file_load_from_file(k, p, 0, NULL)) {
			char *ex = g_key_file_get_string(k, "Thumbnailer Entry", "Exec", NULL), *try = g_key_file_get_string(k, "Thumbnailer Entry", "TryExec", NULL), **t = g_key_file_get_string_list(k, "Thumbnailer Entry", "MimeType", NULL, NULL);
			if (ex && (!try || cmd_has(try))) for (int i = 0; t && t[i]; i++) g_hash_table_insert(makers, g_strdup(t[i]), g_strdup(ex));
			g_free(ex); g_free(try); g_strfreev(t);
		}
		g_key_file_unref(k);
		g_free(p);
	}
	if (d) g_dir_close(d);
}
// O PNG do cache, lido e gravado aqui mesmo: o gdk-pixbuf deixaria no Gerenciador de Arquivos uma linha de execucao que acorda duas vezes por segundo para sempre.
enum { MAXPNG = 16 << 20 };
static bool slurp(const char *path, char **b, gsize *n) { struct stat st; return !stat(path, &st) && S_ISREG(st.st_mode) && st.st_size <= MAXPNG && g_file_get_contents(path, b, n, NULL); }
struct src { const char *b; gsize n, at; };
static cairo_status_t feed(void *d, unsigned char *o, unsigned n) { struct src *s = d; if (n > s->n - s->at) return CAIRO_STATUS_READ_ERROR; memcpy(o, s->b + s->at, n); s->at += n; return CAIRO_STATUS_SUCCESS; }
static cairo_surface_t *load(const char *png, gint64 mtime, int px) { // NULL se nao houver ou se o arquivo mudou depois
	char *b = NULL, *m = NULL;
	gsize n = 0;
	cairo_surface_t *p = NULL, *c = NULL;
	if (!slurp(png, &b, &n) || !png_ok((guchar *)b, n)) goto out;
	m = thumb_text((guchar *)b, n, "Thumb::MTime");
	if (m && g_ascii_strtoll(m, NULL, 10) != mtime) goto out;
	struct src s = { b, n, 0 };
	p = cairo_image_surface_create_from_png_stream(feed, &s);
	if (cairo_surface_status(p)) goto out;
	int w = cairo_image_surface_get_width(p), h = cairo_image_surface_get_height(p);
	double k = fmin(1, (double)px / (w > h ? w : h));
	int W = w * k < 1 ? 1 : (int)(w * k), H = h * k < 1 ? 1 : (int)(h * k);
	c = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, W, H);
	cairo_t *cr = cairo_create(c);
	cairo_scale(cr, (double)W / w, (double)H / h);
	cairo_set_source_surface(cr, p, 0, 0);
	cairo_pattern_set_filter(cairo_get_source(cr), k < 1 ? CAIRO_FILTER_GOOD : CAIRO_FILTER_NEAREST);
	cairo_pattern_set_extend(cairo_get_source(cr), CAIRO_EXTEND_PAD);
	cairo_paint(cr);
	cairo_destroy(cr);
out:
	if (p) cairo_surface_destroy(p);
	g_free(b); g_free(m);
	return c;
}
// Processo filho: le a imagem e grava o PNG no formato do cache
int thumb_make(const char *in, const char *out, int px) {
	struct rlimit cpu = { 20, 20 }, mem = { 4ul << 30, 4ul << 30 };
	setrlimit(RLIMIT_CPU, &cpu);
#ifndef __SANITIZE_ADDRESS__ // o ASan reserva muito mais que isso
	setrlimit(RLIMIT_DATA, &mem);
#else
	(void)mem;
#endif
	GError *e = NULL;
	int w = 0, h = 0;
	gdk_pixbuf_get_file_info(in, &w, &h);
	GdkPixbuf *p = w > px || h > px || !w ? gdk_pixbuf_new_from_file_at_size(in, px, px, &e) : gdk_pixbuf_new_from_file(in, &e), *r = p ? gdk_pixbuf_apply_embedded_orientation(p) : NULL;
	return r && gdk_pixbuf_save(r, out, "png", &e, NULL) ? 0 : 1;
}
static void next(void);
static void done(GObject *o, GAsyncResult *r, gpointer d) {
	struct job *j = d;
	bool ok = g_subprocess_wait_check_finish(G_SUBPROCESS(o), r, NULL);
	char *b = NULL;
	gsize n = 0;
	char *mt = g_strdup_printf("%" G_GINT64_FORMAT, j->mtime), *t2 = g_strdup_printf("%s.w31", j->out);
	GByteArray *p = ok && slurp(j->tmp, &b, &n) ? thumb_tag((guchar *)b, n, j->uri, mt) : NULL;
	g_free(b);
	if (p) { // grava com a data do arquivo, para saber quando refazer
		char *dir = g_path_get_dirname(j->out);
		g_mkdir_with_parents(dir, 0700);
		g_free(dir);
		if (g_file_set_contents_full(t2, (char *)p->data, p->len, G_FILE_SET_CONTENTS_NONE, 0600, NULL)) rename(t2, j->out);
		g_byte_array_unref(p);
	} else g_hash_table_add(bad, g_strdup(j->uri));
	unlink(j->tmp);
	char *dir = g_path_get_dirname(j->tmp);
	rmdir(dir);
	g_free(dir); g_free(mt); g_free(t2);
	g_object_unref(o);
	g_hash_table_remove(busy, j->uri);
	job_free(j);
	running--;
	ui_dirty(win);
	next();
}
static void next(void) {
	while (running < JOBS && !g_queue_is_empty(&queue)) {
		struct job *j = g_queue_pop_head(&queue);
		GPtrArray *a = g_ptr_array_new_with_free_func(g_free);
		char *dir = g_dir_make_tmp("w31-thumb-XXXXXX", NULL), px[8];
		snprintf(px, sizeof px, "%d", j->px);
		if (!dir) { g_ptr_array_unref(a); g_hash_table_remove(busy, j->uri); job_free(j); continue; }
		j->tmp = g_build_filename(dir, "t.png", NULL);
		const char *mk = g_hash_table_lookup(makers, j->type);
#define A(s) g_ptr_array_add(a, g_strdup(s))
		if (g_str_has_prefix(j->type, "image/")) { A("/proc/self/exe"); A("--thumb"); A(j->path); A(j->tmp); A(px); }
		else if (mk && cmd_has("bwrap")) { // sem rede, sem ver mais nada do usuario alem do proprio arquivo
			const char *const box[] = { "bwrap", "--ro-bind", "/usr", "/usr", "--symlink", "usr/bin", "/bin", "--symlink", "usr/lib", "/lib", "--symlink", "usr/lib64", "/lib64", "--ro-bind-try", "/etc/ld.so.cache", "/etc/ld.so.cache",
				"--ro-bind-try", "/etc/fonts", "/etc/fonts", "--ro-bind-try", "/etc/alternatives", "/etc/alternatives", "--ro-bind-try", "/var/cache/fontconfig", "/var/cache/fontconfig", "--proc", "/proc", "--dev", "/dev", "--tmpfs", "/tmp",
				"--setenv", "HOME", "/tmp", "--unshare-all", "--die-with-parent", "--new-session", "--ro-bind", NULL };
			for (int i = 0; box[i]; i++) A(box[i]);
			const char *ext = strrchr(j->path, '.');
			char *in = g_strdup_printf("/tmp/in%s", ext && !strchr(ext, '/') ? ext : ""), *uri = g_filename_to_uri(in, NULL, NULL), **w = NULL;
			A(j->path); A(in); A("--bind"); A(dir); A("/tmp/out");
			if (g_shell_parse_argv(mk, NULL, &w, NULL)) for (int i = 0; w[i]; i++) {
				if (!strcmp(w[i], "%i")) A(in); else if (!strcmp(w[i], "%u")) A(uri); else if (!strcmp(w[i], "%o")) A("/tmp/out/t.png"); else if (!strcmp(w[i], "%s")) A(px); else A(w[i]);
			}
			g_strfreev(w); g_free(in); g_free(uri);
		}
		g_ptr_array_add(a, NULL);
		if (a->len > 1 && !strcmp(a->pdata[0], "/proc/self/exe")) { g_free(a->pdata[0]); a->pdata[0] = g_file_read_link("/proc/self/exe", NULL); }
		GSubprocess *p = a->len > 1 ? g_subprocess_newv((const char *const *)a->pdata, G_SUBPROCESS_FLAGS_STDOUT_SILENCE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL) : NULL;
		g_ptr_array_unref(a);
		if (p) { running++; g_subprocess_wait_check_async(p, NULL, done, j); }
		else { g_hash_table_add(bad, g_strdup(j->uri)); g_hash_table_remove(busy, j->uri); rmdir(dir); job_free(j); }
		g_free(dir);
	}
}
cairo_surface_t *thumb_get(struct ent *e, int px, bool *pending) {
	*pending = false;
	if (e->dir || !e->type || !g_file_is_native(e->f) || e->size == 0) return NULL;
	if (!makers) { makers_load(); bad = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL); busy = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL); mem = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, (GDestroyNotify)cairo_surface_destroy); }
	if (!g_str_has_prefix(e->type, "image/") && !g_hash_table_contains(makers, e->type)) return NULL;
	if (g_str_has_prefix(e->type, "image/") && e->size > (200 << 20)) return NULL;
	char *uri = g_file_get_uri(e->f), *key = g_strdup_printf("%s:%" G_GINT64_FORMAT ":%d", uri, e->mtime, px);
	cairo_surface_t *s = g_hash_table_lookup(mem, key);
	if (!s && !g_hash_table_contains(bad, uri)) {
		int big = px > 128 ? 256 : 128;
		char *sum = g_compute_checksum_for_string(G_CHECKSUM_MD5, uri, -1), *name = g_strconcat(sum, ".png", NULL), *out = g_build_filename(g_get_user_cache_dir(), "thumbnails", big == 256 ? "large" : "normal", name, NULL);
		if ((s = load(out, e->mtime, px))) {
			if (g_hash_table_size(mem) > KEEP) g_hash_table_remove_all(mem);
			g_hash_table_insert(mem, g_strdup(key), s);
		} else {
			if (g_hash_table_add(busy, g_strdup(uri))) {
				struct job *j = g_new0(struct job, 1);
				*j = (struct job){ g_strdup(uri), g_file_get_path(e->f), g_strdup(out), NULL, g_strdup(e->type), e->mtime, big };
				g_queue_push_tail(&queue, j);
				next();
			}
			*pending = true;
		}
		g_free(sum); g_free(name); g_free(out);
	}
	g_free(uri); g_free(key);
	return s ? cairo_surface_reference(s) : NULL;
}
