// Impressoras pelo CUPS (lpstat, lpinfo, lpadmin): instalar, padrao, fila, opcoes, pausar.
#include <ctype.h>
#include "control.h"

enum { F_LIST = 10, F_ADD, F_REMOVE, F_DEFAULT, F_SETUP, F_QUEUE, F_PAUSE, F_TRY, F_STATUS, F_SERVICE };
struct prn { char *name, *state, *info; bool dflt, paused; };
static struct dlg *pd;
static struct prn *ps;
static int np;

static struct prn *cur(void) { int s = dlg_get(pd, F_LIST)->sel; return s >= 0 && s < np ? &ps[s] : NULL; }
static void status(const char *s) { if (pd) { setstr(&dlg_get(pd, F_STATUS)->text, s); ui_dirty(pd->w); } }
static void buttons(void) {
	struct prn *p = cur();
	static const int ids[] = { F_REMOVE, F_DEFAULT, F_SETUP, F_QUEUE, F_PAUSE, F_TRY };
	for (int i = 0; i < 6; i++) dlg_enable(pd, ids[i], p != NULL);
	if (p && p->dflt) dlg_enable(pd, F_DEFAULT, false);
	setstr(&dlg_get(pd, F_PAUSE)->text, p && p->paused ? _("Res&ume", "Continu&ar") : _("Pa&use", "P&ausar"));
	struct ctl *l = dlg_get(pd, F_STATUS);
	setstr(&l->text, p ? p->state : "");
}
static void refresh(void *x);
static void got(struct dlg *d, int st, char *out, char *err, void *data) {
	char *l[256], *keep = data, *def = NULL;
	int n = cmd_lines(out, l, 256);
	for (int i = 0; i < np; i++) { free(ps[i].name); free(ps[i].state); free(ps[i].info); }
	np = 0;
	for (int i = 0; i < n; i++) { // "printer X is idle.  enabled since ..." / "printer X disabled since" / "device for X: uri" / "system default destination: X"
		char nm[256], *q;
		if (sscanf(l[i], "printer %255s", nm) == 1) {
			bool off = strstr(l[i], " disabled since") != NULL, now = strstr(l[i], "now printing") != NULL;
			ps = realloc(ps, (np + 1) * sizeof *ps);
			ps[np++] = (struct prn){ strdup(nm), strdup(off ? _("Paused", "Pausada") : now ? _("Printing", "Imprimindo") : _("Ready", "Pronta")), NULL, false, off };
		} else if ((q = strstr(l[i], "default destination: "))) def = q + 21;
		else if (np && (q = strstr(l[i], "Description: "))) setstr(&ps[np - 1].info, q + 13);
	}
	char **v = malloc((np + 1) * sizeof *v);
	int sel = np ? 0 : -1;
	for (int i = 0; i < np; i++) {
		if (def && !strcmp(def, ps[i].name)) { ps[i].dflt = true; if (!keep) sel = i; }
		if (keep && !strcmp(keep, ps[i].name)) sel = i;
		v[i] = fmt("%s%s\t%s", ps[i].info && *ps[i].info ? ps[i].info : ps[i].name, ps[i].dflt ? _(" (default)", " (padrão)") : "", ps[i].state);
	}
	dlg_items(d, F_LIST, v, np);
	dlg_select(d, F_LIST, sel);
	for (int i = 0; i < np; i++) free(v[i]);
	free(v); free(keep);
	bool down = strstr(err, "not running") || strstr(err, "Bad file descriptor") || strstr(err, "Connection refused") || strstr(err, "No such file");
	dlg_show(d, F_SERVICE, down);
	buttons();
	if (down) status(_("The printing service is stopped.", "O serviço de impressão está parado."));
	else if (!np) status(_("No printers installed.", "Nenhuma impressora instalada."));
}
static void refresh(void *x) {
	static const char *const a[] = { "lpstat", "-l", "-p", "-d", NULL };
	if (!pd) return;
	struct prn *p = cur();
	cmd_run(pd, a, NULL, got, p ? strdup(p->name) : NULL);
}

