// Seletor de compartilhamento de tela, chamado pelo xdg-desktop-portal-wlr (chooser_type=simple).
// Escreve "Monitor: NOME" ou "Window: IDENTIFICADOR" na saida; nada, se cancelado.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include "ui.h"

static char *values[300], *labels[300];
static int n;
static void add(char *value, char *label) { if (n < 300) { values[n] = value; labels[n++] = label; } }

struct out { char *name; int w, h; };
static struct out outs[16];
static int nouts;
static void o_geo(void *d, struct wl_output *o, int32_t x, int32_t y, int32_t pw, int32_t ph, int32_t s, const char *mk, const char *md, int32_t t) {}
static void o_mode(void *d, struct wl_output *o, uint32_t f, int32_t w, int32_t h, int32_t r) { struct out *u = d; if (f & WL_OUTPUT_MODE_CURRENT) { u->w = w; u->h = h; } }
static void o_done(void *d, struct wl_output *o) {}
static void o_scale(void *d, struct wl_output *o, int32_t f) {}
static void o_name(void *d, struct wl_output *o, const char *s) { setstr(&((struct out *)d)->name, s); }
static void o_desc(void *d, struct wl_output *o, const char *s) {}
static const struct wl_output_listener out_l = { o_geo, o_mode, o_done, o_scale, o_name, o_desc };
static void on_global(void *d, struct wl_registry *r, uint32_t id, const char *i, uint32_t v) {
	if (!strcmp(i, "wl_output") && v >= 4 && nouts < 16) wl_output_add_listener(wl_registry_bind(r, id, &wl_output_interface, 4), &out_l, &outs[nouts++]);
}
static void on_rm(void *d, struct wl_registry *r, uint32_t id) {}
static const struct wl_registry_listener reg_l = { on_global, on_rm };

static void list_windows(void) {
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	snprintf(a.sun_path, sizeof a.sun_path, "%s/w31.sock", getenv("XDG_RUNTIME_DIR") ?: "");
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (connect(fd, (void *)&a, sizeof a) < 0 || write(fd, "list\n", 5) < 0) { close(fd); return; }
	FILE *f = fdopen(fd, "r");
	char *l = NULL, id[128];
	size_t cap = 0;
	int desk, first = n;
	while (getline(&l, &cap, f) > 0) {
		char *t = strchr(l, '\t');
		if (!t || sscanf(l, "win %127s %d", id, &desk) != 2) continue;
		t[strcspn(t, "\n")] = 0;
		if (!strcmp(id, "-") || !strcmp(t + 1, "w31-share")) continue;
		add(fmt("Window: %s", id), desk ? fmt("%s  [%d]", t + 1, desk) : strdup(t + 1));
	}
	for (int i = first, j = n - 1; i < j; i++, j--) { // a mais recente primeiro
		char *x = values[i]; values[i] = values[j]; values[j] = x;
		x = labels[i]; labels[i] = labels[j]; labels[j] = x;
	}
	free(l);
	fclose(f);
}

// Guarda so a ultima escolha, para vir marcada: o Chromium pergunta duas vezes (previa e envio).
static char *last_path(void) { return fmt("%s/w31-share.last", getenv("XDG_RUNTIME_DIR") ?: "/nonexistent"); }
static int last_choice(void) {
	char *p = last_path(), l[512];
	FILE *f = fopen(p, "re");
	int s = 0;
	if (f && fgets(l, sizeof l, f)) for (int i = 0; i < n; i++) if (!strcmp(values[i], l)) s = i;
	if (f) fclose(f);
	free(p);
	return s;
}
static void cb(struct dlg *d, int id) {
	int s = dlg_get(d, 10)->sel;
	if ((id == ID_OK || id == (10 | ID_DBL)) && s >= 0) {
		puts(values[s]);
		fflush(stdout);
		char *p = last_path();
		FILE *f = fopen(p, "we");
		if (f) { fputs(values[s], f); fclose(f); }
		free(p);
	}
	else if (id != ID_CANCEL) return;
	dlg_close(d);
	ui_quit();
}
int main(void) {
	util_init();
	struct wl_display *dpy = wl_display_connect(NULL); // conexao a parte so para os nomes dos monitores
	if (!dpy) return 1;
	wl_registry_add_listener(wl_display_get_registry(dpy), &reg_l, NULL);
	wl_display_roundtrip(dpy);
	wl_display_roundtrip(dpy);
	wl_display_disconnect(dpy);
	for (int i = 0; i < nouts; i++) if (outs[i].name)
		add(fmt("Monitor: %s", outs[i].name), fmt(_("Entire screen - %s (%dx%d)", "Tela inteira - %s (%dx%d)"), outs[i].name, outs[i].w, outs[i].h));
	list_windows();
	if (!ui_init("w31-share")) return 1;
	struct dlg *d = dlg_open(NULL, _("Share Screen", "Compartilhar Tela"), 470, 256, cb, NULL);
	dlg_add(d, CT_LABEL, -1, 14, 12, 340, 18, _("An application wants to see your screen. &Share:", "Um programa quer ver a sua tela. &Compartilhar:"));
	dlg_add(d, CT_LIST, 10, 14, 34, 346, 13 * 16 + 2, "");
	dlg_add(d, CT_BUTTON, ID_OK, 372, 34, 84, 26, _("Share", "Compartilhar"));
	dlg_add(d, CT_BUTTON, ID_CANCEL, 372, 68, 84, 26, _("Cancel", "Cancelar"));
	dlg_items(d, 10, labels, n);
	dlg_get(d, 10)->sel = n ? last_choice() : -1;
	ui_run();
	return 0;
}
