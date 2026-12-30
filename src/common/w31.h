// Base compartilhada: desenho no estilo Windows 3.1, icones, configuracao.
#pragma once
#include <cairo.h>
#include <pango/pangocairo.h>
#include <stdbool.h>
#include <stdint.h>
#include <wayland-client.h>

// ---- util.c
extern bool lang_pt;
#define _(en, pt) (lang_pt ? (pt) : (en))
void util_init(void);
void setstr(char **dst, const char *src);
char *fmt(const char *f, ...) __attribute__((format(printf, 1, 2)));
uint32_t now_ms(void);
void spawn(const char *cmd);         // sh -c, solto (outra sessao, sem deixar zumbi), com o ponteiro escolhido no Painel de Controle
// Le um .ini chamando cb(secao, chave, valor). Devolve false se o arquivo nao existir.
bool ini_read(const char *path, void (*cb)(const char *sec, const char *key, const char *val));
char *config_path(const char *name); // ~/.config/w31/<name>
// Muda uma chave de ~/.config/w31/<file> sem mexer no resto (comentarios, ordem). val NULL remove. sec "" e o comeco do arquivo.
bool ini_set(const char *file, const char *sec, const char *key, const char *val);
char *ini_get(const char *file, const char *sec, const char *key); // NULL se nao houver; free depois
char *read_line(const char *path); // primeira linha de um arquivo, sem o \n; NULL se nao abrir
char *data_path(const char *name);   // ~/.local/share/w31/<name>
enum { ZOOM_N = 8 };
extern const double zoom_steps[ZOOM_N];
double zoom_max(int w, int h);
double zoom_for(int px, int mm);     // tamanho da interface para um monitor com px pixels logicos em mm de largura
void snd_play(const char *event);    // start, exit, notify, asterisk... (w31-sound; o Painel de Controle escolhe os sons)

// ---- battery.c
enum { BT_IDLE, BT_DISCHARGING, BT_CHARGING };
struct battery { int pct, st, mins, health; bool ac; }; // mins e health: -1 se nao da para saber
bool battery_read(struct battery *b);            // false: computador sem bateria
char *battery_text(const struct battery *b);     // "87%, descarregando, 3 h 20 min"

// ---- cores fixas
enum {
	C_BLACK = 0x000000, C_WHITE = 0xFFFFFF, C_GRAY = 0xC0C0C0, C_DARK = 0x808080,
	C_NAVY = 0x000080, C_TEAL = 0x008080,
};
// ---- esquema de cores (~/.config/w31/colors.ini), com os elementos do dialogo Color do 3.1
enum scol {
	S_DESKTOP, S_WORKSPACE, S_WINDOW, S_WINDOWTEXT, S_MENU, S_MENUTEXT, S_TITLE, S_TITLETEXT, S_ITITLE, S_ITITLETEXT, S_BORDER, S_IBORDER,
	S_FRAME, S_SCROLL, S_FACE, S_SHADOW, S_LIGHT, S_BTNTEXT, S_GRAYTEXT, S_HILITE, S_HILITETEXT, S_COUNT
};
extern uint32_t g_col[S_COUNT];
extern const uint32_t g_col_default[S_COUNT];
extern const char *const scol_key[S_COUNT];
void colors_load(void);
#define COL(n) g_col[S_##n]

// ---- draw.c: memoria compartilhada
struct buf { struct wl_buffer *wl; void *data; size_t size; cairo_surface_t *cs; int w, h; bool busy; };
extern struct wl_shm *g_shm;
extern double g_zoom;           // tamanho de tudo: 1 = pixels originais; 1.25, 1.5, 2...
extern double g_dens;           // pixels de verdade por pixel logico (a escala do monitor em que estamos)
extern bool g_smooth;           // fontes com as bordas suavizadas
int zi(double v);               // "pixels 3.1" -> pixels logicos inteiros
int zp(double v);               // "pixels 3.1" -> pixels de verdade (tamanho para carregar icones)
double zs(double v);            // v arredondado para cair num pixel logico inteiro
double zoom_parse(const char *v);
extern const char *g_font;
extern int g_dbl;               // ms entre os dois toques de um duplo clique
struct buf *buf_new(int w, int h, uint32_t fmt, bool oneshot); // oneshot: libera sozinho apos o uso
void buf_free(struct buf *b);
typedef void (*draw_fn)(cairo_t *c, double w, double h, void *data); // coordenadas em "pixels 3.1"
void surface_draw(struct wl_surface *s, int w, int h, double k, draw_fn fn, void *data); // attach + damage (sem commit); k: pixels de verdade por pixel logico

