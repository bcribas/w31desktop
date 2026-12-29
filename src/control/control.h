// Painel de Controle: cada assunto e' um dialogo num arquivo proprio.
#pragma once
#include <gio/gio.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ui.h"
#include "keys.h"
#include "filedlg.h"

struct applet { const char *id, *en, *pt, *hint_en, *hint_pt; void (*open)(struct uiwin *parent); };
extern const struct applet applets[];
extern const int napplets;

void color_open(struct uiwin *p);
void fonts_open(struct uiwin *p);
void desktop_open(struct uiwin *p);
void mouse_open(struct uiwin *p);
void pointer_open(struct uiwin *p);
void keyboard_open(struct uiwin *p);
void shortcuts_open(struct uiwin *p);
void printers_open(struct uiwin *p);
void network_open(struct uiwin *p);
void bluetooth_open(struct uiwin *p);
void sound_open(struct uiwin *p);
void display_open(struct uiwin *p);
void power_open(struct uiwin *p);
void datetime_open(struct uiwin *p);
void intl_open(struct uiwin *p);
void defapps_open(struct uiwin *p);
void notify_open(struct uiwin *p);
void system_open(struct uiwin *p);
void gnome_open(struct uiwin *p);
void icons_open(struct uiwin *p);
void sounds_open(struct uiwin *p);

// import.c: originais do Windows 3.1, da copia do usuario
int win31_import(const char *from);                     // "w31-control --import pasta-ou-arquivo": imprime icones, arquivos e sons
void win31_open(struct uiwin *p, void (*done)(void *), void *d);
int win31_use_icons(void);
int win31_use_sounds(void);
void win31_drop_icons(void);

int displays_lid(const char *what);                     // display.c: a tampa abriu (open) ou fechou (lock, off)
int displays_restore(void);                             // display.c: reaplica displays.ini
int displays_boot(void);                                // display.c: o mesmo, insistindo se o monitor ainda nao responde
int convert_image(const char *from, const char *to);    // desktop.c

// main.c: comuns aos dialogos
char *wm_ask(const char *cmd);               // a resposta; free depois
void wm_do(const char *cmd);                 // manda ao window manager ("reload")
bool set_wm(const char *sec, const char *key, const char *val); // wm.ini
bool set_wmi(const char *sec, const char *key, int val);
int get_int(const char *file, const char *sec, const char *key, int dflt);
char *get_str(const char *file, const char *sec, const char *key, const char *dflt); // free depois
char *shq(const char *s);                    // entre aspas para sh; free depois
void need(struct uiwin *p, const char *what_en, const char *what_pt); // falta um programa
void failed(struct uiwin *p, const char *title, const char *err);     // mostra o erro de um comando
bool pick_color(struct uiwin *parent, uint32_t start, void (*cb)(uint32_t c, void *d), void *d); // color.c
