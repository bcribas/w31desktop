// Procura de .desktop e de icones de tema (sem depender de GTK).
#include <dirent.h>
#include <librsvg/rsvg.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include "w31.h"
#include "winres.h"

// Percorre os diretorios de dados XDG; fn devolve true para parar.
static bool each_datadir(bool (*fn)(const char *dir, void *d), void *d) {
	const char *h = getenv("XDG_DATA_HOME"), *s = getenv("XDG_DATA_DIRS");
	char *all = fmt("%s%s:%s:%s/.local/share/flatpak/exports/share:/var/lib/flatpak/exports/share",
		h && *h ? h : getenv("HOME") ?: "", h && *h ? "" : "/.local/share",
		s && *s ? s : "/usr/local/share:/usr/share", getenv("HOME") ?: "");
	bool r = false;
	char *sv, *p = strtok_r(all, ":", &sv);
	for (; p && !r; p = strtok_r(NULL, ":", &sv)) r = fn(p, d);
	free(all);
	return r;
}

// ---- .desktop

static struct app *cur_app;
static char *cur_wmclass;
static int cur_rank; // idioma do Name ja lido: 0 nenhum, 1 generico, 2 exato
static void add_words(char **to, const char *v) { char *t = *to ? fmt("%s;%s", *to, v) : strdup(v); free(*to); *to = t; } // nos dois idiomas
static void desk_cb(const char *sec, const char *k, const char *v) {
	if (!strcmp(sec, "Desktop Action new-window") && !strcmp(k, "Exec")) setstr(&cur_app->more, v); // "ptyxis" sozinho so mostra a que ja existe
	if (strcmp(sec, "Desktop Entry")) return;
	if (!strcmp(k, "Icon")) setstr(&cur_app->icon, v);
	else if (!strcmp(k, "Exec")) setstr(&cur_app->exec, v);
	else if (!strcmp(k, "Path")) setstr(&cur_app->path, v);
	else if (!strcmp(k, "TryExec")) setstr(&cur_app->tryexec, v);
	else if (!strcmp(k, "Categories")) setstr(&cur_app->categories, v);
	else if (!strcmp(k, "StartupWMClass")) setstr(&cur_wmclass, v);
	else if (!strcmp(k, "Terminal")) cur_app->terminal = !strcmp(v, "true");
	else if (!strcmp(k, "NoDisplay") || !strcmp(k, "Hidden")) cur_app->nodisplay |= !strcmp(v, "true");
	else if (!strcmp(k, "OnlyShowIn")) cur_app->nodisplay |= !strstr(v, "w31");
	else if (!strcmp(k, "NotShowIn")) cur_app->nodisplay |= strstr(v, "w31") != NULL;
	else if (!strcmp(k, "Type")) cur_app->nodisplay |= strcmp(v, "Application") != 0;
	else if (!strcmp(k, "GenericName") || !strcmp(k, lang_pt ? "GenericName[pt_BR]" : "GenericName[en_US]")) add_words(&cur_app->generic, v);
	else if (!strcmp(k, "Keywords") || !strcmp(k, lang_pt ? "Keywords[pt_BR]" : "Keywords[en_US]")) add_words(&cur_app->keywords, v);
	else if (!strcmp(k, "Name") && cur_rank < 1) { setstr(&cur_app->name, v); cur_rank = 1; }
	else if (!strcmp(k, lang_pt ? "Name[pt_BR]" : "Name[en_US]")) { setstr(&cur_app->name, v); cur_rank = 2; }
}
static struct app *app_read(const char *path) {
	struct app *a = calloc(1, sizeof *a);
	cur_app = a;
	cur_rank = 0;
	setstr(&cur_wmclass, NULL);
	if (!ini_read(path, desk_cb)) { free(a); return NULL; }
	return a;
}
void app_free(struct app *a) {
	if (!a) return;
	free(a->id); free(a->name); free(a->icon); free(a->exec); free(a->categories);
	free(a->path); free(a->tryexec); free(a->more); free(a->generic); free(a->keywords);
	free(a);
}

