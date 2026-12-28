// Gerenciador de Programas: grupos (janelas MDI) com icones dos programas instalados.
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/inotify.h>
#include <sys/stat.h>
#include <unistd.h>
#include "mdi.h"
#include "about.h"
#include "cursor-shape-v1-client-protocol.h"

enum { CW = 80, CH = 68 }; // celula de icone
enum { G_NORMAL = MDI_NORMAL, G_MIN = MDI_MIN, G_MAX = MDI_MAX };

struct item {
	char *id;                       // .desktop de origem, ou NULL se foi personalizado
	char *name, *exec, *icon, *dir;
	bool term;
	cairo_surface_t *img;
};
struct group {
	union { struct mdi_win m; struct { MDI_FIELDS }; };
	struct item **it;
	int n, sel, scroll;
	bool startup;                   // programas iniciados com a sessao
};
static struct mdi md = { .top = MB_H, .minw = 140, .minh = 80, .sort_icons = true };
#define gr ((struct group **)md.v) // em ordem de empilhamento; o ultimo e o ativo
#define ngr md.n
static char **known;      // ids ja vistos: so os novos entram sozinhos nos grupos
static int nknown;
static bool min_on_use, first_run;
static struct uiwin *win;
static bool session;      // iniciado pela sessao: fechar encerra tudo

static struct group *active(void) { return (struct group *)mdi_active(&md); }
static struct group *top_group(void) { return (struct group *)mdi_top(&md); }
#define group_raise(g) mdi_raise(&md, &(g)->m)
#define activate(g) mdi_activate(&md, &(g)->m)
#define set_state(g, s) mdi_state(&md, &(g)->m, s)

// ---- dados

static struct item *item_new(const char *id, const char *name, const char *exec, const char *icon, const char *dir, bool term) {
	struct item *i = calloc(1, sizeof *i);
	setstr(&i->id, id); setstr(&i->name, name); setstr(&i->exec, exec); setstr(&i->icon, icon); setstr(&i->dir, dir);
	i->term = term;
	return i;
}
static struct item *item_from_app(const struct app *a) { return item_new(a->id, a->name, a->exec, a->icon, a->path, a->terminal); }
static void item_free(struct item *i) {
	if (i->img) cairo_surface_destroy(i->img);
	free(i->id); free(i->name); free(i->exec); free(i->icon); free(i->dir);
	free(i);
}
static cairo_surface_t *item_img(struct item *i) {
	if (!i->img) i->img = icon_load(i->icon, zp(32));
	if (!i->img) i->img = icon_generic(zp(32));
	return i->img;
}
static void imgs_drop(void) { // carrega de novo quando desenhar
	for (int x = 0; x < ngr; x++) for (int y = 0; y < gr[x]->n; y++) if (gr[x]->it[y]->img) { cairo_surface_destroy(gr[x]->it[y]->img); gr[x]->it[y]->img = NULL; }
}
static void insert(struct group *g, struct item *i, int at) {
	if (at < 0 || at > g->n) at = g->n;
	g->it = realloc(g->it, (g->n + 1) * sizeof *g->it);
	memmove(g->it + at + 1, g->it + at, (g->n - at) * sizeof *g->it);
	g->it[at] = i;
	g->n++;
	g->sel = at;
}
static struct item *take(struct group *g, int at) {
	struct item *i = g->it[at];
	memmove(g->it + at, g->it + at + 1, (--g->n - at) * sizeof *g->it);
	if (g->sel >= g->n) g->sel = g->n - 1;
	return i;
}
static struct group *group_new(const char *name) {
	struct group *g = calloc(1, sizeof *g);
	setstr(&g->name, name);
	g->w = 5 * CW + 2 * FR_B + 18;
	g->h = 3 * CH + 2 * FR_B + FR_T;
	g->sel = -1;
	mdi_add(&md, &g->m);
	return g;
}
static struct group *group_find(const char *name) {
	for (int i = 0; i < ngr; i++) if (!strcmp(gr[i]->name, name)) return gr[i];
	return NULL;
}
static bool is_known(const char *id) {
	for (int i = 0; i < nknown; i++) if (!strcmp(known[i], id)) return true;
	return false;
}
static void known_add(const char *id) {
	if (is_known(id)) return;
	known = realloc(known, (nknown + 1) * sizeof *known);
	known[nknown++] = strdup(id);
}

static void load_cb(const char *sec, const char *k, const char *v) {
	static struct group *g;
	if (!strcmp(sec, "settings")) {
		if (!strcmp(k, "minimize-on-use")) min_on_use = atoi(v);
		if (!strcmp(k, "icons-16")) g_vga = atoi(v);
	} else if (!strcmp(sec, "known")) known_add(v);
	else if (!strcmp(sec, "group")) {
		if (!strcmp(k, "name")) g = group_new(v);
		else if (!g) return;
		else if (!strcmp(k, "rect")) sscanf(v, "%lf %lf %lf %lf", &g->x, &g->y, &g->w, &g->h);
		else if (!strcmp(k, "state")) g->st = atoi(v) < 0 || atoi(v) > G_MAX ? G_NORMAL : atoi(v);
		else if (!strcmp(k, "startup")) g->startup = atoi(v);
		else if (!strcmp(k, "item")) {
			if (*v != '*') { // referencia a um .desktop: some junto com o programa desinstalado
				struct app *a = app_load(v);
				if (a) insert(g, item_from_app(a), -1);
				app_free(a);
				return;
			}
			char *f[5] = { 0 }, *s = strdup(v + 1), *p = s;
			for (int i = 0; i < 5; i++) { f[i] = p; p = strchr(p, '\t'); if (!p) break; *p++ = 0; }
			if (f[4]) insert(g, item_new(NULL, f[0], f[1], f[2], f[3], atoi(f[4])), -1);
			free(s);
		}
	}
}
static void save(void) {
	char *p = config_path("progman.ini"), *tmp = fmt("%s.novo", p), *sl = strrchr(p, '/');
	*sl = 0;
	for (char *q = p + 1; (q = strchr(q, '/')); q++) { *q = 0; mkdir(p, 0700); *q = '/'; }
	mkdir(p, 0700);
	*sl = '/';
	FILE *f = fopen(tmp, "we");
	if (!f) { fprintf(stderr, "progman: %s: %s\n", tmp, strerror(errno)); free(p); free(tmp); return; }
	fprintf(f, "[settings]\nminimize-on-use = %d\nicons-16 = %d\n", min_on_use, g_vga);
	for (int i = 0; i < ngr; i++) {
		struct group *g = gr[i];
		fprintf(f, "\n[group]\nname = %s\nrect = %.0f %.0f %.0f %.0f\nstate = %d\n", g->name, g->x, g->y, g->w, g->h, g->st);
		if (g->startup) fprintf(f, "startup = 1\n");
		for (int j = 0; j < g->n; j++) {
			struct item *t = g->it[j];
			if (t->id) fprintf(f, "item = %s\n", t->id);
			else fprintf(f, "item = *%s\t%s\t%s\t%s\t%d\n", t->name, t->exec ? t->exec : "", t->icon ? t->icon : "", t->dir ? t->dir : "", t->term);
		}
	}
	fprintf(f, "\n[known]\n");
	for (int i = 0; i < nknown; i++) fprintf(f, "id = %s\n", known[i]);
	bool ok = !ferror(f);
	if (fclose(f) == 0 && ok) rename(tmp, p); // so troca se gravou inteiro
	free(p); free(tmp);
}
static void save_soon_cb(void *d) { save(); }
static void changed(void) { ui_timer(400, save_soon_cb, NULL); ui_dirty(win); }

