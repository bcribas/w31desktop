// Atalhos de teclado: a lista inteira, captura da combinacao, conflitos e comandos do usuario.
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include "control.h"

struct act { int cat; const char *what, *en, *pt; };
enum { K_WIN, K_ARR, K_DESK, K_PROG, K_MEDIA, K_OWN, NK };
static const char *const kat_en[] = { "Windows", "Arranging Windows", "Desktops", "Programs and Session", "Sound and Screen", "My Commands" };
static const char *const kat_pt[] = { "Janelas", "Arranjar Janelas", "Áreas de Trabalho", "Programas e Sessão", "Som e Tela", "Meus Comandos" };
static const struct act acts[] = {
	{ K_WIN, "switch", "Next window of this desktop", "Próxima janela deste desktop" }, { K_WIN, "switch back", "Previous window of this desktop", "Janela anterior deste desktop" },
	{ K_WIN, "switch all", "Next window of all desktops", "Próxima janela de todos os desktops" }, { K_WIN, "switch all back", "Previous window of all desktops", "Janela anterior de todos os desktops" },
	{ K_WIN, "switch cancel", "Next window, without the panel", "Próxima janela, sem o painel" },
	{ K_WIN, "close", "Close", "Fechar" }, { K_WIN, "minimize", "Minimize", "Minimizar" }, { K_WIN, "maximize", "Maximize", "Maximizar" }, { K_WIN, "toggle-maximize", "Maximize or restore", "Maximizar ou restaurar" },
	{ K_WIN, "restore", "Restore", "Restaurar" }, { K_WIN, "fullscreen", "Full screen", "Tela cheia" }, { K_WIN, "move", "Move with the arrow keys", "Mover com as setas" }, { K_WIN, "size", "Resize with the arrow keys", "Mudar o tamanho com as setas" },
	{ K_WIN, "pointer-move", "Move with the mouse", "Mover com o mouse" }, { K_WIN, "pointer-size", "Resize with the mouse", "Mudar o tamanho com o mouse" },
	{ K_WIN, "lower", "Send behind the others", "Mandar para trás das outras" }, { K_WIN, "menu", "Control menu", "Menu de controle" }, { K_WIN, "tasks", "Task List", "Lista de Tarefas" },
	{ K_ARR, "arrange tile", "Tile: side by side", "Lado a lado" }, { K_ARR, "arrange cascade", "Cascade", "Em cascata" }, { K_ARR, "arrange columns", "In columns", "Em colunas" }, { K_ARR, "arrange rows", "In rows", "Em linhas" },
	{ K_ARR, "arrange main", "Active one large, others stacked", "A ativa grande, as outras empilhadas" }, { K_ARR, "arrange undo", "Undo the last arrangement", "Desfazer o último arranjo" },
	{ K_ARR, "show-desktop", "Show the desktop (again: bring back)", "Mostrar a área de trabalho (de novo: volta)" }, { K_ARR, "restore-all", "Restore all minimized", "Restaurar todas as minimizadas" }, { K_ARR, "arrange-icons", "Arrange icons", "Organizar ícones" },
	{ K_ARR, "snap left", "Dock to the left (again: next step)", "Encostar à esquerda (de novo: próximo passo)" }, { K_ARR, "snap right", "Dock to the right", "Encostar à direita" }, { K_ARR, "snap up", "Maximize, or upper corner of a half", "Maximizar, ou canto de cima da metade" }, { K_ARR, "snap down", "Restore, or lower corner of a half", "Restaurar, ou canto de baixo da metade" },
	{ K_ARR, "tile left", "Left half", "Metade esquerda" }, { K_ARR, "tile right", "Right half", "Metade direita" }, { K_ARR, "tile top", "Top half", "Metade de cima" }, { K_ARR, "tile bottom", "Bottom half", "Metade de baixo" },
	{ K_ARR, "tile top-left", "Top left corner", "Canto superior esquerdo" }, { K_ARR, "tile top-right", "Top right corner", "Canto superior direito" }, { K_ARR, "tile bottom-left", "Bottom left corner", "Canto inferior esquerdo" }, { K_ARR, "tile bottom-right", "Bottom right corner", "Canto inferior direito" },
	{ K_ARR, "monitor left", "To the monitor on the left", "Para o monitor da esquerda" }, { K_ARR, "monitor right", "To the monitor on the right", "Para o monitor da direita" }, { K_ARR, "monitor up", "To the monitor above", "Para o monitor de cima" }, { K_ARR, "monitor down", "To the monitor below", "Para o monitor de baixo" },
	{ K_DESK, "overview", "Desktops screen", "Tela de desktops" }, { K_DESK, "desktop next", "Next desktop", "Próximo desktop" }, { K_DESK, "desktop prev", "Previous desktop", "Desktop anterior" }, { K_DESK, "desktop last", "Desktop I came from", "Desktop de onde vim" },
	{ K_DESK, "send next", "Take window to the next desktop", "Levar a janela ao próximo desktop" }, { K_DESK, "send prev", "Take window to the previous desktop", "Levar a janela ao desktop anterior" }, { K_DESK, "send new", "Take window to a new desktop at the end", "Levar a janela a um desktop novo, no fim" }, { K_DESK, "desktop insert", "New desktop right after this one", "Desktop novo logo depois deste" }, { K_DESK, "send insert", "Take window to a new desktop after this", "Levar a janela a um novo, depois deste" }, { K_DESK, "all-desktops", "Window on all desktops", "Janela em todos os desktops" },
	{ K_PROG, "progman", "Program Manager", "Gerenciador de Programas" }, { K_PROG, "exec w31-fileman", "File Manager", "Gerenciador de Arquivos" }, { K_PROG, "exec w31-control", "Control Panel", "Painel de Controle" }, { K_PROG, "exec w31-progman --run", "Run...", "Executar..." },
	{ K_PROG, "terminal", "Terminal", "Terminal" }, { K_PROG, "zoom in", "Larger interface", "Interface maior" }, { K_PROG, "zoom out", "Smaller interface", "Interface menor" }, { K_PROG, "zoom reset", "Interface in its original size", "Interface no tamanho original" }, { K_PROG, "root-menu", "Desktop menu", "Menu da área de trabalho" }, { K_PROG, "exec w31-lock", "Lock the screen", "Bloquear a tela" }, { K_PROG, "layout next", "Next keyboard layout", "Próximo layout de teclado" },
	{ K_PROG, "restart", "Restart the window manager", "Reiniciar o gerenciador de janelas" }, { K_PROG, "quit", "End the session", "Encerrar a sessão" }, { K_PROG, "power", "Shut down, restart or suspend", "Desligar, reiniciar ou suspender" },
	{ K_MEDIA, "volume up", "Volume up", "Aumentar o volume" }, { K_MEDIA, "volume down", "Volume down", "Diminuir o volume" },
	{ K_MEDIA, "volume mute", "Mute", "Mudo" }, { K_MEDIA, "volume mic", "Mute the microphone", "Microfone mudo" },
	{ K_MEDIA, "exec playerctl play-pause", "Play or pause", "Tocar ou pausar" }, { K_MEDIA, "exec playerctl next", "Next track", "Próxima música" }, { K_MEDIA, "exec playerctl previous", "Previous track", "Música anterior" },
	{ K_MEDIA, "brightness up", "Brightness up", "Aumentar o brilho" }, { K_MEDIA, "brightness down", "Brightness down", "Diminuir o brilho" },
	{ K_MEDIA, "exec w31-shot", "Screenshot", "Capturar a tela" }, { K_MEDIA, "exec w31-shot --area", "Screenshot of an area", "Capturar uma área da tela" },
};
enum { NA = sizeof acts / sizeof *acts };

