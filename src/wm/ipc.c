// Socket de controle ($XDG_RUNTIME_DIR/w31.sock) e estado salvo para sobreviver a reinicios.
#include <errno.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include "wm.h"

static int lfd = -1;
static void state_load(void);
static char *state_path;
struct client { int fd; bool sub, keys, inh; /* keys: cuida das teclas de volume e brilho */ char buf[1024]; int len; };
static struct client cl[24];

void ipc_init(void) {
	const char *r = getenv("XDG_RUNTIME_DIR");
	if (!r) return;
	state_path = fmt("%s/w31.state", r);
	for (size_t i = 0; i < sizeof cl / sizeof *cl; i++) cl[i].fd = -1;
	state_load(); // ja: o primeiro state_save escreve por cima
}
void ipc_listen(void) { // so depois que o river nos aceitou: o soquete que ja existe pode ser do window manager que esta no lugar
	const char *r = getenv("XDG_RUNTIME_DIR");
	if (!r) return;
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	snprintf(a.sun_path, sizeof a.sun_path, "%s/w31.sock", r);
	unlink(a.sun_path);
	lfd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
	if (bind(lfd, (void *)&a, sizeof a) < 0 || listen(lfd, 8) < 0) { perror("w31-wm: socket"); close(lfd); lfd = -1; return; }
	setenv("W31_SOCK", a.sun_path, 1);
}

// Uma linha por janela: win <id> <desktop> <flags> <x> <y> <l> <a> <app_id> TAB <titulo>
static char *dump(void) {
	char *out = NULL;
	size_t n;
	FILE *f = open_memstream(&out, &n);
	fprintf(f, "desk %d %d\n", wm.cur + 1, wm.ndesk);
	if (wm.op.type || wm.kbop.type) fprintf(f, "op %d %d %d\n", wm.op.type, wm.op.started, wm.kbop.type);
	fprintf(f, "zoom %g %g\n", g_zoom, zoom_limit());
	keymap_dump(f);
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) {
		if (w->bar) { fprintf(f, "bar %d %d %d %d\n", w->x, w->y, w->w, w->h); continue; }
		fprintf(f, "win %s %d ", w->ident ? w->ident : "-", w->desk + 1);
		if (w == wm.focus) fputc('f', f);
		if (w->min) fputc('m', f);
		if (w->max) fputc('M', f);
		if (w->full) fputc('F', f);
		if (w->tile) fputc('t', f);
		if (w->parent) fputc('d', f);
		fprintf(f, ". %d %d %d %d %s\t", w->min ? w->ix : w->x, w->min ? w->iy : w->y, w->w, w->h, w->app && *w->app ? w->app : "-");
		for (const char *s = win_name(w); *s; s++) fputc((unsigned char)*s < 32 ? ' ' : *s, f);
		fputc('\n', f);
	}
	fputs("end\n", f);
	fclose(f);
	return out;
}
static bool put(int fd, const char *s) { return send(fd, s, strlen(s), MSG_DONTWAIT | MSG_NOSIGNAL) == (ssize_t)strlen(s); }
static void inhibit(void) { // vale enquanto quem pediu estiver ligado: se ele cair, os atalhos voltam
	bool on = false;
	for (size_t i = 0; i < sizeof cl / sizeof *cl; i++) on |= cl[i].fd >= 0 && cl[i].inh;
	if (on != wm.inhibit) { wm.inhibit = on; dirty(); }
}
static void drop(struct client *c) { bool i = c->inh; close(c->fd); *c = (struct client){ .fd = -1 }; if (i) inhibit(); }

void ipc_changed(void) {
	char *d = NULL;
	for (size_t i = 0; i < sizeof cl / sizeof *cl; i++) if (cl[i].fd >= 0 && cl[i].sub) {
		if (!d) d = dump();
		if (!put(cl[i].fd, d)) drop(&cl[i]); // assinante travado nao segura o WM
	}
	free(d);
}

bool ipc_say(const char *line) { // um recado para quem assina (a barra). Uma barra mais antiga que o window manager, ou um script, nao conta como quem cuida das teclas
	bool any = false;
	for (size_t i = 0; i < sizeof cl / sizeof *cl; i++) if (cl[i].fd >= 0 && cl[i].sub) { if (put(cl[i].fd, line)) any |= cl[i].keys; else drop(&cl[i]); }
	return any;
}

static struct win *by_ident(const char *id) {
	struct win *w;
	wl_list_for_each(w, &wm.wins, link) if (w->ident && !strcmp(w->ident, id)) return w;
	return NULL;
}
static void command(struct client *c, char *line) {
	char *arg = strchr(line, ' ');
	if (arg) *arg++ = 0;
	if (!strcmp(line, "list") || !strcmp(line, "subscribe")) {
		char *d = dump();
		put(c->fd, d);
		free(d);
		if (*line == 's') { c->sub = true; c->keys = arg && !strcmp(arg, "keys"); return; }
		drop(c);
		return;
	}
	if (!strcmp(line, "inhibit")) { c->inh = true; inhibit(); put(c->fd, "ok\n"); return; }
	char id[128] = "";
	int x, y, w, h, off = 0;
	if (!strncmp(line, "win-", 4)) { // win-focus|close|minimize|restore|maximize|send|at <id> ...
		struct win *v = arg && sscanf(arg, "%127s %n", id, &off) >= 1 ? by_ident(id) : NULL;
		const char *a = line + 4, *rest = v ? arg + off : "";
		bool ok = v != NULL;
		if (!ok) ;
		else if (!strcmp(a, "focus")) win_focus(v);
		else if (!strcmp(a, "close")) win_close(v);
		else if (!strcmp(a, "minimize")) win_minimize(v);
		else if (!strcmp(a, "restore")) win_restore(v);
		else if (!strcmp(a, "maximize")) win_maximize(v, true);
		else if (!strcmp(a, "send")) desk_send(v, atoi(rest) - 1);
		else if (!strcmp(a, "at") && sscanf(rest, "%d %d %d %d", &x, &y, &w, &h) == 4) {
			win_maximize(v, false);
			v->tile = 0;
			v->x = x; v->y = y;
			win_resize(v, w, h);
			wm.changed = true;
		} else ok = false;
		put(c->fd, ok ? "ok\n" : "erro\n");
	} else {
		if (!strcmp(line, "restart")) put(c->fd, "ok\n");
		put(c->fd, action_run(line, arg) ? "ok\n" : "comando desconhecido\n");
	}
	drop(c);
}

