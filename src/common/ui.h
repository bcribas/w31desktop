// Mini toolkit no estilo 3.1 para os aplicativos (Program Manager, barra, dialogos).
#pragma once
#include <xkbcommon/xkbcommon-keysyms.h>
#include "scale.h"

enum { UM_SHIFT = 1, UM_CTRL = 2, UM_ALT = 4, UM_SUPER = 8 };
struct uiwin;
struct uiops { // coordenadas sempre em pixels 3.1 (ja divididas pelo zoom)
	void (*draw)(struct uiwin *w, cairo_t *c);
	void (*button)(struct uiwin *w, double x, double y, int button, bool down, bool dbl); // 1 esq, 2 meio, 3 dir
	void (*motion)(struct uiwin *w, double x, double y); // x < 0: o ponteiro saiu
	void (*wheel)(struct uiwin *w, double x, double y, int dir);
	void (*key)(struct uiwin *w, uint32_t sym, uint32_t mods, const char *utf8);
	void (*close)(struct uiwin *w);
	void (*resized)(struct uiwin *w);
	// arrastar e soltar arquivos (text/uri-list). actions: o que a origem permite; devolve a escolhida (0 recusa). x < 0: saiu
	uint32_t (*drag_over)(struct uiwin *w, double x, double y, uint32_t actions);
	void (*dropped)(struct uiwin *w, double x, double y, uint32_t action, const char *uris);
};
enum { DA_COPY = 1, DA_MOVE = 2, DA_ASK = 4 }; // como em wl_data_device_manager
struct uiwin {
	const struct uiops *op;
	void *data;
	double w, h;
	bool active;
	// interno
	struct wl_surface *s;
	struct xdg_surface *xs;
	struct xdg_toplevel *top;
	struct xdg_popup *pop;
	struct zwlr_layer_surface_v1 *layer;
	struct wl_callback *frame;
	struct scaler sc;
	int pw, ph, lw, lh; // em pixels logicos; o tamanho pedido, em pixels 3.1 (janelas de tamanho fixo)
	bool mapped, dirty, dead, fixed;
	struct wl_list link;
};

void ui_app_id(const char *id); // para as proximas janelas
bool ui_init(const char *app_id); // conecta, le zoom e fonte de wm.ini
struct wl_display *ui_display(void);
void ui_run(void);                // ate ui_quit ou a ultima janela fechar
void ui_misfit(const char *f, ...) __attribute__((format(printf, 1, 2))); // para os testes: anota em $W31_FITS um texto que nao cabe ou uma letra repetida
bool ui_fitting(void);
void ui_quit(void);
struct uiwin *ui_open(const struct uiops *op, void *data, const char *title, int w, int h, struct uiwin *parent, bool fixed);
enum { LY_TOP = 1, LY_BOTTOM = 2, LY_LEFT = 4, LY_RIGHT = 8, LY_OVER = 16 }; // LY_OVER: por cima ate de uma janela em tela cheia
// Superficie layer-shell (avisos). anchor: a que bordas se prende (LY_*); margens em pixels reais.
struct uiwin *ui_layer(const struct uiops *op, void *data, const char *ns, int w, int h, uint32_t anchor, int mt, int mr, int mb, int ml);
void ui_on_output(void (*cb)(void));                       // chegou um monitor: as que ui_layer recusou (NULL: nao ha nenhum) ja podem ser criadas
void ui_layer_margin(struct uiwin *w, int mt, int mr, int mb, int ml);
void ui_through(struct uiwin *w);                         // o mouse passa direto, como se nao estivesse ali
void ui_title(struct uiwin *w, const char *title);
void ui_minimize(struct uiwin *w);
void ui_move(struct uiwin *w);                            // entrega o arrasto ao window manager
void ui_resize(struct uiwin *w, int nw, int nh);          // janela de tamanho fixo ou layer que muda de tamanho
struct uiwin *ui_popup(struct uiwin *parent, const struct uiops *op, void *data, double x, double y, int w, int h, bool above, bool grab); // grab: fecha ao clicar fora (op->close); NULL se o clique acabou de fechar este mesmo
void ui_hook(void (*cb)(void));                           // chamado a cada volta do laco, antes de dormir
void ui_close(struct uiwin *w);
void ui_dirty(struct uiwin *w);
void ui_cursor(uint32_t shape);   // wp_cursor_shape_device_v1_shape
void ui_fd(int fd, void (*cb)(int fd, void *d), void *d); // cb NULL remove
void ui_timer(int ms, void (*cb)(void *d), void *d);      // unico por cb; ms < 0 cancela
void ui_paste(void (*cb)(const char *text, void *d), void *d);
struct clip { const char *mime, *data; };
void ui_copy(const struct clip *c, int n);                // poe na area de transferencia (copia os dados)
bool ui_clip_has(const char *mime);
void ui_paste_as(const char *mime, void (*cb)(const char *text, void *d), void *d);
// Comeca a arrastar; so dentro de button/motion com um botao apertado. done(acao) no fim: 0 se foi cancelado.
bool ui_drag(struct uiwin *from, const struct clip *c, int n, uint32_t actions, draw_fn icon, int iw, int ih, void (*done)(uint32_t action, void *d), void *d);
void ui_on_config(void (*cb)(const char *file));          // um arquivo de ~/.config/w31 mudou (cores, fonte e tamanho ja relidos). "icons.ini": carregue os icones de novo
void ui_key_hook(bool (*cb)(uint32_t sym, uint32_t mods, bool down)); // ve toda tecla antes (sym sem Shift); true: consumida
extern int ui_line;                                       // quantas linhas a roda do mouse anda
extern int ui_mods;

