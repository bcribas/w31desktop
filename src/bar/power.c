// Botao de ligar do computador e a janela "O que voce quer fazer?". power-button em ~/.config/w31/power.ini: ask (padrao), suspend, off ou none.
// Sem a barra quem cuida do botao e' o systemd-logind, que desliga na hora; por isso a barra segura uma trava enquanto vive.
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "bar.h"

#define LOGIND "org.freedesktop.login1", "/org/freedesktop/login1", "org.freedesktop.login1.Manager"
static sd_bus *sys;

// ---- travas do logind
static int inh_got(sd_bus_message *m, void *d, sd_bus_error *e) {
	struct inhibit *i = d;
	int fd = -1;
	i->asking = false;
	if (sd_bus_message_is_method_error(m, NULL) || sd_bus_message_read(m, "h", &fd) < 0) { fprintf(stderr, "w31-bar: o logind nao deu a trava %s\n", i->what); return 0; }
	if (i->fd < 0) i->fd = fcntl(fd, F_DUPFD_CLOEXEC, 3);
	if (!i->on && i->fd >= 0) { close(i->fd); i->fd = -1; } // mudou de ideia nesse meio tempo
	return 0;
}
void inhibit_set(sd_bus *b, struct inhibit *i, bool on) {
	i->on = on;
	if (!on && i->fd >= 0) { close(i->fd); i->fd = -1; }
	else if (on && i->fd < 0 && !i->asking) i->asking = sd_bus_call_method_async(b, NULL, LOGIND, "Inhibit", inh_got, i, "ssss", i->what, "W31", "Painel de Controle, Energia", "block") >= 0;
}

// ---- suspender, reiniciar, desligar
static struct dlg *ask, *waiting;
static const char *verb;     // metodo do logind a chamar quando tudo fechar
static uint32_t since, woke; // woke: quando voltou de uma suspensao
static int refused(sd_bus_message *m, void *d, sd_bus_error *e) {
	const sd_bus_error *x = sd_bus_message_get_error(m);
	if (!x) return 0;
	char *t = fmt(_("The system refused:\n%s", "O sistema recusou:\n%s"), x->message ?: x->name);
	ui_alert(NULL, _("Shut Down", "Desligar"), t);
	free(t);
	return 0;
}
static void login1(const char *method) { if (sys) sd_bus_call_method_async(sys, NULL, LOGIND, method, refused, NULL, "b", 1); } // 1: pode pedir a senha
static void go(void *d) { login1(verb); }
static void leave(void) { snd_play("exit"); ui_timer(1300, go, NULL); }
static void wait_cb(struct dlg *d, int id);
static void check(void *x) { // espera os programas fecharem: quem tem algo por salvar pergunta
	char *l = windows_open_list();
	if (!l) {
		if (waiting) { dlg_close(waiting); waiting = NULL; }
		leave();
		return;
	}
	if (!waiting && now_ms() - since > 1500) {
		struct dlg *d = waiting = dlg_open(NULL, _("Shut Down", "Desligar"), 420, 210, wait_cb, NULL);
		dlg_add(d, CT_TEXT, -1, 16, 14, 390, 34, _("Waiting for these programs to close. They may have something to save.", "Esperando estes programas fecharem. Eles podem ter algo por salvar."));
		dlg_add(d, CT_TEXT, 10, 30, 54, 376, 104, "");
		dlg_add(d, CT_BUTTON, ID_CANCEL, 306, 172, 100, 26, _("Cancel", "Cancelar"));
		dlg_add(d, CT_BUTTON, 11, 16, 172, 200, 26, !strcmp(verb, "Reboot") ? _("&Restart Anyway", "&Reiniciar Assim Mesmo") : _("&Shut Down Anyway", "&Desligar Assim Mesmo"));
		snd_play("exclamation");
	}
	if (waiting && strcmp(dlg_get(waiting, 10)->text, l)) dlg_settext(waiting, 10, l);
	free(l);
	ui_timer(250, check, NULL);
}
static void wait_cb(struct dlg *d, int id) {
	if (id != 11 && id != ID_CANCEL) return;
	ui_timer(-1, check, NULL);
	waiting = NULL;
	dlg_close(d);
	if (id == 11) leave();
}
static void finish(const char *method) {
	verb = method;
	since = now_ms();
	windows_close_all();
	ui_timer(200, check, NULL);
}