int ipc_poll(struct pollfd *p, int max) {
	int n = 0;
	if (lfd < 0) return 0;
	p[n++] = (struct pollfd){ lfd, POLLIN, 0 };
	for (size_t i = 0; i < sizeof cl / sizeof *cl && n < max; i++) if (cl[i].fd >= 0) p[n++] = (struct pollfd){ cl[i].fd, POLLIN, 0 };
	return n;
}
void ipc_handle(struct pollfd *p, int n) {
	for (int k = 0; k < n; k++) {
		if (!p[k].revents) continue;
		if (p[k].fd == lfd) {
			int fd = accept4(lfd, NULL, NULL, SOCK_CLOEXEC | SOCK_NONBLOCK);
			for (size_t i = 0; i < sizeof cl / sizeof *cl && fd >= 0; i++) if (cl[i].fd < 0) { cl[i] = (struct client){ .fd = fd }; fd = -1; }
			if (fd >= 0) close(fd);
			continue;
		}
		for (size_t i = 0; i < sizeof cl / sizeof *cl; i++) {
			struct client *c = &cl[i];
			if (c->fd != p[k].fd) continue;
			ssize_t r = read(c->fd, c->buf + c->len, sizeof c->buf - 1 - c->len);
			if (r <= 0) { if (r == 0 || errno != EAGAIN) drop(c); break; }
			c->len += r;
			c->buf[c->len] = 0;
			char *nl = strchr(c->buf, '\n');
			if (nl) { *nl = 0; c->len = 0; command(c, c->buf); }
			else if (c->len >= (int)sizeof c->buf - 1) drop(c);
			break;
		}
	}
}

// ---- estado salvo

void state_save(void) {
	if (!state_path || !wm.ready) return; // antes da primeira sequencia as janelas ainda nao tem lugar: gravaria um estado vazio
	char *tmp = fmt("%s.novo", state_path);
	FILE *f = fopen(tmp, "we");
	if (f) {
		fprintf(f, "%d %d\n", wm.cur, wm.ndesk);
		int z = 1;
		struct win *w;
		wl_list_for_each(w, &wm.wins, link) if (w->ident && !w->fresh) // tambem as que ainda nao responderam com o seu tamanho
			fprintf(f, "%s %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d\n", w->ident, z++, w->desk, w->x, w->y, w->w ? w->w : w->pw, w->h ? w->h : w->ph,
				w->min, w->max, w->tile, w->saved.x, w->saved.y, w->saved.w, w->saved.h, w->iplaced, w->ix, w->iy, w == wm.focus);
		fclose(f);
		rename(tmp, state_path);
	}
	free(tmp);
}

struct saved { char id[128]; int v[17]; };
static struct saved *sv;
static int nsv, sv_cur, sv_n;
static void state_load(void) {
	FILE *f = state_path ? fopen(state_path, "re") : NULL;
	if (!f) return;
	if (fscanf(f, "%d %d", &sv_cur, &sv_n) == 2) for (;;) {
		struct saved s;
		if (fscanf(f, "%127s", s.id) != 1) break;
		int i = 0;
		while (i < 17 && fscanf(f, "%d", &s.v[i]) == 1) i++;
		if (i < 17) break;
		sv = realloc(sv, (nsv + 1) * sizeof *sv);
		sv[nsv++] = s;
	}
	fclose(f);
}
bool state_restore(struct win *w) {
	for (int i = 0; w->ident && i < nsv; i++) {
		if (strcmp(sv[i].id, w->ident)) continue;
		const int *v = sv[i].v;
		if (sv_n > 0) { // primeira janela reconhecida: mesma sessao de antes
			wm.ndesk = sv_n > MAXDESK ? MAXDESK : sv_n;
			wm.cur = sv_cur < 0 || sv_cur >= wm.ndesk ? 0 : sv_cur;
			sv_n = 0;
		}
		w->z = v[0]; w->desk = v[1] < STICKY || v[1] >= MAXDESK ? wm.cur : v[1];
		w->x = v[2]; w->y = v[3]; w->w = v[4]; w->h = v[5];
		w->min = v[6]; w->max = v[7]; w->tile = v[8];
		w->saved = (struct rect){ v[9], v[10], v[11], v[12] };
		w->iplaced = v[13]; w->ix = v[14]; w->iy = v[15];
		if (v[16]) { wm.focus = w; wm.refocus = true; }
		sv[i].id[0] = 0;
		struct win *o; // mesma ordem de empilhamento de antes
		wl_list_remove(&w->link);
		struct wl_list *pos = &wm.wins;
		wl_list_for_each(o, &wm.wins, link) if (o->z > w->z || !o->z) { pos = &o->link; break; }
		wl_list_insert(pos->prev, &w->link);
		wm.restack = true;
		return true;
	}
	return false;
}
