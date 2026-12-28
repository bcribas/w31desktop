// Comandos externos: assincronos (GSubprocess) para nao travar a janela, ou esperando, para os rapidos.
#include <gio/gio.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"

struct job { struct dlg *d; bool owned; cmd_fn cb; void *data; struct job *next; };
static struct job *jobs;

void cmd_forget(struct dlg *d) { for (struct job *j = jobs; j; j = j->next) if (j->d == d) j->cb = NULL; }
static void finish(struct job *j, int st, char *out, char *err) {
	for (struct job **p = &jobs; *p; p = &(*p)->next) if (*p == j) { *p = j->next; break; }
	if (j->cb) j->cb(j->d, st, out ? out : (char[]){ 0 }, err ? err : (char[]){ 0 }, j->data);
	free(j);
}
static void done(GObject *o, GAsyncResult *r, gpointer data) {
	GSubprocess *p = G_SUBPROCESS(o);
	GBytes *b[2] = { NULL, NULL };
	char *t[2] = { NULL, NULL };
	GError *e = NULL;
	bool ok = g_subprocess_communicate_finish(p, r, &b[0], &b[1], &e);
	for (int i = 0; i < 2; i++) if (b[i]) { // nome de rede ou de arquivo pode nao ser UTF-8: nao perder a saida toda por isso
		gsize n;
		const char *s = g_bytes_get_data(b[i], &n);
		t[i] = g_utf8_make_valid(s ? s : "", n);
		g_bytes_unref(b[i]);
	}
	finish(data, !ok || !g_subprocess_get_if_exited(p) ? -1 : g_subprocess_get_exit_status(p), t[0], e ? e->message : t[1]);
	g_clear_error(&e);
	g_free(t[0]); g_free(t[1]);
	g_object_unref(p);
}
struct failed { struct job *j; char *msg; };
static gboolean failed(gpointer d) {
	struct failed *f = d;
	finish(f->j, -1, NULL, f->msg);
	free(f->msg); free(f);
	return G_SOURCE_REMOVE;
}
void cmd_run(struct dlg *d, const char *const argv[], const char *input, cmd_fn cb, void *data) {
	struct job *j = calloc(1, sizeof *j);
	*j = (struct job){ d, d != NULL, cb, data, jobs };
	jobs = j;
	GError *e = NULL;
	GSubprocessLauncher *l = g_subprocess_launcher_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_PIPE | (input ? G_SUBPROCESS_FLAGS_STDIN_PIPE : 0));
	g_subprocess_launcher_setenv(l, "LC_ALL", "C.UTF-8", TRUE); // a saida e' lida por programa
	GSubprocess *p = g_subprocess_launcher_spawnv(l, argv, &e);
	g_object_unref(l);
	if (!p) { // o cb nunca roda dentro de cmd_run
		struct failed *f = malloc(sizeof *f);
		*f = (struct failed){ j, strdup(e->message) };
		g_error_free(e);
		g_idle_add(failed, f);
		return;
	}
	GBytes *in = input ? g_bytes_new(input, strlen(input)) : NULL;
	g_subprocess_communicate_async(p, in, NULL, done, j);
	if (in) g_bytes_unref(in);
}
char *cmd_out(const char *cmd) {
	FILE *f = popen(cmd, "re");
	char *b = malloc(1);
	size_t n = 0, r;
	char t[4096];
	while (f && (r = fread(t, 1, sizeof t, f)) > 0) { b = realloc(b, n + r + 1); memcpy(b + n, t, r); n += r; }
	b[n] = 0;
	if (f) pclose(f);
	return b;
}
int cmd_lines(char *t, char **v, int max) {
	int n = 0;
	for (char *e; *t && n < max; t = e) {
		e = t + strcspn(t, "\n");
		if (*e) *e++ = 0;
		v[n++] = t;
	}
	return n;
}
bool cmd_has(const char *prog) {
	char *p = g_find_program_in_path(prog);
	g_free(p);
	return p != NULL;
}