// ---- menus
enum { MF_OFF = 1, MF_CHECK = 2 };
enum { MENU_LEFT = -2, MENU_RIGHT = -3, MENU_NONE = -1 }; // devolvidos no lugar do id
struct mitem { const char *label, *accel; int id, flags; }; // label NULL: separador
typedef void (*menu_cb)(int id, void *d);
void ui_menu(struct uiwin *parent, double x, double y, const struct mitem *it, int n, menu_cb cb, void *d);
void ui_menu_close(void);
bool ui_shut(struct uiwin *parent, double x, double y); // este mesmo clique acabou de fechar o popup que estava aberto ali: nao abrir de novo
void ui_reopen(void);       // ... a nao ser que se queira
bool ui_menu_open(void);
void ui_on_focus(void (*cb)(struct uiwin *u)); // o teclado chegou a uma janela nossa

// ---- dialogos
enum ctype { CT_LABEL, CT_EDIT, CT_BUTTON, CT_CHECK, CT_RADIO, CT_LIST, CT_ICON,
	CT_GROUP,    // moldura com titulo
	CT_COMBO,    // items/sel, abre para baixo
	CT_SCROLL,   // barra horizontal: val entre min e max
	CT_PROGRESS, // val entre 0 e max
	CT_CUSTOM,   // draw e mouse proprios
	CT_TEXT };   // texto que quebra linha
struct dlg;
struct ctl {
	enum ctype t;
	int id, x, y, w, h;
	char *text;               // rotulo ou conteudo do campo
	int cur, mark, off;       // cursor, ancora da selecao e rolagem do campo
	bool on;                  // marcado
	bool dis, hide, secret;   // cinza; invisivel; senha
	char **items; int n, sel, top; // lista; \t separa colunas
	int tabs[6];              // inicio da 2a coluna em diante
	int val, min, max;
	cairo_surface_t *icon;
	void (*draw)(struct dlg *d, struct ctl *k, cairo_t *c);
	void (*mouse)(struct dlg *d, struct ctl *k, double x, double y, int ev); // 1 apertou, 0 arrasta, -1 soltou; relativo ao controle
	bool dbl;                 // o aperto que esta chegando em mouse() e' o segundo de um duplo clique
	void (*wheel)(struct dlg *d, struct ctl *k, int dir);
	bool (*key)(struct dlg *d, struct ctl *k, uint32_t sym); // true: usou a tecla
	void *data;
};
enum { ID_CANCEL = 0, ID_OK = 1, ID_DBL = 0x1000 }; // duplo clique na lista: id | ID_DBL
typedef void (*dlg_cb)(struct dlg *d, int id);     // botoes, mudancas em campos e listas; feche com dlg_close
struct dlg { struct uiwin *w; struct ctl c[80]; int n, focus, press; dlg_cb cb; void *data; struct dlg *parent, *child; char title[100]; };
// Um dialogo aberto a partir de outro prende o de baixo ate fechar. CT_RADIO: os adicionados em seguida formam um grupo.
struct dlg *dlg_open(struct uiwin *parent, const char *title, int w, int h, dlg_cb cb, void *data);
struct ctl *dlg_add(struct dlg *d, enum ctype t, int id, int x, int y, int w, int h, const char *text);
struct ctl *dlg_get(struct dlg *d, int id);
void dlg_items(struct dlg *d, int id, char **items, int n); // copia
void dlg_settext(struct dlg *d, int id, const char *text);
void dlg_focus(struct dlg *d, int id);           // o teclado passa a este controle
void dlg_show(struct dlg *d, int id, bool show);
void dlg_enable(struct dlg *d, int id, bool on);
void dlg_select(struct dlg *d, int id, int sel);  // sem avisar o cb
void dlg_okcancel(struct dlg *d, int x, int y);   // OK e Cancelar, um sob o outro
void dlg_close(struct dlg *d);
struct dlg *ui_message(struct uiwin *parent, const char *title, const char *text);
struct dlg *ui_alert(struct uiwin *parent, const char *title, const char *text); // o mesmo, com o som de erro
void ui_ask(struct uiwin *parent, const char *title, const char *text, void (*yes)(void *data), void *data); // OK chama yes

// ---- iconpick.c: "Mudar Icone". cur: o atual, ou NULL. O cb recebe um nome para icon_load; nao e' chamado se cancelar.
void icon_pick(struct uiwin *parent, const char *cur, void (*cb)(const char *name, void *d), void *d);

// ---- cmd.c: comandos externos sem travar a janela
typedef void (*cmd_fn)(struct dlg *d, int status, char *out, char *err, void *data); // status 0: deu certo; -1: nem rodou
// input: escrito na entrada do comando (senhas), ou NULL. d: se fechar antes, cb nao e chamado. argv termina em NULL.
void cmd_run(struct dlg *d, const char *const argv[], const char *input, cmd_fn cb, void *data);
void cmd_forget(struct dlg *d);
char *cmd_out(const char *cmd);                   // espera terminar; saida de sh -c (nunca NULL). So para comandos locais e rapidos
int cmd_lines(char *text, char **v, int max);     // corta text em linhas
bool cmd_has(const char *prog);
