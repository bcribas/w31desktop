// w31-saver: o protetor de tela. Quem o chama e' o w31-idle. Some com qualquer tecla, clique ou movimento do mouse.
//   w31-saver                    mostra o escolhido em ~/.config/w31/saver.ini
//   w31-saver --test [sec.k=v]   mostra ja, com opcoes ainda nao gravadas e sem senha
//   w31-saver --lock             se houver um na tela, tranca por baixo dele; falha se nao houver
//   w31-saver --stop             tira o que estiver na tela
// Com senha, o proprio desenho e' a tela de bloqueio (ext-session-lock). Ao voltar, este programa sai SEM destrancar: o compositor
// mantem tudo trancado ate o w31-lock assumir e pedir a senha. Em nenhum momento a area de trabalho aparece.
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/wait.h>
#include <unistd.h>
#include "anim.h"
#include "w31.h"
#include "ext-session-lock-v1-client-protocol.h"
#include "wlr-layer-shell-unstable-v1-client-protocol.h"

struct out {
	struct wl_output *o;
	uint32_t name;
	struct wl_surface *s;
	struct zwlr_layer_surface_v1 *layer, *old_layer;
	struct wl_surface *old_s;           // a superficie de antes de trancar, ate a tranca valer
	struct ext_session_lock_surface_v1 *ls;
	struct anim *a;
	struct buf *b[2];
	uint8_t *stale[2];                  // ladrilhos atrasados em cada buffer
	struct wl_callback *cb;
	uint32_t last;
	bool ready, fresh;
	struct out *next;
};
static struct out *outs;
static struct saver_opt opt;
static struct wl_display *dpy;
static struct wl_compositor *comp;
static struct wl_seat *seat;
static struct zwlr_layer_shell_v1 *shell;
static struct ext_session_lock_manager_v1 *lockman;
static struct ext_session_lock_v1 *lock;
static bool locked, denied, over, started;
static uint32_t t0;
static volatile sig_atomic_t sig_lock, sig_stop;
static int lockfd = -1;

static void activity(void) { if (now_ms() - t0 > 400) over = true; } // o clique em "Testar" ainda esta terminando

// ---- quadros
static void frame(struct out *o);
static void frame_done(void *d, struct wl_callback *cb, uint32_t t) { struct out *o = d; wl_callback_destroy(cb); o->cb = NULL; }
static const struct wl_callback_listener frame_l = { frame_done };
static bool slow; // na bateria, metade dos quadros: a mesma velocidade, em passos maiores
static int fps(struct anim *a) { return slow ? a->fps / 2 : a->fps; }
static void frame(struct out *o) {
	uint32_t now = now_ms();
	struct anim *a = o->a;
	if (!o->ready || o->cb || (!o->fresh && now - o->last < 1000u / fps(a) - 1)) return;
	int k = !o->b[0]->busy ? 0 : !o->b[1]->busy ? 1 : -1;
	if (k < 0) return;
	anim_step(a, o->last ? (now - o->last) / 1000. : 0);
	o->last = now;
	int n = a->tw * a->th;
	for (int i = 0; i < n; i++) if (a->dirty[i]) o->stale[0][i] = o->stale[1][i] = 1;
	uint32_t *to = o->b[k]->data;
	bool any = o->fresh;
	for (int ty = 0; ty < a->th; ty++) for (int tx = 0; tx < a->tw; tx++) {
		if (!o->stale[k][ty * a->tw + tx]) continue;
		int x0 = tx * TILE, w = a->w - x0 < TILE ? a->w - x0 : TILE;
		for (int y = ty * TILE; y < a->h && y < (ty + 1) * TILE; y++) memcpy(to + y * a->w + x0, a->px + y * a->w + x0, w * 4);
	}
	memset(o->stale[k], 0, n);
	for (int ty = 0; ty < a->th; ty++) for (int tx = 0; tx < a->tw; tx++) { // dano: o que mudou desde o quadro anterior, em faixas
		int run = 0;
		while (tx + run < a->tw && a->dirty[ty * a->tw + tx + run]) run++;
		if (run) { wl_surface_damage_buffer(o->s, tx * TILE, ty * TILE, run * TILE, TILE); any = true; }
		tx += run;
	}
	memset(a->dirty, 0, n);
	if (!any) return;
	if (o->fresh) wl_surface_damage_buffer(o->s, 0, 0, a->w, a->h);
	o->fresh = false;
	wl_surface_attach(o->s, o->b[k]->wl, 0, 0);
	o->b[k]->busy = true;
	o->cb = wl_surface_frame(o->s);
	wl_callback_add_listener(o->cb, &frame_l, o);
	wl_surface_commit(o->s);
}
static void sized(struct out *o, int w, int h) {
	if (w < 1 || h < 1) return;
	if (!o->a || o->a->w != w || o->a->h != h) {
		anim_free(o->a);
		o->a = anim_new(&opt, w, h);
		for (int i = 0; i < 2; i++) {
			buf_free(o->b[i]);
			free(o->stale[i]);
			o->b[i] = buf_new(w, h, WL_SHM_FORMAT_XRGB8888, false);
			o->stale[i] = malloc(o->a->tw * o->a->th);
			memset(o->stale[i], 1, o->a->tw * o->a->th);
		}
	}
	o->ready = o->fresh = true;
	frame(o);
}