// ---- o que vale agora: os padroes com o [keys] do wm.ini por cima
struct bind { struct combo c; char *what; bool user, dflt; }; // user: veio do wm.ini; dflt: existe um padrao nessa combinacao
static struct bind *bs;
static int nb;
static void put(const char *combo, const char *what, bool user) {
	what = key_action(what);
	struct combo c;
	if (!combo_parse(combo, &c)) return;
	for (int i = 0; i < nb; i++) if (combo_eq(&bs[i].c, &c)) { setstr(&bs[i].what, what); bs[i].user = user; return; }
	bs = realloc(bs, (nb + 1) * sizeof *bs);
	bs[nb++] = (struct bind){ c, strdup(what), user, !user };
}
static void keys_cb(const char *sec, const char *k, const char *v) { if (!strcmp(sec, "keys")) put(k, v, true); }
static void load(void) {
	while (nb) free(bs[--nb].what);
	for (int i = 0; i < key_ndefaults; i++) put(key_defaults[i][0], key_defaults[i][1], false);
	char *p = config_path("wm.ini");
	if (!ini_read(p, keys_cb)) ini_read(W31_DATADIR "/wm.ini", keys_cb);
	free(p);
}
static const char *dflt_of(const struct combo *c) {
	for (int i = 0; i < key_ndefaults; i++) { struct combo k; if (combo_parse(key_defaults[i][0], &k) && combo_eq(&k, c)) return key_defaults[i][1]; }
	return NULL;
}
static const struct combo *drop_c;
static char *drop_k[64];
static int drop_n;
static void drop_cb(const char *sec, const char *k, const char *v) { struct combo c; if (!strcmp(sec, "keys") && combo_parse(k, &c) && combo_eq(&c, drop_c) && drop_n < 64) drop_k[drop_n++] = strdup(k); }
static void assign(const struct combo *c, const char *what) { // NULL: solta a combinacao
	char *p = config_path("wm.ini"), *n = combo_name(c); // o arquivo pode ter a mesma combinacao escrita de outro jeito
	const char *d = dflt_of(c);
	drop_c = c;
	drop_n = 0;
	ini_read(p, drop_cb);
	free(p);
	while (drop_n) { set_wm("keys", drop_k[--drop_n], NULL); free(drop_k[drop_n]); }
	if (what ? !d || strcmp(d, what) : d != NULL) set_wm("keys", n, what ? what : "none");
	free(n);
}