// ---- draw.c: primitivas
enum { AL_LEFT, AL_CENTER, AL_RIGHT };
enum { FT_BOLD = 1, FT_SMALL = 2, FT_MNEM = 4, FT_WRAP2 = 8, FT_WRAP = 16 }; // WRAP2: ate duas linhas; WRAP: quantas precisar
void d_rgb(cairo_t *c, uint32_t v);
void d_rect(cairo_t *c, uint32_t v, double x, double y, double w, double h);
void d_box(cairo_t *c, uint32_t v, double x, double y, double w, double h); // contorno de 1px
void d_hline(cairo_t *c, uint32_t v, double x, double y, double w); // linhas de 1, sempre da mesma grossura
void d_vline(cairo_t *c, uint32_t v, double x, double y, double h);
void d_relief(cairo_t *c, uint32_t hi, uint32_t lo, double x, double y, double w, double h); // luz em cima e a esquerda, sombra embaixo e a direita
void d_arrow(cairo_t *c, uint32_t v, double cx, double cy, int n, char dir); // triangulo de n linhas; dir: u d l r
void d_art(cairo_t *c, double x, double y, int w, int h, uint32_t (*at)(const void *d, int x, int y), const void *data); // desenho ponto a ponto, 0xAARRGGBB
void d_text(cairo_t *c, const char *s, int style, double x, double y, double w, double h, int align);
void d_text_size(const char *s, int style, int wrap_w, int *w, int *h);
void d_icon(cairo_t *c, cairo_surface_t *icon, double x, double y, double size);
void d_button(cairo_t *c, double x, double y, double w, double h, const char *label, bool pressed, bool dflt, bool focus);
void d_scrollbar(cairo_t *c, double x, double y, double h, int pos, int page, int total);
void d_hscrollbar(cairo_t *c, double x, double y, double w, int pos, int page, int total);
void d_progress(cairo_t *c, double x, double y, double w, double h, double fr, uint32_t fill, int style); // fr de 0 a 1, com a porcentagem escrita no meio
void d_check(cairo_t *c, double x, double y, bool on);      // caixinha de 13x13
void d_dots(cairo_t *c, double x, double y, double w, double h); // retangulo pontilhado de foco
char mnemonic(const char *label); // letra depois de '&', minuscula e sem acento, ou 0

// ---- draw.c: moldura
enum { FR_B = 5, FR_T = 19, FR_S = 18 }; // borda, titulo, lado dos botoes
enum { FR_ACTIVE = 1, FR_MAXIMIZED = 2, FR_DIALOG = 4, FR_HASMIN = 8, FR_HASMAX = 16, FR_FIXED = 32 };
enum zone { Z_NONE, Z_TITLE, Z_MENU, Z_MIN, Z_MAX, Z_EDGE = 16 }; // Z_EDGE|bits: 1 cima 2 baixo 4 esq 8 dir
void d_frame(cairo_t *c, double W, double H, const char *title, int flags, int pressed);
int frame_zone(double W, double H, double x, double y, int flags);

// ---- icons.c
struct app { char *id, *name, *icon, *exec, *more, *path, *categories, *tryexec, *generic, *keywords; bool terminal, nodisplay; }; // more: abre mais uma janela, se for outro comando
struct app *app_load(const char *id);            // le de novo do disco (sem cache); app_free depois
void app_free(struct app *a);
int apps_scan(struct app ***out);                 // todos os visiveis no menu, em ordem alfabetica
int apps_dirs(char ***out);                       // onde eles moram: as pastas "applications" (existam ou nao) e as de dentro delas
int app_match(const struct app *a, const char *what); // 4: e' este mesmo; 3: comeca assim; 2: esta no nome; 1: nas palavras-chave ou no comando; 0: nao
void app_run(const char *exec, const char *dir, bool terminal);
char *term_wrap(const char *term, const char *cmd); // o comando que abre cmd no terminal escolhido no Painel (NULL: o que houver)
extern bool g_vga;                                // icones reduzidos as 16 cores do VGA
const struct app *app_find(const char *app_id);  // procura o .desktop do app_id
cairo_surface_t *icon_load(const char *name, int px); // nome do tema, caminho ou "/pasta/ARQUIVO.EXE,3"; NULL se nao achar
cairo_surface_t *icon_own(const char *id, int px);    // um dos nossos (data/icons/w31), ou o que o usuario pos no lugar
char *icon_mapped(const char *name);                  // o que o usuario pos no lugar, em icons.ini; NULL se nada
void icons_reload(void);                              // icons.ini mudou: esquece o que estava em cache
cairo_surface_t *icon_generic(int px);
cairo_surface_t *icon_for_app(const char *app_id);    // com cache e icone generico
