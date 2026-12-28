// w31-control: a janela de icones e as funcoes comuns. "w31-control <assunto>" abre um dialogo direto.
#include <math.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <signal.h>
#include <unistd.h>
#include "control.h"
#include "mdi.h"

const struct applet applets[] = {
	{ "color", "Color", "Cores", "Changes the screen colors", "Muda as cores da tela", color_open },
	{ "fonts", "Fonts", "Fontes", "Chooses the screen font and the size of everything", "Escolhe a fonte da tela e o tamanho de tudo", fonts_open },
	{ "desktop", "Desktop", "Área de Trabalho", "Pattern, wallpaper and screen saver", "Padrão, papel de parede e protetor de tela", desktop_open },
	{ "mouse", "Mouse", "Mouse", "Buttons, speed, touchpad and pointer colors", "Botões, velocidade, touchpad e cores do ponteiro", mouse_open },
	{ "keyboard", "Keyboard", "Teclado", "Layouts, repeat rate and special keys", "Layouts, repetição e teclas especiais", keyboard_open },
	{ "shortcuts", "Shortcuts", "Atalhos", "Keyboard shortcuts for windows, desktops and programs", "Atalhos de teclado para janelas, desktops e programas", shortcuts_open },
	{ "printers", "Printers", "Impressoras", "Installs, removes and configures printers", "Instala, remove e configura impressoras", printers_open },
	{ "network", "Network", "Rede", "Wi-Fi, wired connections, addresses and VPN", "Wi-Fi, rede com fio, endereços e VPN", network_open },
	{ "bluetooth", "Bluetooth", "Bluetooth", "Pairs and connects Bluetooth devices", "Pareia e conecta aparelhos Bluetooth", bluetooth_open },
	{ "sounds", "Sound", "Som", "Which sound plays when something happens", "Que som toca quando algo acontece", sounds_open },
	{ "sound", "Volume", "Volume", "Volume, speakers, microphone and programs", "Volume, alto-falantes, microfone e programas", sound_open },
	{ "icons", "Icons", "Ícones", "Changes icons and brings the original ones from Windows 3.1", "Troca os ícones e traz os originais do Windows 3.1", icons_open },
	{ "display", "Displays", "Monitores", "Resolution, position, scale and night light", "Resolução, posição, escala e luz noturna", display_open },
	{ "power", "Power", "Energia", "Screen lock, suspend, brightness and battery", "Bloqueio de tela, suspensão, brilho e bateria", power_open },
	{ "datetime", "Date/Time", "Data/Hora", "Date, time and time zone", "Data, hora e fuso horário", datetime_open },
	{ "international", "International", "Internacional", "Language and formats", "Idioma e formatos", intl_open },
	{ "programs", "Default Programs", "Programas Padrão", "Which program opens each kind of file", "Qual programa abre cada tipo de arquivo", defapps_open },
	{ "notifications", "Notifications", "Notificações", "How messages from programs are shown", "Como os avisos dos programas aparecem", notify_open },
	{ "system", "System", "Sistema", "About this computer, its name and updates", "Sobre este computador, seu nome e atualizações", system_open },
	{ "gnome", "More Settings", "Mais Ajustes", "Accounts, users, sharing, color profiles and other GNOME panels", "Contas, usuários, compartilhamento, perfis de cor e outros painéis do GNOME", gnome_open },
};
const int napplets = sizeof applets / sizeof *applets;

// ---- comuns

char *wm_ask(const char *cmd) {
	struct sockaddr_un a = { .sun_family = AF_UNIX };
	snprintf(a.sun_path, sizeof a.sun_path, "%s/w31.sock", getenv("XDG_RUNTIME_DIR") ?: "");
	int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
	struct timeval tv = { 2, 0 };
	setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
	char *out = NULL, b[4096];
	size_t n = 0;
	ssize_t r;
	if (connect(fd, (void *)&a, sizeof a) == 0 && dprintf(fd, "%s\n", cmd) > 0)
		while ((r = read(fd, b, sizeof b)) > 0) { out = realloc(out, n + r + 1); memcpy(out + n, b, r); out[n += r] = 0; }
	close(fd);
	return out;
}
void wm_do(const char *cmd) { free(wm_ask(cmd)); }
bool set_wm(const char *sec, const char *key, const char *val) { return ini_set("wm.ini", sec, key, val); }
bool set_wmi(const char *sec, const char *key, int val) { char b[16]; snprintf(b, sizeof b, "%d", val); return set_wm(sec, key, b); }
char *get_str(const char *file, const char *sec, const char *key, const char *dflt) { char *s = ini_get(file, sec, key); return s ? s : dflt ? strdup(dflt) : NULL; }
int get_int(const char *file, const char *sec, const char *key, int dflt) { char *s = ini_get(file, sec, key); int v = s && *s ? atoi(s) : dflt; free(s); return v; }
char *shq(const char *s) { char *q = g_shell_quote(s), *r = strdup(q); g_free(q); return r; }
void need(struct uiwin *p, const char *en, const char *pt) { ui_message(p, _("Control Panel", "Painel de Controle"), _(en, pt)); }
void failed(struct uiwin *p, const char *title, const char *err) {
	char *t = strdup(err && *err ? err : _("The command failed.", "O comando falhou."));
	if (strlen(t) > 600) t[600] = 0;
	for (int n = strlen(t); n && t[n - 1] == '\n';) t[--n] = 0;
	ui_alert(p, title, t);
	free(t);
}