// Percorre os .desktop de uma pasta "applications" e das de dentro dela: o de sub/nome.desktop chama-se "sub-nome". fn devolve true para parar.
static bool walk(const char *dir, const char *pre, int depth, bool (*fn)(const char *path, const char *id, void *d), void *d) {
	DIR *dp = opendir(dir);
	struct dirent *e;
	bool stop = false;
	while (dp && !stop && (e = readdir(dp))) {
		if (*e->d_name == '.') continue;
		size_t n = strlen(e->d_name);
		char *p = fmt("%s/%s", dir, e->d_name);
		if (n > 8 && !strcmp(e->d_name + n - 8, ".desktop")) {
			char *id = fmt("%s%.*s", pre, (int)n - 8, e->d_name);
			stop = fn(p, id, d);
			free(id);
		} else if (depth && (e->d_type == DT_DIR || ((e->d_type == DT_UNKNOWN || e->d_type == DT_LNK) && g_file_test(p, G_FILE_TEST_IS_DIR)))) {
			char *sub = fmt("%s%s-", pre, e->d_name);
			stop = walk(p, sub, depth - 1, fn, d);
			free(sub);
		}
		free(p);
	}
	if (dp) closedir(dp);
	return stop;
}
enum { DEEP = 3 };

static const char *last_part(const char *id) { // "org.gnome.Ptyxis": "Ptyxis"
	const char *last = id;
	for (const char *q = id; *q; q++) if (*q == '.' && q[1]) last = q + 1;
	return last;
}
struct find { const char *id; struct app *found; };
static bool find_one(const char *path, const char *id, void *data) {
	struct find *f = data;
	struct app *a = app_read(path);
	if (a && (!strcasecmp(id, f->id) || !strcasecmp(id, last_part(f->id)) || (cur_wmclass && !strcasecmp(cur_wmclass, f->id)))) f->found = a;
	else app_free(a);
	return f->found != NULL;
}
static bool find_in(const char *dir, void *data) {
	struct find *f = data;
	char *d = fmt("%s/applications", dir), *p = fmt("%s/%s.desktop", d, f->id);
	f->found = access(p, R_OK) == 0 ? app_read(p) : NULL;
	free(p);
	if (!f->found) walk(d, "", DEEP, find_one, f);
	free(d);
	return f->found != NULL;
}

static bool load_one(const char *path, const char *id, void *data) { struct find *f = data; return !strcmp(id, f->id) && (f->found = app_read(path)); }
static bool load_in(const char *dir, void *data) {
	struct find *f = data;
	char *p = fmt("%s/applications/%s.desktop", dir, f->id);
	f->found = access(p, R_OK) == 0 ? app_read(p) : NULL;
	free(p);
	if (!f->found && strchr(f->id, '-')) { // pode ser "sub-nome", de uma pasta de dentro
		p = fmt("%s/applications", dir);
		walk(p, "", DEEP, load_one, f);
		free(p);
	}
	return f->found != NULL;
}
struct app *app_load(const char *id) {
	struct find f = { id };
	if (strchr(id, '/')) return NULL;
	each_datadir(load_in, &f);
	if (f.found) f.found->id = strdup(id);
	return f.found;
}

struct scan { struct app **v; int n; char **seen; int ns; };
static bool on_path(const char *bin) {
	if (strchr(bin, '/')) return access(bin, X_OK) == 0;
	char *all = strdup(getenv("PATH") ?: "/usr/bin"), *sv;
	bool ok = false;
	for (char *p = strtok_r(all, ":", &sv); p && !ok; p = strtok_r(NULL, ":", &sv)) {
		char *f = fmt("%s/%s", p, bin);
		ok = access(f, X_OK) == 0;
		free(f);
	}
	free(all);
	return ok;
}
static bool scan_one(const char *path, const char *id, void *data) {
	struct scan *s = data;
	for (int i = 0; i < s->ns; i++) if (!strcmp(s->seen[i], id)) return false; // o diretorio mais prioritario vence, mesmo que esconda o programa
	s->seen = realloc(s->seen, (s->ns + 1) * sizeof *s->seen);
	s->seen[s->ns++] = strdup(id);
	struct app *a = app_read(path);
	if (!a) return false;
	if (a->nodisplay || !a->name || !a->exec || (a->tryexec && !on_path(a->tryexec))) { app_free(a); return false; }
	a->id = strdup(id);
	s->v = realloc(s->v, (s->n + 1) * sizeof *s->v);
	s->v[s->n++] = a;
	return false;
}
static bool scan_in(const char *dir, void *data) {
	char *d = fmt("%s/applications", dir);
	walk(d, "", DEEP, scan_one, data);
	free(d);
	return false;
}
struct dirs { char **v; int n; };
static void dirs_add(struct dirs *l, const char *p, int depth) {
	for (int i = 0; i < l->n; i++) if (!strcmp(l->v[i], p)) return;
	l->v = realloc(l->v, (l->n + 1) * sizeof *l->v);
	l->v[l->n++] = strdup(p);
	DIR *dp = depth ? opendir(p) : NULL;
	struct dirent *e;
	while (dp && (e = readdir(dp))) if (*e->d_name != '.' && e->d_type != DT_REG) {
		char *s = fmt("%s/%s", p, e->d_name);
		if (g_file_test(s, G_FILE_TEST_IS_DIR)) dirs_add(l, s, depth - 1);
		free(s);
	}
	if (dp) closedir(dp);
}
static bool dirs_in(const char *dir, void *data) { char *d = fmt("%s/applications", dir); dirs_add(data, d, DEEP); free(d); return false; }
int apps_dirs(char ***out) { struct dirs l = { 0 }; each_datadir(dirs_in, &l); *out = l.v; return l.n; }

