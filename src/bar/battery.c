// Bateria: icone na barra, menu e avisos de carga baixa. So aparece se o computador tiver uma.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bar.h"

static struct battery b;
static bool have, upower, percent = true;
static int warned = 100; // ultimo nivel avisado nesta descarga

static void warn(void) {
	static const int level[] = { 5, 10, 20 };
	if (b.st != BT_DISCHARGING) { warned = 100; notify_gone("battery"); return; }
	for (int i = 0; i < 3; i++) if (b.pct <= level[i]) {
		if (warned <= level[i]) return;
		warned = level[i];
		char *left = b.mins > 0 ? fmt(_("%d%% left, about %d h %02d min.", "Restam %d%%, cerca de %d h %02d min."), b.pct, b.mins / 60, b.mins % 60) : fmt(_("%d%% left.", "Restam %d%%."), b.pct);
		char *t = i ? strdup(left) : fmt(_("%s Plug in the charger or save your work now.", "%s Ligue o carregador ou salve o trabalho agora."), left);
		notify_own("battery", i ? _("Low battery", "Bateria fraca") : _("Battery almost empty", "Bateria no fim"), t, "power", i ? 1 : 2);
		if (!notify_quiet() || !i) snd_play("exclamation");
		free(left); free(t);
		return;
	}
}
void battery_tick(void *d) {
	struct battery o = b;
	bool h0 = have;
	have = battery_read(&b);
	if (have && b.mins >= 0 && o.mins >= 0 && o.st == b.st) b.mins = (o.mins * 2 + b.mins) / 3; // o consumo oscila: suaviza a previsao
	if (have) warn();
	if (h0 != have || o.pct != b.pct || o.st != b.st || o.ac != b.ac) bar_layout();
	char *p = fmt("%s/.ms", getenv("W31_POWER_SUPPLY") ?: ""), *ms = read_line(p); // os testes tem pressa: a pasta de mentira deles diz de quanto em quanto
	ui_timer(ms && atoi(ms) > 0 ? atoi(ms) : !have ? 600000 : upower ? 120000 : 30000, battery_tick, NULL); // as mudancas chegam pelo UPower; isto e' a garantia. Cada leitura acorda o controlador da placa
	free(p); free(ms);
}
void battery_conf(bool pct) { percent = pct; }
bool battery_here(void) { return have; }
int battery_width(void) {
	if (!percent) return 24;
	char t[8];
	int w;
	snprintf(t, sizeof t, "%d%%", b.pct);
	d_text_size(t, FT_BOLD | FT_SMALL, 0, &w, NULL);
	return 24 + w + 4;
}
void battery_draw(cairo_t *c, double x, double y, double h) {
	uint32_t fill = b.st == BT_DISCHARGING && b.pct <= 10 ? 0xFF0000 : b.st == BT_DISCHARGING && b.pct <= 20 ? 0xFFFF00 : 0x00C000;
	d_rect(c, C_BLACK, x + 3, y + 3, 16, 10); // a pilha deitada
	d_rect(c, C_BLACK, x + 19, y + 6, 2, 4);
	d_rect(c, C_WHITE, x + 4, y + 4, 14, 8);
	double w = ceil(b.pct * 14 / 100.);
	d_rect(c, fill, x + 4, y + 4, w, 8);
	if (w > 2) d_rect(c, C_DARK, x + 4, y + 11, w, 1);
	if (b.st == BT_CHARGING || (b.st == BT_IDLE && b.ac)) { // raio
		static const char *const z[10] = { "....kkk", "...kyk.", "..kyyk.", ".kyyk..", "kyyykkk", "kkkyyyk", "..kyyk.", ".kyyk..", ".kyk...", ".kk...." };
		for (int j = 0; j < 10; j++) for (int i = 0; i < 7; i++) if (z[j][i] != '.') d_rect(c, z[j][i] == 'k' ? C_BLACK : 0xFFFF00, x + 7 + i, y + 3 + j, 1, 1);
	}
	if (!percent) return;
	char t[8];
	snprintf(t, sizeof t, "%d%%", b.pct);
	d_rgb(c, COL(BTNTEXT));
	d_text(c, t, FT_BOLD | FT_SMALL, x + 24, 0, 40, h, AL_LEFT);
}
char *battery_tip(void) { char *t = battery_text(&b), *r = fmt(_("Battery: %s", "Bateria: %s"), t); free(t); return r; }
static void picked(int id, void *d) {
	if (id == 1) spawn("exec w31-control power");
	if (id == 2) { ini_set("bar.ini", "bar", "battery-percent", percent ? "0" : "1"); percent = !percent; bar_layout(); }
}
void battery_menu(double x) {
	char *t = battery_text(&b), *h = b.health > 0 ? fmt(_("Holds %d%% of its original charge", "Guarda %d%% da carga original"), b.health) : NULL;
	struct mitem m[6];
	int n = 0;
	m[n++] = (struct mitem){ t, NULL, 9, MF_OFF };
	if (h) m[n++] = (struct mitem){ h, NULL, 9, MF_OFF };
	m[n++] = (struct mitem){ 0 };
	m[n++] = (struct mitem){ _("&Show Percentage", "Mostrar a &Porcentagem"), NULL, 2, percent ? MF_CHECK : 0 };
	m[n++] = (struct mitem){ _("&Power Settings...", "&Energia..."), NULL, 1, 0 };
	ui_menu(bar, x, bar->h, m, n, picked, NULL);
	free(t); free(h);
}
static int changed(sd_bus_message *m, void *d, sd_bus_error *e) { ui_timer(300, battery_tick, NULL); return 0; }
static int woke(sd_bus_message *m, void *d, sd_bus_error *e) { upower = !sd_bus_message_is_method_error(m, NULL); return 0; }
void battery_init(sd_bus *sys) {
	if (sys) {
		sd_bus_match_signal_async(sys, NULL, "org.freedesktop.UPower", NULL, "org.freedesktop.DBus.Properties", "PropertiesChanged", changed, NULL, NULL);
		// fora do GNOME ninguem acorda o UPower: esta pergunta faz isso, e dai em diante ele avisa
		sd_bus_call_method_async(sys, NULL, "org.freedesktop.UPower", "/org/freedesktop/UPower", "org.freedesktop.DBus.Properties", "Get", woke, NULL, "ss", "org.freedesktop.UPower", "OnBattery");
	}
	battery_tick(NULL);
}