// ---- a janela

enum { CW = 88, CH = 68, ST = 22 };
static struct uiwin *win;
static cairo_surface_t *img[64];
static int sel, top;
enum { M_OPEN = 1, M_EXIT, M_ABOUT, M_APPLET = 100 };

static int cols(void) { int c = (int)((win->w - 8) / CW); return c < 1 ? 1 : c; }
static double view(void) { return win->h - MB_H - ST; }
static int rows_all(void) { return (napplets + cols() - 1) / cols(); }
static bool scrolls(void) { return rows_all() * CH + 8 > view(); }
static void clamp(void) { int max = rows_all() * CH + 8 - (int)view(); top = top > max ? max : top; if (top < 0) top = 0; }
static void run(int i) { applets[i].open(win); }

static const char *mlabel(int i) { return i ? _("&Help", "Aj&uda") : _("&Settings", "&Configurações"); }
static int mfill(int i, struct mitem *m) {
	int n = 0;
	if (i) { m[n++] = (struct mitem){ _("&About...", "&Sobre..."), NULL, M_ABOUT, 0 }; return n; }
	for (int k = 0; k < napplets; k++) m[n++] = (struct mitem){ _(applets[k].en, applets[k].pt), NULL, M_APPLET + k, 0 };
	m[n++] = (struct mitem){ 0 };
	m[n++] = (struct mitem){ _("E&xit", "&Sair"), "Alt+F4", M_EXIT, 0 };
	return n;
}
static void mpick(int id) {
	if (id >= M_APPLET) run(id - M_APPLET);
	else if (id == M_EXIT) ui_close(win);
	else if (id == M_ABOUT) ui_message(win, _("About", "Sobre"), _("Control Panel\nSettings for the W31 desktop.\nThey are kept in ~/.config/w31 and do not touch GNOME.", "Painel de Controle\nAjustes do desktop W31.\nFicam em ~/.config/w31 e não mexem no GNOME."));
}
static struct mbar mb = { .n = 2, .label = mlabel, .fill = mfill, .pick = mpick, .open = -1, .x0 = 3 };