// ---- grupos automaticos

static const char *category(const struct app *a) {
	const char *c = a->categories ? a->categories : "";
#define HAS(s) strstr(c, s)
	if (HAS("Game")) return _("Games", "Jogos");
	if (HAS("Office")) return _("Office", "Escritório");
	if (HAS("Graphics")) return _("Graphics", "Gráficos");
	if (HAS("AudioVideo") || HAS("Audio") || HAS("Video")) return _("Multimedia", "Multimídia");
	if (HAS("Development")) return _("Development", "Desenvolvimento");
	if (HAS("Network")) return _("Internet", "Internet");
	if (HAS("Education") || HAS("Science")) return _("Education", "Educação");
	if (HAS("Settings") || HAS("System") || HAS("Monitor")) return _("System", "Sistema");
	return _("Accessories", "Acessórios");
}
static bool is_main(const char *id) { // os que vao para o grupo Principal na primeira vez
	static const char *const ids[] = { "org.gnome.Ptyxis", "org.mozilla.firefox", "firefox", "emacs", "org.telegram.desktop", "com.obsproject.Studio",
		"org.gnome.Nautilus", "org.gnome.TextEditor", "google-chrome", "foot", NULL };
	for (int i = 0; ids[i]; i++) if (!strcmp(ids[i], id)) return true;
	return false;
}
static bool sync_apps(void) { // poe nos grupos o que foi instalado e tira o que foi removido
	struct app **v;
	int n = apps_scan(&v);
	bool ch = false;
	for (int i = 0; i < ngr; i++) for (int j = gr[i]->n - 1; j >= 0; j--) if (gr[i]->it[j]->id) {
		struct app *a = app_load(gr[i]->it[j]->id);
		if (!a) { item_free(take(gr[i], j)); ch = true; }
		app_free(a);
	}
	for (int k = nknown - 1; k >= 0; k--) { // desinstalado: esquece, para entrar de novo se voltar
		bool here = false;
		for (int i = 0; i < n && !here; i++) here = !strcmp(v[i]->id, known[k]);
		struct app *a = here ? NULL : app_load(known[k]); // instalado, mas escondido do menu
		if (!here && !a) { free(known[k]); memmove(known + k, known + k + 1, (--nknown - k) * sizeof *known); ch = true; }
		app_free(a);
	}
	struct group *was = top_group();
	for (int i = 0; i < n; i++) {
		if (!is_known(v[i]->id)) {
			known_add(v[i]->id);
			bool ours = !strcmp(v[i]->id, "w31-control") || !strcmp(v[i]->id, "w31-fileman"); // sempre no Main, e na frente
			const char *name = ours || (first_run && is_main(v[i]->id)) ? _("Main", "Principal") : category(v[i]);
			struct group *g = group_find(name);
			if (!g) { g = group_new(name); if (!first_run && !ours) g->st = G_MIN; }
			int sel = g->sel;
			insert(g, item_from_app(v[i]), ours ? 0 : -1);
			if (sel >= 0) g->sel = sel;
			ch = true;
		}
		app_free(v[i]);
	}
	free(v);
	if (was && !first_run) group_raise(was);
	return ch;
}

// ---- medidas

static double area_w(struct group *g) { double x, y, w, h; mdi_area(&md, &g->m, &x, &y, &w, &h); return w; }
static double area_h(struct group *g) { double x, y, w, h; mdi_area(&md, &g->m, &x, &y, &w, &h); return h; }
static double area_x(struct group *g) { double x, y, w, h; mdi_area(&md, &g->m, &x, &y, &w, &h); return x; }
static double area_y(struct group *g) { double x, y, w, h; mdi_area(&md, &g->m, &x, &y, &w, &h); return y; }
static int cols(struct group *g) { int c = (int)((area_w(g) - 18) / CW); return c < 1 ? 1 : c; }
static int content_h(struct group *g) { return (g->n + cols(g) - 1) / cols(g) * CH + 4; }
static bool scrolls(struct group *g) { return content_h(g) > area_h(g); }
static void clamp_scroll(struct group *g) {
	int max = content_h(g) - (int)area_h(g);
	if (g->scroll > max) g->scroll = max;
	if (g->scroll < 0) g->scroll = 0;
}
static void show_sel(struct group *g) {
	if (g->sel < 0) return;
	int y = g->sel / cols(g) * CH;
	if (y < g->scroll) g->scroll = y;
	if (y + CH + 4 > g->scroll + area_h(g)) g->scroll = y + CH + 4 - (int)area_h(g);
	clamp_scroll(g);
}
// ---- acoes

static void launch(struct item *i) {
	if (!i->exec || !*i->exec) return;
	app_run(i->exec, i->dir, i->term);
	if (min_on_use && win && win->top) ui_minimize(win);
}

