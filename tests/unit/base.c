// Bateria, arquivos .ini, atalhos, opcoes do protetor e trocas de icone: o que nao precisa de tela.
#include "t.h"
#include "../../src/common/w31.h"
#include "../../src/common/keys.h"
#include "../../src/saver/anim.h"

static char *root;
static void bat(const char *dev, const char *f, const char *v) { char *p = fmt("%s/%s/%s", root, dev, f); wfile(p, v); free(p); }
static bool txt(const struct battery *b, const char *want) { char *t = battery_text(b); bool r = !strcmp(t, want); if (!r) printf("  \"%s\" != \"%s\"\n", t, want); free(t); return r; }

int main(void) {
	char *home = tmpdir();
	struct battery b;
	// ---- bateria
	root = fmt("%s/bat", home);
	mkdir(root, 0700);
	setenv("W31_POWER_SUPPLY", root, 1);
	lang_pt = true;
	ok("sem bateria", !battery_read(&b));
	bat("mouse", "type", "Battery"); bat("mouse", "scope", "Device"); bat("mouse", "capacity", "50");
	ok("bateria de mouse nao conta", !battery_read(&b));
	bat("AC", "type", "Mains"); bat("AC", "online", "0");
	bat("BAT0", "type", "Battery"); bat("BAT0", "present", "1"); bat("BAT0", "status", "Discharging"); bat("BAT0", "capacity", "40");
	bat("BAT0", "energy_now", "20000000"); bat("BAT0", "energy_full", "50000000"); bat("BAT0", "energy_full_design", "62500000"); bat("BAT0", "power_now", "8000000");
	ok("descarregando", battery_read(&b) && b.pct == 40 && b.st == BT_DISCHARGING && !b.ac);
	ok("previsao: 20 Wh a 8 W sao 2 h 30", b.mins == 150);
	ok("saude: 50 de 62,5", b.health == 80);
	ok("texto em portugues", txt(&b, "40%, descarregando, 2 h 30 min"));
	lang_pt = false;
	ok("texto em ingles", txt(&b, "40%, discharging, 2 h 30 min"));
	lang_pt = true;
	bat("BAT0", "status", "Charging"); bat("AC", "online", "1");
	ok("carregando: faltam 30 Wh", battery_read(&b) && b.st == BT_CHARGING && b.ac && b.mins == 225);
	bat("BAT0", "status", "Not charging"); bat("BAT0", "capacity", "80");
	ok("parada em 80%: na tomada, sem previsao", battery_read(&b) && b.st == BT_IDLE && b.mins == -1 && txt(&b, "80%, na tomada"));
	bat("BAT0", "status", "Full"); bat("BAT0", "capacity", "100");
	ok("cheia", battery_read(&b) && txt(&b, "100%, carregada"));
	bat("BAT1", "type", "Battery"); bat("BAT1", "status", "Discharging"); bat("BAT1", "capacity", "10"); bat("BAT1", "energy_now", "5000000"); bat("BAT1", "energy_full", "50000000"); bat("BAT1", "power_now", "5000000");
	ok("duas baterias somam a energia", battery_read(&b) && b.pct == 25 && b.st == BT_DISCHARGING);
	char *c = fmt("rm -r '%s/BAT0' '%s/BAT1'", root, root);
	if (system(c)) return 2;
	free(c);
	bat("BAT0", "type", "Battery"); bat("BAT0", "status", "Discharging"); bat("BAT0", "capacity", "50"); bat("BAT0", "charge_now", "2000000"); bat("BAT0", "charge_full", "4000000"); bat("BAT0", "current_now", "-1000000"); bat("BAT0", "voltage_now", "12000000");
	ok("bateria que so informa carga, com corrente negativa", battery_read(&b) && b.pct == 50 && b.mins == 120);
	bat("BAT0", "current_now", "0"); bat("BAT0", "capacity", "250");
	ok("leitura absurda nao estoura", battery_read(&b) && b.pct == 100 && b.mins == -1);

	// ---- .ini
	ok("grava e le", ini_set("t.ini", "", "a", "1") && ini_set("t.ini", "sec", "b", "dois três") && ini_set("t.ini", "sec", "a", "2"));
	char *v = ini_get("t.ini", "sec", "b"), *w = ini_get("t.ini", "", "a");
	ok("valores certos por secao", v && w && !strcmp(v, "dois três") && !strcmp(w, "1"));
	free(v); free(w);
	char *p = config_path("c.ini");
	wfile(p, "# meu comentario\nx = 1\n\n[s]\n; outro\ny = 2\n");
	ini_set("c.ini", "s", "y", "3"); ini_set("c.ini", "", "x", NULL);
	FILE *f = fopen(p, "r");
	char buf[256] = "";
	ok("comentarios sobrevivem; chave removida some", fread(buf, 1, sizeof buf - 1, f) > 0 && strstr(buf, "# meu comentario") && strstr(buf, "; outro") && strstr(buf, "y = 3") && !strstr(buf, "x = 1"));
	fclose(f);
	free(p);

	// ---- atalhos: todo padrao tem de ser uma combinacao valida e unica
	bool good = true, uniq = true;
	for (int i = 0; i < key_ndefaults; i++) {
		struct combo a, d;
		if (!combo_parse(key_defaults[i][0], &a)) { good = false; printf("  %s\n", key_defaults[i][0]); }
		for (int j = 0; j < i; j++) if (combo_parse(key_defaults[j][0], &d) && combo_eq(&a, &d) && a.tap == d.tap) { uniq = false; printf("  repetido: %s\n", key_defaults[i][0]); }
	}
	ok("atalhos padrao validos", good);
	ok("nenhum atalho repetido", uniq);
	bool pw = false;
	for (int i = 0; i < key_ndefaults; i++) pw |= !strcmp(key_defaults[i][0], "XF86PowerOff") && !strcmp(key_defaults[i][1], "power");
	ok("o botao de ligar chega a barra", pw);
	ok("comandos de volume, brilho e foto de versoes antigas viram as acoes de hoje", !strcmp(key_action("exec wpctl set-volume -l 1.0 @DEFAULT_AUDIO_SINK@ 5%+"), "volume up") && !strcmp(key_action("exec wpctl set-mute @DEFAULT_AUDIO_SOURCE@ toggle"), "volume mic")
		&& !strcmp(key_action("exec brightnessctl set 5%-"), "brightness down") && !strcmp(key_action("exec f=\"$(xdg-user-dir PICTURES)/$(date +%F-%H%M%S).png\"; grim \"$f\" && wl-copy < \"$f\""), "exec w31-shot"));
	ok("os outros comandos ficam como estao", !strcmp(key_action("exec wpctl set-volume @DEFAULT_AUDIO_SINK@ 2%-"), "exec wpctl set-volume @DEFAULT_AUDIO_SINK@ 2%-") && !strcmp(key_action(""), ""));

	// ---- programas instalados
	unsetenv("XDG_DATA_HOME");
	char *path0 = strdup(getenv("PATH") ?: "/usr/bin:/bin"), *sys = fmt("%s/sys", home), *sysa = fmt("%s/applications", sys), *loc = fmt("%s/.local/share/applications", home), *bin = fmt("%s/bin", home), *f1;
	setenv("XDG_DATA_DIRS", sys, 1);
	setenv("PATH", bin, 1);
	struct app **av = NULL;
	char **dv;
	ok("sem nenhuma pasta de programas da pessoa", access(loc, F_OK) != 0);
	int nd = apps_dirs(&dv);
	bool has = false;
	for (int i = 0; i < nd; i++) { has |= !strcmp(dv[i], loc); free(dv[i]); }
	free(dv);
	ok("a pasta dela e' vigiada antes mesmo de existir", has);
#define DESK(dir, n, t) (f1 = fmt("%s/%s", dir, n), wfile(f1, "[Desktop Entry]\nType=Application\n" t), free(f1))
	DESK(loc, "local.desktop", "Name=Zz Programa\nExec=/opt/x/zebraloc --a %U\nTryExec=zebraloc\nKeywords=stripes;\nKeywords[pt_BR]=listras;\nKeywords[en_US]=bars;\nGenericName=Bicho\n");
	DESK(loc, "sub/fundo.desktop", "Name=Zz Fundo\nExec=fundo\n");
	DESK(loc, "sub/mais-a/x.desktop", "Name=Zz Mais Fundo\nExec=x\n");
	DESK(loc, "quebrado.desktop", "Name=Zz Quebrado\nExec=y\nTryExec=nao-existe\n");
	DESK(loc, "org.teste.Coisa.desktop", "Name=Zz Outra\nExec=env A=1 z\n");
	DESK(loc, "doido.txt", "Name=Zz Doido\nExec=y\n");
	DESK(sysa, "local.desktop", "Name=Zz Do Sistema\nExec=w\n");
	DESK(loc, "some.desktop", "Name=Zz Some\nExec=w\nNoDisplay=true\n");
	DESK(sysa, "some.desktop", "Name=Zz Some\nExec=w\n");
	struct app *zz[8];
	int na, nz;
	#define SCAN() (na = apps_scan(&av), nz = 0) // so os "Zz": o flatpak do sistema tambem entra na conta
	SCAN();
	for (int i = 0; i < na; i++) { if (!strncmp(av[i]->name, "Zz ", 3)) nz++; app_free(av[i]); }
	free(av);
	ok("so os que podem abrir: o de ~/.local/bin ainda nao esta la", nz == 3);
	f1 = fmt("%s/zebraloc", bin); wfile(f1, "#!/bin/sh\n"); chmod(f1, 0755); free(f1);
	SCAN();
	for (int i = 0; i < na; i++) if (!strncmp(av[i]->name, "Zz ", 3) && nz < 8) zz[nz++] = av[i];
	bool got = nz == 4 && !strcmp(zz[0]->id, "sub-fundo") && !strcmp(zz[1]->id, "sub-mais-a-x") && !strcmp(zz[2]->id, "org.teste.Coisa") && !strcmp(zz[3]->name, "Zz Programa");
	ok("agora sim; o de subpasta chama-se sub-nome; o da pessoa vence o do sistema", got);
	if (got) {
		const struct app *a = zz[3], *z = zz[2];
		ok("busca: o nome exato antes de tudo", app_match(a, "zz programa") == 4 && app_match(a, "LOCAL") == 4 && app_match(z, "coisa") == 4 && app_match(a, "zz") == 3 && app_match(a, "programa") == 2);
		ok("e pelas palavras-chave, descricao e comando", app_match(a, "stripes") == 1 && app_match(a, lang_pt ? "LISTRA" : "BARS") == 1 && app_match(a, "bicho") == 1 && app_match(a, "zebraloc") == 1);
		ok("mas nao pela pasta, pelos argumentos nem por uma letra solta", !app_match(a, "opt") && !app_match(a, "--a") && !app_match(a, "b") && app_match(a, "z") == 3 && app_match(a, "") == 1);
	}
	for (int i = 0; i < na; i++) app_free(av[i]);
	free(av);
	struct app *one = app_load("sub-mais-a-x"), *no = app_load("sub-nada");
	ok("acha pelo identificador um de subpasta", one && !strcmp(one->name, "Zz Mais Fundo") && !no);
	app_free(one); app_free(no);
	ok("o icone de uma janela acha o programa pelo fim do nome dela", app_find("org.outro.LOCAL") && !strcmp(app_find("org.outro.LOCAL")->name, "Zz Programa"));
	setenv("PATH", path0, 1);
	free(path0); free(sys); free(sysa); free(loc); free(bin);

	// ---- o terminal escolhido no Painel
	char *w1 = term_wrap("foot", "echo 'a b'"), *w2 = term_wrap("/usr/bin/gnome-terminal --window", "top"), *w3 = term_wrap(NULL, "top"), *w4 = term_wrap("meu-terminal -x; rm z", "top");
	ok("foot", strstr(w1, "command -v foot >/dev/null && exec foot  sh -c 'echo ") == w1 && strstr(w1, "; if command -v ptyxis"));
	ok("com caminho e opcoes", strstr(w2, "exec /usr/bin/gnome-terminal -- sh -c 'top'"));
	ok("sem escolha, ou um que nao se sabe chamar: o que houver", !strncmp(w3, "if command -v ptyxis", 20) && !strcmp(w3, w4));
	free(w1); free(w2); free(w3); free(w4);

	// ---- protetor de tela
	struct saver_opt o;
	saver_load(&o);
	ok("de fabrica: estrelas, 5 minutos, sem senha", !strcmp(o.kind, "stars") && o.delay == 5 && !o.password);
	saver_set(&o, "saver", "name", "inexistente"); saver_set(&o, "saver", "delay", "-3"); saver_set(&o, "stars", "count", "99999"); saver_set(&o, "lines", "count", "0"); saver_set(&o, "marquee", "size", "9");
	ok("valores absurdos sao contidos", !strcmp(o.kind, "stars") && o.delay == 1 && o.star_count == 200 && o.line_count == 1 && o.text_size == 3);
	char big[1000];
	memset(big, 'x', 999); big[999] = 0;
	saver_set(&o, "marquee", "text", big);
	ok("texto enorme e' cortado", strlen(o.text) == sizeof o.text - 1);
	ini_set("saver.ini", "saver", "name", "marquee"); ini_set("saver.ini", "marquee", "text", "Olá"); ini_set("saver.ini", "marquee", "color", "FF8000");
	saver_load(&o);
	ok("le o arquivo", !strcmp(o.kind, "marquee") && !strcmp(o.text, "Olá") && o.text_fg == 0xFF8000);

	// ---- trocas de icone
	ok("letra do menu sem o acento", mnemonic("&Ícones") == 'i' && mnemonic("Organizar &Ícones") == 'i' && mnemonic("À&s:") == 's' && mnemonic("&Às:") == 'a' && mnemonic("Endere&ços") == 'c' && mnemonic("E&xit") == 'x' && mnemonic("&2 a") == '2' && !mnemonic("nada") && !mnemonic("fim&"));
	ok("sem trocas", !icon_mapped("w31-fileman"));
	ini_set("icons.ini", "icons", "w31-fileman", "/x/WINFILE.EXE,0");
	icons_reload();
	v = icon_mapped("w31-fileman");
	ok("a troca vale", v && !strcmp(v, "/x/WINFILE.EXE,0"));
	free(v);
	char *sh = fmt("%s/share", home), *ic = fmt("%s/icons", sh), *src = fmt("%s/icons/w31", getenv("W31_DATA") ?: "data"); // como fica instalado
	mkdir(sh, 0700);
	if (symlink(src, ic)) return 2;
	setenv("W31_SHARE", sh, 1);
	cairo_surface_t *s = icon_own("w31-fileman", 32);
	ok("arquivo que sumiu: vale o de sempre", s && cairo_image_surface_get_width(s) == 32);
	if (s) cairo_surface_destroy(s);
	free(sh); free(ic); free(src);
	cleanup(home);
	return done();
}
