// saver.c: o protetor de tela dentro do dialogo Area de Trabalho
#pragma once
#include "ui.h"
void saver_ui(struct dlg *d, int y);           // poe os controles
bool saver_cb(int id);
bool saver_draw(cairo_t *c, int w, int h);     // a miniatura, se for a vez dela
void saver_preview(bool on);
void saver_save(void);
void saver_closed(void);
