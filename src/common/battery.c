// Bateria do computador, somando todas quando ha mais de uma. Bateria de mouse e teclado nao conta.
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "w31.h"

static long num(const char *dir, const char *f) {
	char *p = fmt("%s/%s", dir, f), *l = read_line(p);
	long v = l && *l ? atol(l) : -1;
	free(p); free(l);
	return v;
}
static bool is(const char *dir, const char *f, const char *want) {
	char *p = fmt("%s/%s", dir, f), *l = read_line(p);
	bool r = l && !strcmp(l, want);
	free(p); free(l);
	return r;
}
bool battery_read(struct battery *b) {
	const char *root = getenv("W31_POWER_SUPPLY") ?: "/sys/class/power_supply"; // os testes usam uma pasta de mentira
	DIR *d = opendir(root);
	struct dirent *e;
	double now = 0, full = 0, design = 0, watt = 0;
	int n = 0, caps = 0, mains = -1;
	bool dis = false, chg = false;
	*b = (struct battery){ .mins = -1, .health = -1 };
	while (d && (e = readdir(d))) {
		if (*e->d_name == '.') continue;
		char *p = fmt("%s/%s", root, e->d_name);
		if (is(p, "type", "Mains") || is(p, "type", "USB")) { if (mains < 1) mains = num(p, "online") > 0; }
		else if (is(p, "type", "Battery") && !is(p, "scope", "Device") && num(p, "present") != 0) {
			long c = num(p, "capacity"), en = num(p, "energy_now"), v;
			double k = 1; // sem energy_*, o kernel da carga: vira energia pela tensao
			bool charge = en < 0;
			if (charge) { v = num(p, "voltage_now"); k = v > 0 ? v / 1e6 : 1; en = num(p, "charge_now"); }
			long f = num(p, charge ? "charge_full" : "energy_full"), g = num(p, charge ? "charge_full_design" : "energy_full_design"), w = num(p, charge ? "current_now" : "power_now");
			n++;
			caps += c < 0 ? 0 : c > 100 ? 100 : c;
			if (en >= 0 && f > 0) { now += en * k; full += f * k; if (g > 0) design += g * k; }
			if (w != -1) watt += labs(w) * k; // descarregando, alguns dao negativo
			dis |= is(p, "status", "Discharging");
			chg |= is(p, "status", "Charging");
		}
		free(p);
	}
	if (d) closedir(d);
	if (!n) return false;
	b->pct = n == 1 || full <= 0 ? caps / n : (int)(100 * now / full + .5);
	if (b->pct > 100) b->pct = 100;
	b->st = dis ? BT_DISCHARGING : chg ? BT_CHARGING : BT_IDLE;
	b->ac = mains < 0 ? !dis : mains;
	if (full > 0 && design > 0) b->health = (int)(100 * full / design + .5);
	double h = watt > 0 && full > 0 && b->st != BT_IDLE ? (dis ? now : full - now) / watt : -1;
	if (h >= 0 && h < 40) b->mins = (int)(h * 60);
	return true;
}
char *battery_text(const struct battery *b) {
	const char *st = b->st == BT_DISCHARGING ? _("discharging", "descarregando") : b->st == BT_CHARGING ? _("charging", "carregando") : b->pct >= 95 ? _("full", "carregada") : _("plugged in", "na tomada");
	return b->mins > 0 ? fmt("%d%%, %s, %d h %02d min", b->pct, st, b->mins / 60, b->mins % 60) : fmt("%d%%, %s", b->pct, st);
}
