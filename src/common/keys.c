// Combinacoes de teclas e atalhos padrao: usados pelo window manager e pelo Painel de Controle.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <xkbcommon/xkbcommon.h>
#include "keys.h"

const char *const key_defaults[][2] = {
	// como no Windows 3.1
	{ "Alt+F4", "close" }, { "Alt+F5", "restore" }, { "Alt+F7", "move" }, { "Alt+F8", "size" }, { "Alt+F9", "minimize" },
	{ "Alt+F10", "maximize" }, { "Alt+space", "menu" }, { "Ctrl+Escape", "tasks" }, { "Alt+Tab", "switch" },
	{ "Alt+Shift+Tab", "switch back" }, { "Alt+Escape", "switch cancel" },
	// modernos, parecidos com os do GNOME
	{ "Super", "overview" }, { "Super+Tab", "switch all" }, { "Super+Shift+Tab", "switch all back" }, { "Super+Escape", "switch cancel" },
	{ "Super+Page_Down", "desktop next" }, { "Super+Page_Up", "desktop prev" },
	{ "Super+Shift+Page_Down", "send next" }, { "Super+Shift+Page_Up", "send prev" },
	{ "Ctrl+Alt+Right", "desktop next" }, { "Ctrl+Alt+Left", "desktop prev" },
	{ "Ctrl+Alt+Shift+Right", "send next" }, { "Ctrl+Alt+Shift+Left", "send prev" },
	{ "Super+1", "desktop 1" }, { "Super+2", "desktop 2" }, { "Super+3", "desktop 3" }, { "Super+4", "desktop 4" },
	{ "Super+5", "desktop 5" }, { "Super+6", "desktop 6" }, { "Super+7", "desktop 7" }, { "Super+8", "desktop 8" },
	{ "Super+9", "desktop 9" }, { "Super+0", "desktop 10" }, { "Super+minus", "desktop 11" }, { "Super+equal", "desktop 12" },
	{ "Super+grave", "desktop last" }, { "Super+n", "desktop insert" }, { "Super+Shift+n", "send insert" }, // um desktop novo logo depois deste; os seguintes andam uma casa
	{ "Super+Shift+1", "send 1" }, { "Super+Shift+2", "send 2" }, { "Super+Shift+3", "send 3" }, { "Super+Shift+4", "send 4" },
	{ "Super+Shift+5", "send 5" }, { "Super+Shift+6", "send 6" }, { "Super+Shift+7", "send 7" }, { "Super+Shift+8", "send 8" },
	{ "Super+Shift+9", "send 9" }, { "Super+Shift+0", "send 10" }, { "Super+Shift+minus", "send 11" }, { "Super+Shift+equal", "send 12" },
	// setas: metades e maximizar; numa metade, para cima ou para baixo encosta no canto
	{ "Super+Left", "snap left" }, { "Super+Right", "snap right" }, { "Super+Up", "snap up" }, { "Super+Down", "snap down" },
	{ "Super+Ctrl+Up", "tile top" }, { "Super+Ctrl+Down", "tile bottom" },
	// direto nos cantos: U I J K estao no teclado como os quartos na tela
	{ "Super+Ctrl+u", "tile top-left" }, { "Super+Ctrl+i", "tile top-right" }, { "Super+Ctrl+j", "tile bottom-left" }, { "Super+Ctrl+k", "tile bottom-right" },
	// tamanho da interface
	{ "Super+Ctrl+equal", "zoom in" }, { "Super+Ctrl+minus", "zoom out" }, { "Super+Ctrl+0", "zoom reset" },
	{ "Super+Shift+Left", "monitor left" }, { "Super+Shift+Right", "monitor right" },
	{ "Super+Shift+Up", "monitor up" }, { "Super+Shift+Down", "monitor down" },
	// arranjar as janelas abertas do desktop
	{ "Super+t", "arrange tile" }, { "Super+c", "arrange cascade" }, { "Super+v", "arrange columns" }, { "Super+h", "arrange rows" },
	{ "Super+m", "arrange main" }, { "Super+z", "arrange undo" }, { "Super+d", "show-desktop" }, { "Super+Shift+d", "restore-all" },
	// programas
	{ "Super+p", "progman" }, { "Super+space", "exec w31-progman --run" }, { "Super+e", "exec w31-fileman" }, { "Super+i", "exec w31-control" },
	{ "Super+l", "exec w31-lock" }, { "Super+Return", "terminal" }, { "Super+F11", "fullscreen" }, { "Super+Shift+space", "layout next" },
	{ "Super+Shift+r", "restart" }, { "Super+Shift+q", "quit" },
	{ "Super+Button1", "pointer-move" }, { "Super+Button3", "pointer-size" },
	{ "XF86AudioRaiseVolume", "volume up" }, { "XF86AudioLowerVolume", "volume down" }, { "XF86AudioMute", "volume mute" }, { "XF86AudioMicMute", "volume mic" }, // a barra muda e mostra (src/bar/osd.c)
	{ "XF86AudioPlay", "exec playerctl play-pause" }, { "XF86AudioNext", "exec playerctl next" }, { "XF86AudioPrev", "exec playerctl previous" },
	{ "XF86MonBrightnessUp", "brightness up" }, { "XF86MonBrightnessDown", "brightness down" },
	{ "XF86PowerOff", "power" }, // botao de ligar: a barra pergunta o que fazer (Painel de Controle, Energia)
	{ "Print", "exec w31-shot" }, { "Shift+Print", "exec w31-shot --area" },
};
const int key_ndefaults = sizeof key_defaults / sizeof *key_defaults;