// ---- lista
enum { F_CAT = 10, F_LIST, F_CHANGE, F_ADD, F_CLEAR, F_RESET, F_ALL, F_FIND, F_CMD = 40, F_NAME, F_COMBO, F_BROWSE };
static struct dlg *sd;
struct row { int act, bind; char *what; }; // bind -1: acao sem tecla
static struct row *rows;
static int nrows;
static const char *title_of(const char *what, int *cat) {
	static char b[64];
	int n;
	char c;
	for (int i = 0; i < NA; i++) if (!strcmp(acts[i].what, what)) { *cat = acts[i].cat; return _(acts[i].en, acts[i].pt); }
	*cat = K_DESK;
	if (sscanf(what, "desktop %d%c", &n, &c) == 1) { snprintf(b, sizeof b, _("Go to desktop %d", "Ir ao desktop %d"), n); return b; }
	if (sscanf(what, "send %d%c", &n, &c) == 1) { snprintf(b, sizeof b, _("Take window to desktop %d", "Levar a janela ao desktop %d"), n); return b; }
	*cat = K_OWN;
	return g_str_has_prefix(what, "exec ") ? what + 5 : what;
}
static char *combo_nice(const struct combo *c) { // para ler: "Super+Shift+1"
	static const char *const sw[][2] = { { "minus", "-" }, { "equal", "=" }, { "grave", "`" }, { "space", "Space" }, { "Page_Down", "PgDn" }, { "Page_Up", "PgUp" }, { "Prior", "PgUp" }, { "Next", "PgDn" }, { "Return", "Enter" }, { "Escape", "Esc" }, { "comma", "," }, { "period", "." }, { "slash", "/" }, { "backslash", "\\" }, { "semicolon", ";" }, { "apostrophe", "'" }, { "bracketleft", "[" }, { "bracketright", "]" },
		{ "Button1", "Mouse 1" }, { "Button2", "Mouse 2" }, { "Button3", "Mouse 3" }, { "ccedilla", "Ç" }, { "dead_tilde", "~" }, { "dead_acute", "´" } };
	char *n = combo_name(c), *k = strrchr(n, '+');
	k = k ? k + 1 : n;
	const char *r = k;
	for (size_t i = 0; i < sizeof sw / sizeof *sw; i++) if (!strcmp(k, sw[i][0])) r = sw[i][1];
	if (!strncmp(r, "XF86", 4)) r += 4;
	char *o = fmt("%.*s%s", (int)(k - n), n, r), *l = strrchr(o, '+');
	l = l && l[1] ? l + 1 : o;
	if (!l[1] && *l >= 'a' && *l <= 'z') *l -= 32;
	free(n);
	return o;
}
static void add_row(int act, int bind, const char *what) {
	rows = realloc(rows, (nrows + 1) * sizeof *rows);
	rows[nrows++] = (struct row){ act, bind, strdup(what) };
}
static void fill(const char *keep) {
	int cat = dlg_get(sd, F_CAT)->sel, c, at = 0; // 0: todas
	while (nrows) free(rows[--nrows].what);
	char *q = g_utf8_casefold(dlg_get(sd, F_FIND)->text, -1);
	for (int i = 0; i < NA; i++) {
		bool any = false;
		for (int j = 0; j < nb; j++) if (!strcmp(bs[j].what, acts[i].what)) { add_row(i, j, acts[i].what); any = true; }
		if (!any) add_row(i, -1, acts[i].what);
		if (i + 1 < NA && acts[i].cat == K_DESK && acts[i + 1].cat != K_DESK) // desktops numerados no fim da categoria
			for (int s = 0; s < 2; s++) for (int n = 1; n <= 12; n++) {
				char *w = fmt(s ? "send %d" : "desktop %d", n);
				bool f = false;
				for (int j = 0; j < nb; j++) if (!strcmp(bs[j].what, w)) { add_row(-1, j, w); f = true; }
				if (!f) add_row(-1, -1, w);
				free(w);
			}
	}
	for (int j = 0; j < nb; j++) { // o resto: comandos do usuario
		bool seen = !strcmp(bs[j].what, "none");
		for (int r = 0; r < nrows && !seen; r++) seen = rows[r].bind == j;
		if (!seen) add_row(-1, j, bs[j].what);
	}
	char **v = malloc((nrows + 1) * sizeof *v);
	int n = 0;
	for (int r = 0; r < nrows; r++) {
		const char *t = title_of(rows[r].what, &c);
		char *k = rows[r].bind >= 0 ? combo_nice(&bs[rows[r].bind].c) : strdup("-"), *l = fmt("%s\t%s", t, k), *f = g_utf8_casefold(l, -1);
		bool ok = (!cat || c == cat - 1) && (!*q || strstr(f, q));
		g_free(f); free(k);
		if (!ok) { free(l); free(rows[r].what); rows[r].what = NULL; continue; }
		if (keep && !strcmp(rows[r].what, keep)) at = n;
		rows[n] = rows[r];
		v[n++] = l;
	}
	nrows = n;
	g_free(q);
	dlg_items(sd, F_LIST, v, n);
	dlg_select(sd, F_LIST, n ? at : -1);
	while (n) free(v[--n]);
	free(v);
}
static void done(const char *keep) { load(); fill(keep); wm_do("reload"); }

