// Window manager estilo Windows 3.1 sobre o river (protocolo river-window-management-v1).
#pragma once
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "scale.h"
#include "river-window-management-v1-client-protocol.h"
#include "river-xkb-bindings-v1-client-protocol.h"
#include "river-layer-shell-v1-client-protocol.h"
#include "ext-foreign-toplevel-list-v1-client-protocol.h"
#include "ext-image-capture-source-v1-client-protocol.h"
#include "ext-image-copy-capture-v1-client-protocol.h"
#include "cursor-shape-v1-client-protocol.h"

#define MAXDESK 32
#define STICKY (-1)

struct rect { int x, y, w, h; };

// Tudo que recebe ponteiro nas nossas superficies aponta para um hit.
enum hit_kind { H_BG, H_ICON, H_PART, H_KBD, H_OSD, H_SWITCH, H_TASKS, H_OVERVIEW, H_MENU }; // ordem = empilhamento
struct hit { enum hit_kind kind; void *data; int part; };

// Superficie do proprio WM (desktop, icones, menus...).
struct surf {
	struct hit hit; // primeiro campo: user data do wl_surface
	struct wl_surface *s;
	struct river_shell_surface_v1 *sh;
	struct river_node_v1 *node;
	int x, y, w, h;
	bool moved;
	struct scaler sc;
	draw_fn fn; void *fd; // o ultimo desenho: repetido quando a escala do monitor muda
	struct wl_list link; // wm.surfs
};

struct output {
	struct river_output_v1 *obj;
	struct river_layer_shell_output_v1 *ls;
	struct rect r, area; // area: sem as zonas exclusivas de layer-shell
	bool removed, has_area, bgdirty;
	bool lost; // o canario morreu: o monitor ja se foi, e o river ainda nao disse
	struct surf *bg;
	struct wl_surface *canary_s;
	struct zwlr_layer_surface_v1 *canary; // com a tela apagada: morre com o monitor, e assim sabemos
	uint32_t wl; // nome do wl_output
	struct wl_list link;
};

enum { P_TOP, P_LEFT, P_RIGHT, P_BOTTOM, P_N };
struct part { struct hit hit; struct scaler sc; struct wl_surface *s; struct river_decoration_v1 *deco; int w, h; bool mapped; };

struct win {
	struct river_window_v1 *obj;
	struct river_node_v1 *node;
	char *title, *app, *ident;
	struct win *parent;
	int desk;             // 0..n-1 ou STICKY
	int x, y, w, h;       // conteudo, sem a moldura
	int minw, minh, maxw, maxh;
	bool fresh, placed, closed, hidden;
	uint32_t cascaded; // quando foi posta em cascata (0: nao foi)
	int cx, cy;        // e onde
	bool min, max, full;
	bool bar;             // a barra de atalhos: sem moldura, sempre a vista, nunca recebe o foco
	int tile;             // 0; -1 esquerda, 1 direita, 2 cima, 3 baixo, 4..7 cantos
	bool swept;           // minimizada por show-desktop
	uint32_t refit;       // ate quando uma mudanca de tamanho do programa e' por causa do zoom: manter o centro
	struct { struct rect r, saved; bool max; int tile; } undo; // antes do ultimo arranjo; r.w 0: nada
	struct { bool on, icon, act; struct rect from, now; uint32_t t0, born; } an; // anim.c: a caminho do lugar novo; icon: vira icone, ou volta dele; act: com cara de ativa
	int vw, vh, clw, clh; // o conteudo a vista agora: w e h, menos no meio de uma animacao; e o recorte que o river ja conhece
	bool clipped;         // inteira recortada, moldura e tudo: nao invade o monitor vizinho
	int z;                // posicao na pilha restaurada do estado salvo (0 = nenhuma)
	struct rect saved;    // antes de maximizar/encostar
	// pendencias para a proxima sequencia manage
	bool do_propose, do_max, do_full, do_close;
	int pw, ph;
	struct river_output_v1 *full_on;
	// moldura
	struct part part[P_N];
	struct { int w, h, flags, pressed; char *title; } drawn;
	int pressed; // botao da moldura pressionado (enum zone)
	// icone de minimizado
	struct surf *icon;
	int ix, iy;
	bool iplaced;
	// captura para o overview
	struct ext_image_capture_source_v1 *csrc;
	struct ext_image_copy_capture_session_v1 *cses;
	struct ext_image_copy_capture_frame_v1 *cfr;
	struct buf *cbuf;
	int cw, ch;
	uint32_t cfmt, cnext; // proximo instante para capturar (0 = nada agendado)
	cairo_surface_t *thumb;
	struct wl_list link; // wm.wins, do fundo para o topo
};

enum op_type { OP_NONE, OP_MOVE, OP_RESIZE, OP_ICON };

