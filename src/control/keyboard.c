// Teclado: repeticao, layouts e teclas especiais.
#include "control.h"

#define LST "/usr/share/X11/xkb/rules/evdev.lst"
struct lay { char *id, *var, *name; }; // variante vazia: o layout basico
static struct lay *all;
static int nall;
static void lay_add(const char *id, const char *var, const char *name) {
	all = realloc(all, (nall + 1) * sizeof *all);
	all[nall++] = (struct lay){ strdup(id), strdup(var), strdup(name) };
}
static int by_name(const void *a, const void *b) { return strcoll(((const struct lay *)a)->name, ((const struct lay *)b)->name); }
static void lay_load(void) { // "  br   Portuguese (Brazil)" e "  nodeadkeys   br: Portuguese (Brazil, no dead keys)"
	FILE *f = nall ? NULL : fopen(LST, "re");
	char l[512], sec = 0;
	while (f && fgets(l, sizeof l, f)) {
		char id[64], lay[64];
		int off = 0;
		l[strcspn(l, "\n")] = 0;
		if (*l == '!') { sec = strstr(l, "layout") ? 'l' : strstr(l, "variant") ? 'v' : 0; continue; }
		if (sec == 'l' && sscanf(l, " %63s %n", id, &off) == 1 && off) lay_add(id, "", l + off);
		if (sec == 'v' && sscanf(l, " %63s %63[^:]: %n", id, lay, &off) == 2 && off) lay_add(lay, id, l + off);
	}
	if (f) fclose(f);
	if (nall) qsort(all, nall, sizeof *all, by_name);
}
static const char *lay_name(const char *id, const char *var) {
	for (int i = 0; i < nall; i++) if (!strcmp(all[i].id, id) && !strcmp(all[i].var, var)) return all[i].name;
	return id;
}

enum { F_DELAY = 10, F_RATE, F_TRY, F_LAY, F_ADD, F_DEL, F_UP, F_SWITCH, F_CAPS, F_COMPOSE, F_NUM, F_KEYS, F_REP, F_FIND = 40, F_ALL };
static struct dlg *kd;
static struct lay use[4];
static int nuse;
static const struct { const char *opt, *en, *pt; } sw[] = {
	{ "", "Super+Shift+Space only", "Só Super+Shift+Espaço" }, { "grp:alt_shift_toggle", "Alt+Shift", "Alt+Shift" }, { "grp:ctrl_shift_toggle", "Ctrl+Shift", "Ctrl+Shift" }, { "grp:caps_toggle", "Caps Lock", "Caps Lock" },
	{ "grp:toggle", "Right Alt", "Alt direito" }, { "grp:shifts_toggle", "Both Shifts", "Os dois Shifts" } },
caps[] = { { "", "Caps Lock", "Caps Lock" }, { "ctrl:nocaps", "Another Ctrl", "Outro Ctrl" }, { "caps:escape", "Escape", "Escape" }, { "ctrl:swapcaps", "Swapped with Ctrl", "Trocado com Ctrl" }, { "caps:swapescape", "Swapped with Escape", "Trocado com Escape" },
	{ "caps:super", "Another Super", "Outro Super" }, { "caps:none", "Nothing", "Nada" } },
comp[] = { { "", "None", "Nenhuma" }, { "compose:ralt", "Right Alt", "Alt direito" }, { "compose:rctrl", "Right Ctrl", "Ctrl direito" }, { "compose:menu", "Menu", "Menu" }, { "compose:rwin", "Right Super", "Super direito" }, { "compose:caps", "Caps Lock", "Caps Lock" }, { "compose:prsc", "Print Screen", "Print Screen" } };
#define N(a) (int)(sizeof a / sizeof *a)

static void use_fill(int sel) {
	char *v[4];
	for (int i = 0; i < nuse; i++) v[i] = (char *)lay_name(use[i].id, use[i].var);
	dlg_items(kd, F_LAY, v, nuse);
	dlg_select(kd, F_LAY, sel < nuse ? sel : nuse - 1);
	dlg_enable(kd, F_DEL, nuse > 1);
	dlg_enable(kd, F_UP, nuse > 1);
	dlg_enable(kd, F_ADD, nuse < 4); // limite do xkb
}
static void use_load(void) {
	char *l = get_str("wm.ini", "input", "xkb-layout", NULL), *v;
	bool own = l && *l;
	if (own) v = get_str("wm.ini", "input", "xkb-variant", "");
	else { free(l); l = strdup(getenv("XKB_DEFAULT_LAYOUT") ?: "us"); v = strdup(getenv("XKB_DEFAULT_VARIANT") ?: ""); }
	char **ls = g_strsplit(*l ? l : "us", ",", 5), **vs = g_strsplit(v, ",", 5);
	nuse = 0;
	for (int i = 0, end = 0; ls[i] && nuse < 4; i++) {
		if (!vs[i]) end = 1;
		use[nuse++] = (struct lay){ strdup(g_strstrip(ls[i])), strdup(end || !g_strv_length(vs) || (guint)i >= g_strv_length(vs) ? "" : g_strstrip(vs[i])), NULL };
	}
	g_strfreev(ls); g_strfreev(vs);
	free(l); free(v);
}