// ---- as duas formas de cobrir a tela
static void ly_conf(void *d, struct zwlr_layer_surface_v1 *l, uint32_t serial, uint32_t w, uint32_t h) { zwlr_layer_surface_v1_ack_configure(l, serial); sized(d, w, h); }
static void ly_closed(void *d, struct zwlr_layer_surface_v1 *l) { over = true; }
static const struct zwlr_layer_surface_v1_listener ly_l = { ly_conf, ly_closed };
static void ls_conf(void *d, struct ext_session_lock_surface_v1 *l, uint32_t serial, uint32_t w, uint32_t h) { ext_session_lock_surface_v1_ack_configure(l, serial); sized(d, w, h); }
static const struct ext_session_lock_surface_v1_listener ls_l = { ls_conf };
static void drop_old(struct out *o) {
	if (o->old_layer) zwlr_layer_surface_v1_destroy(o->old_layer);
	if (o->old_s) wl_surface_destroy(o->old_s);
	o->old_layer = NULL;
	o->old_s = NULL;
}
static void cover(struct out *o) {
	if (o->cb) { wl_callback_destroy(o->cb); o->cb = NULL; }
	o->old_s = o->s; o->old_layer = o->layer;
	o->layer = NULL;
	o->ready = false;
	o->s = wl_compositor_create_surface(comp);
	if (lock) {
		o->ls = ext_session_lock_v1_get_lock_surface(lock, o->s, o->o);
		ext_session_lock_surface_v1_add_listener(o->ls, &ls_l, o);
		return; // o configure chega sozinho
	}
	o->layer = zwlr_layer_shell_v1_get_layer_surface(shell, o->s, o->o, ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, "w31-saver");
	zwlr_layer_surface_v1_add_listener(o->layer, &ly_l, o);
	zwlr_layer_surface_v1_set_anchor(o->layer, 15);
	zwlr_layer_surface_v1_set_exclusive_zone(o->layer, -1);
	zwlr_layer_surface_v1_set_keyboard_interactivity(o->layer, ZWLR_LAYER_SURFACE_V1_KEYBOARD_INTERACTIVITY_EXCLUSIVE);
	wl_surface_commit(o->s);
}
static void say(const char *how) { // para o --lock saber
	char *t = fmt("%d %s\n", getpid(), how);
	if (lockfd >= 0 && ftruncate(lockfd, 0) == 0 && pwrite(lockfd, t, strlen(t), 0) < 0) perror("w31-saver");
	free(t);
}
static void lk_locked(void *d, struct ext_session_lock_v1 *l) { locked = true; for (struct out *o = outs; o; o = o->next) drop_old(o); say("locked"); }
static void lk_finished(void *d, struct ext_session_lock_v1 *l) { denied = over = true; } // outro ja trancou: nada a proteger aqui
static const struct ext_session_lock_v1_listener lk_l = { lk_locked, lk_finished };
static bool can_lock(void) { // sem quem peca a senha depois, trancar seria prender o usuario do lado de fora
	char *own = config_path("lock");
	bool r = access(own, X_OK) == 0;
	free(own);
	char *all = strdup(getenv("PATH") ?: "/usr/bin"), *sv;
	for (char *p = strtok_r(all, ":", &sv); p && !r; p = strtok_r(NULL, ":", &sv)) { char *f = fmt("%s/swaylock", p); r = access(f, X_OK) == 0; free(f); }
	free(all);
	return r;
}
static void take_lock(void) {
	if (lock || !lockman || !can_lock()) return;
	lock = ext_session_lock_manager_v1_lock(lockman);
	ext_session_lock_v1_add_listener(lock, &lk_l, NULL);
	if (started) for (struct out *o = outs; o; o = o->next) cover(o);
}

