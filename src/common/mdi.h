// Barra de menus e janelas internas (MDI), usadas pelo Program Manager e pelo File Manager.
#pragma once
#include "ui.h"

// ---- barra de menus: MB_H de altura, no topo da janela
enum { MB_H = 20 };
struct mbar {
	struct uiwin *w;
	uint32_t slid;                               // quando o menu trocou so por passar o ponteiro
	int n;                                       // quantos titulos
	const char *(*label)(int i);
	int (*fill)(int i, struct mitem *it);        // monta o menu i (ate 64 itens); devolve quantos
	void (*pick)(int id);
	double x0;                                   // espaco reservado a esquerda (caixa de controle da janela interna maximizada)
	int open;                                    // titulo aberto ou -1
	char *tmp[96];                               // rotulos montados na hora; liberados depois de copiados
	int ntmp;
};
const char *mbar_tmp(struct mbar *m, char *s);   // guarda s (de fmt) para liberar depois
void mbar_open(struct mbar *m, int i);
void mbar_draw(struct mbar *m, cairo_t *c);
bool mbar_button(struct mbar *m, double x, double y); // clique numa das palavras
void mbar_motion(struct mbar *m, double x, double y); // com um menu aberto, passear abre o vizinho
bool mbar_key(struct mbar *m, uint32_t sym, uint32_t mods); // Alt+letra, F10

// ---- janelas internas
enum { MDI_NORMAL, MDI_MIN, MDI_MAX };
enum { MDI_IW = 80, MDI_IH = 62 };               // celula do icone de uma janela minimizada
#define MDI_FIELDS \
	char *name; \
	double x, y, w, h;   /* moldura, relativa a area MDI */ \
	int st;              /* MDI_NORMAL... */ \
	double ix, iy;       /* icone, quando minimizada */
struct mdi_win { MDI_FIELDS };                   // embutir como: union { struct mdi_win m; struct { MDI_FIELDS }; };
struct mdi {
	struct uiwin *win;
	double top, bottom;                          // espaco acima (menus, barras) e abaixo (barra de status) da area MDI
	double minw, minh;
	struct mdi_win **v;                          // em ordem de empilhamento; a ultima e a ativa
	int n;
	void (*draw)(struct mdi_win *g, cairo_t *c, double x, double y, double w, double h, bool active); // conteudo
	void (*icon)(struct mdi_win *g, cairo_t *c, double x, double y); // 32x32
	void (*menu)(struct mdi_win *g, double x, double y);             // menu de controle
	void (*sized)(struct mdi_win *g);            // mudou de tamanho
	void (*changed)(void);                       // algo para gravar e redesenhar
	bool sort_icons;                             // icones em ordem alfabetica (senao, na ordem da pilha)
	struct { int kind, edges, zone; struct mdi_win *g; double x, y, ox, oy, ow, oh; } drag; // 1 mover, 2 dimensionar, 4 botao
};
void mdi_add(struct mdi *m, struct mdi_win *g);
void mdi_remove(struct mdi *m, struct mdi_win *g);
struct mdi_win *mdi_active(struct mdi *m);       // NULL se so ha minimizadas
struct mdi_win *mdi_top(struct mdi *m);
bool mdi_maximized(struct mdi *m);
double mdi_height(struct mdi *m);
void mdi_area(struct mdi *m, struct mdi_win *g, double *x, double *y, double *w, double *h); // conteudo, em coordenadas da janela
void mdi_raise(struct mdi *m, struct mdi_win *g);
void mdi_clamp(struct mdi *m, struct mdi_win *g);
void mdi_arrange_icons(struct mdi *m);
void mdi_cascade(struct mdi *m);
void mdi_tile(struct mdi *m, bool horizontal);
void mdi_state(struct mdi *m, struct mdi_win *g, int st);
void mdi_activate(struct mdi *m, struct mdi_win *g);
void mdi_next(struct mdi *m, int dir);
struct mdi_win *mdi_at(struct mdi *m, double x, double y, int *zone); // de cima para baixo; zone como em frame_zone
void mdi_draw(struct mdi *m, cairo_t *c);        // fundo, icones, molduras e conteudos
void mdi_draw_box(struct mdi *m, cairo_t *c);    // com janela maximizada: caixa de controle e botao de restaurar na barra de menus
// true: era da moldura e ja foi tratado. Clicar no conteudo so traz a janela para a frente (devolve false).
bool mdi_button(struct mdi *m, double x, double y, int b, bool down, bool dbl);
bool mdi_motion(struct mdi *m, double x, double y);
void mdi_resized(struct mdi *m);