static cairo_surface_t *icon(int i) {
	if (!img[i]) img[i] = icon_own(applets[i].id, zp(32));
	return img[i];
}
static void draw(struct uiwin *u, cairo_t *c) {
	int nc = cols();
	d_rect(c, COL(WINDOW), 0, MB_H, u->w, view());
	cairo_save(c);
	cairo_rectangle(c, 0, MB_H, u->w, view());
	cairo_clip(c);
	for (int i = 0; i < napplets; i++) {
		double x = 4 + i % nc * CW, y = MB_H + 6 + i / nc * CH - top;
		int tw, th;
		const char *name = _(applets[i].en, applets[i].pt);
		d_icon(c, icon(i), x + (CW - 32) / 2, y, 32);
		d_text_size(name, FT_SMALL | FT_WRAP2, CW - 4, &tw, &th);
		if (i == sel) d_rect(c, COL(HILITE), x + floor((CW - tw) / 2) - 2, y + 35, tw + 4, th);
		d_rgb(c, i == sel ? COL(HILITETEXT) : COL(WINDOWTEXT));
		d_text(c, name, FT_SMALL | FT_WRAP2, x + 2, y + 35, CW - 4, th, AL_CENTER);
	}
	if (scrolls()) d_scrollbar(c, u->w - 17, MB_H, view(), top, (int)view(), rows_all() * CH + 8);
	cairo_restore(c);
	mbar_draw(&mb, c);
	d_rect(c, COL(FACE), 0, u->h - ST, u->w, ST);
	d_rect(c, COL(FRAME), 0, u->h - ST, u->w, 1);
	d_rect(c, COL(SHADOW), 6, u->h - ST + 4, u->w - 12, 1); d_rect(c, COL(SHADOW), 6, u->h - ST + 4, 1, ST - 7);
	d_rect(c, COL(LIGHT), 6, u->h - 4, u->w - 12, 1); d_rect(c, COL(LIGHT), u->w - 7, u->h - ST + 4, 1, ST - 7);
	d_rgb(c, COL(BTNTEXT));
	d_text(c, _(applets[sel].hint_en, applets[sel].hint_pt), FT_SMALL, 12, u->h - ST + 1, u->w - 24, ST, AL_LEFT);
}
static int at(double x, double y) {
	if (y < MB_H || y >= win->h - ST || x < 4) return -1;
	int cx = (int)((x - 4) / CW), i = (int)((y - MB_H - 6 + top) / CH) * cols() + cx;
	return cx < cols() && i >= 0 && i < napplets ? i : -1;
}
static void show_sel(void) {
	int y = sel / cols() * CH;
	if (y < top) top = y;
	if (y + CH + 8 > top + view()) top = y + CH + 8 - (int)view();
	clamp();
	ui_dirty(win);
}
static void button(struct uiwin *u, double x, double y, int b, bool down, bool dbl) {
	if (!down || mbar_button(&mb, x, y)) return;
	if (scrolls() && x > u->w - 18 && y > MB_H && y < u->h - ST) {
		double h = view(), yy = y - MB_H;
		int max = rows_all() * CH + 8 - (int)h;
		top = yy < 17 ? top - CH : yy > h - 17 ? top + CH : (int)((yy - 17) / (h - 34) * max);
		clamp();
		ui_dirty(u);
		return;
	}
	int i = at(x, y);
	if (i < 0) return;
	sel = i;
	ui_dirty(u);
	if (dbl) run(i);
}
static void motion(struct uiwin *u, double x, double y) { mbar_motion(&mb, x, y); }
static void wheel(struct uiwin *u, double x, double y, int dir) { top += dir * CH / 2; clamp(); ui_dirty(u); }
static void key(struct uiwin *u, uint32_t s, uint32_t m, const char *utf) {
	if (mbar_key(&mb, s, m)) return;
	int d = s == XKB_KEY_Left ? -1 : s == XKB_KEY_Right ? 1 : s == XKB_KEY_Up ? -cols() : s == XKB_KEY_Down ? cols() : 0;
	if (d && sel + d >= 0 && sel + d < napplets) { sel += d; show_sel(); }
	else if (s == XKB_KEY_Home || s == XKB_KEY_End) { sel = s == XKB_KEY_Home ? 0 : napplets - 1; show_sel(); }
	else if (s == XKB_KEY_Return || s == XKB_KEY_KP_Enter) run(sel);
	else if (utf && *utf) for (int k = 1; k <= napplets; k++) { // letra: proximo com essa inicial
		int i = (sel + k) % napplets;
		gunichar a = g_unichar_tolower(g_utf8_get_char(_(applets[i].en, applets[i].pt))), b = g_unichar_tolower(g_utf8_get_char(utf));
		if (a == b) { sel = i; show_sel(); break; }
	}
}
static void resized(struct uiwin *u) { if (win) clamp(); }
static void conf_changed(const char *f) {
	if (strcmp(f, "icons.ini")) return;
	for (int i = 0; i < napplets; i++) if (img[i]) { cairo_surface_destroy(img[i]); img[i] = NULL; }
}
static const struct uiops ops = { .draw = draw, .button = button, .motion = motion, .wheel = wheel, .key = key, .resized = resized };

int main(int argc, char **argv) {
	int direct = -1;
	if (argc == 2 && !strcmp(argv[1], "--displays")) return displays_restore();
	if (argc == 3 && !strcmp(argv[1], "--lid")) return displays_lid(argv[2]);
	if (argc == 3 && !strcmp(argv[1], "--import")) return win31_import(argv[2]);
	if (argc == 4 && !strcmp(argv[1], "--convert")) return convert_image(argv[2], argv[3]);
	if (argc > 1) {
		for (int i = 0; i < napplets; i++) if (!strcmp(argv[1], applets[i].id)) direct = i;
		if (!strcmp(argv[1], "pointer")) direct = napplets;
		if (direct < 0) {
			fprintf(stderr, "uso: w31-control [assunto]\n");
			for (int i = 0; i < napplets; i++) fprintf(stderr, "  %s\n", applets[i].id);
			return 2;
		}
	} else { // um so Painel de Controle: traz o que ja esta aberto
		char *l = wm_ask("list"), *t = l ? strstr(l, " w31-control\t") : NULL;
		if (t) {
			while (t > l && t[-1] != '\n') t--;
			char id[128];
			if (sscanf(t, "win %127s", id) == 1 && strcmp(id, "-")) { char *c = fmt("win-focus %s", id); wm_do(c); return 0; }
		}
		free(l);
	}
	if (!ui_init("w31-control")) return 1;
	signal(SIGCHLD, SIG_DFL); // o GSubprocess espera os filhos dele
	if (direct >= 0) { if (direct == napplets) pointer_open(NULL); else applets[direct].open(NULL); }
	else {
		win = ui_open(&ops, NULL, _("Control Panel", "Painel de Controle"), 4 + 6 * CW + 4, MB_H + 6 + 4 * CH + 6 + ST, NULL, false);
		mb.w = win;
		ui_on_config(conf_changed);
	}
	ui_run();
	return 0;
}