enum { F_NAME = 10, F_EXEC, F_DIR, F_ICON, F_PICK, F_TERM, F_PREVIEW, F_LIST, F_FIND, F_GROUP, F_ITEM, F_CUSTOM };
static struct uiwin *modal; // um dialogo por vez
static void finish(struct dlg *d) { modal = NULL; dlg_close(d); }
static struct dlg *open_dlg(const char *title, int w, int h, dlg_cb cb, void *data) {
	if (modal) return NULL;
	struct dlg *d = dlg_open(win, title, w, h, cb, data);
	modal = d->w;
	return d;
}
static void ok_cancel(struct dlg *d, int x, int y) {
	dlg_add(d, CT_BUTTON, ID_OK, x, y, 84, 26, "OK");
	dlg_add(d, CT_BUTTON, ID_CANCEL, x, y + 34, 84, 26, _("Cancel", "Cancelar"));
}
static struct group *cur_group(void) { return active() ? active() : top_group(); }
static bool tab_free(const char *s) { return !strpbrk(s, "\t\n"); }

// propriedades de um item (edit != NULL) ou item personalizado novo
static cairo_surface_t *preview;
static void set_preview(struct dlg *d) {
	if (preview) cairo_surface_destroy(preview);
	preview = icon_load(dlg_get(d, F_ICON)->text, zp(32));
	if (!preview) preview = icon_generic(zp(32));
	for (int i = 0; i < d->n; i++) if (d->c[i].t == CT_ICON) d->c[i].icon = preview;
	ui_dirty(d->w);
}
static void picked(const char *name, void *d) { dlg_settext(d, F_ICON, name); set_preview(d); dlg_focus(d, ID_OK); }
static void props_cb(struct dlg *d, int id) {
	struct item *e = d->data;
	if (id == F_ICON) set_preview(d);
	if (id == F_PICK) { icon_pick(d->w, dlg_get(d, F_ICON)->text, picked, d); return; }
	if (id == ID_CANCEL) { finish(d); return; }
	if (id != ID_OK) return;
	const char *name = dlg_get(d, F_NAME)->text, *exec = dlg_get(d, F_EXEC)->text, *dir = dlg_get(d, F_DIR)->text, *icon = dlg_get(d, F_ICON)->text;
	bool term = dlg_get(d, F_TERM)->on;
	if (!*name || !*exec || !tab_free(name) || !tab_free(exec) || !tab_free(dir) || !tab_free(icon)) return;
	struct group *g = cur_group();
	if (!e && g) insert(g, item_new(NULL, name, exec, icon, dir, term), -1);
	else if (e) {
		bool alive = false; // o programa pode ter sido removido com o dialogo aberto
		for (int i = 0; i < ngr; i++) for (int j = 0; j < gr[i]->n; j++) alive |= gr[i]->it[j] == e;
		if (alive && (strcmp(name, e->name) || strcmp(exec, e->exec ?: "") || strcmp(dir, e->dir ?: "") || strcmp(icon, e->icon ?: "") || term != e->term)) {
			setstr(&e->id, NULL); // editado: deixa de seguir o .desktop
			setstr(&e->name, name); setstr(&e->exec, exec); setstr(&e->dir, dir); setstr(&e->icon, icon);
			e->term = term;
			if (e->img) cairo_surface_destroy(e->img);
			e->img = NULL;
		}
	}
	finish(d);
	changed();
}
static void props_open(struct item *e) {
	struct dlg *d = open_dlg(_("Program Item Properties", "Propriedades do Programa"), 500, 176, props_cb, e);
	if (!d) return;
	const char *lab[] = { _("&Description:", "&Descrição:"), _("&Command Line:", "Linha de &Comando:"), _("&Working Directory:", "Diretório de &Trabalho:"), _("&Icon:", "&Ícone:") };
	const char *val[] = { e ? e->name : "", e ? e->exec : "", e ? e->dir : "", e ? e->icon : "" };
	int ids[] = { F_NAME, F_EXEC, F_DIR, F_ICON };
	for (int i = 0; i < 4; i++) {
		dlg_add(d, CT_LABEL, -1, 14, 18 + i * 28, 130, 20, lab[i]);
		dlg_add(d, CT_EDIT, ids[i], 146, 18 + i * 28, 244, 20, val[i] ? val[i] : "");
	}
	dlg_add(d, CT_CHECK, F_TERM, 146, 134, 200, 19, _("Run in &Terminal", "Rodar no T&erminal"))->on = e && e->term;
	dlg_add(d, CT_ICON, -1, 40, 130, 32, 32, "");
	ok_cancel(d, 402, 18);
	dlg_add(d, CT_BUTTON, F_PICK, 402, 94, 84, 26, _("Ic&on...", "&Mudar..."));
	set_preview(d);
}

// propriedades de grupo, ou grupo novo (data == NULL)
static void group_cb(struct dlg *d, int id) {
	struct group *g = d->data;
	const char *name = id == ID_OK ? dlg_get(d, F_NAME)->text : "";
	if (id == ID_OK) {
		if (!*name) return;
		bool alive = !g;
		for (int i = 0; i < ngr; i++) alive |= gr[i] == g;
		if (!g) { g = group_new(name); g->x = g->y = 24 * (ngr % 6); mdi_clamp(&md, (struct mdi_win *)g); if (ngr > 1 && gr[ngr - 2]->st == G_MAX) g->st = G_MAX; }
		else if (alive) setstr(&g->name, name);
		if (alive) g->startup = dlg_get(d, F_TERM)->on;
		mdi_arrange_icons(&md);
		changed();
	} else if (id != ID_CANCEL) return;
	finish(d);
}
static void group_open(struct group *g) {
	struct dlg *d = open_dlg(_("Program Group Properties", "Propriedades do Grupo"), 420, 96, group_cb, g);
	if (!d) return;
	dlg_add(d, CT_LABEL, -1, 14, 18, 90, 20, _("&Description:", "&Descrição:"));
	dlg_add(d, CT_EDIT, F_NAME, 106, 18, 204, 20, g ? g->name : "");
	dlg_add(d, CT_CHECK, F_TERM, 106, 50, 210, 19, _("&Start with the session", "&Iniciar com a sessão"))->on = g && g->startup;
	ok_cancel(d, 322, 18);
}