// ---- entrada: qualquer coisa serve
static double mx = -1, my;
static struct wl_pointer *ptr;
static struct wl_keyboard *kbd;
static struct wl_touch *tch;
static void p_enter(void *d, struct wl_pointer *p, uint32_t ser, struct wl_surface *s, wl_fixed_t x, wl_fixed_t y) { wl_pointer_set_cursor(p, ser, NULL, 0, 0); mx = -1; }
static void p_leave(void *d, struct wl_pointer *p, uint32_t ser, struct wl_surface *s) {}
static void p_motion(void *d, struct wl_pointer *p, uint32_t t, wl_fixed_t fx, wl_fixed_t fy) {
	double x = wl_fixed_to_double(fx), y = wl_fixed_to_double(fy);
	if (mx < 0) { mx = x; my = y; }
	if ((x - mx) * (x - mx) + (y - my) * (y - my) > 25) activity();
}
static void p_button(void *d, struct wl_pointer *p, uint32_t ser, uint32_t t, uint32_t b, uint32_t st) { if (st) activity(); }
static void p_axis(void *d, struct wl_pointer *p, uint32_t t, uint32_t a, wl_fixed_t v) { activity(); }
static const struct wl_pointer_listener ptr_l = { .enter = p_enter, .leave = p_leave, .motion = p_motion, .button = p_button, .axis = p_axis };
static void k_map(void *d, struct wl_keyboard *k, uint32_t f, int32_t fd, uint32_t n) { close(fd); }
static void k_enter(void *d, struct wl_keyboard *k, uint32_t ser, struct wl_surface *s, struct wl_array *a) {}
static void k_leave(void *d, struct wl_keyboard *k, uint32_t ser, struct wl_surface *s) {}
static void k_key(void *d, struct wl_keyboard *k, uint32_t ser, uint32_t t, uint32_t c, uint32_t st) { if (st == 1) activity(); }
static void k_mods(void *d, struct wl_keyboard *k, uint32_t ser, uint32_t a, uint32_t b, uint32_t c, uint32_t e) {}
static void k_rep(void *d, struct wl_keyboard *k, int32_t r, int32_t dl) {}
static const struct wl_keyboard_listener kbd_l = { k_map, k_enter, k_leave, k_key, k_mods, k_rep };
static void t_down(void *d, struct wl_touch *w, uint32_t ser, uint32_t t, struct wl_surface *s, int32_t id, wl_fixed_t x, wl_fixed_t y) { activity(); }
static void t_up(void *d, struct wl_touch *w, uint32_t ser, uint32_t t, int32_t id) {}
static void t_motion(void *d, struct wl_touch *w, uint32_t t, int32_t id, wl_fixed_t x, wl_fixed_t y) {}
static void t_frame(void *d, struct wl_touch *w) {}
static void t_cancel(void *d, struct wl_touch *w) {}
static const struct wl_touch_listener tch_l = { .down = t_down, .up = t_up, .motion = t_motion, .frame = t_frame, .cancel = t_cancel };
static void caps(void *d, struct wl_seat *s, uint32_t c) {
	// um mouse sem fio dorme com o protetor na tela: ao voltar, o wl_pointer e' outro
	if (!(c & WL_SEAT_CAPABILITY_POINTER) && ptr) { wl_pointer_release(ptr); ptr = NULL; }
	if (!(c & WL_SEAT_CAPABILITY_KEYBOARD) && kbd) { wl_keyboard_release(kbd); kbd = NULL; }
	if (!(c & WL_SEAT_CAPABILITY_TOUCH) && tch) { wl_touch_release(tch); tch = NULL; }
	if (c & WL_SEAT_CAPABILITY_POINTER && !ptr) wl_pointer_add_listener(ptr = wl_seat_get_pointer(s), &ptr_l, NULL);
	if (c & WL_SEAT_CAPABILITY_KEYBOARD && !kbd) wl_keyboard_add_listener(kbd = wl_seat_get_keyboard(s), &kbd_l, NULL);
	if (c & WL_SEAT_CAPABILITY_TOUCH && !tch) wl_touch_add_listener(tch = wl_seat_get_touch(s), &tch_l, NULL);
}
static void seat_name(void *d, struct wl_seat *s, const char *n) {}
static const struct wl_seat_listener seat_l = { caps, seat_name };