// ---- escolher um layout
static int hits[2048], nhits;
static void a_fill(struct dlg *d) {
	char *q = g_utf8_casefold(dlg_get(d, F_FIND)->text, -1), *v[2048];
	nhits = 0;
	for (int i = 0; i < nall && nhits < 2048; i++) {
		char *n = g_utf8_casefold(all[i].name, -1);
		if (!*q || strstr(n, q) || !strcmp(all[i].id, q)) { hits[nhits] = i; v[nhits++] = all[i].name; }
		g_free(n);
	}
	g_free(q);
	dlg_items(d, F_ALL, v, nhits);
	dlg_select(d, F_ALL, nhits ? 0 : -1);
}
static void a_cb(struct dlg *d, int id) {
	int s = dlg_get(d, F_ALL)->sel;
	if (id == F_FIND) a_fill(d);
	else if (id == ID_CANCEL) dlg_close(d);
	else if ((id == ID_OK || id == (F_ALL | ID_DBL)) && s >= 0) {
		struct lay *l = &all[hits[s]];
		dlg_close(d);
		if (!kd || nuse >= 4) return;
		use[nuse++] = (struct lay){ strdup(l->id), strdup(l->var), NULL };
		use_fill(nuse - 1);
	}
}
static void add_open(void) {
	struct dlg *d = dlg_open(kd->w, _("Add Layout", "Adicionar Layout"), 460, 280, a_cb, NULL);
	dlg_add(d, CT_LABEL, -1, 14, 12, 330, 16, _("&Language or country:", "&Idioma ou país (em inglês):"));
	dlg_add(d, CT_EDIT, F_FIND, 14, 30, 336, 22, "");
	dlg_add(d, CT_LIST, F_ALL, 14, 58, 336, 13 * 16 + 2, "");
	dlg_okcancel(d, 364, 30);
	a_fill(d);
}