int app_match(const struct app *a, const char *what) {
	if (!*what) return 1;
	if (!strcasecmp(a->name, what) || !strcasecmp(a->id, what) || !strcasecmp(last_part(a->id), what)) return 4;
	if (!strncasecmp(a->name, what, strlen(what))) return 3;
	if (strcasestr(a->name, what)) return 2;
	if (!what[1]) return 0; // uma letra so esta em toda parte
	if (strcasestr(a->id, what) || (a->generic && strcasestr(a->generic, what)) || (a->keywords && strcasestr(a->keywords, what))) return 1;
	size_t n = strcspn(a->exec, " "); // o nome do executavel, sem a pasta
	const char *b = a->exec;
	for (size_t i = 0; i < n; i++) if (a->exec[i] == '/') b = a->exec + i + 1;
	char *bin = strndup(b, a->exec + n - b);
	bool hit = strcasestr(bin, what) != NULL;
	free(bin);
	return hit;
}
static int by_name(const void *a, const void *b) { return strcasecmp((*(struct app **)a)->name, (*(struct app **)b)->name); }
int apps_scan(struct app ***out) {
	struct scan s = { 0 };
	each_datadir(scan_in, &s);
	for (int i = 0; i < s.ns; i++) free(s.seen[i]);
	free(s.seen);
	if (s.n) qsort(s.v, s.n, sizeof *s.v, by_name);
	*out = s.v;
	return s.n;
}

char *term_wrap(const char *term, const char *cmd) {
	static const struct { const char *bin, *opt; } how[] = { { "ptyxis", "--new-window --" }, { "gnome-terminal", "--" }, { "kgx", "-e" }, { "gnome-console", "-e" }, { "foot", "" }, { "footclient", "" },
		{ "kitty", "" }, { "alacritty", "-e" }, { "konsole", "-e" }, { "xterm", "-e" }, { "uxterm", "-e" }, { "urxvt", "-e" }, { "st", "-e" }, { "ghostty", "-e" }, { "wezterm", "start --" }, { "terminator", "-x" } };
	char *q = g_shell_quote(cmd), *r = NULL;
	if (term && *term) { // so os que se sabe como chamar; "xfce4-terminal", com regras proprias, fica com o automatico
		size_t n = strcspn(term, " ");
		const char *b = term;
		for (size_t i = 0; i < n; i++) if (term[i] == '/') b = term + i + 1;
		n -= b - term;
		for (size_t i = 0; i < sizeof how / sizeof *how && !r; i++) if (strlen(how[i].bin) == n && !strncmp(how[i].bin, b, n))
			r = fmt("command -v %.*s >/dev/null && exec %.*s %s sh -c %s; ", (int)(b - term + n), term, (int)(b - term + n), term, how[i].opt, q);
	}
	char *all = fmt("%sif command -v ptyxis >/dev/null; then exec ptyxis --new-window -- sh -c %s; elif command -v foot >/dev/null; then exec foot sh -c %s; else exec xterm -e sh -c %s; fi", r ? r : "", q, q, q);
	g_free(q); free(r);
	return all;
}
void app_run(const char *exec, const char *dir, bool terminal) {
	// tira os codigos de campo (%U, %f...) do Exec=
	char *cmd = malloc(strlen(exec) + 1), *o = cmd;
	for (const char *p = exec; *p; p++) {
		if (*p != '%') *o++ = *p;
		else if (p[1] == '%') { *o++ = '%'; p++; }
		else if (p[1]) p++;
	}
	*o = 0;
	char *cd = NULL, *all;
	if (dir && *dir) { char *q = g_shell_quote(dir); cd = fmt("cd %s && ", q); g_free(q); }
	if (terminal) {
		char *t = ini_get("wm.ini", "", "terminal"), *w = term_wrap(t, cmd);
		all = fmt("%s%s", cd ? cd : "", w);
		free(t); free(w);
	} else all = fmt("%s%s", cd ? cd : "", cmd);
	spawn(all);
	free(all); free(cd); free(cmd);
}