struct wm {
	struct wl_display *dpy;
	struct wl_compositor *comp;
	struct river_window_manager_v1 *mgr;
	struct river_xkb_bindings_v1 *xkb;
	struct river_layer_shell_v1 *ls;
	struct river_seat_v1 *seat;
	struct ext_foreign_toplevel_list_v1 *ftl;
	struct ext_image_copy_capture_manager_v1 *ccm;
	struct ext_foreign_toplevel_image_capture_source_manager_v1 *csm;
	struct wp_cursor_shape_manager_v1 *shapes;

	struct wl_list outputs, wins, surfs;
	int cur, ndesk, last;   // desktop atual, quantidade, anterior
	struct win *focus;      // janela ativa
	struct surf *grab;      // superficie nossa com o teclado (menu, lista, overview)
	bool layer_grab;        // um cliente layer-shell esta com o teclado
	bool refocus, restack, changed;
	bool outs_changed; // monitor novo, removido ou com outra resolucao
	bool outs_new;     // um monitor novo ja publicado: por nele o arranjo guardado
	bool bar_keys; // a barra abriu um menu e pediu o teclado
	bool locked; // tela bloqueada: atalhos desligados, menos os de volume
	bool dark;   // a tela foi apagada porque nao ha ninguem: um monitor que chega agora espera para acender
	bool in_manage, dirty_sent;
	bool ready;   // ja houve uma sequencia manage: conhecemos todas as janelas
	bool reload;  // relê a configuracao na proxima volta do laco
	bool inhibit; // atalhos suspensos enquanto o Painel de Controle captura uma combinacao
	int ptr_x, ptr_y;
	int hz;       // milesimos de Hz do monitor mais rapido

	struct {
		enum op_type type;
		struct win *w;
		int edges, sx, sy, sw, sh, dx, dy;
		bool started, release;
		struct output *on; // so para comparar: o monitor em que o arrasto esta
		int in;            // lados da tela que a janela ainda nao atravessou: so esses resistem
		int side;          // onde ela encaixa se for solta agora (como em tile), com a borda ja desenhada la; 0: em lugar nenhum
		struct rect back;  // para onde o Restaurar a leva depois de encaixada
	} op;
	struct { enum op_type type; struct win *w; struct rect orig; } kbop;
	struct surf *kbd; // superficie invisivel para operacoes por teclado
};
extern struct wm wm;

struct conf {
	uint32_t desktop;     // cor de fundo
	char *wallpaper;      // png opcional
	enum { WP_TILE, WP_CENTER, WP_FILL, WP_FIT, WP_STRETCH } wallpaper_mode;
	unsigned char pattern[8];
	bool has_pattern;
	double zoom;          // 0: ainda nao escolhido
	char *terminal;
	int anim;             // quanto dura uma animacao, em ms; 0: nenhuma
	bool gestures;        // tres dedos no touchpad
	int fps;              // quadros por segundo das miniaturas do overview
};
extern struct conf conf;

// devices.c
struct river_input_manager_v1;
struct river_libinput_config_v1;
void devices_conf(const char *key, const char *value);
void devices_env(void);
void devices_reset(void);
void devices_apply(void);         // reaplica a todos os aparelhos ligados
const char *devices_cursor(bool size);
bool devices_pad_off(void); // desligado no Painel
struct river_input_device_v1;
bool device_virtual(struct river_input_device_v1 *i);
void devices_input(struct river_input_manager_v1 *m);
void devices_libinput(struct river_libinput_config_v1 *c);

// keymap.c
struct river_xkb_config_v1;
void keymap_init(struct river_xkb_config_v1 *c);
bool keymap_conf(const char *key, const char *value);
void keymap_reset(void);
void keymap_apply(void);
void keymap_layout(const char *arg);
void keymap_dump(FILE *f);

// main.c
void wallpaper_forget(void);
void bg_paint(cairo_t *c, double w, double h); // a mesa em miniatura: c ja na escala e w, h no tamanho de verdade
void dirty(void);
struct surf *surf_new(enum hit_kind k, void *data, int x, int y, int w, int h);
void surf_free(struct surf **s);
void screen_dark(bool on);              // apagada por inatividade (w31-idle), ou acordando
void surf_move(struct surf *s, int x, int y);
void surf_deaf(struct surf *s); // os cliques passam direto por ela
void surf_paint(struct surf *s, draw_fn fn, void *data);
struct output *output_at(int x, int y);
void output_snap(struct output *o, int *x, int *y); // encosta num pixel de verdade, se o monitor tem escala
struct output *output_cur(void); // onde esta o ponteiro
struct rect outputs_bbox(void);
void desk_go(int d);
int desk_insert(int p);                      // abre um desktop vazio na posicao p; devolve onde ficou, ou -1. Vai-se ou manda-se algo para ele em seguida: vazio, some
bool desk_only(int d, struct win *w);       // neste desktop so ha esta janela e os dialogos dela (NULL: nada)
void desk_send(struct win *w, int d);
void wm_restart(void);