// escolher entre os programas instalados
static struct app **found;
static int nfound, *shown, nshown;
static void find_fill(struct dlg *d, const char *what) {
	char **v = malloc((nfound + 1) * sizeof *v);
	nshown = 0;
	for (int m = 4; m > 0; m--) for (int i = 0; i < nfound; i++) if (app_match(found[i], what) == m) { shown[nshown] = i; v[nshown++] = found[i]->name; } // os mais parecidos primeiro
	dlg_items(d, F_LIST, v, nshown);
	free(v);
}
static void find_load(void) {
	for (int i = 0; i < nfound; i++) app_free(found[i]);
	free(found);
	nfound = apps_scan(&found);
	shown = realloc(shown, (nfound + 1) * sizeof *shown);
}
static void add_cb(struct dlg *d, int id) {
	struct ctl *l = dlg_get(d, F_LIST);
	if (id == F_FIND) { find_fill(d, dlg_get(d, F_FIND)->text); if (l->n) l->sel = 0; return; }
	if (id == F_CUSTOM) { finish(d); props_open(NULL); return; }
	if (id == ID_CANCEL) { finish(d); return; }
	if ((id != ID_OK && id != (F_LIST | ID_DBL)) || l->sel < 0) return;
	struct group *g = cur_group();
	if (g) { insert(g, item_from_app(found[shown[l->sel]]), -1); show_sel(g); changed(); }
	finish(d);
}
static void add_open(void) {
	struct dlg *d = open_dlg(_("Add Program", "Adicionar Programa"), 420, 300, add_cb, NULL);
	if (!d) return;
	find_load();
	dlg_add(d, CT_LABEL, -1, 14, 14, 60, 20, _("&Find:", "&Buscar:"));
	dlg_add(d, CT_EDIT, F_FIND, 74, 14, 236, 20, "");
	dlg_add(d, CT_LIST, F_LIST, 14, 46, 296, 14 * 16 + 2, "");
	ok_cancel(d, 322, 14);
	dlg_add(d, CT_BUTTON, F_CUSTOM, 322, 92, 84, 26, _("&Custom...", "&Outro..."));
	find_fill(d, "");
}
static void new_cb(struct dlg *d, int id) {
	if (id != ID_OK && id != ID_CANCEL) return;
	bool group = dlg_get(d, F_GROUP)->on;
	finish(d);
	if (id == ID_OK) { if (group || !ngr) group_open(NULL); else add_open(); }
}
static void new_open(void) {
	struct dlg *d = open_dlg(_("New Program Object", "Novo Objeto"), 300, 88, new_cb, NULL);
	if (!d) return;
	bool item = active() != NULL;
	dlg_add(d, CT_RADIO, F_GROUP, 20, 22, 160, 19, _("Program &Group", "&Grupo de Programas"))->on = !item;
	dlg_add(d, CT_RADIO, F_ITEM, 20, 46, 160, 19, _("Program &Item", "&Programa"))->on = item;
	d->focus = item ? 1 : 0;
	ok_cancel(d, 202, 14);
}

// mover/copiar para outro grupo
static void move_cb(struct dlg *d, int id) {
	bool copy = d->data != NULL;
	struct ctl *l = dlg_get(d, F_LIST);
	if (id == ID_CANCEL) { finish(d); return; }
	if ((id != ID_OK && id != (F_LIST | ID_DBL)) || l->sel < 0) return;
	struct group *g = active(), *to = group_find(l->items[l->sel]);
	if (g && to && g->sel >= 0) {
		struct item *i = g->it[g->sel];
		if (copy) insert(to, item_new(i->id, i->name, i->exec, i->icon, i->dir, i->term), -1);
		else if (to != g) insert(to, take(g, g->sel), -1);
		changed();
	}
	finish(d);
}
static void move_open(bool copy) {
	struct group *g = active();
	if (!g || g->sel < 0) return;
	struct dlg *d = open_dlg(copy ? _("Copy Program Item", "Copiar Programa") : _("Move Program Item", "Mover Programa"), 380, 206, move_cb, copy ? (void *)1 : NULL);
	if (!d) return;
	char *t = fmt(copy ? _("Copy \"%s\" to:", "Copiar \"%s\" para:") : _("Move \"%s\" to:", "Mover \"%s\" para:"), g->it[g->sel]->name);
	dlg_add(d, CT_LABEL, -1, 14, 14, 256, 20, t);
	free(t);
	dlg_add(d, CT_LIST, F_LIST, 14, 40, 256, 9 * 16 + 2, "");
	ok_cancel(d, 282, 14);
	char **v = malloc(ngr * sizeof *v);
	int n = 0;
	for (int i = 0; i < ngr; i++) if (copy || gr[i] != g) v[n++] = gr[i]->name;
	for (int i = 1; i < n; i++) for (int j = i; j > 0 && strcoll(v[j - 1], v[j]) > 0; j--) { char *x = v[j]; v[j] = v[j - 1]; v[j - 1] = x; }
	dlg_items(d, F_LIST, v, n);
	dlg_get(d, F_LIST)->sel = n ? 0 : -1;
	free(v);
}

static void delete_cb(struct dlg *d, int id) {
	struct group *g = top_group();
	if (id == ID_OK && g) {
		if (d->data == NULL && g->st != G_MIN && g->sel >= 0) item_free(take(g, g->sel));
		else if (d->data == g) {
			while (g->n) item_free(take(g, 0));
			mdi_remove(&md, &g->m);
			free(g->it); free(g->name); free(g);
			mdi_arrange_icons(&md);
		}
		changed();
	}
	if (id == ID_OK || id == ID_CANCEL) finish(d);
}
static void delete_open(void) {
	struct group *g = top_group();
	if (!g) return;
	bool item = g->st != G_MIN && g->sel >= 0;
	struct dlg *d = open_dlg(_("Delete", "Excluir"), 400, 104, delete_cb, item ? NULL : g);
	if (!d) return;
	char *t = item ? fmt(_("Delete the item '%s'?", "Excluir o item '%s'?"), g->it[g->sel]->name) : fmt(_("Delete the group '%s'?", "Excluir o grupo '%s'?"), g->name);
	dlg_add(d, CT_LABEL, -1, 20, 20, 360, 18, t);
	free(t);
	dlg_add(d, CT_BUTTON, ID_OK, 110, 60, 84, 26, _("&Yes", "&Sim"));
	dlg_add(d, CT_BUTTON, ID_CANCEL, 206, 60, 84, 26, _("&No", "&Não"));
}

