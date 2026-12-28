// Gerenciador de Arquivos: janelas com arvore e lista, como o do 3.11, sobre o GIO (discos, lixeira, rede).
#pragma once
#include <gio/gio.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "filedlg.h"
#include "mdi.h"

enum view { V_NAME, V_DETAIL, V_ICON };
enum sortby { SB_NAME, SB_TYPE, SB_SIZE, SB_DATE };
enum panes { P_BOTH, P_TREE, P_DIR };
enum { T_DIR = 1, T_PROG = 2, T_DOC = 4, T_OTHER = 8, T_ALL = 15 }; // View > By File Type

struct ent { // um arquivo na lista
	GFile *f;
	char *name, *key, *type; // nome para mostrar, chave de ordenacao, tipo MIME
	char *where;             // busca, recentes: a pasta; lixeira: de onde veio
	goffset size;
	gint64 mtime;
	guint32 mode;
	bool dir, link, hidden, exec, sel, up, mount; // up: a linha [..]
	cairo_surface_t *img;    // icone ou miniatura da visao Icones
	bool img_tried;
};
struct node { // uma pasta na arvore
	GFile *f;
	char *name, *key;
	struct node *up, **kid;
	int n;
	bool open, loaded, loading, hidden, link, more, last; // more: tem subpastas; last: ultima visivel entre as irmas
	int depth, deep;         // deep: abrir tambem as de baixo quando chegarem
};
struct fwin {
	union { struct mdi_win m; struct { MDI_FIELDS }; };
	int id;
	GFile *root, *dir;       // o "drive" e a pasta atual
	char *rootname, *pat;    // filtro: "*.txt;*.c"
	int types;
	struct node *tree, **row; int nrow; // row: a arvore achatada, na ordem da tela
	struct ent **e; int n;
	enum view view; enum sortby sort; bool desc; enum panes panes;
	double split;
	int ttop, top;           // rolagem (linhas; na visao Nome, colunas; em Icones, pixels)
	int cur, anchor;         // cursor na lista
	int focus;               // 0 arvore, 1 lista
	GCancellable *can;
	GFileMonitor *mon;
	guint again;             // recarga marcada
	gint64 took;             // quanto demorou a ultima leitura (us)
	bool loading, search, trash;
	char *err, *want;        // want: nome (URI) a selecionar quando a leitura terminar
	GPtrArray *hist; int at; // visitadas
	guint64 dfree, dtotal;
	GThread *finder;
	int colw;                // largura da coluna de nomes; 0: medir de novo
};

// model.c: leitura das pastas, arvore, unidades
enum { D_HOME, D_ROOT, D_MOUNT, D_VOLUME, D_FAV, D_RECENT, D_NET, D_TRASH };
struct drive { int kind; char *name; const char *icon; GFile *root; GMount *mount; GVolume *vol; };
extern struct drive *drv; extern int ndrv;
void drives_init(void);
struct drive *drive_of(struct fwin *w);                // a unidade marcada na barra
bool fav_has(GFile *f);
void fav_toggle(GFile *f);
void list_load(struct fwin *w);
void list_sort(struct fwin *w);
void list_clear(struct fwin *w);
void list_add(struct fwin *w, struct ent *e);
struct ent *ent_new(GFile *f, GFileInfo *in);
#define ENT_ATTR "standard::name,standard::display-name,standard::type,standard::size,standard::is-hidden,standard::is-backup,standard::is-symlink,standard::fast-content-type,standard::target-uri,time::modified,unix::mode,access::can-execute,trash::orig-path,trash::deletion-date"
void ent_free(struct ent *e);
void tree_to(struct fwin *w);                          // abre o caminho ate a pasta atual
void tree_flat(struct fwin *w);
void tree_open(struct fwin *w, struct node *n, int deep);
void tree_load(struct fwin *w, struct node *n);        // (re)le as subpastas
struct node *tree_find(struct fwin *w, GFile *f);
void tree_free(struct node *n);
bool in_dir(GFile *f, GFile *dir);                     // f e' dir ou esta dentro
extern bool show_more;

// view.c: geometria e desenho
enum { ROW = 18, HEAD = 18, BAR = 28, STAT = 24, CELLW = 96, CELLH = 100, THUMB = 64 };
struct geo { double x, y, w, h, dh; double tx, ty, tw, th; double lx, ly, lw, lh; bool tree, list; }; // dh: barra de unidades
struct geo geo_of(struct fwin *w);
struct lay { int rows, cols, page, total; bool sb; double w, h; }; // lista: linhas e colunas; page/total da barra de rolagem
struct lay lay_of(struct fwin *w);
bool item_rect(struct fwin *w, int i, double *x, double *y, double *iw, double *ih); // false: fora da vista
int item_at(struct fwin *w, double x, double y);
int row_at(struct fwin *w, double x, double y);
int drive_at(struct fwin *w, double x, double y);
int head_at(struct fwin *w, double x, double y);       // coluna do cabecalho, como enum sortby
int tool_at(double x, double y);                       // id da acao, 0 nada, -1 caixa do caminho
const char *tool_tip(int id);
void view_clamp(struct fwin *w);
void view_show(struct fwin *w, int i);                 // rola ate aparecer
void view_tree_show(struct fwin *w);
void view_draw(struct mdi_win *g, cairo_t *c, double x, double y, double w, double h, bool active);
void view_icon(struct mdi_win *g, cairo_t *c, double x, double y);
void tools_draw(cairo_t *c);
void status_draw(cairo_t *c);
cairo_surface_t *ic(const char *name, int px);         // icone do programa, com cache
extern int tool_down, hover;
extern struct dropat { struct fwin *w; int kind, i; } drop; // destino iluminado: 1 unidade, 2 arvore, 3 lista, 4 a pasta toda
extern struct band { bool on; double x, y, x1, y1; } band;
extern GHashTable *cutset;
extern bool show_tools, show_status, show_drives;