// window.c
struct win *win_new(struct river_window_v1 *obj);
void win_destroy(struct win *w);
void win_manage(struct win *w);
void win_render(struct win *w);
bool win_visible(struct win *w);
int win_flags(struct win *w);
bool win_can_max(struct win *w);
struct win *win_top(void);
void win_raise(struct win *w);
void win_lower(struct win *w);
void win_focus(struct win *w);   // traz para frente, troca de desktop e restaura se preciso
void win_minimize(struct win *w);
void win_restore(struct win *w);
void win_maximize(struct win *w, bool on);
void win_fullscreen(struct win *w, bool on, struct river_output_v1 *o);
void win_snap(struct win *w, int dx, int dy); // atalho com setas
void win_tile(struct win *w, int side);
void win_tile_on(struct win *w, struct output *o, int side); // o: NULL, no monitor em que ela esta
struct rect tile_rect(const struct output *o, int side);     // a metade ou o canto, moldura inclusa
struct rect win_frame(struct win *w);                        // a janela com a moldura
void win_resize(struct win *w, int cw, int ch);
void win_clamp(struct win *w);
void win_close(struct win *w);
void bar_save(struct win *w);
void outputs_changed(void); // traz de volta o que ficou fora da tela
const char *win_name(struct win *w);
void icons_arrange(int desk);
void icon_paint(struct win *w);
struct rect icon_rect(struct win *w);
enum arrange { AR_TILE, AR_CASCADE, AR_COLUMNS, AR_ROWS, AR_MAIN, AR_UNDO };
void windows_arrange(enum arrange how); // as janelas abertas do desktop atual, no monitor do ponteiro
double zoom_limit(void);     // o maior tamanho que cabe nos monitores de agora
void zoom_save(double z);    // muda e guarda em wm.ini
void zoom_apply(double z); // muda o tamanho da interface com tudo aberto
void win_monitor(struct win *w, const char *dir); // left, right, up, down
void frame_size(struct win *w, int *b, int *t);

// input.c
void input_init(struct wl_seat *s);
void input_seat(struct river_seat_v1 *s);
void input_manage(void);
void input_render(void);
void focus_manage(void);
void op_begin(enum op_type t, struct win *w, int edges);
void kbop_begin(enum op_type t, struct win *w);
bool action_run(const char *name, const char *arg);
void conf_load(void);
void conf_reload(void);
void switch_watch(uint32_t mods); // so dentro de manage
int input_timeout(void);
void input_tick(void);
void input_forget(struct win *w);
void input_forget_surf(struct surf *s);

// popups.c
void menu_window(struct win *w);
void menu_root(int x, int y);
void menu_add_root(const char *label, const char *cmd);
void menu_clear_root(void);
bool menu_is_open(struct win *w);
void menu_close(void);
void menu_motion(struct surf *s, double x, double y);
void menu_click(struct surf *s, double x, double y, bool down);
void menu_key(uint32_t sym);
void switch_step(int dir, bool all, uint32_t mods);
bool switch_active(void);
void switch_end(bool commit);
void switch_mods(uint32_t mods);
void switch_manage(void);
void tasks_toggle(void);
void tasks_close(void);
void tasks_refresh(void);
void tasks_click(double x, double y, bool down, bool dbl);
void tasks_wheel(int dir);
void tasks_key(uint32_t sym);
void switch_next(void);
void confirm_exit(void);
void osd_desk(void);
void outline(struct rect r);                 // a borda que mostra onde algo vai parar; r.w 0: nenhuma
void flash(struct rect r);                   // o clarao de uma foto de tela
int popups_timeout(void);
void popups_tick(void);
void popups_forget(struct win *w);

// overview.c
void overview_init(void);
void overview_toggle(void);
bool overview_active(void);
void overview_close(void);
void overview_dirty(void);
void overview_dens(void);
void overview_bg(void); // o fundo da mesa mudou
void overview_motion(double x, double y);
void overview_button(double x, double y, bool down);
void overview_key(uint32_t sym);
int overview_timeout(void);
void overview_tick(void);
void overview_forget(struct win *w);

// anim.c
int anim_ms(void);               // duracao de uma animacao; 0: desligadas
double anim_ease(double t);
int anim_step(void);             // ms entre quadros
void anim_desk(int from, int to);
void anim_desk_gone(int d);
void anim_desk_new(int d);
void anim_hand(double v);        // os dedos arrastam: -1 desktop anterior, 1 proximo
void anim_hand_end(bool go);
bool anim_shift(int desk, struct output *o, int *dx);
bool anim_sliding(void);
void anim_win(struct win *w);
void anim_icon(struct win *w);
bool anim_place(struct win *w, int dx, struct output *o);
void anim_begin(void);
void anim_stop(void);
int anim_timeout(void);
void anim_tick(void);

// gest.c
void gest_init(void);
void gest_conf(void);             // depois de reler o wm.ini
int gest_poll(struct pollfd *p);  // ate 2
int gest_timeout(void);
void gest_handle(struct pollfd *p, int n);

// ipc.c
void ipc_init(void);
void ipc_listen(void);
int ipc_poll(struct pollfd *p, int max);
void ipc_handle(struct pollfd *p, int n);
void ipc_changed(void);
bool ipc_say(const char *line); // false: ninguem que cuide das teclas ouviu
void state_save(void);
bool state_restore(struct win *w);
