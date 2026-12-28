#include <errno.h>
#include <math.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include "w31.h"

bool lang_pt;

void util_init(void) {
	const char *v[] = { getenv("LC_ALL"), getenv("LC_MESSAGES"), getenv("LANG") };
	for (int i = 0; i < 3; i++)
		if (v[i] && *v[i]) { lang_pt = !strncmp(v[i], "pt", 2); break; }
}

void setstr(char **dst, const char *src) {
	char *n = src ? strdup(src) : NULL;
	free(*dst);
	*dst = n;
}

char *fmt(const char *f, ...) {
	char *s = NULL;
	va_list a;
	va_start(a, f);
	if (vasprintf(&s, f, a) < 0) abort();
	va_end(a);
	return s;
}

uint32_t now_ms(void) {
	struct timespec t;
	clock_gettime(CLOCK_MONOTONIC, &t);
	return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

static char *cur_theme, *cur_size;
static void cur_cb(const char *sec, const char *k, const char *v) {
	if (strcmp(sec, "input")) return;
	if (!strcmp(k, "cursor-theme")) setstr(&cur_theme, v);
	if (!strcmp(k, "cursor-size")) setstr(&cur_size, v);
}
void spawn(const char *cmd) {
	pid_t p = fork();
	if (p) { if (p > 0) waitpid(p, NULL, 0); return; }
	setsid();
	if (fork()) _exit(0);
	signal(SIGCHLD, SIG_DFL);
	signal(SIGPIPE, SIG_DFL);
	char *f = config_path("wm.ini"); // o ponteiro pode ter mudado depois que a sessao comecou
	ini_read(f, cur_cb);
	if (cur_theme && *cur_theme) setenv("XCURSOR_THEME", cur_theme, 1);
	if (cur_size && atoi(cur_size) > 0) setenv("XCURSOR_SIZE", cur_size, 1);
	execl("/bin/sh", "sh", "-c", cmd, (char *)NULL);
	_exit(127);
}

void snd_play(const char *event) {
	char *c = fmt("exec w31-sound %s", event);
	spawn(c);
	free(c);
}
char *data_path(const char *name) {
	const char *x = getenv("XDG_DATA_HOME");
	return x && *x ? fmt("%s/w31/%s", x, name) : fmt("%s/.local/share/w31/%s", getenv("HOME") ?: "", name);
}

static char *trim(char *s) {
	while (*s == ' ' || *s == '\t') s++;
	char *e = s + strlen(s);
	while (e > s && strchr(" \t\r\n", e[-1])) *--e = 0;
	return s;
}

bool ini_read(const char *path, void (*cb)(const char *, const char *, const char *)) {
	FILE *f = fopen(path, "re");
	if (!f) return false;
	char *line = NULL, sec[64] = "";
	size_t cap = 0;
	while (getline(&line, &cap, f) > 0) {
		char *s = trim(line);
		if (!*s || *s == '#' || *s == ';') continue;
		if (*s == '[') {
			char *e = strchr(s, ']');
			if (e) { *e = 0; snprintf(sec, sizeof sec, "%s", s + 1); }
			continue;
		}
		char *eq = strchr(s, '=');
		if (!eq) continue;
		*eq = 0;
		cb(sec, trim(s), trim(eq + 1));
	}
	free(line);
	fclose(f);
	return true;
}

char *config_path(const char *name) {
	const char *x = getenv("XDG_CONFIG_HOME");
	return x && *x ? fmt("%s/w31/%s", x, name) : fmt("%s/.config/w31/%s", getenv("HOME") ?: "", name);
}

static void mkdirs(char *p) { // todos os diretorios antes da ultima barra
	for (char *q = p + 1; (q = strchr(q, '/')); q++) { *q = 0; mkdir(p, 0700); *q = '/'; }
}
static bool same_key(const char *line, const char *key) { // "  key = ..."
	size_t n = strlen(key);
	while (*line == ' ' || *line == '\t') line++;
	if (strncasecmp(line, key, n)) return false;
	for (line += n; *line == ' ' || *line == '\t'; line++) ;
	return *line == '=';
}
bool ini_set(const char *file, const char *sec, const char *key, const char *val) {
	char *p = config_path(file), *tmp = fmt("%s.novo", p), *line = NULL;
	mkdirs(p);
	FILE *f = fopen(p, "re");
	if (!f) { char *sys = fmt("%s/%s", W31_DATADIR, file); f = fopen(sys, "re"); free(sys); } // parte do modelo do sistema: enquanto o do usuario nao existe, vale ele
	FILE *o = fopen(tmp, "we");
	if (!o) { fprintf(stderr, "%s: %s\n", tmp, strerror(errno)); if (f) fclose(f); free(p); free(tmp); return false; }
	size_t cap = 0;
	const char *eq = strstr(file, "mimeapps.list") ? "=" : " = "; // o xdg-open nao entende espacos ali
	bool in = !*sec, done = !val;
	int blank = 0; // linhas vazias seguradas, para a chave nova ficar junto da secao
	while (f && getline(&line, &cap, f) > 0) {
		char *s = line;
		while (*s == ' ' || *s == '\t') s++;
		if (*s == '\n' || !*s) { blank++; continue; }
		if (*s == '[') {
			if (in && !done) { fprintf(o, "%s%s%s\n", key, eq, val); done = true; }
			char *e = strchr(s, ']');
			in = e && (size_t)(e - s - 1) == strlen(sec) && !strncmp(s + 1, sec, strlen(sec));
		} else if (in && *s != '#' && *s != ';' && same_key(s, key)) {
			for (; blank; blank--) fputc('\n', o);
			if (!done) fprintf(o, "%s%s%s\n", key, eq, val);
			done = true;
			continue;
		}
		for (; blank; blank--) fputc('\n', o);
		fputs(line, o);
		if (line[strlen(line) - 1] != '\n') fputc('\n', o);
	}
	if (!done) {
		if (!in) fprintf(o, "\n[%s]\n", sec);
		fprintf(o, "%s%s%s\n", key, eq, val);
	}
	free(line);
	if (f) fclose(f);
	bool ok = !ferror(o);
	ok = fclose(o) == 0 && ok && rename(tmp, p) == 0; // so troca se gravou inteiro
	free(p); free(tmp);
	return ok;
}

static const char *want_sec, *want_key;
static char *got;
static void get_cb(const char *sec, const char *k, const char *v) { if (!strcmp(sec, want_sec) && !strcasecmp(k, want_key)) setstr(&got, v); }
char *ini_get(const char *file, const char *sec, const char *key) {
	char *p = config_path(file);
	want_sec = sec; want_key = key; got = NULL;
	if (!ini_read(p, get_cb)) { char *sys = fmt("%s/%s", W31_DATADIR, file); ini_read(sys, get_cb); free(sys); }
	free(p);
	return got;
}
char *read_line(const char *path) {
	FILE *f = fopen(path, "re");
	char *l = NULL;
	size_t cap = 0;
	if (!f) return NULL;
	if (getline(&l, &cap, f) < 0) { free(l); l = NULL; }
	else l[strcspn(l, "\n")] = 0;
	fclose(f);
	return l;
}

const double zoom_steps[ZOOM_N] = { 1, 1.25, 1.5, 1.75, 2, 2.5, 3, 4 };
double zoom_max(int w, int h) { // o maior em que as nossas janelas ainda cabem num monitor de w x h pixels logicos
	double m = 1;
	for (int i = 0; i < ZOOM_N; i++) if (w / zoom_steps[i] >= 610 && h / zoom_steps[i] >= 480) m = zoom_steps[i];
	return m;
}
double zoom_for(int px, int mm) {
	if (px <= 0 || mm <= 160) return 1; // sem medida, ou a de mentira das TVs e projetores (160x90)
	double z = floor(px * 25.4 / mm / 125 * 4 + .5) / 4; // ate uns 140 pontos por polegada, os pixels originais; dali em diante, de 25 em 25%
	return z < 1 ? 1 : z > 3 ? 3 : z;
}