// Comandos de administracao: quem esta no grupo wheel pode direto; senao, pkexec pergunta a senha.
struct adm { char **argv; char *msg; bool again; void (*then)(void); };
static void adm_free(struct adm *a) { g_strfreev(a->argv); free(a); }
static void adm_done(struct dlg *d, int st, char *out, char *err, void *data) {
	struct adm *a = data;
	if (st && !a->again && (strstr(err, "orbidden") || strstr(err, "nauthorized") || strstr(err, "not authorized") || strstr(err, "Not authorized") || strstr(err, "assword") || strstr(err, "permission"))) {
		a->again = true;
		int n = g_strv_length(a->argv);
		char **v = g_new0(char *, n + 2);
		v[0] = g_strdup("pkexec");
		memcpy(v + 1, a->argv, n * sizeof *v);
		g_free(a->argv);
		a->argv = v;
		cmd_run(d, (const char *const *)a->argv, NULL, adm_done, a);
		return;
	}
	if (st) failed(d->w, _("Printers", "Impressoras"), *err ? err : out);
	else if (a->then) a->then();
	adm_free(a);
	refresh(NULL);
}
static void adm(const char *msg, void (*then)(void), const char *first, ...) {
	struct adm *a = calloc(1, sizeof *a);
	GPtrArray *v = g_ptr_array_new();
	va_list ap;
	va_start(ap, first);
	for (const char *s = first; s; s = va_arg(ap, const char *)) g_ptr_array_add(v, g_strdup(s));
	va_end(ap);
	g_ptr_array_add(v, NULL);
	a->argv = (char **)g_ptr_array_free(v, FALSE);
	a->then = then;
	status(msg);
	cmd_run(pd, (const char *const *)a->argv, NULL, adm_done, a);
}