// Executar: linha de comando ou busca pelo nome do programa
static void run_done(struct dlg *d) { if (modal == d->w) modal = NULL; dlg_close(d); if (!win) ui_quit(); }
static void run_cb(struct dlg *d, int id) {
	struct ctl *l = dlg_get(d, F_LIST), *e = dlg_get(d, F_EXEC);
	if (id == F_EXEC) { find_fill(d, e->text); return; }
	if (id == ID_CANCEL) { run_done(d); return; }
	if (id != ID_OK && id != (F_LIST | ID_DBL)) return;
	int pick = l->sel;
	bool term = false;
	if (pick < 0 && l->n && *e->text && app_match(found[shown[0]], e->text) == 4) { pick = 0; term = dlg_get(d, F_TERM)->on; } // o nome exato de um programa instalado
	if (pick < 0 && *e->text) { // depois um comando existente; senao, o primeiro da lista
		char *q = strndup(e->text, strcspn(e->text, " ")), *t = fmt("command -v '%s' >/dev/null 2>&1", strchr(q, '\'') ? "" : q);
		signal(SIGCHLD, SIG_DFL);
		bool cmd = strpbrk(e->text, "/|;&$") || system(t) == 0;
		signal(SIGCHLD, SIG_IGN);
		free(q); free(t);
		if (!cmd && l->n) pick = 0;
	}
	if (pick >= 0) { struct app *a = found[shown[pick]]; app_run(a->exec, a->path, a->terminal || term); }
	else if (*e->text) app_run(e->text, getenv("HOME"), dlg_get(d, F_TERM)->on);
	else return;
	run_done(d);
}
static void run_open(void) {
	if (modal) return;
	struct dlg *d = dlg_open(win, _("Run", "Executar"), 420, 252, run_cb, NULL);
	modal = d->w;
	find_load();
	dlg_add(d, CT_LABEL, -1, 14, 12, 290, 18, _("&Command Line or Program Name:", "&Linha de Comando ou Nome do Programa:"));
	dlg_add(d, CT_EDIT, F_EXEC, 14, 32, 296, 20, "");
	dlg_add(d, CT_LIST, F_LIST, 14, 60, 296, 9 * 16 + 2, "");
	dlg_add(d, CT_CHECK, F_TERM, 14, 218, 240, 19, _("Run in &Terminal", "Rodar no &Terminal"));
	ok_cancel(d, 322, 14);
	find_fill(d, "");
}

static void exit_session(void) {
	save();
	if (session) spawn("w31ctl quit"); // o window manager pede a confirmacao
	else ui_quit();
}

// ---- menus

enum { A_NEW = 1, A_OPEN, A_MOVE, A_COPY, A_DELETE, A_PROPS, A_RUN, A_EXIT, A_MINUSE, A_VGA, A_ZIN, A_ZOUT, A_CASCADE, A_TILE, A_ARRANGE, A_ABOUT,
	A_RESTORE, A_MIN, A_MAX, A_NEXT, A_GROUP = 100 };
static struct group *menu_group;

static const char *bar_label(int i) {
	switch (i) {
	case 0: return _("&File", "&Arquivo");
	case 1: return _("&Options", "&Opções");
	case 2: return _("&Window", "&Janela");
	default: return _("&Help", "Aj&uda");
	}
}
static void do_action(int a) {
	struct group *g = active();
	struct item *i = g && g->sel >= 0 ? g->it[g->sel] : NULL;
	switch (a) {
	case A_NEW: new_open(); break;
	case A_OPEN: if (i) launch(i); else if (top_group() && !g) activate(top_group()); break;
	case A_MOVE: move_open(false); break;
	case A_COPY: move_open(true); break;
	case A_DELETE: delete_open(); break;
	case A_PROPS: if (i) props_open(i); else if (top_group()) group_open(top_group()); break;
	case A_RUN: run_open(); break;
	case A_EXIT: exit_session(); break;
	case A_MINUSE: min_on_use = !min_on_use; changed(); break;
	case A_VGA: g_vga = !g_vga; imgs_drop(); changed(); break;
	case A_ZIN: spawn("w31ctl zoom in"); break; // o window manager muda tudo junto
	case A_ZOUT: spawn("w31ctl zoom out"); break;
	case A_CASCADE: mdi_cascade(&md); break;
	case A_TILE: mdi_tile(&md, false); break;
	case A_ARRANGE: mdi_arrange_icons(&md); changed(); break;
	case A_ABOUT: about_open(win); break;
	case A_NEXT: mdi_next(&md, 1); break;
	default:
		if (a >= A_GROUP && a - A_GROUP < ngr) { // indice na ordem alfabetica do menu
			struct group *s[256];
			int n = ngr < 256 ? ngr : 256;
			for (int k = 0; k < n; k++) { s[k] = gr[k]; for (int j = k; j > 0 && strcoll(s[j - 1]->name, s[j]->name) > 0; j--) { struct group *t = s[j]; s[j] = s[j - 1]; s[j - 1] = t; } }
			if (a - A_GROUP < n) activate(s[a - A_GROUP]);
		}
	}
}
static struct mbar mb;
static int bar_fill(int i, struct mitem *m) {
	int n = 0;
#define MI(l, a, id, f) m[n++] = (struct mitem){ l, a, id, f }
	struct group *g = active();
	bool it = g && g->sel >= 0;
	if (i == 0) {
		MI(_("&New...", "&Novo..."), NULL, A_NEW, 0);
		MI(_("&Open", "A&brir"), "Enter", A_OPEN, it || (!g && ngr) ? 0 : MF_OFF);
		MI(_("&Move...", "&Mover..."), "F7", A_MOVE, it ? 0 : MF_OFF);
		MI(_("&Copy...", "&Copiar..."), "F8", A_COPY, it ? 0 : MF_OFF);
		MI(_("&Delete", "&Excluir"), "Del", A_DELETE, ngr ? 0 : MF_OFF);
		MI(_("&Properties...", "&Propriedades..."), "Alt+Enter", A_PROPS, ngr ? 0 : MF_OFF);
		MI(NULL, NULL, 0, 0);
		MI(_("&Run...", "E&xecutar..."), "Super+Space", A_RUN, 0);
		MI(NULL, NULL, 0, 0);
		MI(session ? _("E&xit Session...", "Encerrar a &Sessão...") : _("E&xit", "&Sair"), NULL, A_EXIT, 0);
	} else if (i == 1) {
		MI(_("&Minimize on Use", "&Minimizar ao Usar"), NULL, A_MINUSE, min_on_use ? MF_CHECK : 0);
		MI(_("&16-Color Icons", "Ícones de &16 Cores"), NULL, A_VGA, g_vga ? MF_CHECK : 0);
		MI(NULL, NULL, 0, 0);
		MI(_("&Larger Interface", "&Aumentar a Interface"), "Super+Ctrl+=", A_ZIN, session ? 0 : MF_OFF);
		MI(_("&Smaller Interface", "&Diminuir a Interface"), "Super+Ctrl+-", A_ZOUT, session && g_zoom > 1 ? 0 : MF_OFF);
	} else if (i == 2) {
		MI(_("&Cascade", "Em &Cascata"), "Shift+F5", A_CASCADE, 0);
		MI(_("&Tile", "&Lado a Lado"), "Shift+F4", A_TILE, 0);
		MI(_("&Arrange Icons", "&Organizar Ícones"), NULL, A_ARRANGE, 0);
		MI(NULL, NULL, 0, 0);
		struct group *s[40];
		int k = 0;
		for (; k < ngr && k < 40; k++) { s[k] = gr[k]; for (int j = k; j > 0 && strcoll(s[j - 1]->name, s[j]->name) > 0; j--) { struct group *t = s[j]; s[j] = s[j - 1]; s[j - 1] = t; } }
		for (int j = 0; j < k; j++) { MI(mbar_tmp(&mb, fmt(j < 9 ? "&%d %s" : "%d %s", j + 1, s[j]->name)), NULL, A_GROUP + j, s[j] == top_group() && s[j]->st != G_MIN ? MF_CHECK : 0); }
	} else MI(_("&About...", "&Sobre..."), NULL, A_ABOUT, 0);
	return n;
}
static struct mbar mb = { .n = 4, .label = bar_label, .fill = bar_fill, .pick = do_action, .open = -1, .x0 = 3 };