static int opt_find(const char *opts, int n, int which) { // qual das opcoes conhecidas esta ligada
	for (int i = 1; i < n; i++) if (g_strstr_len(opts, -1, which == 0 ? sw[i].opt : which == 1 ? caps[i].opt : comp[i].opt)) return i;
	return 0;
}
static char *opts_now(void) { return get_str("wm.ini", "input", "xkb-options", getenv("XKB_DEFAULT_OPTIONS") ?: ""); }
static void save(void) {
	GString *l = g_string_new(NULL), *v = g_string_new(NULL), *o = g_string_new(NULL);
	for (int i = 0; i < nuse; i++) { g_string_append_printf(l, "%s%s", i ? "," : "", use[i].id); g_string_append_printf(v, "%s%s", i ? "," : "", use[i].var); }
	char *old = opts_now(), **parts = g_strsplit(old, ",", -1); // preserva opcoes que este dialogo nao conhece
	for (int i = 0; parts[i]; i++) {
		bool known = !*parts[i];
		for (int k = 1; k < N(sw); k++) known |= !strcmp(parts[i], sw[k].opt);
		for (int k = 1; k < N(caps); k++) known |= !strcmp(parts[i], caps[k].opt);
		for (int k = 1; k < N(comp); k++) known |= !strcmp(parts[i], comp[k].opt);
		if (!known) g_string_append_printf(o, "%s%s", o->len ? "," : "", parts[i]);
	}
	const char *pick[] = { sw[dlg_get(kd, F_SWITCH)->sel].opt, caps[dlg_get(kd, F_CAPS)->sel].opt, comp[dlg_get(kd, F_COMPOSE)->sel].opt };
	for (int i = 0; i < 3; i++) if (*pick[i]) g_string_append_printf(o, "%s%s", o->len ? "," : "", pick[i]);
	set_wm("input", "xkb-layout", l->str);
	set_wm("input", "xkb-variant", v->str);
	set_wm("input", "xkb-options", o->str);
	set_wmi("input", "numlock", dlg_get(kd, F_NUM)->on);
	set_wmi("input", "repeat-delay", 1100 - dlg_get(kd, F_DELAY)->val);
	set_wmi("input", "repeat-rate", dlg_get(kd, F_REP)->on ? dlg_get(kd, F_RATE)->val : 0);
	g_string_free(l, TRUE); g_string_free(v, TRUE); g_string_free(o, TRUE);
	g_strfreev(parts); free(old);
	wm_do("reload");
}
static void cb(struct dlg *d, int id) {
	int s = dlg_get(d, F_LAY)->sel;
	if (id == F_ADD) add_open();
	else if (id == F_DEL && s >= 0 && nuse > 1) { memmove(use + s, use + s + 1, (--nuse - s) * sizeof *use); use_fill(s); }
	else if (id == F_UP && s > 0) { struct lay t = use[s]; use[s] = use[s - 1]; use[s - 1] = t; use_fill(s - 1); }
	else if (id == F_KEYS) shortcuts_open(d->w);
	else if (id == F_REP) dlg_enable(d, F_RATE, dlg_get(d, F_REP)->on);
	else if (id == ID_OK || id == ID_CANCEL) { if (id == ID_OK) save(); kd = NULL; dlg_close(d); }
}
static int inherited(const char *key, int dflt) { // wm.ini > GNOME (W31_INPUT) > padrao
	char *k = fmt("%s=", key), *p = strstr(getenv("W31_INPUT") ?: "", k);
	int v = get_int("wm.ini", "input", key, p ? atoi(p + strlen(k)) : dflt);
	free(k);
	return v;
}
void keyboard_open(struct uiwin *p) {
	if (kd) return;
	struct dlg *d = kd = dlg_open(p, _("Keyboard", "Teclado"), 480, 420, cb, NULL);
	struct ctl *c;
	lay_load();
	use_load();
	dlg_add(d, CT_GROUP, -1, 12, 8, 356, 128, _("&Layouts", "&Layouts"));
	dlg_add(d, CT_LIST, F_LAY, 24, 30, 230, 4 * 16 + 2, "");
	dlg_add(d, CT_BUTTON, F_ADD, 264, 30, 94, 26, _("&Add...", "&Adicionar..."));
	dlg_add(d, CT_BUTTON, F_DEL, 264, 60, 94, 26, _("&Remove", "&Remover"));
	dlg_add(d, CT_BUTTON, F_UP, 264, 90, 94, 26, _("Move &Up", "S&ubir"));
	dlg_add(d, CT_LABEL, -1, 24, 104, 230, 16, _("The first one is used at login.", "O primeiro vale ao entrar."));
	static const char *const en[] = { "&Switch layouts with:", "&Caps Lock works as:", "C&ompose key:" }, *const pt[] = { "&Trocar de layout com:", "&Caps Lock funciona como:", "Tecla c&ompor (Compose):" };
	char *opts = opts_now();
	for (int k = 0; k < 3; k++) {
		int n = k == 0 ? N(sw) : k == 1 ? N(caps) : N(comp);
		char *v[8];
		for (int i = 0; i < n; i++) v[i] = (char *)(k == 0 ? _(sw[i].en, sw[i].pt) : k == 1 ? _(caps[i].en, caps[i].pt) : _(comp[i].en, comp[i].pt));
		dlg_add(d, CT_LABEL, -1, 14, 148 + k * 28, 166, 22, _(en[k], pt[k]));
		dlg_add(d, CT_COMBO, F_SWITCH + k, 184, 148 + k * 28, 184, 22, "");
		dlg_items(d, F_SWITCH + k, v, n);
		dlg_select(d, F_SWITCH + k, opt_find(opts, n, k));
	}
	free(opts);
	dlg_add(d, CT_CHECK, F_NUM, 14, 236, 340, 19, _("&Num Lock on at login", "&Num Lock ligado ao entrar"))->on = get_int("wm.ini", "input", "numlock", 0);
	dlg_add(d, CT_GROUP, -1, 12, 262, 356, 142, _("Keyboard Speed", "Velocidade"));
	dlg_add(d, CT_CHECK, F_REP, 24, 282, 300, 19, _("R&epeat keys held down", "Repetir a tecla &mantida apertada"));
	dlg_add(d, CT_LABEL, -1, 24, 308, 120, 19, _("&Delay:", "&Espera:"));
	c = dlg_add(d, CT_SCROLL, F_DELAY, 146, 308, 210, 19, "");
	c->min = 100; c->max = 950; c->val = 1100 - inherited("repeat-delay", 500);
	dlg_add(d, CT_LABEL, -1, 24, 334, 120, 19, _("Re&peat rate:", "Re&petição:"));
	c = dlg_add(d, CT_SCROLL, F_RATE, 146, 334, 210, 19, "");
	int r = inherited("repeat-rate", 30);
	c->min = 2; c->max = 80; c->val = r > 0 ? r : 30;
	dlg_get(d, F_REP)->on = r > 0;
	dlg_enable(d, F_RATE, r > 0);
	dlg_add(d, CT_LABEL, -1, 24, 366, 120, 22, _("&Test:", "Te&ste:"));
	dlg_add(d, CT_EDIT, F_TRY, 146, 366, 210, 22, "");
	dlg_okcancel(d, 382, 14);
	dlg_add(d, CT_BUTTON, F_KEYS, 382, 86, 84, 26, _("S&hortcuts...", "Atal&hos..."));
	use_fill(0);
}