// ---- instalar
enum { A_FOUND = 40, A_URI, A_NAME, A_MODEL, A_MFIND, A_STATUS, A_SCAN, A_AUTO, A_MANUAL };
static struct dlg *ad;
static char **uris, **models; // a parte escondida de cada linha das listas
static int nuris, nmodels;
static void dev_got(struct dlg *d, int st, char *out, char *err, void *data) {
	char *l[512], **v = NULL;
	int n = cmd_lines(out, l, 512), k = 0;
	g_strfreev(uris);
	uris = g_new0(char *, n + 1);
	v = calloc(n + 1, sizeof *v);
	char *uri = NULL, *info = NULL, *model = NULL;
	for (int i = 0; i <= n; i++) { // lpinfo -l -v: blocos "Device: uri = ..." seguidos de "        info = ..."
		char *q;
		if (i == n || !strncmp(l[i], "Device:", 7)) {
			if (uri && strstr(uri, ":/")) {
				const char *t = info && *info && strcmp(info, "Unknown") ? info : model && strcmp(model, "Unknown") ? model : uri;
				uris[k] = g_strdup(uri);
				v[k++] = fmt("%s\t%s", t, g_str_has_prefix(uri, "usb") || strstr(uri, "ippusb") ? "USB" : _("network", "rede"));
			}
			uri = info = model = NULL;
			if (i < n && (q = strstr(l[i], "uri = "))) uri = q + 6;
		} else if ((q = strstr(l[i], "info = "))) info = q + 7;
		else if ((q = strstr(l[i], "make-and-model = "))) model = q + 17;
	}
	nuris = k;
	dlg_items(d, A_FOUND, v, k);
	while (k) free(v[--k]);
	free(v);
	setstr(&dlg_get(d, A_STATUS)->text, nuris ? _("Choose one, or type its address below.", "Escolha uma, ou digite o endereço abaixo.") : _("None found. Type the address below.", "Nenhuma encontrada. Digite o endereço abaixo."));
	dlg_enable(d, A_SCAN, true);
}
static void scan(struct dlg *d) {
	static const char *const a[] = { "lpinfo", "--timeout", "8", "-l", "-v", NULL };
	setstr(&dlg_get(d, A_STATUS)->text, _("Searching the network and USB...", "Procurando na rede e no USB..."));
	dlg_enable(d, A_SCAN, false);
	cmd_run(d, a, NULL, dev_got, NULL);
}
static char *all_models;
static void model_fill(struct dlg *d) {
	char *q = g_utf8_casefold(dlg_get(d, A_MFIND)->text, -1), *t = strdup(all_models ? all_models : ""), **l = malloc(20000 * sizeof *l), **v = malloc(20000 * sizeof *v), **words = g_strsplit(q, " ", 6);
	int n = cmd_lines(t, l, 20000);
	g_strfreev(models);
	models = g_new0(char *, n + 1);
	nmodels = 0;
	for (int i = 0; i < n && nmodels < 2000; i++) { // "drv:///sample.drv/generic.ppd Generic PostScript Printer"
		char *sp = strchr(l[i], ' ');
		if (!sp) continue;
		*sp++ = 0;
		char *f = g_utf8_casefold(sp, -1);
		bool ok = true;
		for (int k = 0; words[k]; k++) ok &= strstr(f, words[k]) != NULL;
		g_free(f);
		if (ok) { models[nmodels] = g_strdup(l[i]); v[nmodels++] = sp; }
	}
	dlg_items(d, A_MODEL, v, nmodels);
	dlg_select(d, A_MODEL, nmodels ? 0 : -1);
	free(l); free(v); free(t);
	g_strfreev(words);
	g_free(q);
}
static void model_got(struct dlg *d, int st, char *out, char *err, void *data) { setstr(&all_models, out); model_fill(d); }
static void model_en(struct dlg *d) {
	bool man = dlg_get(d, A_MANUAL)->on;
	dlg_enable(d, A_MODEL, man);
	dlg_enable(d, A_MFIND, man);
	if (man && !all_models) { static const char *const a[] = { "lpinfo", "-m", NULL }; cmd_run(d, a, NULL, model_got, NULL); }
	else if (man) model_fill(d);
}
static char *clean(const char *s) { // nome de fila: sem espacos, '/', '#'
	char *o = calloc(1, strlen(s) + 1), *q = o;
	for (const char *p = s; *p && q - o < 100; p++) { if (isalnum((unsigned char)*p) || *p == '-' || *p == '.') *q++ = *p; else if (q > o && q[-1] != '_') *q++ = '_'; }
	while (q > o && q[-1] == '_') *--q = 0;
	return o;
}
static void add_cb(struct dlg *d, int id) {
	int s = dlg_get(d, A_FOUND)->sel;
	if (id == A_FOUND && s >= 0 && s < nuris) {
		char *t = strdup(dlg_get(d, A_FOUND)->items[s]);
		t[strcspn(t, "\t(")] = 0;
		dlg_settext(d, A_URI, uris[s]);
		dlg_settext(d, A_NAME, g_strstrip(t));
		free(t);
		bool ipp = strstr(uris[s], "ipp") || strstr(uris[s], "_ipp");
		dlg_get(d, A_AUTO)->on = ipp;
		dlg_get(d, A_MANUAL)->on = !ipp;
		model_en(d);
	} else if (id == A_SCAN) scan(d);
	else if (id == A_AUTO || id == A_MANUAL) model_en(d);
	else if (id == A_MFIND) model_fill(d);
	else if (id == ID_CANCEL) { ad = NULL; dlg_close(d); }
	else if (id == ID_OK) {
		char *uri = strdup(g_strstrip(dlg_get(d, A_URI)->text)), *info = strdup(g_strstrip(dlg_get(d, A_NAME)->text));
		int m = dlg_get(d, A_MODEL)->sel;
		bool man = dlg_get(d, A_MANUAL)->on;
		if (*uri && !strstr(uri, ":/") && !strstr(uri, "://")) { char *t = fmt("ipp://%s/ipp/print", uri); free(uri); uri = t; } // so o nome ou o IP
		char *name = clean(*info ? info : "Impressora");
		if (!*uri || !*name || (man && m < 0)) ui_message(d->w, _("Printers", "Impressoras"), _("Choose a printer or type its address and a name.", "Escolha uma impressora ou digite o endereço e um nome."));
		else {
			char *model = strdup(man ? models[m] : "everywhere");
			ad = NULL;
			dlg_close(d);
			adm(_("Installing...", "Instalando..."), NULL, "lpadmin", "-p", name, "-D", *info ? info : name, "-v", uri, "-m", model, "-E", NULL);
			free(model);
		}
		free(uri); free(info); free(name);
	}
}
static void add_open(void) {
	if (ad) return;
	struct dlg *d = ad = dlg_open(pd->w, _("Install Printer", "Instalar Impressora"), 500, 428, add_cb, NULL);
	dlg_add(d, CT_LABEL, -1, 14, 10, 300, 16, _("&Printers found:", "&Impressoras encontradas:"));
	dlg_add(d, CT_LIST, A_FOUND, 14, 28, 372, 7 * 16 + 2, "")->tabs[0] = 300;
	dlg_add(d, CT_LABEL, A_STATUS, 14, 146, 372, 18, "");
	dlg_add(d, CT_LABEL, -1, 14, 172, 76, 22, _("&Address:", "&Endereço:"));
	dlg_add(d, CT_EDIT, A_URI, 92, 172, 294, 22, "");
	dlg_add(d, CT_LABEL, -1, 14, 202, 76, 22, _("&Name:", "&Nome:"));
	dlg_add(d, CT_EDIT, A_NAME, 92, 202, 294, 22, "");
	dlg_add(d, CT_RADIO, A_AUTO, 14, 234, 372, 19, _("&Driverless (any printer since about 2012)", "&Sem driver (qualquer impressora desde uns 2012)"))->on = true;
	dlg_add(d, CT_RADIO, A_MANUAL, 14, 256, 220, 19, _("Choose the &model:", "Escolher o &modelo:"));
	dlg_add(d, CT_EDIT, A_MFIND, 236, 254, 150, 22, "")->dis = true;
	dlg_add(d, CT_LIST, A_MODEL, 14, 282, 372, 8 * 16 + 2, "")->dis = true;
	dlg_okcancel(d, 400, 14);
	dlg_add(d, CT_BUTTON, A_SCAN, 400, 86, 84, 26, _("Searc&h", "&Buscar"));
	scan(d);
}