const char *key_action(const char *what) { // ate a versao 0.1.0-6 estas eram comandos soltos: quem as pos noutra tecla ganha a barrinha, o som e o clarao tambem
	static const char *const old[][2] = {
		{ "exec wpctl set-volume -l 1.0 @DEFAULT_AUDIO_SINK@ 5%+", "volume up" }, { "exec wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-", "volume down" },
		{ "exec wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle", "volume mute" }, { "exec wpctl set-mute @DEFAULT_AUDIO_SOURCE@ toggle", "volume mic" },
		{ "exec brightnessctl set 5%+", "brightness up" }, { "exec brightnessctl set 5%-", "brightness down" },
		{ "exec f=\"$(xdg-user-dir PICTURES)/$(date +%F-%H%M%S).png\"; grim \"$f\" && wl-copy < \"$f\"", "exec w31-shot" },
		{ "exec f=\"$(xdg-user-dir PICTURES)/$(date +%F-%H%M%S).png\"; r=$(slurp) && grim -g \"$r\" \"$f\" && wl-copy < \"$f\"", "exec w31-shot --area" } };
	for (size_t i = 0; i < sizeof old / sizeof *old; i++) if (!strcmp(what, old[i][0])) return old[i][1];
	return what;
}

static uint32_t mod_of(const char *t) {
	return !strcasecmp(t, "Shift") ? KM_SHIFT : !strcasecmp(t, "Ctrl") ? KM_CTRL : !strcasecmp(t, "Alt") ? KM_ALT : !strcasecmp(t, "Super") ? KM_SUPER : 0;
}
bool combo_parse(const char *s, struct combo *n) {
	*n = (struct combo){ 0 };
	char *c = strdup(s), *sv, *last = NULL;
	for (char *t = strtok_r(c, "+", &sv); t; t = strtok_r(NULL, "+", &sv)) {
		bool more = sv && *sv;
		uint32_t m = mod_of(t);
		if (m && more) n->mods |= m;
		else if (m) { n->tap = true; n->sym = m == KM_SUPER ? XKB_KEY_Super_L : m == KM_ALT ? XKB_KEY_Alt_L : m == KM_CTRL ? XKB_KEY_Control_L : XKB_KEY_Shift_L; }
		else last = t;
	}
	if (last && !strncasecmp(last, "Button", 6)) {
		int i = atoi(last + 6);
		if (i >= 1 && i <= 3) n->button = i;
	} else if (last) n->sym = xkb_keysym_to_lower(xkb_keysym_from_name(last, XKB_KEYSYM_CASE_INSENSITIVE));
	free(c);
	return n->sym || n->button;
}
bool combo_eq(const struct combo *a, const struct combo *b) { return a->mods == b->mods && a->sym == b->sym && a->button == b->button; }
char *combo_name(const struct combo *c) {
	char k[64] = "";
	if (c->tap) return strdup(c->sym == XKB_KEY_Super_L ? "Super" : c->sym == XKB_KEY_Alt_L ? "Alt" : c->sym == XKB_KEY_Control_L ? "Ctrl" : "Shift");
	if (c->button) snprintf(k, sizeof k, "Button%u", c->button);
	else xkb_keysym_get_name(c->sym, k, sizeof k);
	return fmt("%s%s%s%s%s", c->mods & KM_SUPER ? "Super+" : "", c->mods & KM_CTRL ? "Ctrl+" : "", c->mods & KM_ALT ? "Alt+" : "", c->mods & KM_SHIFT ? "Shift+" : "", k);
}
