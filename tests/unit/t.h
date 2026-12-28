// Verificacoes dos testes em C: ok("nome", condicao). No fim, return done().
#pragma once
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
static int fails_;
static inline void ok(const char *name, bool c) { if (!c) fails_++; printf("%s %s\n", c ? "ok    " : "FALHOU", name); }
static inline int done(void) { printf("%d falha(s)\n", fails_); return fails_ > 0; }
static inline void wfile(const char *path, const char *text) { // cria as pastas do caminho
	char *p = strdup(path);
	for (char *q = p + 1; (q = strchr(q, '/')); q++) { *q = 0; mkdir(p, 0700); *q = '/'; }
	FILE *f = fopen(p, "w");
	if (!f) { perror(p); exit(2); }
	fputs(text, f);
	fclose(f);
	free(p);
}
static inline char *tmpdir(void) { // pasta so deste teste, em $TMPDIR; vira o HOME
	char *d = NULL;
	if (asprintf(&d, "%s/w31-teste-XXXXXX", getenv("TMPDIR") ?: "/var/tmp") < 0 || !mkdtemp(d)) { perror("mkdtemp"); exit(2); }
	setenv("HOME", d, 1);
	unsetenv("XDG_CONFIG_HOME"); unsetenv("XDG_DATA_HOME"); unsetenv("W31_SHARE");
	return d;
}
static inline void cleanup(const char *d) { char *c = NULL; if (strstr(d, "/w31-teste-") && asprintf(&c, "rm -rf '%s'", d) > 0 && system(c)) perror(c); free(c); }
