// Tampa do laptop, conforme lid-ac e lid-battery em ~/.config/w31/power.ini: suspend (padrao), lock ou off.
// Quem suspende e' o systemd-logind. So o impedimos quando a escolha e' outra: se a barra cair, volta a valer a suspensao,
// e o laptop nunca fica ligado e esquecido dentro da mochila. As telas ficam com "w31-control --lid".
#include <stdio.h>
#include <string.h>
#include "bar.h"

#define LOGIND "org.freedesktop.login1", "/org/freedesktop/login1"
#define MANAGER "org.freedesktop.login1.Manager"
#define PROPS "org.freedesktop.DBus.Properties"
enum { SUSPEND, LOCK, OFF };
static const char *const names[] = { "suspend", "lock", "off" };
static sd_bus *sys;
static struct inhibit trap = { "handle-lid-switch", -1 };
static int want[2]; // want[na tomada]
static bool closed, docked, ac = true;

static void hold(void) { inhibit_set(sys, &trap, want[ac] != SUSPEND); } // solta com a tampa ja fechada, o logind suspende em seguida
static void act(void *d) {
	if (!closed) spawn("exec w31-control --lid open");
	else if (docked || want[ac] != SUSPEND) { // na base com "suspender", o logind nao suspende: so apagamos a tela de dentro
		char *c = fmt("exec w31-control --lid %s", names[want[ac] == SUSPEND ? LOCK : want[ac]]);
		spawn(c);
		free(c);
	}
}
static int got(sd_bus_message *m, void *d, sd_bus_error *e) {
	bool was = closed;
	if (sd_bus_message_is_method_error(m, NULL) || sd_bus_message_enter_container(m, 'a', "{sv}") < 0) return 0;
	while (sd_bus_message_enter_container(m, 'e', "sv") > 0) {
		const char *k;
		int b;
		if (sd_bus_message_read(m, "s", &k) < 0) break;
		bool *to = !strcmp(k, "LidClosed") ? &closed : !strcmp(k, "Docked") ? &docked : !strcmp(k, "OnExternalPower") ? &ac : NULL;
		const char *s;
		if (!strcmp(k, "BlockInhibited") && sd_bus_message_read(m, "v", "s", &s) >= 0) idle_systemd(strstr(s, "idle")); // systemd-inhibit --what=idle
		else if (!to) sd_bus_message_skip(m, "v");
		else if (sd_bus_message_read(m, "v", "b", &b) >= 0) *to = b;
		sd_bus_message_exit_container(m);
	}
	hold();
	if (was != closed) act(NULL);
	return 0;
}
static void ask(void *d) {
	sd_bus_call_method_async(sys, NULL, LOGIND, PROPS, "GetAll", got, NULL, "s", MANAGER);
	ui_timer(want[0] != want[1] ? 30000 : -1, ask, NULL); // sem o UPower ninguem avisa que a tomada saiu
}
static int changed(sd_bus_message *m, void *d, sd_bus_error *e) { ui_timer(40, ask, NULL); return 0; }

static void conf(const char *sec, const char *k, const char *v) {
	int i = !strcmp(k, "lid-ac") ? 1 : !strcmp(k, "lid-battery") ? 0 : -1;
	for (int j = 0; i >= 0 && j < 3; j++) if (!strcmp(v, names[j])) want[i] = j;
}
void lid_load(void) {
	if (!sys) return;
	want[0] = want[1] = SUSPEND;
	char *p = config_path("power.ini");
	ini_read(p, conf);
	free(p);
	ask(NULL);
}
void lid_outputs(void) { if (sys && closed) { ui_timer(1500, act, NULL); ask(NULL); } } // ligaram ou tiraram um monitor com a tampa fechada
void lid_init(sd_bus *b) {
	sys = b;
	sd_bus_match_signal_async(sys, NULL, LOGIND, PROPS, "PropertiesChanged", changed, NULL, NULL);
	sd_bus_match_signal_async(sys, NULL, "org.freedesktop.UPower", "/org/freedesktop/UPower", PROPS, "PropertiesChanged", changed, NULL, NULL);
	lid_load();
}
