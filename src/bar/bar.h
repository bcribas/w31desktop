// Barra de atalhos no estilo do Office Manager: atalhos, desktop, avisos, bandeja, volume, rede e relogio.
#pragma once
#include <systemd/sd-bus.h>
#include "ui.h"

extern struct uiwin *bar;
extern sd_bus *bus;
void bar_layout(void); // o conteudo mudou de largura
double bar_q(void);    // quanto a barra cresceu com o tamanho dos botoes: 1, 1.5...
const char *px16(cairo_t *c, double x, double y, const char *art); // desenha arte de 16x16 (paleta de letras)

// tray.c: icones da bandeja (StatusNotifierItem)
void tray_init(void);
int tray_count(void);
void tray_draw(cairo_t *c, int i, double x, double y);
void tray_click(int i, int button, double x); // x: onde abrir o menu
void tray_scroll(int i, int dir);
const char *tray_title(int i);
void tray_reload(void); // carrega os icones de novo, no tamanho de agora
cairo_surface_t *pixmap_surface(const uint8_t *data, int w, int h, int stride, int channels, bool alpha, bool argb_be, int size);

// notify.c: org.freedesktop.Notifications
void notify_init(void);
void files_init(void); // files.c
void notify_conf(void); // rele bar.ini
int notify_unread(void);
bool notify_quiet(void);
void notify_history(double x); // menu com as ultimas
void notify_own(const char *tag, const char *title, const char *body, const char *icon, int urgency); // aviso da propria barra; o de mesma marca e' trocado. urgency 2: fica ate fechar
void notify_gone(const char *tag); // nao vale mais
void notify_app(const char *app); // a pessoa foi ate a janela deste programa: os avisos dele ja cumpriram o papel
void notify_away(int ms);         // ms >= 0: ninguem mexe em nada ha tanto tempo; -1: voltou
// idle.c: quem pede para a tela nao apagar, e quando a pessoa se afastou
void idle_init(void);
void idle_systemd(bool on);       // ha uma trava "idle" no logind
void idle_locked(bool on);        // com a tela trancada ninguem assiste a nada: ela pode apagar
void idle_away(int ms);
// osd.c: a barrinha de volume e de brilho
enum osd { OSD_VOLUME, OSD_MIC, OSD_BRIGHT };
void osd_show(enum osd what, int pct, bool off);
void bright_step(int dir);
// night.c: luz noturna
void night_init(void);
void night_load(void);
// battery.c
void battery_init(sd_bus *system); // system pode ser NULL
void battery_tick(void *d);        // rele agora
void battery_conf(bool percent);
bool battery_here(void);
int battery_width(void);
void battery_draw(cairo_t *c, double x, double y, double h);
char *battery_tip(void);
void battery_menu(double x);
// power.c: botao de ligar, desligar e as travas do logind
struct inhibit { const char *what; int fd; bool on, asking; }; // comeca com fd -1
void inhibit_set(sd_bus *system, struct inhibit *i, bool on);
void power_init(sd_bus *system);
void power_load(void);
void power_key(bool locked);
void power_ask(void);              // a janela
char *windows_open_list(void);     // bar.c: titulos do que ainda esta aberto, um por linha; NULL se nada
void windows_close_all(void);
// lid.c: tampa do laptop
void lid_init(sd_bus *system);
void lid_load(void);
void lid_outputs(void); // apareceu ou sumiu um monitor
// Clicar num aviso traz a janela do programa: procura por id do .desktop ou nome.
void focus_app(const char *desktop_id, const char *name);
bool front_app(const char *desktop_id, const char *name); // e' o programa da janela ativa?
