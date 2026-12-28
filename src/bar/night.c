// Luz noturna: muda a cor dos monitores pelo wlr-gamma-control, conforme ~/.config/w31/night.ini.
// Mora na barra porque o compositor desfaz tudo quando a conexao que pediu termina.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>
#include "bar.h"
#include "wlr-gamma-control-unstable-v1-client-protocol.h"

enum { NEUTRAL = 6500, FADE = 30 }; // minutos para esquentar e esfriar
static struct zwlr_gamma_control_manager_v1 *mgr;
static struct wl_registry *reg;
struct go { struct wl_output *o; uint32_t name; struct zwlr_gamma_control_v1 *g; uint32_t size; int temp; bool bad; struct go *next; };
static struct go *outs;
static struct { bool on, always; int temp, from, to, test; time_t test_end; } cf;

static void rgb(double k, double *c) { // cor de um corpo negro (aproximacao de T. Helland), relativa a 6500 K
	static double ref[3];
	for (int pass = ref[0] ? 1 : 0; pass < 2; pass++) {
		double t = (pass ? k : NEUTRAL) / 100;
		c[0] = t <= 66 ? 255 : 329.698727446 * pow(t - 60, -0.1332047592);
		c[1] = t <= 66 ? 99.4708025861 * log(t) - 161.1195681661 : 288.1221695283 * pow(t - 60, -0.0755148492);
		c[2] = t >= 66 ? 255 : t <= 19 ? 0 : 138.5177312231 * log(t - 10) - 305.0447927307;
		for (int i = 0; i < 3; i++) { c[i] = fmin(fmax(c[i], 0), 255); if (!pass) ref[i] = c[i]; }
	}
	for (int i = 0; i < 3; i++) c[i] = fmin(c[i] / ref[i], 1);
}
static void set(struct go *o, int temp) {
	if (!o->g || !o->size || o->temp == temp) return;
	size_t n = o->size * 3 * sizeof(uint16_t);
	int fd = memfd_create("w31-gamma", MFD_CLOEXEC);
	uint16_t *t = malloc(n);
	double c[3];
	rgb(temp, c);
	for (int k = 0; k < 3; k++) for (uint32_t i = 0; i < o->size; i++) t[k * o->size + i] = (uint16_t)(65535. * i / (o->size - 1) * c[k]);
	if (fd >= 0 && write(fd, t, n) == (ssize_t)n) { lseek(fd, 0, SEEK_SET); zwlr_gamma_control_v1_set_gamma(o->g, fd); o->temp = temp; }
	if (fd >= 0) close(fd);
	free(t);
}
static void apply(void *d);
static void g_size(void *d, struct zwlr_gamma_control_v1 *g, uint32_t n) { struct go *o = d; o->size = n > 1 ? n : 0; o->temp = 0; apply(NULL); }
static void g_fail(void *d, struct zwlr_gamma_control_v1 *g) { struct go *o = d; zwlr_gamma_control_v1_destroy(g); o->g = NULL; o->bad = true; }
static const struct zwlr_gamma_control_v1_listener gl = { g_size, g_fail };

static int target(void) { // a temperatura de agora; 0: nada a fazer
	time_t now = time(NULL);
	if (cf.test && now < cf.test_end) return cf.test;
	if (!cf.on) return 0;
	if (cf.always || cf.from == cf.to) return cf.temp;
	struct tm t;
	localtime_r(&now, &t);
	int m = t.tm_hour * 60 + t.tm_min, len = (cf.to - cf.from + 1440) % 1440, in = (m - cf.from + 1440) % 1440, fade = len < 2 * FADE ? len / 2 : FADE;
	if (in >= len) return 0;
	double f = fade && in < fade ? (in + 1.) / fade : fade && len - in < fade ? (double)(len - in) / fade : 1;
	return (int)(NEUTRAL + (cf.temp - NEUTRAL) * f);
}
static void apply(void *d) {
	int t = target();
	if (!mgr) return;
	for (struct go *o = outs; o; o = o->next) {
		if (t && !o->g && !o->bad) { o->g = zwlr_gamma_control_manager_v1_get_gamma_control(mgr, o->o); zwlr_gamma_control_v1_add_listener(o->g, &gl, o); o->size = 0; }
		else if (!t && o->g) { zwlr_gamma_control_v1_destroy(o->g); o->g = NULL; } // devolve a cor original
		else if (t) set(o, t);
	}
	ui_timer(cf.test && time(NULL) < cf.test_end ? 1000 : cf.on ? 60000 : -1, apply, NULL);
}
static int hhmm(const char *s) { int h = 0, m = 0; sscanf(s, "%d:%d", &h, &m); return (h * 60 + m) % 1440; }
static void conf(const char *sec, const char *k, const char *v) {
	if (!strcmp(k, "on")) cf.on = atoi(v);
	else if (!strcmp(k, "always")) cf.always = atoi(v);
	else if (!strcmp(k, "temp")) cf.temp = atoi(v) < 1500 ? 1500 : atoi(v) > NEUTRAL ? NEUTRAL : atoi(v);
	else if (!strcmp(k, "from")) cf.from = hhmm(v);
	else if (!strcmp(k, "to")) cf.to = hhmm(v);
	else if (!strcmp(k, "test")) { long e = 0; if (sscanf(v, "%d %ld", &cf.test, &e) == 2) cf.test_end = e; if (cf.test < 1500) cf.test = 1500; }
}
void night_load(void) {
	memset(&cf, 0, sizeof cf);
	cf.temp = 4000; cf.from = 20 * 60; cf.to = 6 * 60;
	char *p = config_path("night.ini");
	ini_read(p, conf);
	free(p);
	apply(NULL);
}
static void on_global(void *d, struct wl_registry *r, uint32_t n, const char *i, uint32_t v) {
	if (!strcmp(i, zwlr_gamma_control_manager_v1_interface.name)) mgr = wl_registry_bind(r, n, &zwlr_gamma_control_manager_v1_interface, 1);
	else if (!strcmp(i, "wl_output")) {
		struct go *o = calloc(1, sizeof *o);
		*o = (struct go){ .o = wl_registry_bind(r, n, &wl_output_interface, 1), .name = n, .next = outs };
		outs = o;
		lid_outputs();
	} else return;
	ui_timer(300, apply, NULL); // monitor novo
}
static void on_gone(void *d, struct wl_registry *r, uint32_t n) {
	for (struct go **p = &outs, *o; (o = *p); p = &o->next) if (o->name == n) {
		*p = o->next;
		if (o->g) zwlr_gamma_control_v1_destroy(o->g);
		wl_output_destroy(o->o);
		free(o);
		lid_outputs();
		return;
	}
}
static const struct wl_registry_listener rl = { on_global, on_gone };
void night_init(void) {
	reg = wl_display_get_registry(ui_display());
	wl_registry_add_listener(reg, &rl, NULL);
	night_load();
}