struct cached { char *id; struct app *app; cairo_surface_t *icon; bool icon_done; struct cached *next; };
static struct cached *cache;
static struct cached *cached(const char *id) {
	if (!id || strchr(id, '/')) id = "";
	for (struct cached *c = cache; c; c = c->next) if (!strcmp(c->id, id)) return c;
	struct cached *c = calloc(1, sizeof *c);
	c->id = strdup(id);
	if (*id) {
		struct find f = { id };
		each_datadir(find_in, &f);
		c->app = f.found;
		if (c->app) c->app->id = strdup(id);
	}
	c->next = cache;
	return cache = c;
}
const struct app *app_find(const char *id) { return cached(id)->app; }

// ---- icones

static cairo_surface_t *fit(cairo_surface_t *s, int px) { // cabe em px por px; consome s
	int w = cairo_image_surface_get_width(s), h = cairo_image_surface_get_height(s), big = w > h ? w : h;
	cairo_surface_t *out = NULL;
	if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS && w > 0 && h > 0) {
		out = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, px, px);
		cairo_t *c = cairo_create(out);
		double k = (double)px / big;
		cairo_translate(c, (px - w * k) / 2, (px - h * k) / 2);
		cairo_scale(c, k, k);
		cairo_set_source_surface(c, s, 0, 0);
		cairo_pattern_set_filter(cairo_get_source(c), px % big == 0 ? CAIRO_FILTER_NEAREST : CAIRO_FILTER_BEST);
		cairo_paint(c);
		cairo_destroy(c);
	}
	cairo_surface_destroy(s);
	return out;
}
static cairo_surface_t *load_file(const char *path, int px) {
	const char *dot = strrchr(path, '.');
	cairo_surface_t *out = NULL;
	if (winres_name(path)) { out = winres_load(path, px); return out ? fit(out, px) : NULL; }
	if (dot && !strcasecmp(dot, ".png")) return fit(cairo_image_surface_create_from_png(path), px);
	if (dot && !strcasecmp(dot, ".svg")) {
		RsvgHandle *h = rsvg_handle_new_from_file(path, NULL);
		if (h) {
			out = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, px, px);
			cairo_t *c = cairo_create(out);
			RsvgRectangle v = { 0, 0, px, px };
			rsvg_handle_render_document(h, c, &v, NULL);
			cairo_destroy(c);
			g_object_unref(h);
		}
	}
	return out;
}

// Trocas do usuario: ~/.config/w31/icons.ini, [icons] nome = caminho (Painel de Controle, Icones)
static struct swap { char *name, *to; } *swaps;
static int nswap = -1;
static void swap_cb(const char *sec, const char *k, const char *v) {
	if (strcmp(sec, "icons") || !*v) return;
	swaps = realloc(swaps, (nswap + 1) * sizeof *swaps);
	swaps[nswap++] = (struct swap){ strdup(k), strdup(v) };
}
char *icon_mapped(const char *name) {
	if (nswap < 0) {
		nswap = 0;
		char *p = config_path("icons.ini");
		ini_read(p, swap_cb);
		free(p);
	}
	for (int i = nswap - 1; name && i >= 0; i--) if (!strcmp(swaps[i].name, name)) return strdup(swaps[i].to);
	return NULL;
}
void icons_reload(void) {
	while (nswap > 0) { nswap--; free(swaps[nswap].name); free(swaps[nswap].to); }
	nswap = -1;
	for (struct cached *c = cache; c; c = c->next) if (c->icon_done) { cairo_surface_destroy(c->icon); c->icon = NULL; c->icon_done = false; }
}

struct ilook { const char *name; int px; cairo_surface_t *out; };
static bool icon_in(const char *dir, void *data) {
	struct ilook *l = data;
	static const char *themes[] = { "hicolor", "Adwaita", "breeze", "AdwaitaLegacy", NULL };
	static const char *sizes[] = { "32x32", "48x48", "64x64", "128x128", "256x256", "512x512", "scalable", "apps/48", "apps/32", NULL };
	for (int t = 0; themes[t]; t++)
		for (int i = 0; sizes[i]; i++) {
			if (atoi(sizes[i]) && atoi(sizes[i]) < l->px) continue;
			for (int e = 0; e < 2; e++) {
				char *p = fmt("%s/icons/%s/%s%s/%s.%s", dir, themes[t], sizes[i], strncmp(sizes[i], "apps", 4) ? "/apps" : "", l->name, e ? "svg" : "png");
				if (access(p, R_OK) == 0) l->out = load_file(p, l->px);
				free(p);
				if (l->out) return true;
			}
		}
	for (int e = 0; e < 2; e++) {
		char *p = fmt("%s/pixmaps/%s.%s", dir, l->name, e ? "svg" : "png");
		if (access(p, R_OK) == 0) l->out = load_file(p, l->px);
		free(p);
		if (l->out) return true;
	}
	return false;
}