enum { B_SUSPEND = 10, B_REBOOT, B_OFF, B_LOCK, B_EXIT };
static void ask_cb(struct dlg *d, int id) {
	if (id == ID_OK) id = B_SUSPEND;
	ask = NULL;
	dlg_close(d);
	switch (id) {
	case B_SUSPEND: login1("Suspend"); break;
	case B_REBOOT: finish("Reboot"); break;
	case B_OFF: finish("PowerOff"); break;
	case B_LOCK: spawn("w31-lock"); break;
	case B_EXIT: spawn("w31ctl quit"); break;
	}
}
void power_ask(void) {
	static cairo_surface_t *img;
	if (ask || waiting) return;
	struct dlg *d = ask = dlg_open(NULL, _("Shut Down", "Desligar"), 350, 218, ask_cb, NULL);
	struct battery b;
	if (img) cairo_surface_destroy(img);
	img = icon_own("shutdown", zp(32));
	dlg_add(d, CT_ICON, -1, 18, 18, 32, 32, "")->icon = img;
	dlg_add(d, CT_TEXT, -1, 64, 18, 110, 60, _("What do you want to do?", "O que você quer fazer?"));
	if (battery_read(&b)) { char *t = battery_text(&b); dlg_add(d, CT_TEXT, -1, 18, 160, 150, 48, t); free(t); }
	static const struct { int id; const char *en, *pt; } bt[] = { { B_SUSPEND, "&Suspend", "&Suspender" }, { B_REBOOT, "&Restart", "&Reiniciar" }, { B_OFF, "Shut &Down", "&Desligar" },
		{ B_LOCK, "&Lock the Screen", "&Bloquear a Tela" }, { B_EXIT, "E&xit Session...", "&Encerrar a Sessão..." }, { ID_CANCEL, "Cancel", "Cancelar" } };
	for (int i = 0; i < 6; i++) dlg_add(d, CT_BUTTON, bt[i].id, 182, 14 + i * 32 + (i == 5) * 4, 154, 26, _(bt[i].en, bt[i].pt));
	snd_play("question");
}

// ---- o botao
static struct inhibit hold = { "handle-power-key", -1 };
static enum { ASK, SUSPEND, OFF, NONE } want;
static bool dark(void) { // o w31-idle apagou a tela: o toque so a acende
	char *p = fmt("%s/w31-dark", getenv("XDG_RUNTIME_DIR") ?: "");
	bool r = access(p, F_OK) == 0;
	free(p);
	return r;
}
void power_key(bool locked) { // chega pelo window manager (tecla XF86PowerOff)
	if (hold.fd < 0 || dark() || (woke && now_ms() - woke < 3000)) return; // sem a trava, o logind ja esta desligando
	if (want == SUSPEND || (want == ASK && locked)) login1("Suspend"); // trancado nao da para perguntar
	else if (want == ASK) power_ask();
}
static void conf(const char *sec, const char *k, const char *v) {
	if (!*sec && !strcmp(k, "power-button")) want = !strcmp(v, "suspend") ? SUSPEND : !strcmp(v, "off") ? OFF : !strcmp(v, "none") ? NONE : ASK;
}
void power_load(void) {
	if (!sys) return;
	want = ASK;
	char *p = config_path("power.ini");
	ini_read(p, conf);
	free(p);
	inhibit_set(sys, &hold, want != OFF);
}
static int slept(sd_bus_message *m, void *d, sd_bus_error *e) {
	int going = 1;
	if (sd_bus_message_read(m, "b", &going) >= 0 && !going) woke = now_ms();
	return 0;
}
void power_init(sd_bus *b) {
	sys = b;
	sd_bus_match_signal_async(sys, NULL, LOGIND, "PrepareForSleep", slept, NULL, NULL);
	power_load();
}