static void ctl_cb(int id, void *d) { // menu de controle do grupo
	struct group *g = menu_group;
	bool alive = false;
	for (int i = 0; i < ngr; i++) alive |= gr[i] == g;
	ui_dirty(win);
	if (!alive) return;
	if (id == A_RESTORE) { if (g->st == G_MIN) activate(g); else set_state(g, G_NORMAL); }
	else if (id == A_MIN) set_state(g, G_MIN);
	else if (id == A_MAX) set_state(g, G_MAX);
	else if (id == A_NEXT || id == A_PROPS || id == A_DELETE) do_action(id);
}
static void ctl_open(struct mdi_win *w, double x, double y) {
	struct group *g = (struct group *)w;
	struct mitem m[12];
	int n = 0;
	MI(_("&Restore", "&Restaurar"), NULL, A_RESTORE, g->st == G_NORMAL ? MF_OFF : 0);
	MI(_("Mi&nimize", "Mi&nimizar"), "Ctrl+F4", A_MIN, g->st == G_MIN ? MF_OFF : 0);
	MI(_("Ma&ximize", "Ma&ximizar"), NULL, A_MAX, g->st == G_MAX ? MF_OFF : 0);
	MI(NULL, NULL, 0, 0);
	MI(_("&Delete Group...", "&Excluir Grupo..."), NULL, A_DELETE, g->n && g->st != G_MIN ? MF_OFF : 0);
	MI(_("&Properties...", "&Propriedades..."), NULL, A_PROPS, g->st == G_MIN ? 0 : MF_OFF);
	MI(NULL, NULL, 0, 0);
	MI(_("Nex&t", "Próxi&mo"), "Ctrl+F6", A_NEXT, 0);
	menu_group = g;
	ui_menu(win, x, y, m, n, ctl_cb, NULL);
}

// ---- desenho

static struct { bool on, moved; struct group *g; int idx; double x, y; } drag; // icone sendo arrastado
static double mx, my;

static void draw_item(cairo_t *c, struct item *i, double x, double y, bool sel, bool act) {
	d_icon(c, item_img(i), x + (CW - 32) / 2, y + 4, 32);
	int tw, th;
	d_text_size(i->name, FT_SMALL | FT_WRAP2, CW - 4, &tw, &th);
	if (sel) d_rect(c, act ? COL(HILITE) : COL(WINDOW), x + floor((CW - tw) / 2) - 2, y + 39, tw + 4, th);
	if (sel && !act) d_box(c, COL(WINDOWTEXT), x + floor((CW - tw) / 2) - 2, y + 39, tw + 4, th);
	d_rgb(c, sel && act ? COL(HILITETEXT) : COL(WINDOWTEXT));
	d_text(c, i->name, FT_SMALL | FT_WRAP2, x + 2, y + 39, CW - 4, th, AL_CENTER);
}
static void draw_area(cairo_t *c, struct group *g, bool act) {
	double x = area_x(g), y = area_y(g), w = area_w(g), h = area_h(g);
	d_rect(c, COL(WINDOW), x, y, w, h);
	cairo_save(c);
	cairo_rectangle(c, x, y, w, h);
	cairo_clip(c);
	int nc = cols(g);
	for (int i = 0; i < g->n; i++) {
		double iy = y + i / nc * CH - g->scroll;
		if (iy + CH < y || iy > y + h || (drag.on && drag.moved && drag.g == g && drag.idx == i && !(ui_mods & UM_CTRL))) continue;
		draw_item(c, g->it[i], x + i % nc * CW, iy, i == g->sel, act && win->active);
	}
	if (scrolls(g)) d_scrollbar(c, x + w - 17, y, h, g->scroll, (int)h, content_h(g));
	cairo_restore(c);
}
static void draw_group_icon(cairo_t *c, double x, double y) { // janelinha com quatro programas
	d_rect(c, C_BLACK, x, y + 3, 32, 26);
	d_rect(c, C_WHITE, x + 1, y + 4, 30, 24);
	d_rect(c, C_NAVY, x + 1, y + 4, 30, 5);
	d_rect(c, C_GRAY, x + 1, y + 4, 5, 5);
	d_rect(c, C_GRAY, x + 26, y + 4, 5, 5);
	d_rect(c, C_BLACK, x + 1, y + 9, 30, 1);
	static const uint32_t col[] = { 0x800000, C_TEAL, 0x808000, C_NAVY, 0x008000, 0x800080 };
	for (int i = 0; i < 6; i++) { d_rect(c, col[i], x + 4 + i % 3 * 9, y + 12 + i / 3 * 8, 6, 4); d_rect(c, C_DARK, x + 4 + i % 3 * 9, y + 17 + i / 3 * 8, 6, 1); }
}
static void draw_group(struct mdi_win *g, cairo_t *c, double x, double y, double w, double h, bool active) { draw_area(c, (struct group *)g, active); }
static void draw_gicon(struct mdi_win *g, cairo_t *c, double x, double y) { draw_group_icon(c, x, y); }
static void draw(struct uiwin *u, cairo_t *c) {
	mb.x0 = mdi_maximized(&md) ? 21 : 3;
	mbar_draw(&mb, c);
	mdi_draw_box(&md, c);
	mdi_draw(&md, c);
	if (drag.on && drag.moved) d_icon(c, item_img(drag.g->it[drag.idx]), mx - 16, my - 16, 32);
}