// ---- opcoes do papel, frente e verso, cor... (lpoptions -l)
enum { O_LIST = 60, O_VAL };
struct opt { char *key, *title, **vals; int nv, cur; };
static struct opt opts[64];
static int nopt;
static char *opt_prn;
static const char *opt_title(const char *key, const char *t) {
	static const char *const k[][3] = { { "PageSize", "Paper size", "Tamanho do papel" }, { "Duplex", "Both sides", "Frente e verso" }, { "ColorModel", "Color", "Cor" }, { "MediaType", "Paper type", "Tipo de papel" }, { "InputSlot", "Paper source", "Bandeja" }, { "cupsPrintQuality", "Quality", "Qualidade" }, { "Resolution", "Resolution", "Resolução" }, { "OutputBin", "Output tray", "Saída" }, { "print-color-mode", "Color", "Cor" } };
	for (size_t i = 0; i < sizeof k / sizeof *k; i++) if (!strcmp(k[i][0], key)) return _(k[i][1], k[i][2]);
	return t;
}
static void opt_free(void) { for (int i = 0; i < nopt; i++) { free(opts[i].key); free(opts[i].title); g_strfreev(opts[i].vals); } nopt = 0; }
static void opt_list(struct dlg *d, int sel) {
	char *v[64];
	for (int i = 0; i < nopt; i++) v[i] = fmt("%s\t%s", opts[i].title, opts[i].vals[opts[i].cur]);
	dlg_items(d, O_LIST, v, nopt);
	dlg_select(d, O_LIST, sel);
	for (int i = 0; i < nopt; i++) free(v[i]);
}
static void opt_vals(struct dlg *d) {
	int s = dlg_get(d, O_LIST)->sel;
	if (s < 0) return;
	dlg_items(d, O_VAL, opts[s].vals, opts[s].nv);
	dlg_select(d, O_VAL, opts[s].cur);
}
static void opt_cb(struct dlg *d, int id) {
	int s = dlg_get(d, O_LIST)->sel;
	if (id == O_LIST) opt_vals(d);
	else if (id == O_VAL && s >= 0) { opts[s].cur = dlg_get(d, O_VAL)->sel; opt_list(d, s); }
	else if (id == ID_OK || id == ID_CANCEL) {
		if (id == ID_OK) {
			const char *a[3 + 2 * 64 + 1] = { "lpoptions", "-p", opt_prn };
			char *o[64];
			int n = 3;
			for (int i = 0; i < nopt; i++) { o[i] = fmt("%s=%s", opts[i].key, opts[i].vals[opts[i].cur]); a[n++] = "-o"; a[n++] = o[i]; }
			a[n] = NULL;
			cmd_run(pd, a, NULL, NULL, NULL);
			for (int i = 0; i < nopt; i++) free(o[i]);
		}
		dlg_close(d);
		opt_free();
	}
}
static void opt_got(struct dlg *p, int st, char *out, char *err, void *data) { // "PageSize/Media Size: *A4 Letter Legal"
	char *l[64];
	int n = cmd_lines(out, l, 64);
	opt_free();
	for (int i = 0; i < n; i++) {
		char *sl = strchr(l[i], '/'), *co = strstr(l[i], ": ");
		if (!sl || !co || sl > co) continue;
		*sl = *co = 0;
		struct opt *o = &opts[nopt];
		*o = (struct opt){ strdup(l[i]), strdup(opt_title(l[i], sl + 1)), g_strsplit(co + 2, " ", 0), 0, 0 };
		for (o->nv = 0; o->vals[o->nv]; o->nv++) if (*o->vals[o->nv] == '*') { o->cur = o->nv; memmove(o->vals[o->nv], o->vals[o->nv] + 1, strlen(o->vals[o->nv])); }
		if (o->nv > 1) nopt++;
		else { free(o->key); free(o->title); g_strfreev(o->vals); }
	}
	if (!nopt) { failed(p->w, _("Printers", "Impressoras"), *err ? err : _("This printer has no options.", "Esta impressora não tem opções.")); return; }
	if (p->child) return;
	struct dlg *d = dlg_open(p->w, _("Printer Setup", "Configurar Impressora"), 470, 260, opt_cb, NULL);
	dlg_add(d, CT_LABEL, -1, 14, 10, 200, 16, _("&Option:", "&Opção:"));
	dlg_add(d, CT_LIST, O_LIST, 14, 28, 346, 10 * 16 + 2, "")->tabs[0] = 180;
	dlg_add(d, CT_LABEL, -1, 14, 208, 60, 22, _("&Value:", "&Valor:"));
	dlg_add(d, CT_COMBO, O_VAL, 78, 208, 282, 22, "");
	dlg_okcancel(d, 372, 14);
	opt_list(d, 0);
	opt_vals(d);
}