// ---- captura: o window manager solta os atalhos enquanto a conexao estiver aberta
static struct { struct dlg *d; int fd; struct combo c; bool have, held; char *what; int bind; void (*cb)(const struct combo *); } cap;
static struct ctl *cap_box(void) { return dlg_get(cap.d, F_COMBO); }
static void cap_state(void) {
	char *n = cap.have ? combo_nice(&cap.c) : NULL;
	dlg_settext(cap.d, F_COMBO, n ? n : _("(press the keys)", "(aperte as teclas)"));
	free(n);
	const char *msg = _("Hold Super, Ctrl, Alt or Shift and press a key. Esc cancels.", "Segure Super, Ctrl, Alt ou Shift e aperte uma tecla. Esc cancela.");
	char *t = NULL;
	if (cap.have) for (int j = 0; j < nb; j++) if (combo_eq(&bs[j].c, &cap.c) && strcmp(bs[j].what, "none") && (!cap.what || strcmp(bs[j].what, cap.what))) {
		int c;
		t = fmt(_("In use by \"%s\". OK gives it to this action instead.", "Em uso por \"%s\". OK passa a tecla para esta ação."), title_of(bs[j].what, &c));
	}
	setstr(&dlg_get(cap.d, F_NAME)->text, t ? t : msg);
	free(t);
	dlg_enable(cap.d, ID_OK, cap.have);
}
static bool cap_key(uint32_t sym, uint32_t mods, bool down) {
	uint32_t m = (mods & UM_SHIFT ? KM_SHIFT : 0) | (mods & UM_CTRL ? KM_CTRL : 0) | (mods & UM_ALT ? KM_ALT : 0) | (mods & UM_SUPER ? KM_SUPER : 0);
	bool mod = sym >= XKB_KEY_Shift_L && sym <= XKB_KEY_Hyper_R;
	if (!cap.d) return false;
	if (mod) { // so a tecla Super, tocada e solta, tambem vale
		if (down) cap.held = sym == XKB_KEY_Super_L && !m;
		else if (cap.held) { cap.held = false; cap.c = (struct combo){ .sym = XKB_KEY_Super_L, .tap = true }; cap.have = true; cap_state(); }
		return true;
	}
	cap.held = false;
	if (!down) return false;
	if (!m && (sym == XKB_KEY_Escape || sym == XKB_KEY_Return || sym == XKB_KEY_KP_Enter || sym == XKB_KEY_Tab)) return false; // operam o dialogo
	bool alone = (sym >= XKB_KEY_F1 && sym <= XKB_KEY_F35) || sym >= 0x1008FF00 || sym == XKB_KEY_Print || sym == XKB_KEY_Pause || sym == XKB_KEY_Menu;
	if (!(m & ~KM_SHIFT) && !alone) return true; // uma letra sozinha tornaria o teclado inutil
	cap.c = (struct combo){ .mods = m, .sym = sym };
	cap.have = true;
	cap_state();
	return true;
}
static void cap_cb(struct dlg *d, int id) {
	if (id != ID_OK && id != ID_CANCEL) return;
	if (id == ID_OK && !cap.have) return;
	ui_key_hook(NULL);
	if (cap.fd >= 0) close(cap.fd);
	cap.d = NULL;
	dlg_close(d);
	if (id == ID_OK) cap.cb(&cap.c);
}
static void capture(const char *title, const char *what, void (*cb)(const struct combo *)) {
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	snprintf(a.sun_path, sizeof a.sun_path, "%s/w31.sock", getenv("XDG_RUNTIME_DIR") ?: "");
	cap.fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	if (connect(cap.fd, (void *)&a, sizeof a) < 0 || write(cap.fd, "inhibit\n", 8) < 0) { close(cap.fd); cap.fd = -1; }
	cap.have = cap.held = false;
	setstr(&cap.what, what);
	cap.cb = cb;
	struct dlg *d = cap.d = dlg_open(sd->w, _("New Shortcut", "Novo Atalho"), 420, 160, cap_cb, NULL);
	dlg_add(d, CT_LABEL, -1, 16, 12, 300, 16, title);
	struct ctl *c = dlg_add(d, CT_LABEL, F_COMBO, 16, 40, 290, 26, "");
	(void)c;
	dlg_add(d, CT_TEXT, F_NAME, 16, 84, 290, 60, "");
	dlg_okcancel(d, 322, 14);
	cap_state();
	ui_key_hook(cap_key);
	(void)cap_box;
}
static void changed(const struct combo *c) {
	char *what = strdup(cap.what);
	if (cap.bind >= 0 && !combo_eq(&bs[cap.bind].c, c)) { struct combo old = bs[cap.bind].c; assign(&old, NULL); }
	assign(c, what);
	done(what);
	free(what);
}