static void set_title(void) {
	static char *last;
	const char *pm = _("Program Manager", "Gerenciador de Programas");
	char *t = mdi_maximized(&md) ? fmt("%s - [%s]", pm, active()->name) : strdup(pm);
	if (!last || strcmp(t, last)) { ui_title(win, t); setstr(&last, t); }
	free(t);
}

// ---- mouse

static int item_at(struct group *g, double x, double y, bool slot) { // slot: posicao de soltar, mesmo entre icones
	x -= area_x(g); y -= area_y(g);
	if (x < 0 || y < 0 || x >= area_w(g) || y >= area_h(g)) return -1;
	int c = (int)(x / CW), r = (int)((y + g->scroll) / CH), i = r * cols(g) + c;
	if (c >= cols(g)) return slot ? g->n : -1;
	return i < g->n ? i : slot ? g->n : -1;
}

static void motion(struct uiwin *u, double x, double y) {
	if (x < 0 && y < 0 && !drag.on && !md.drag.kind) return;
	mx = x; my = y;
	mbar_motion(&mb, x, y);
	if (!drag.on) { mdi_motion(&md, x, y); return; }
	if (hypot(x - drag.x, y - drag.y) > 4) drag.moved = true;
	if (!drag.moved) return;
	ui_cursor(WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_GRABBING);
	ui_dirty(u);
}
static void scroll_click(struct group *g, double y) {
	double yy = y - area_y(g), h = area_h(g);
	if (yy < 17) g->scroll -= CH / 2;
	else if (yy > h - 17) g->scroll += CH / 2;
	else g->scroll = (int)((yy - 26) / (h - 52) * (content_h(g) - h));
	clamp_scroll(g);
	ui_dirty(win);
}

static void drop_item(struct uiwin *u, double x, double y) { // soltou um icone: move (ou copia, com Ctrl) para o grupo sob o ponteiro
	int z;
	struct group *g = (struct group *)mdi_at(&md, x, y, &z);
	ui_cursor(WP_CURSOR_SHAPE_DEVICE_V1_SHAPE_DEFAULT);
	ui_dirty(u);
	if (!g || (z & Z_EDGE)) return;
	struct item *i = drag.g->it[drag.idx];
	int at = g->st == G_MIN ? g->n : item_at(g, x, y, true);
	if (at < 0) at = g->n;
	if (ui_mods & UM_CTRL) insert(g, item_new(i->id, i->name, i->exec, i->icon, i->dir, i->term), at);
	else {
		take(drag.g, drag.idx);
		insert(g, i, at > g->n ? g->n : at);
	}
	if (g->st != G_MIN) group_raise(g);
	clamp_scroll(drag.g);
	changed();
}
static void button(struct uiwin *u, double x, double y, int b, bool down, bool dbl) {
	mx = x; my = y;
	if (!down) {
		bool was = drag.on && drag.moved;
		drag.on = false;
		if (was) drop_item(u, x, y);
		else mdi_button(&md, x, y, b, false, false);
		return;
	}
	if (b == 1 && !(mdi_maximized(&md) && (x < 19 || x > u->w - 19)) && mbar_button(&mb, x, y)) return;
	if (mdi_button(&md, x, y, b, true, dbl) || y < MB_H) return;
	int z;
	struct group *g = (struct group *)mdi_at(&md, x, y, &z);
	if (!g) { if (dbl) run_open(); else if (b == 3) mbar_open(&mb, 0); return; }
	if (scrolls(g) && x >= area_x(g) + area_w(g) - 17) { scroll_click(g, y); return; }
	int i = item_at(g, x, y, false);
	if (i < 0) { if (b == 3) mbar_open(&mb, 0); return; }
	g->sel = i;
	ui_dirty(u);
	if (dbl) { launch(g->it[i]); return; }
	if (b == 3) { mbar_open(&mb, 0); return; }
	if (b == 1) { drag.on = true; drag.moved = false; drag.g = g; drag.idx = i; drag.x = x; drag.y = y; }
}
static void wheel(struct uiwin *u, double x, double y, int dir) {
	int z;
	struct group *g = (struct group *)mdi_at(&md, x, y, &z);
	if (!g || g->st == G_MIN) return;
	g->scroll += dir * CH;
	clamp_scroll(g);
	ui_dirty(u);
}

// ---- teclado