// ---- fila
enum { Q_LIST = 80, Q_CANCEL, Q_ALL };
static char *q_prn;
static void q_refresh(void *dlg);
static struct dlg *qd;
static void q_got(struct dlg *d, int st, char *out, char *err, void *data) { // "HP-12  user  1024  qua 23 dez ..."
	char *l[256], *v[256];
	int n = cmd_lines(out, l, 256), k = 0;
	for (int i = 0; i < n; i++) {
		char job[200], user[80], size[40];
		int off = 0;
		if (sscanf(l[i], "%199s %79s %39s %n", job, user, size, &off) < 3) continue;
		v[k++] = fmt("%s\t%s\t%s", job, user, off ? l[i] + off : "");
	}
	int keep = dlg_get(d, Q_LIST)->sel;
	dlg_items(d, Q_LIST, v, k);
	dlg_select(d, Q_LIST, keep < 0 ? 0 : keep);
	dlg_enable(d, Q_CANCEL, k > 0);
	dlg_enable(d, Q_ALL, k > 0);
	while (k) free(v[--k]);
	ui_timer(3000, q_refresh, NULL);
}
static void q_refresh(void *x) { if (qd) { const char *const a[] = { "lpstat", "-o", q_prn, NULL }; cmd_run(qd, a, NULL, q_got, NULL); } }
static void q_done(struct dlg *d, int st, char *out, char *err, void *data) { if (st) failed(d->w, _("Printers", "Impressoras"), err); q_refresh(NULL); }
static void q_cb(struct dlg *d, int id) {
	struct ctl *l = dlg_get(d, Q_LIST);
	if (id == Q_CANCEL && l->sel >= 0) { char *j = strdup(l->items[l->sel]); j[strcspn(j, "\t")] = 0; const char *const a[] = { "cancel", j, NULL }; cmd_run(d, a, NULL, q_done, NULL); free(j); }
	else if (id == Q_ALL) { const char *const a[] = { "cancel", "-a", q_prn, NULL }; cmd_run(d, a, NULL, q_done, NULL); }
	else if (id == ID_OK || id == ID_CANCEL) { qd = NULL; ui_timer(-1, q_refresh, NULL); dlg_close(d); }
}
static void q_open(struct prn *p) {
	char *t = fmt(_("Queue of %s", "Fila de %s"), p->info && *p->info ? p->info : p->name);
	setstr(&q_prn, p->name);
	struct dlg *d = qd = dlg_open(pd->w, t, 560, 220, q_cb, NULL);
	free(t);
	struct ctl *l = dlg_add(d, CT_LIST, Q_LIST, 14, 14, 420, 12 * 16 + 2, "");
	l->tabs[0] = 150; l->tabs[1] = 230;
	dlg_add(d, CT_BUTTON, ID_OK, 448, 14, 98, 26, _("Close", "Fechar"));
	dlg_add(d, CT_BUTTON, Q_CANCEL, 448, 58, 98, 26, _("&Delete", "&Excluir"))->dis = true;
	dlg_add(d, CT_BUTTON, Q_ALL, 448, 90, 98, 26, _("Delete &All", "Excluir &Tudo"))->dis = true;
	q_refresh(NULL);
}

