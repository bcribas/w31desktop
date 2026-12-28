// A barrinha com a porcentagem que aparece quando o volume ou o brilho mudam, e some sozinha. E o brilho, que so existe aqui (brightnessctl).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bar.h"

enum { OW = 236, OH = 58, SHOW = 1500 };
static const char art_spk[] =
	"................" "................" ".......k........" "......kk....k..." ".....kyk.....k.." "....kyyk..k...k." ".kkkkyyk...k..k." ".kookyyk...k...k"
	".kookyyk...k...k" ".kookyyk...k..k." ".kkkkyyk..k...k." "....kyyk.....k.." ".....kyk....k..." "......kk........" ".......k........" "................";
static const char art_mute[] =
	"................" "................" ".......k........" "......kk........" ".....kyk........" "....kyyk........" ".kkkkyyk.r....r." ".kookyyk..r..r.."
	".kookyyk...rr..." ".kookyyk...rr..." ".kkkkyyk..r..r.." "....kyyk.r....r." ".....kyk........" "......kk........" ".......k........" "................";
static const char art_mic[] =
	"................" ".....kkkkk......" "....kgwgwgk....." "....kwgwgwk....." "....kgwgwgk....." "....kwgwgwk....." "....kkkkkkk....." "....kyyoook....."
	".....kyook......" ".....kyook......" ".....kyook......" ".....kyook......" ".....kyook......" "......kkk.kkk..." ".......kkk......" "................";
static const char art_nomic[] =
	"................" ".....kkkkk......" "....kgwgwgk....." "....kwgwgwk....." "....kgwgwgk....." "....kwgwgwk....." "....kkkkkkk....." "....kyyoook....."
	".....kyook.r..r." ".....kyook..rr.." ".....kyook..rr.." ".....kyook.r..r." ".....kyook......" "......kkk.kkk..." ".......kkk......" "................";
static const char art_sun[] =
	".......k........" ".......k........" "..k....k....k..." "...k.......k...." ".....kkkkk......" "....kyyyyyk....." "....kywyyyk....." "kkk.kyyyyyk.kkk."
	"....kyyyyyk....." "....kyyyyyk....." ".....kkkkk......" "...k.......k...." "..k....k....k..." ".......k........" ".......k........" "................";
static struct uiwin *w;
static struct { enum osd what; int pct; bool off; } now;

static void draw(struct uiwin *u, cairo_t *c) {
	static const char *const art[][2] = { { art_spk, art_mute }, { art_mic, art_nomic }, { art_sun, art_sun } };
	d_rect(c, COL(FACE), 0, 0, u->w, u->h);
	d_box(c, COL(FRAME), 0, 0, u->w, u->h);
	d_relief(c, COL(LIGHT), COL(SHADOW), 1, 1, u->w - 2, u->h - 2);
	cairo_save(c);
	cairo_translate(c, 12, 13);
	cairo_scale(c, 2, 2);
	px16(c, 0, 0, art[now.what][now.off]);
	cairo_restore(c);
	const char *t = now.what == OSD_BRIGHT ? _("Brightness", "Brilho") : now.what == OSD_MIC ? (now.off ? _("Microphone off", "Microfone desligado") : _("Microphone", "Microfone")) : now.off ? _("Volume (mute)", "Volume (mudo)") : "Volume";
	d_rgb(c, COL(BTNTEXT));
	d_text(c, t, FT_BOLD, 56, 8, OW - 68, 18, AL_LEFT);
	d_rect(c, COL(WINDOW), 56, 29, OW - 70, 18);
	d_progress(c, 56, 29, OW - 70, 18, now.pct / 100., now.off ? COL(SHADOW) : COL(HILITE), FT_BOLD);
}
static void hide(void *d) { if (w) ui_close(w); w = NULL; }
static void closed(struct uiwin *u) { hide(NULL); }
static const struct uiops ops = { .draw = draw, .close = closed };
void osd_show(enum osd what, int pct, bool off) {
	now = (typeof(now)){ what, pct < 0 ? 0 : pct, off };
	if (!w && (w = ui_layer(&ops, NULL, "w31-osd", OW, OH, LY_BOTTOM | LY_OVER, 0, 0, zi(90), 0))) ui_through(w);
	if (w) ui_dirty(w);
	ui_timer(SHOW, hide, NULL);
}

// ---- brilho: um comando por vez; o que chegar enquanto isso se soma

static FILE *cmd;
static int todo;
static void run(void);
static void got(int fd, void *f) { // "intel_backlight,backlight,500,50%,1000"
	char l[256], *p = NULL;
	int v, max;
	if (fgets(l, sizeof l, f) && (p = strchr(l, ',')) && (p = strchr(p + 1, ',')) && sscanf(p + 1, "%d,%*d%%,%d", &v, &max) == 2 && v >= 0 && max > 0 && !todo)
		osd_show(OSD_BRIGHT, (int)((v * 100L + max / 2) / max), false);
	ui_fd(fd, NULL, NULL);
	fclose(f);
	cmd = NULL;
	if (todo) run();
}
static void run(void) { // de 5 em 5%, sem passar de 1%: em muitas telas o zero e' preto
	char *c = fmt("export LC_ALL=C; i=$(brightnessctl -m -c backlight 2>/dev/null) || exit; IFS=,; set -- $i; s=$(($5 / 20)); [ $s -gt 0 ] || s=1; lo=$((($5 + 99) / 100)); "
		"n=$(($3 + s * %d)); [ $n -ge $lo ] || n=$lo; [ $n -le $5 ] || n=$5; exec brightnessctl -m -c backlight set $n 2>/dev/null", todo);
	todo = 0;
	cmd = popen(c, "re");
	free(c);
	if (cmd) ui_fd(fileno(cmd), got, cmd);
}
void bright_step(int dir) { todo += dir; if (!cmd && todo) run(); }