static void key(struct uiwin *u, uint32_t sym, uint32_t m, const char *utf) {
	struct group *g = active();
	static char typed[32];
	static uint32_t typed_at;
	if (m & UM_ALT) {
		if (sym == XKB_KEY_Return) { do_action(A_PROPS); return; }
		if (sym == XKB_KEY_minus && g) { ctl_open(&g->m, area_x(g), area_y(g)); return; }
		mbar_key(&mb, sym, m);
		return;
	}
	if (m & UM_CTRL) {
		if (sym == XKB_KEY_F4 && g) set_state(g, G_MIN);
		if (sym == XKB_KEY_F6 || sym == XKB_KEY_Tab) do_action(A_NEXT);
		return;
	}
	if (sym == XKB_KEY_F5 && m & UM_SHIFT) { mdi_cascade(&md); return; }
	if (sym == XKB_KEY_F4 && m & UM_SHIFT) { mdi_tile(&md, false); return; }
	switch (sym) {
	case XKB_KEY_F10: mbar_open(&mb, 0); return;
	case XKB_KEY_F7: do_action(A_MOVE); return;
	case XKB_KEY_F8: do_action(A_COPY); return;
	case XKB_KEY_Delete: do_action(A_DELETE); return;
	case XKB_KEY_Return: case XKB_KEY_KP_Enter: do_action(A_OPEN); return;
	}
	if (!g || !g->n) return;
	int s = g->sel, c = cols(g);
	if (sym == XKB_KEY_Left) s--;
	else if (sym == XKB_KEY_Right) s++;
	else if (sym == XKB_KEY_Up) s -= s >= c ? c : 0;
	else if (sym == XKB_KEY_Down) s += s + c < g->n ? c : 0;
	else if (sym == XKB_KEY_Home) s = 0;
	else if (sym == XKB_KEY_End) s = g->n - 1;
	else if (utf && *utf) { // letras: vai ao programa cujo nome comeca com o que foi digitado
		uint32_t now = now_ms();
		if (now - typed_at > 900) typed[0] = 0;
		typed_at = now;
		if (strlen(typed) + strlen(utf) < sizeof typed) strcat(typed, utf);
		int from = strlen(typed) > strlen(utf) ? s : s + 1;
		for (int k = 0; k < g->n; k++) { int i = (from + k + g->n) % g->n; if (!strncasecmp(g->it[i]->name, typed, strlen(typed))) { s = i; break; } }
	} else return;
	g->sel = s < 0 ? 0 : s >= g->n ? g->n - 1 : s;
	show_sel(g);
	ui_dirty(u);
}

static void resized(struct uiwin *u) {
	if (!win) return;
	mdi_resized(&md);
}
static void closed(struct uiwin *u) { exit_session(); }
static void draw_all(struct uiwin *u, cairo_t *c) { set_title(); draw(u, c); }
static void group_ctl(struct mdi_win *g, double x, double y) { ctl_open(g, x, y); }
static void group_sized(struct mdi_win *g) { clamp_scroll((struct group *)g); }
static const struct uiops ops = { .draw = draw_all, .button = button, .motion = motion, .wheel = wheel, .key = key, .close = closed, .resized = resized };

// ---- programas instalados ou removidos com o Program Manager aberto

static int wfd = -1;
static void watched(int fd, void *d);
static void watch(void) { // do zero a cada mudanca: pastas podem ter aparecido e sumido
	char **v;
	if (wfd >= 0) { ui_fd(wfd, NULL, NULL); close(wfd); }
	if ((wfd = inotify_init1(IN_CLOEXEC | IN_NONBLOCK)) < 0) return;
	ui_fd(wfd, watched, NULL);
	int n = apps_dirs(&v);
	for (int i = 0; i < n; i++) {
		if (inotify_add_watch(wfd, v[i], IN_CREATE | IN_DELETE | IN_MOVED_FROM | IN_MOVED_TO | IN_CLOSE_WRITE) < 0) { // ainda nao existe: espera que a criem
			*strrchr(v[i], '/') = 0;
			inotify_add_watch(wfd, v[i], IN_CREATE | IN_MOVED_TO | IN_ONLYDIR);
		}
		free(v[i]);
	}
	free(v);
}
static void rescan(void *d) {
	drag.on = false;
	watch();
	if (sync_apps()) { mdi_arrange_icons(&md); for (int i = 0; i < ngr; i++) clamp_scroll(gr[i]); changed(); }
}
static void watched(int fd, void *d) {
	char b[4096] __attribute__((aligned(8)));
	bool any = false;
	for (ssize_t n; (n = read(fd, b, sizeof b)) > 0;) for (char *p = b; p < b + n;) {
		struct inotify_event *e = (void *)p;
		p += sizeof *e + e->len;
		const char *x = e->len ? strrchr(e->name, '.') : NULL;
		any |= (x && !strcmp(x, ".desktop")) || (e->mask & IN_ISDIR && e->len); // o resto da pasta (recentes, caches) nao interessa
	}
	if (any) ui_timer(1500, rescan, NULL); // espera a instalacao terminar
}

static void conf_changed(const char *f) { if (!strcmp(f, "icons.ini")) imgs_drop(); }

int main(int argc, char **argv) {
	bool run_only = false, startup = false;
	for (int i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--run")) run_only = true;
		else if (!strcmp(argv[i], "--session")) session = true;
		else if (!strcmp(argv[i], "--startup")) startup = true;
		else { fprintf(stderr, "uso: w31-progman [--run] [--session] [--startup]\n"); return 2; }
	}
	if (!ui_init(run_only ? "w31-run" : "w31-progman")) return 1;
	if (run_only) { run_open(); ui_run(); return 0; }
	char *p = config_path("progman.ini");
	first_run = !ini_read(p, load_cb);
	free(p);
	win = ui_open(&ops, NULL, _("Program Manager", "Gerenciador de Programas"), 820, 560, NULL, false);
	md.win = mb.w = win;
	ui_on_config(conf_changed);
	md.draw = draw_group; md.icon = draw_gicon; md.menu = group_ctl; md.sized = group_sized; md.changed = changed;
	bool ch = sync_apps();
	if (first_run) {
		struct group *st = group_find(_("StartUp", "Iniciar"));
		if (!st) st = group_new(_("StartUp", "Iniciar"));
		st->startup = true;
		struct group *m = group_find(_("Main", "Principal"));
		for (int i = 0; i < ngr; i++) { gr[i]->sel = gr[i]->n ? 0 : -1; if (gr[i] != m) gr[i]->st = G_MIN; }
		if (m) { m->x = 20; m->y = 16; group_raise(m); }
		first_run = false;
	}
	mdi_arrange_icons(&md);
	if (ch) save();
	watch();
	if (startup) for (int i = 0; i < ngr; i++) if (gr[i]->startup) for (int j = 0; j < gr[i]->n; j++) app_run(gr[i]->it[j]->exec, gr[i]->it[j]->dir, gr[i]->it[j]->term);
	ui_run();
	return 0;
}