// ---- comando novo
static char *new_cmd;
static void cmd_bound(const struct combo *c) { assign(c, new_cmd); dlg_select(sd, F_CAT, 0); done(new_cmd); }
static void add_cb(struct dlg *d, int id) {
	if (id != ID_OK && id != ID_CANCEL) return;
	char *t = strdup(dlg_get(d, F_CMD)->text);
	g_strstrip(t);
	if (id == ID_OK && !*t) { free(t); return; }
	dlg_close(d);
	if (id == ID_OK) { free(new_cmd); new_cmd = fmt("exec %s", t); capture(t, new_cmd, cmd_bound); }
	free(t);
}
static void reset_all(void *d) {
	char *p = config_path("wm.ini");
	for (int i = 0; i < nb; i++) if (bs[i].user) assign(&bs[i].c, dflt_of(&bs[i].c));
	free(p);
	done(NULL);
}
static void cb(struct dlg *d, int id) {
	int s = dlg_get(d, F_LIST)->sel;
	struct row *r = s >= 0 && s < nrows ? &rows[s] : NULL;
	int c;
	switch (id) {
	case F_CAT: case F_FIND: fill(NULL); break;
	case F_LIST | ID_DBL: case F_CHANGE:
		if (!r) break;
		cap.bind = r->bind;
		capture(title_of(r->what, &c), r->what, changed);
		break;
	case F_ADD: {
		struct dlg *n = dlg_open(d->w, _("New Command", "Novo Comando"), 420, 100, add_cb, NULL);
		dlg_add(n, CT_LABEL, -1, 14, 14, 290, 16, _("&Command line:", "Linha de &comando:"));
		dlg_add(n, CT_EDIT, F_CMD, 14, 34, 294, 22, "");
		dlg_add(n, CT_LABEL, -1, 14, 66, 300, 16, _("Next you choose the keys.", "Em seguida você escolhe as teclas."));
		dlg_okcancel(n, 322, 14);
		break;
	}
	case F_CLEAR:
		if (!r || r->bind < 0) break;
		{ char *w = strdup(r->what); struct combo k = bs[r->bind].c; assign(&k, NULL); done(w); free(w); }
		break;
	case F_RESET: { // devolve a esta acao as teclas de fabrica
		if (!r) break;
		char *w = strdup(r->what);
		for (int i = 0; i < nb; i++) if (!strcmp(bs[i].what, w) && bs[i].user) assign(&bs[i].c, dflt_of(&bs[i].c));
		for (int i = 0; i < key_ndefaults; i++) { struct combo k; if (!strcmp(key_defaults[i][1], w) && combo_parse(key_defaults[i][0], &k)) assign(&k, w); }
		done(w);
		free(w);
		break;
	}
	case F_ALL: ui_ask(d->w, _("Shortcuts", "Atalhos"), _("Put every shortcut back to the original?\nCommands you added lose their keys.", "Voltar todos os atalhos ao original?\nOs comandos que você criou perdem as teclas."), reset_all, NULL); break;
	case ID_OK: case ID_CANCEL: sd = NULL; dlg_close(d); break;
	}
}
void shortcuts_open(struct uiwin *p) {
	if (sd) return;
	struct dlg *d = sd = dlg_open(p, _("Shortcuts", "Atalhos"), 590, 400, cb, NULL);
	char *v[NK + 1] = { _("All", "Todos") };
	for (int i = 0; i < NK; i++) v[i + 1] = (char *)_(kat_en[i], kat_pt[i]);
	dlg_add(d, CT_LABEL, -1, 14, 14, 76, 22, _("&Group:", "&Grupo:"));
	dlg_add(d, CT_COMBO, F_CAT, 90, 14, 190, 22, "");
	dlg_items(d, F_CAT, v, NK + 1);
	dlg_select(d, F_CAT, 0);
	dlg_add(d, CT_LABEL, -1, 296, 14, 50, 22, _("&Find:", "&Buscar:"));
	dlg_add(d, CT_EDIT, F_FIND, 350, 14, 110, 22, "");
	dlg_add(d, CT_LIST, F_LIST, 14, 46, 446, 21 * 16 + 2, "")->tabs[0] = 264;
	dlg_add(d, CT_BUTTON, ID_OK, 474, 14, 102, 26, _("Close", "Fechar"));
	dlg_add(d, CT_BUTTON, F_CHANGE, 474, 64, 102, 26, _("&Change...", "&Mudar..."));
	dlg_add(d, CT_BUTTON, F_CLEAR, 474, 96, 102, 26, _("&Remove", "&Remover"));
	dlg_add(d, CT_BUTTON, F_RESET, 474, 128, 102, 26, _("&Original", "&Original"));
	dlg_add(d, CT_BUTTON, F_ADD, 474, 178, 102, 26, _("&New...", "&Novo..."));
	dlg_add(d, CT_BUTTON, F_ALL, 474, 228, 102, 26, _("Reset &All...", "&Tudo Original..."));
	load();
	fill(NULL);
}