// ---- registro
static void on_global(void *d, struct wl_registry *r, uint32_t n, const char *i, uint32_t v) {
#define G(var, iface, want) if (!strcmp(i, iface.name)) var = wl_registry_bind(r, n, &iface, v < want ? v : want)
	G(comp, wl_compositor_interface, 4);
	G(g_shm, wl_shm_interface, 1);
	G(shell, zwlr_layer_shell_v1_interface, 1);
	G(lockman, ext_session_lock_manager_v1_interface, 1);
	if (!strcmp(i, "wl_seat") && !seat) { seat = wl_registry_bind(r, n, &wl_seat_interface, v < 4 ? v : 4); wl_seat_add_listener(seat, &seat_l, NULL); }
	if (!strcmp(i, "wl_output")) {
		struct out *o = calloc(1, sizeof *o);
		o->o = wl_registry_bind(r, n, &wl_output_interface, 1);
		o->name = n;
		o->next = outs;
		outs = o;
		if (started) cover(o);
	}
}
static void on_global_rm(void *d, struct wl_registry *r, uint32_t n) {
	for (struct out **p = &outs; *p; p = &(*p)->next) if ((*p)->name == n) {
		struct out *o = *p;
		*p = o->next;
		drop_old(o);
		if (o->cb) wl_callback_destroy(o->cb);
		if (o->layer) zwlr_layer_surface_v1_destroy(o->layer);
		if (o->ls) ext_session_lock_surface_v1_destroy(o->ls);
		if (o->s) wl_surface_destroy(o->s);
		for (int i = 0; i < 2; i++) { buf_free(o->b[i]); free(o->stale[i]); }
		anim_free(o->a);
		wl_output_destroy(o->o);
		free(o);
		return;
	}
}
static const struct wl_registry_listener reg_l = { on_global, on_global_rm };

// ---- um por vez, com recados por sinal
static void on_sig(int s) { if (s == SIGUSR1) sig_lock = 1; else sig_stop = 1; }
static int other(char *how, int size) { // pid do que esta na tela, ou 0
	char *p = fmt("%s/w31-saver.pid", getenv("XDG_RUNTIME_DIR") ?: "/tmp"), b[64] = "";
	if (lockfd < 0) lockfd = open(p, O_RDWR | O_CREAT | O_CLOEXEC, 0600);
	free(p);
	if (lockfd < 0 || flock(lockfd, LOCK_EX | LOCK_NB) == 0) return 0;
	int pid = 0;
	if (pread(lockfd, b, sizeof b - 1, 0) > 0) { char w[16] = ""; sscanf(b, "%d %15s", &pid, w); snprintf(how, size, "%s", w); }
	return pid;
}
static int tell(int sig) {
	char how[16] = "";
	int pid = other(how, sizeof how);
	if (pid <= 1 || (sig == SIGUSR1 && !strcmp(how, "nolock"))) return 1;
	if (strcmp(how, "locked") || sig != SIGUSR1) kill(pid, sig);
	for (int i = 0; i < 60; i++) {
		if (sig == SIGUSR1 ? !strcmp(how, "locked") : !pid) return 0;
		usleep(50000);
		pid = other(how, sizeof how);
		if (sig == SIGUSR1 && !pid) return 1; // saiu nesse meio tempo
	}
	return 1;
}