// acoes (menus, barra de ferramentas)
enum act { A_OPEN = 1, A_OPENWITH, A_OPENNEW, A_MOVE, A_COPY, A_LINK, A_DELETE, A_WIPE, A_RESTORE, A_RENAME, A_PROPS, A_COMPRESS, A_EXTRACT, A_TERM, A_NEWDIR, A_NEWFILE,
	A_SEARCH, A_SELECT, A_RUN, A_EXIT, A_UNDO, A_CUT, A_CLIP, A_PASTE, A_ALLSEL, A_INVERT, A_COPYPATH, A_CONNECT, A_EJECT, A_EMPTY, A_FAV, A_DISKS, A_GOTO,
	A_XONE, A_XBRANCH, A_XALL, A_COLLAPSE, A_MOREMARK, A_BOTH, A_TREE, A_DIR, A_SPLIT, A_VNAME, A_VDETAIL, A_VICON, A_BYNAME, A_BYTYPE, A_BYSIZE, A_BYDATE, A_DESC, A_FILTER, A_HIDDEN,
	A_CONFIRM, A_TOOLS, A_STATUS, A_DRIVES, A_SAVE, A_NEWWIN, A_CASCADE, A_TILEH, A_TILEV, A_ARRANGE, A_REFRESH, A_KEYS, A_ABOUT, A_UP, A_BACK, A_FWD, A_NEXT,
	A_WRESTORE, A_WMIN, A_WMAX, A_WCLOSE, A_DRIVE = 1000, A_WIN = 2000 };
void act(int id);

extern struct uiwin *win;
extern struct mdi md;
#define fw(i) ((struct fwin *)md.v[i])
struct fwin *fm_id(int id);                            // NULL se ja fechou
struct fwin *fm_top(void);                             // a janela ativa ou NULL
struct fwin *fm_open(GFile *dir, const char *select);  // janela nova
void fm_goto(struct fwin *w, GFile *dir, const char *select); // muda de pasta (com historico)
void fm_reload(struct fwin *w);
void fm_changed(GFile *dir);                           // algo mudou numa pasta: atualiza quem a mostra
void fm_error(const char *title, const char *text);
GList *fm_selected(struct fwin *w);                    // GFile*, com referencia; solte com g_list_free_full(l, g_object_unref)
struct ent *fm_one(struct fwin *w);                    // o arquivo sob o cursor se for o unico escolhido
int fm_nsel(struct fwin *w);
void fm_mount(struct fwin *w, GVolume *v, GFile *remote); // monta (perguntando a senha) e abre na janela (NULL: nova)
void fm_title(struct fwin *w);
char *size_str(guint64 n);
char *path_str(GFile *f);                              // caminho, com ~, ou a URI legivel; free depois
extern bool show_hidden, conf_trash, conf_delete, conf_mouse, conf_replace;
bool mime_is(const char *type, const char *parent);

// ops.c: copiar, mover, apagar... numa thread, com progresso, conflitos e desfazer
enum opkind { OP_COPY, OP_MOVE, OP_LINK, OP_TRASH, OP_DELETE, OP_RESTORE };
void op_run(enum opkind k, GList *src, GFile *dst);    // src: GFile* (a lista passa a ser da operacao); dst: a pasta
void op_named(enum opkind k, GFile *src, GFile *dst);  // copia, move ou renomeia para este nome exato
void op_batch(GList *src, GList *dst);                 // renomear varios
bool op_busy(void);
void undo_created(GFile *f);                           // pasta ou arquivo novo
const char *undo_label(void);                          // NULL: nada a desfazer
void undo_run(void);
GFile *free_name(GFile *dir, const char *name, bool copy); // primeiro nome livre

// thumbs.c
cairo_surface_t *thumb_get(struct ent *e, int px, bool *pending); // NULL se nao houver
void thumb_forget(void);                               // mudou de pasta: esquece a fila
int thumb_make(const char *in, const char *out, int px); // "w31-fileman --thumb": num processo a parte

// dialogs.c
void rename_open(struct fwin *w);
void new_open(GFile *dir, bool folder);
void to_open(struct fwin *w, enum opkind k);           // "Copiar para", "Mover para", "Atalho para"
void props_open(struct fwin *w);
void openwith_open(GList *files, const char *type);
void search_open(struct fwin *w);
void filter_open(struct fwin *w);
void select_open(struct fwin *w);
void goto_open(struct fwin *w);
void connect_open(void);
void compress_open(struct fwin *w);
void extract(GFile *archive, GFile *dir);
void confirm_open(void);
void launch(GList *files);                             // abre com o programa padrao
bool is_archive(const char *type);
GMountOperation *mount_op(void);                       // pergunta usuario, senha e chaves
