// Som: qual arquivo toca em cada evento, como no 3.1. Quem toca e' o w31-sound, conforme ~/.config/w31/sounds.ini.
#include <dirent.h>
#include "control.h"

enum { F_EV = 10, F_FILES, F_TRY, F_BROWSE, F_ON, F_BRING, F_VOLUME };
static const struct { const char *id, *en, *pt; } evs[] = {
	{ "start", "Session Start", "Início da Sessão" }, { "exit", "Session End", "Fim da Sessão" }, { "notify", "Notification", "Aviso de Programa" }, { "asterisk", "Message", "Mensagem" },
	{ "question", "Question", "Pergunta" }, { "exclamation", "Warning", "Alerta" }, { "stop", "Error", "Erro" }, { "shot", "Screenshot", "Foto da Tela" }, { "volume", "Volume Changed", "Mudança de Volume" }, { "mines-win", "Minefield: Won", "Campo Minado: Vitória" }, { "mines-boom", "Minefield: Lost", "Campo Minado: Explosão" } };
enum { NE = sizeof evs / sizeof *evs };
static struct dlg *sd;
static char *cur[NE];            // "none", nome de um dos nossos ou caminho
static struct { char *label, *val; } *fs;
static int nf;

static char *share(const char *n) { return fmt("%s/%s", getenv("W31_SHARE") ?: W31_DATADIR, n); }
static const char *found;
static char *found_v;
static void dflt_cb(const char *sec, const char *k, const char *v) { if (!strcmp(sec, "events") && !strcmp(k, found)) setstr(&found_v, v); }
static void f_add(const char *label, const char *val) {
	fs = realloc(fs, (nf + 1) * sizeof *fs);
	fs[nf].label = strdup(label);
	fs[nf++].val = strdup(val);
}
static int by_label(const void *a, const void *b) { return strcasecmp(*(char *const *)a, *(char *const *)b); }
static void scan(const char *dir, bool ours) {
	DIR *d = opendir(dir);
	struct dirent *e;
	int n0 = nf;
	while (d && (e = readdir(d))) {
		const char *x = strrchr(e->d_name, '.');
		if (*e->d_name == '.' || !x || strcasecmp(x, ".wav")) continue;
		char *p = fmt("%s/%s", dir, e->d_name), *l = ours ? strndup(e->d_name, x - e->d_name) : fmt("Windows 3.1: %s", e->d_name);
		f_add(l, ours ? e->d_name : p);
		free(p); free(l);
	}
	if (d) closedir(d);
	qsort(fs + n0, nf - n0, sizeof *fs, by_label);
}
static void files(void) {
	while (nf) { nf--; free(fs[nf].label); free(fs[nf].val); }
	f_add(_("<none>", "<nenhum>"), "none");
	char *a = share("sounds"), *b = data_path("win31");
	scan(a, true);
	scan(b, false);
	free(a); free(b);
	for (int i = 0; i < NE; i++) { // um arquivo qualquer do usuario
		bool has = false;
		for (int k = 0; k < nf; k++) has |= !strcmp(fs[k].val, cur[i]);
		if (!has) f_add(strrchr(cur[i], '/') ? strrchr(cur[i], '/') + 1 : cur[i], cur[i]);
	}
	char **v = malloc(nf * sizeof *v);
	for (int i = 0; i < nf; i++) v[i] = fs[i].label;
	dlg_items(sd, F_FILES, v, nf);
	free(v);
}
static void show(void) {
	int e = dlg_get(sd, F_EV)->sel;
	for (int i = 0; e >= 0 && i < nf; i++) if (!strcmp(fs[i].val, cur[e])) dlg_select(sd, F_FILES, i);
}
static void load(void) {
	char *def = share("sounds.ini"), *on = ini_get("sounds.ini", "", "enabled");
	for (int i = 0; i < NE; i++) {
		char *v = ini_get("sounds.ini", "events", evs[i].id);
		setstr(&found_v, NULL);
		found = evs[i].id;
		if (!v || !*v) ini_read(def, dflt_cb);
		setstr(&cur[i], v && *v ? v : found_v ? found_v : "none");
		free(v);
	}
	dlg_get(sd, F_ON)->on = !on || atoi(on);
	free(on); free(def);
}
static void brought(void *x) { if (sd) { load(); files(); show(); } }
static void test(const char *val) {
	if (!strcmp(val, "none")) return;
	char *q = shq(val), *c = fmt("exec w31-sound --file %s", q);
	spawn(c);
	free(q); free(c);
}
static void chosen(const char *path, void *x) {
	int e = sd ? dlg_get(sd, F_EV)->sel : -1;
	if (e < 0) return;
	setstr(&cur[e], path);
	files();
	show();
	test(path);
}
static void cb(struct dlg *d, int id) {
	int e = dlg_get(d, F_EV)->sel, f = dlg_get(d, F_FILES)->sel;
	switch (id) {
	case F_EV: show(); break;
	case F_FILES: if (e >= 0 && f >= 0) setstr(&cur[e], fs[f].val); break;
	case F_EV | ID_DBL: case F_FILES | ID_DBL: case F_TRY: if (e >= 0) { if (f >= 0) setstr(&cur[e], fs[f].val); test(cur[e]); } break;
	case F_BROWSE: file_open(d->w, _("Sound File", "Arquivo de Som"), NULL, _("Sounds", "Sons"), "*.wav;*.ogg;*.oga;*.flac;*.mp3", chosen, NULL); break;
	case F_BRING: win31_open(d->w, brought, NULL); break;
	case F_VOLUME: spawn("exec w31-control sound"); break;
	case ID_OK:
		ini_set("sounds.ini", "", "enabled", dlg_get(d, F_ON)->on ? "1" : "0");
		for (int i = 0; i < NE; i++) ini_set("sounds.ini", "events", evs[i].id, cur[i]);
		// fall through
	case ID_CANCEL: sd = NULL; dlg_close(d); break;
	}
}
void sounds_open(struct uiwin *p) {
	if (sd) return;
	struct dlg *d = sd = dlg_open(p, _("Sound", "Som"), 560, 268, cb, NULL);
	dlg_add(d, CT_LABEL, -1, 14, 10, 200, 18, _("&Events:", "&Eventos:"));
	dlg_add(d, CT_LIST, F_EV, 14, 30, 196, 11 * 16 + 2, "");
	dlg_add(d, CT_LABEL, -1, 222, 10, 200, 18, _("&Files:", "Ar&quivos:"));
	dlg_add(d, CT_LIST, F_FILES, 222, 30, 210, 11 * 16 + 2, "");
	dlg_add(d, CT_CHECK, F_ON, 14, 222, 300, 19, _("E&nable system sounds", "&Ligar os sons do sistema"));
	dlg_okcancel(d, 452, 14);
	dlg_add(d, CT_BUTTON, F_TRY, 452, 86, 94, 26, _("&Test", "&Testar"));
	dlg_add(d, CT_BUTTON, F_BROWSE, 452, 118, 94, 26, _("&Browse...", "&Procurar..."));
	dlg_add(d, CT_BUTTON, F_VOLUME, 452, 150, 94, 26, _("&Volume...", "&Volume..."));
	dlg_add(d, CT_BUTTON, F_BRING, 350, 220, 196, 26, _("Bring from Windows &3.1...", "Trazer do Windows &3.1..."));
	char *v[NE];
	for (int i = 0; i < NE; i++) v[i] = (char *)_(evs[i].en, evs[i].pt);
	dlg_items(d, F_EV, v, NE);
	load();
	files();
	dlg_select(d, F_EV, 0);
	show();
}