// Reduz para as 16 cores do VGA com pontilhado ordenado, e a transparencia para liga/desliga.
bool g_vga;
static void to_vga(cairo_surface_t *s) {
	static const uint8_t pal[16][3] = { { 0, 0, 0 }, { 128, 0, 0 }, { 0, 128, 0 }, { 128, 128, 0 }, { 0, 0, 128 }, { 128, 0, 128 }, { 0, 128, 128 }, { 128, 128, 128 },
		{ 192, 192, 192 }, { 255, 0, 0 }, { 0, 255, 0 }, { 255, 255, 0 }, { 0, 0, 255 }, { 255, 0, 255 }, { 0, 255, 255 }, { 255, 255, 255 } };
	static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
	int w = cairo_image_surface_get_width(s), h = cairo_image_surface_get_height(s), st = cairo_image_surface_get_stride(s) / 4;
	cairo_surface_flush(s);
	uint32_t *px = (uint32_t *)cairo_image_surface_get_data(s);
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
		uint32_t p = px[y * st + x], a = p >> 24;
		if (a < 128) { px[y * st + x] = 0; continue; }
		int t = (bayer[y & 3][x & 3] * 2 - 15) * 3, best = 0;
		long bd = 1L << 40;
		for (int i = 0; i < 16; i++) {
			long d = 0;
			for (int k = 0; k < 3; k++) { long v = (long)(p >> (16 - 8 * k) & 255) * 255 / a + t - pal[i][k]; d += v * v * (k == 1 ? 4 : k == 0 ? 3 : 2); }
			if (d < bd) { bd = d; best = i; }
		}
		px[y * st + x] = 0xFF000000u | pal[best][0] << 16 | pal[best][1] << 8 | pal[best][2];
	}
	cairo_surface_mark_dirty(s);
}

cairo_surface_t *icon_load(const char *name, int px) {
	if (!name || !*name) return NULL;
	char *to = icon_mapped(name);
	cairo_surface_t *s = to ? load_file(to, px) : NULL; // se o arquivo sumiu, vale o de sempre
	free(to);
	if (s) ;
	else if (*name == '/') s = load_file(name, px);
	else {
		struct ilook l = { name, px };
		each_datadir(icon_in, &l);
		s = l.out;
	}
	if (s && g_vga) to_vga(s);
	return s;
}
cairo_surface_t *icon_own(const char *id, int px) {
	char *to = icon_mapped(id), *p = fmt("%s/icons/%s.svg", getenv("W31_SHARE") ?: W31_DATADIR, id);
	cairo_surface_t *s = to ? load_file(to, px) : NULL;
	if (!s) s = load_file(p, px);
	free(to); free(p);
	if (s && g_vga) to_vga(s);
	return s ? s : icon_generic(px);
}

// Icone generico: uma janelinha 3.1.
cairo_surface_t *icon_generic(int px) {
	cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, px, px);
	cairo_t *c = cairo_create(s);
	cairo_set_antialias(c, CAIRO_ANTIALIAS_NONE);
	cairo_scale(c, px / 32., px / 32.);
	d_rect(c, C_BLACK, 1, 3, 30, 26);
	d_rect(c, C_WHITE, 2, 4, 28, 24);
	d_rect(c, C_NAVY, 2, 4, 28, 6);
	d_rect(c, C_GRAY, 2, 4, 6, 6);
	d_rect(c, C_BLACK, 2, 10, 28, 1);
	d_rect(c, C_BLACK, 8, 4, 1, 6);
	d_rect(c, C_BLACK, 3, 6, 4, 1);
	for (int i = 0; i < 4; i++) d_rect(c, C_DARK, 5, 14 + i * 3, i == 3 ? 12 : 21, 1);
	cairo_destroy(c);
	return s;
}

cairo_surface_t *icon_for_app(const char *id) {
	struct cached *c = cached(id);
	if (!c->icon_done) {
		c->icon_done = true;
		int px = zp(32);
		c->icon = c->app ? icon_load(c->app->icon, px) : NULL;
		if (!c->icon && *c->id) c->icon = icon_load(c->id, px);
		if (!c->icon) c->icon = icon_generic(px);
	}
	return c->icon;
}
