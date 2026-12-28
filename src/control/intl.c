// Idioma e formatos desta sessao (~/.config/w31/session.ini, lido por w31-session ao entrar).
#include "control.h"

enum { F_LANG = 10, F_FIND, F_FMT, F_SAMPLE, F_KEYB, F_MORE };
struct loc { char *id, *name; };
static struct loc *ls;
static int nl, *hit, nh;
static struct dlg *dd;
static char *lang, *form;
static const char *const cats[] = { "LC_TIME", "LC_NUMERIC", "LC_MONETARY", "LC_MEASUREMENT", "LC_PAPER" };

static void sample_got(struct dlg *d, int st, char *out, char *err, void *data) { setstr(&dlg_get(d, F_SAMPLE)->text, out); ui_dirty(d->w); }
static const char *fmt_id(void) { int s = dlg_get(dd, F_FMT)->sel, l = dlg_get(dd, F_LANG)->sel; return s > 0 ? ls[s - 1].id : l >= 0 && l < nh ? ls[hit[l]].id : "C.UTF-8"; }
static void sample(void) {
	char *q = shq(fmt_id()), *c = fmt("export LC_ALL=%s; date '+%%A, %%x  %%X'; printf \"%%'.2f   \" 1234567.89 2>/dev/null || LC_ALL=C printf '1234567.89   '; locale currency_symbol", q);
	const char *const a[] = { "bash", "-c", c, NULL };
	cmd_run(dd, a, NULL, sample_got, NULL);
	free(q); free(c);
}
static void fill(bool here) {
	char *q = g_utf8_casefold(dlg_get(dd, F_FIND)->text, -1), **v = malloc((nl + 1) * sizeof *v);
	int s = 0;
	nh = 0;
	for (int i = 0; i < nl; i++) {
		char *f = g_utf8_casefold(ls[i].name, -1);
		if (!*q || strstr(f, q)) { if (lang && !strcmp(ls[i].id, lang)) s = nh; hit[nh] = i; v[nh++] = ls[i].name; }
		g_free(f);
	}
	g_free(q);
	dlg_items(dd, F_LANG, v, nh);
	dlg_select(dd, F_LANG, nh ? s : -1);
	free(v);
}
static int by_name(const void *a, const void *b) { return strcoll(((const struct loc *)a)->name, ((const struct loc *)b)->name); }
static void got(struct dlg *d, int st, char *out, char *err, void *data) { // locale -av: blocos "locale: pt_BR.utf8 ..." com "language | Portuguese"
	char id[128] = "", lg[128] = "", tr[128] = "", *q;
	for (int i = 0; i < nl; i++) { free(ls[i].id); free(ls[i].name); }
	nl = 0;
	for (char *l = out, *e; *l || *id; l = e) {
		e = l + strcspn(l, "\n");
		bool end = !*l;
		if (*e) *e++ = 0;
		if (end || !strncmp(l, "locale: ", 8)) {
			char *dot = strstr(id, ".utf8");
			if (dot && strcmp(id, "C.utf8") && !*lg) snprintf(lg, sizeof lg, "%s", id);
			if (!strcmp(id, "C.utf8")) snprintf(lg, sizeof lg, "%s", _("(neutral)", "(neutro)"));
			if (dot && *lg) {
				char *base = strndup(id, dot - id), *full = fmt("%s.UTF-8%s", base, dot + 5), *mod = dot[5] == '@' ? dot + 6 : "";
				ls = realloc(ls, (nl + 1) * sizeof *ls);
				ls[nl++] = (struct loc){ full, fmt("%s%s%s%s%s%s", lg, *tr ? " (" : "", tr, *tr ? ")" : "", *mod ? " " : "", mod) };
				free(base);
			}
			*id = *lg = *tr = 0;
			if (end && !*l) break;
			sscanf(l + 8, "%127s", id);
		} else if ((q = strstr(l, "language | "))) snprintf(lg, sizeof lg, "%s", q + 11);
		else if ((q = strstr(l, "territory | "))) snprintf(tr, sizeof tr, "%s", q + 12);
	}
	if (nl) qsort(ls, nl, sizeof *ls, by_name);
	hit = realloc(hit, (nl + 1) * sizeof *hit);
	char **v = malloc((nl + 1) * sizeof *v);
	int s = 0;
	v[0] = _("Same as the language", "Os do idioma");
	for (int i = 0; i < nl; i++) { v[i + 1] = ls[i].name; if (form && lang && strcmp(form, lang) && !strcmp(form, ls[i].id)) s = i + 1; }
	dlg_items(d, F_FMT, v, nl + 1);
	dlg_select(d, F_FMT, s);
	free(v);
	fill(true);
	sample();
}
static void cb(struct dlg *d, int id) {
	int s = dlg_get(d, F_LANG)->sel;
	if (id == F_FIND) { fill(false); sample(); }
	else if (id == F_LANG || id == F_FMT) sample();
	else if (id == F_KEYB) keyboard_open(d->w);
	else if (id == F_MORE) ui_message(d->w, _("International", "Internacional"), _("Each language is a system package. In the terminal, with the code of the language (pt, es, fr, ja...):\nsudo dnf install langpacks-pt\nThen open this window again.", "Cada idioma é um pacote do sistema. No terminal, com o código do idioma (pt, es, fr, ja...):\nsudo dnf install langpacks-pt\nDepois abra esta janela de novo."));
	else if (id == ID_OK || id == ID_CANCEL) {
		bool ch = false;
		if (id == ID_OK && s >= 0 && s < nh) {
			const char *l = ls[hit[s]].id, *f = dlg_get(d, F_FMT)->sel > 0 ? fmt_id() : NULL;
			ch = !lang || strcmp(l, lang) || strcmp(f ? f : l, form ? form : "");
			if (ch) {
				ini_set("session.ini", "", "LANG", l);
				for (int i = 0; i < 5; i++) ini_set("session.ini", "", cats[i], f ? f : l);
			}
		}
		struct uiwin *p = d->parent ? d->parent->w : NULL;
		dd = NULL;
		dlg_close(d);
		if (ch) ui_message(p, _("International", "Internacional"), _("It takes effect the next time you log in.", "Vale a partir da próxima vez que você entrar."));
	}
}
void intl_open(struct uiwin *p) {
	if (dd) return;
	struct dlg *d = dd = dlg_open(p, _("International", "Internacional"), 480, 326, cb, NULL);
	setstr(&lang, getenv("LANG") ?: "C.UTF-8");
	setstr(&form, getenv("LC_ALL") ?: getenv("LC_TIME") ?: lang);
	char *a = ini_get("session.ini", "", "LANG"), *b = ini_get("session.ini", "", "LC_TIME"); // o ja escolhido, mesmo que ainda nao valha
	if (a) setstr(&lang, a);
	if (b) setstr(&form, b);
	free(a); free(b);
	dlg_add(d, CT_LABEL, -1, 14, 10, 340, 16, _("&Language of menus and messages (English names):", "&Idioma dos menus e mensagens (nomes em inglês):"));
	dlg_add(d, CT_EDIT, F_FIND, 14, 30, 350, 22, "");
	dlg_add(d, CT_LIST, F_LANG, 14, 58, 350, 9 * 16 + 2, "");
	dlg_add(d, CT_LABEL, -1, 14, 216, 90, 22, _("&Formats:", "&Formatos:"));
	dlg_add(d, CT_COMBO, F_FMT, 106, 216, 258, 22, "");
	dlg_add(d, CT_GROUP, -1, 12, 246, 352, 66, _("Sample", "Exemplo"));
	dlg_add(d, CT_TEXT, F_SAMPLE, 24, 266, 330, 40, "");
	dlg_okcancel(d, 380, 14);
	dlg_add(d, CT_BUTTON, F_KEYB, 380, 86, 86, 26, _("&Keyboard...", "&Teclado..."));
	dlg_add(d, CT_BUTTON, F_MORE, 380, 118, 86, 26, _("&More...", "&Mais..."));
	static const char *const c[] = { "locale", "-av", NULL };
	cmd_run(d, c, NULL, got, NULL);
}