int main(int argc, char **argv) {
	bool test = false;
	util_init();
	if (argc == 2 && !strcmp(argv[1], "--lock")) return tell(SIGUSR1);
	if (argc == 2 && !strcmp(argv[1], "--stop")) return tell(SIGTERM);
	saver_load(&opt);
	if (argc > 1 && !strcmp(argv[1], "--test")) {
		test = true;
		for (int i = 2; i < argc; i++) {
			char *s = strdup(argv[i]), *dot = strchr(s, '.'), *eq = dot ? strchr(dot, '=') : NULL;
			if (eq) { *dot = *eq = 0; saver_set(&opt, s, dot + 1, eq + 1); }
			free(s);
		}
	} else if (argc > 1) { fprintf(stderr, "uso: w31-saver [--test [secao.chave=valor...] | --lock | --stop]\n"); return 2; }
	if (!strcmp(opt.kind, "none")) return 0;
	char how[16];
	if (other(how, sizeof how)) return 0;
	say("showing");
	struct sigaction sa = { .sa_handler = on_sig };
	sigaction(SIGUSR1, &sa, NULL); sigaction(SIGTERM, &sa, NULL); sigaction(SIGINT, &sa, NULL);
	signal(SIGPIPE, SIG_IGN);
	sigset_t sigs, held; // os recados so entram durante a espera: assim nenhum se perde entre conferir e dormir
	sigemptyset(&held);
	sigaddset(&held, SIGUSR1); sigaddset(&held, SIGTERM); sigaddset(&held, SIGINT);
	sigprocmask(SIG_BLOCK, &held, &sigs);
	uint32_t power = now_ms() - 60000;
	if (!(dpy = wl_display_connect(NULL))) { fprintf(stderr, "w31-saver: sem servidor Wayland\n"); return 1; }
	wl_registry_add_listener(wl_display_get_registry(dpy), &reg_l, NULL);
	wl_display_roundtrip(dpy);
	if (!comp || !g_shm || !shell) { fprintf(stderr, "w31-saver: compositor sem layer-shell\n"); return 1; }
	t0 = now_ms();
	if (opt.password && !test) take_lock();
	started = true;
	for (struct out *o = outs; o; o = o->next) cover(o);
	while (!over && !sig_stop) {
		if (sig_lock) { sig_lock = 0; if (!lock) take_lock(); if (!lock) say("nolock"); }
		for (struct out *o = outs; o; o = o->next) if (o->a) frame(o);
		while (wl_display_prepare_read(dpy) < 0) wl_display_dispatch_pending(dpy);
		if (wl_display_flush(dpy) < 0 && errno != EAGAIN) break;
		if (now_ms() - power > 30000) { power = now_ms(); struct battery b; slow = battery_read(&b) && b.st == BT_DISCHARGING && !b.ac; }
		int wait = strcmp(opt.kind, "blank") ? 1000 : -1; // tela preta: nada a fazer ate alguem mexer
		for (struct out *o = outs; o; o = o->next) if (o->ready && !o->cb && strcmp(opt.kind, "blank")) { // o compositor ja quer o proximo: espera so a cadencia
			int left = 1000 / fps(o->a) - (int)(now_ms() - o->last);
			if (left < 2) left = 2;
			if (left < wait) wait = left;
		}
		struct pollfd p = { wl_display_get_fd(dpy), POLLIN, 0 };
		struct timespec ts = { wait / 1000, wait % 1000 * 1000000L };
		if (sig_stop || sig_lock) ts = (struct timespec){ 0 }, wait = 0;
		if (ppoll(&p, 1, wait < 0 ? NULL : &ts, &sigs) > 0) { if (wl_display_read_events(dpy) < 0) break; }
		else wl_display_cancel_read(dpy);
		if (wl_display_dispatch_pending(dpy) < 0) break;
	}
	bool ask = lock && !denied; // sem unlock: continua trancado
	wl_display_disconnect(dpy);
	sigprocmask(SIG_SETMASK, &sigs, NULL); // o w31-lock nao herda
	for (int i = 0; ask && i < 10; i++) { // o w31-lock volta com 0 quando a tranca e' dele
		int st = system("w31-lock");
		if (WIFEXITED(st) && WEXITSTATUS(st) == 0) break;
		usleep(200000);
	}
	return 0;
}