static void removed(void *x) { struct prn *p = pd ? cur() : NULL; if (p) adm(_("Removing...", "Removendo..."), NULL, "lpadmin", "-x", p->name, NULL); }
static void test_done(struct dlg *d, int st, char *out, char *err, void *data) { if (st) failed(d->w, _("Printers", "Impressoras"), err); else status(_("Test page sent.", "Página de teste enviada.")); }
static void serv_done(struct dlg *d, int st, char *out, char *err, void *data) { if (st) failed(d->w, _("Printers", "Impressoras"), err); ui_timer(1000, refresh, NULL); }
static void cb(struct dlg *d, int id) {
	struct prn *p = cur();
	char *t;
	switch (id) {
	case F_LIST: buttons(); break;
	case F_ADD: add_open(); break;
	case F_REMOVE:
		if (!p) break;
		t = fmt(_("Remove the printer \"%s\"?", "Remover a impressora \"%s\"?"), p->info && *p->info ? p->info : p->name);
		ui_ask(d->w, _("Printers", "Impressoras"), t, removed, NULL);
		free(t);
		break;
	case F_DEFAULT: if (p) adm(_("Please wait...", "Aguarde..."), NULL, "lpadmin", "-d", p->name, NULL); break;
	case F_PAUSE: if (p) adm(_("Please wait...", "Aguarde..."), NULL, p->paused ? "cupsenable" : "cupsdisable", p->name, NULL); break;
	case F_LIST | ID_DBL: case F_SETUP:
		if (!p) break;
		setstr(&opt_prn, p->name);
		{ const char *const a[] = { "lpoptions", "-p", p->name, "-l", NULL }; cmd_run(d, a, NULL, opt_got, NULL); }
		break;
	case F_QUEUE: if (p) q_open(p); break;
	case F_TRY:
		if (!p) break;
		{ const char *const a[] = { "sh", "-c", "for f in /usr/share/cups/data/default-testpage.pdf /usr/share/cups/data/testprint; do [ -r \"$f\" ] && exec lp -d \"$0\" \"$f\"; done; echo 'W31' | lp -d \"$0\"", p->name, NULL }; cmd_run(d, a, NULL, test_done, NULL); }
		break;
	case F_SERVICE: { static const char *const a[] = { "pkexec", "systemctl", "enable", "--now", "cups.socket", "cups.service", NULL }; cmd_run(d, a, NULL, serv_done, NULL); break; }
	case ID_OK: case ID_CANCEL: ui_timer(-1, refresh, NULL); pd = NULL; dlg_close(d); break;
	}
}
void printers_open(struct uiwin *p) {
	if (pd) return;
	if (!cmd_has("lpstat")) { need(p, "Printing needs the package \"cups\":\nsudo dnf install cups", "Para imprimir é preciso o pacote \"cups\":\nsudo dnf install cups"); return; }
	struct dlg *d = pd = dlg_open(p, _("Printers", "Impressoras"), 500, 274, cb, NULL);
	np = 0;
	dlg_add(d, CT_LABEL, -1, 14, 10, 300, 16, _("Installed &Printers:", "&Impressoras Instaladas:"));
	dlg_add(d, CT_LIST, F_LIST, 14, 28, 344, 11 * 16 + 2, "")->tabs[0] = 260;
	dlg_add(d, CT_LABEL, F_STATUS, 14, 214, 344, 18, "");
	dlg_add(d, CT_BUTTON, F_SERVICE, 14, 236, 200, 26, _("&Start the printing service", "&Ligar o serviço"))->hide = true;
	dlg_add(d, CT_BUTTON, ID_OK, 372, 10, 114, 26, _("Close", "Fechar"));
	dlg_add(d, CT_BUTTON, F_ADD, 372, 44, 114, 24, _("&Install...", "I&nstalar..."));
	dlg_add(d, CT_BUTTON, F_DEFAULT, 372, 72, 114, 24, _("Set as &Default", "&Tornar Padrão"));
	dlg_add(d, CT_BUTTON, F_SETUP, 372, 100, 114, 24, _("&Setup...", "&Configurar..."));
	dlg_add(d, CT_BUTTON, F_QUEUE, 372, 128, 114, 24, _("&Queue...", "&Fila..."));
	dlg_add(d, CT_BUTTON, F_PAUSE, 372, 156, 114, 24, _("Pa&use", "P&ausar"));
	dlg_add(d, CT_BUTTON, F_TRY, 372, 184, 114, 24, _("&Test Page", "Pá&gina de Teste"));
	dlg_add(d, CT_BUTTON, F_REMOVE, 372, 212, 114, 24, _("&Remove...", "&Remover..."));
	buttons();
	refresh(NULL);
}
