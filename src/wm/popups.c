// Menus, alternador (Alt+Tab), lista de tarefas, confirmacao de saida e aviso de troca de desktop.
#include <ctype.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include "wm.h"

static struct surf *popup_new(enum hit_kind k, void *data, int w, int h, int x, int y) { // x,y < 0: centralizado
	struct output *o = output_cur();
	if (!o) return NULL;
	w = zi(w); h = zi(h);
	if (x < 0) { x = o->r.x + (o->r.w - w) / 2; y = o->r.y + (o->r.h - h) / 2; }
	if (x + w > o->r.x + o->r.w) x = o->r.x + o->r.w - w;
	if (y + h > o->r.y + o->r.h) y = o->r.y + o->r.h - h;
	if (x < o->r.x) x = o->r.x;
	if (y < o->r.y) y = o->r.y;
	return surf_new(k, data, x, y, w, h);
}
static void take_keyboard(struct surf *s) { wm.grab = s; wm.refocus = true; dirty(); }

// ---- menus

enum { MI_H = 19, MI_SEP = 7 };
struct item { char *label, *accel, *act, *arg; bool off, check, sub; };
struct menu { struct surf *s; struct item *it; int n, sel, w, h; };
static struct menu menus[2];
static int nmenus;
static struct win *menu_win; // NULL: menu do fundo
static struct item *root;
static int nroot;

static void item_add(struct menu *m, const char *label, const char *accel, const char *act, const char *arg, bool off, bool check) {
	m->it = realloc(m->it, (m->n + 1) * sizeof *m->it);
	struct item *i = &m->it[m->n++];
	*i = (struct item){ .off = off, .check = check };
	setstr(&i->label, label); setstr(&i->accel, accel); setstr(&i->act, act); setstr(&i->arg, arg);
}
static int item_h(struct item *i) { return i->label ? MI_H : MI_SEP; }

static void draw_menu(cairo_t *c, double w, double h, void *data) {
	struct menu *m = data;
	d_rect(c, COL(MENU), 0, 0, w, h);
	d_box(c, COL(FRAME), 0, 0, w, h);
	int y = 1;
	for (int i = 0; i < m->n; y += item_h(&m->it[i++])) {
		struct item *it = &m->it[i];
		if (!it->label) { d_hline(c, COL(FRAME), 1, y + MI_SEP / 2, w - 2); continue; }
		bool sel = i == m->sel;
		if (sel) d_rect(c, COL(HILITE), 1, y, w - 2, MI_H);
		uint32_t fg = it->off ? (sel ? COL(FACE) : COL(GRAYTEXT)) : sel ? COL(HILITETEXT) : COL(MENUTEXT);
		d_rgb(c, fg);
		d_text(c, it->label, FT_BOLD | FT_MNEM, 19, y, w - 24, MI_H, AL_LEFT);
		if (it->accel) d_text(c, it->accel, FT_BOLD, 19, y, w - 19 - 18, MI_H, AL_RIGHT);
		if (it->check) for (int k = 0; k < 7; k++) d_rect(c, fg, 6 + k, y + 9 + (k < 3 ? k : 4 - k), 1, 2);
		if (it->sub) d_arrow(c, fg, w - 10, y + 8.5, 4, 'r');
	}
}
static void menu_paint(struct menu *m) { surf_paint(m->s, draw_menu, m); }

static void menu_pop(void) {
	struct menu *m = &menus[--nmenus];
	for (int i = 0; i < m->n; i++) { free(m->it[i].label); free(m->it[i].accel); free(m->it[i].act); free(m->it[i].arg); }
	free(m->it);
	surf_free(&m->s);
	*m = (struct menu){ 0 };
}
void menu_close(void) {
	if (!nmenus) return;
	struct win *w = menu_win;
	menu_win = NULL;
	while (nmenus) menu_pop();
	if (w && w->icon) icon_paint(w);
}
bool menu_is_open(struct win *w) { return nmenus && menu_win == w; }

static void menu_show(int x, int y, bool above) {
	struct menu *m = &menus[nmenus];
	int tw, aw = 0, lw = 0, h = 2;
	for (int i = 0; i < m->n; i++) {
		h += item_h(&m->it[i]);
		if (!m->it[i].label) continue;
		d_text_size(m->it[i].label, FT_BOLD | FT_MNEM, 0, &tw, NULL);
		if (tw > lw) lw = tw;
		if (!m->it[i].accel) continue;
		d_text_size(m->it[i].accel, FT_BOLD, 0, &tw, NULL);
		if (tw > aw) aw = tw;
	}
	m->w = 19 + lw + (aw ? aw + 20 : 0) + 20;
	m->h = h;
	m->sel = -1;
	m->s = popup_new(H_MENU, m, m->w, m->h, x < 0 ? 0 : x, above ? y - zi(h) : y);
	if (!m->s) return;
	nmenus++;
	menu_paint(m);
	if (nmenus == 1) take_keyboard(m->s);
}

static void menu_sub(void) { // "Mandar para o desktop"
	struct menu *p = &menus[0], *m = &menus[1];
	if (nmenus != 1 || p->sel < 0) return;
	int y = 0;
	for (int i = 0; i < p->sel; i++) y += item_h(&p->it[i]);
	for (int d = 0; d < wm.ndesk; d++) {
		char *n = d < 9 ? fmt("Desktop &%d", d + 1) : fmt("Desktop %d", d + 1), *a = fmt("%d", d);
		bool here = menu_win && menu_win->desk == d;
		item_add(m, n, d == wm.ndesk - 1 ? _("new", "novo") : NULL, "@send", a, here, here);
		free(n); free(a);
	}
	item_add(m, NULL, NULL, NULL, NULL, true, false);
	item_add(m, _("&New, Right After This One", "&Novo, Logo Depois Deste"), "Super+Shift+N", "@insert", NULL, menu_win && menu_win->desk >= 0 && desk_only(menu_win->desk, menu_win), false);
	menu_show(p->s->x + zi(p->w - 3), p->s->y + zi(y), false);
	if (nmenus == 2) { m->sel = 0; menu_paint(m); }
}

static void menu_run(struct menu *m, int i) {
	if (i < 0 || i >= m->n || !m->it[i].label || m->it[i].off) return;
	if (m->it[i].sub) { menu_sub(); return; }
	struct win *w = menu_win;
	char *act = strdup(m->it[i].act), *arg = m->it[i].arg ? strdup(m->it[i].arg) : NULL;
	menu_close();
	if (*act != '@') spawn(act);
	else if (!w) action_run(act + 1, arg);
	else if (!strcmp(act, "@restore")) win_restore(w);
	else if (!strcmp(act, "@move")) kbop_begin(OP_MOVE, w);
	else if (!strcmp(act, "@size")) kbop_begin(OP_RESIZE, w);
	else if (!strcmp(act, "@minimize")) win_minimize(w);
	else if (!strcmp(act, "@maximize")) { if (w->min) win_focus(w); win_maximize(w, true); }
	else if (!strcmp(act, "@close")) win_close(w);
	else if (!strcmp(act, "@sticky")) desk_send(w, w->desk == STICKY ? wm.cur : STICKY);
	else if (!strcmp(act, "@send")) desk_send(w, atoi(arg));
	else if (!strcmp(act, "@insert")) { int p = desk_insert((w->desk < 0 ? wm.cur : w->desk) + 1); if (p >= 0) desk_send(w, p); }
	else if (!strcmp(act, "@tasks")) tasks_toggle();
	free(act); free(arg);
}

void menu_window(struct win *w) {
	menu_close();
	if (w->closed || w->bar) return;
	menu_win = w;
	struct menu *m = &menus[0];
	bool fl = !w->min && !w->max && !w->full, can = win_can_max(w);
	item_add(m, _("&Restore", "&Restaurar"), "Alt+F5", "@restore", NULL, fl && !w->tile, false);
	item_add(m, _("&Move", "&Mover"), "Alt+F7", "@move", NULL, !fl, false);
	item_add(m, _("&Size", "&Tamanho"), "Alt+F8", "@size", NULL, !fl || (win_flags(w) & FR_FIXED), false);
	item_add(m, _("Mi&nimize", "Mi&nimizar"), "Alt+F9", "@minimize", NULL, w->min || w->parent, false);
	item_add(m, _("Ma&ximize", "Ma&ximizar"), "Alt+F10", "@maximize", NULL, w->max || !can, false);
	item_add(m, NULL, NULL, NULL, NULL, true, false);
	item_add(m, _("&Close", "&Fechar"), "Alt+F4", "@close", NULL, false, false);
	item_add(m, NULL, NULL, NULL, NULL, true, false);
	item_add(m, _("Send to &Desktop", "Mandar para o &Desktop"), NULL, "@", NULL, w->desk == STICKY, false);
	m->it[m->n - 1].sub = true;
	item_add(m, _("&All Desktops", "T&odos os Desktops"), NULL, "@sticky", NULL, false, w->desk == STICKY);
	item_add(m, NULL, NULL, NULL, NULL, true, false);
	item_add(m, _("S&witch To...", "&Alternar para..."), "Ctrl+Esc", "@tasks", NULL, false, false);
	if (w->min) menu_show(w->ix, w->iy, true);
	else menu_show(w->full ? w->x : w->x - (w->max ? 0 : 1), w->y - zi(1), false);
	if (!nmenus) menu_win = NULL;
	if (w->icon) icon_paint(w);
}

void menu_add_root(const char *label, const char *cmd) {
	struct menu m = { .it = root, .n = nroot };
	bool sep = !strncmp(label, "-", 1);
	const char *sp = *cmd == '@' ? strchr(cmd, ' ') : NULL;
	char *act = sp ? strndup(cmd, sp - cmd) : strdup(cmd);
	item_add(&m, sep ? NULL : label, NULL, act, sp ? sp + 1 : NULL, false, false);
	free(act);
	root = m.it;
	nroot = m.n;
}
void menu_clear_root(void) {
	for (int i = 0; i < nroot; i++) { free(root[i].label); free(root[i].accel); free(root[i].act); free(root[i].arg); }
	free(root);
	root = NULL;
	nroot = 0;
}
void menu_root(int x, int y) {
	menu_close();
	struct menu *m = &menus[0];
	for (int i = 0; i < nroot; i++) item_add(m, root[i].label, NULL, root[i].act, root[i].arg, false, false);
	if (nroot) item_add(m, NULL, NULL, NULL, NULL, true, false);
	item_add(m, _("&Program Manager", "Gerenciador de &Programas"), "Super+P", "@progman", NULL, false, false);
	item_add(m, _("&Run...", "E&xecutar..."), "Super+Space", "w31-progman --run", NULL, false, false);
	item_add(m, _("&File Manager", "Gerenciador de &Arquivos"), "Super+E", "w31-fileman", NULL, false, false);
	item_add(m, _("&Control Panel", "Painel de &Controle"), "Super+I", "w31-control", NULL, false, false);
	item_add(m, _("&Desktops", "&Desktops"), "Super", "@overview", NULL, false, false);
	item_add(m, _("Task &List...", "&Lista de Tarefas..."), "Ctrl+Esc", "@tasks", NULL, false, false);
	item_add(m, _("&Tile Windows", "Janelas &Lado a Lado"), "Super+T", "@arrange", "tile", false, false);
	item_add(m, _("Ca&scade Windows", "Janelas em Ca&scata"), "Super+C", "@arrange", "cascade", false, false);
	item_add(m, _("&Arrange Icons", "&Organizar Ícones"), NULL, "@arrange-icons", NULL, false, false);
	item_add(m, NULL, NULL, NULL, NULL, true, false);
	item_add(m, _("E&xit Session...", "Encerrar a &Sessão..."), NULL, "@quit", NULL, false, false);
	menu_show(x, y, false);
}

static struct menu *menu_at(void) { return nmenus ? &menus[nmenus - 1] : NULL; }
static int item_at(struct menu *m, double x, double y) {
	double yy = 1;
	if (x < 0 || x >= m->w) return -1;
	for (int i = 0; i < m->n; yy += item_h(&m->it[i++])) if (y >= yy && y < yy + item_h(&m->it[i])) return m->it[i].label ? i : -1;
	return -1;
}
void menu_motion(struct surf *s, double x, double y) {
	struct menu *m = s->hit.data;
	int i = item_at(m, x, y);
	if (i == m->sel || (i < 0 && m == &menus[0] && nmenus == 2)) return;
	if (m == &menus[0] && nmenus == 2) menu_pop();
	m->sel = i;
	menu_paint(m);
}
void menu_click(struct surf *s, double x, double y, bool down) {
	struct menu *m = s->hit.data;
	menu_motion(s, x, y);
	if (!down) menu_run(m, item_at(m, x, y));
}
void menu_key(uint32_t sym) {
	struct menu *m = menu_at();
	if (!m) return;
	int d = sym == XKB_KEY_Down ? 1 : sym == XKB_KEY_Up ? -1 : 0;
	if (d) {
		int i = m->sel < 0 ? (d > 0 ? -1 : m->n) : m->sel;
		do i = (i + d + m->n) % m->n; while (!m->it[i].label);
		m->sel = i;
		menu_paint(m);
	} else if (sym == XKB_KEY_Escape || sym == XKB_KEY_Left) {
		if (nmenus == 2) menu_pop();
		else if (sym == XKB_KEY_Escape) menu_close();
	} else if (sym == XKB_KEY_Return || sym == XKB_KEY_KP_Enter) menu_run(m, m->sel);
	else if (sym == XKB_KEY_Right) { if (m->sel >= 0 && m->it[m->sel].sub) menu_run(m, m->sel); }
	else if (sym < 128) for (int i = 0; i < m->n; i++) if (mnemonic(m->it[i].label) == tolower(sym)) {
		m->sel = i;
		if (!m->it[i].off) menu_paint(m);
		menu_run(m, i);
		break;
	}
}

// ---- alternador: caixa central com icone e nome, como no Alt+Tab do 3.1

static struct { bool on, all; struct win *v[256]; int n, i; uint32_t mods, watching; struct surf *s; } sw;
enum { SW_W = 380, SW_H = 58 };

static void draw_switch(cairo_t *c, double w, double h, void *data) {
	struct win *v = sw.v[sw.i];
	d_rect(c, COL(FACE), 0, 0, w, h);
	d_box(c, COL(FRAME), 0, 0, w, h);
	d_relief(c, COL(LIGHT), COL(SHADOW), 1, 1, w - 2, h - 2);
	d_icon(c, icon_for_app(v->app), 13, 13, 32);
	d_rgb(c, COL(BTNTEXT));
	d_text(c, win_name(v), FT_BOLD, 58, sw.all ? 8 : 0, w - 70, sw.all ? 24 : h, AL_LEFT);
	if (sw.all) {
		char *t = v->desk == STICKY ? strdup(_("All desktops", "Todos os desktops")) : fmt("Desktop %d", v->desk + 1);
		d_text(c, t, 0, 58, 30, w - 70, 18, AL_LEFT);
		free(t);
	}
}

static struct win *root_of(struct win *w) { for (int i = 0; w && w->parent && i < 8; i++) w = w->parent; return w; }
static struct win *top_child(struct win *r) { // dialogo mais acima da janela, ou ela mesma
	struct win *w;
	wl_list_for_each_reverse(w, &wm.wins, link) if (root_of(w) == r) return w;
	return r;
}
static void switch_build(bool all) { // so as abertas: as minimizadas voltam pelo icone, pela Lista de Tarefas ou pelo Program Manager
	struct win *w;
	sw.n = 0;
	wl_list_for_each_reverse(w, &wm.wins, link)
		if (sw.n < 256 && !w->parent && !w->closed && !w->bar && !w->min && (all || w->desk == wm.cur || w->desk == STICKY)) sw.v[sw.n++] = w;
}
static void switch_mark(void) { // em volta da janela que vai receber o foco, mesmo atras das outras
	struct win *v = sw.v[sw.i];
	struct output *o = output_at(v->x + v->w / 2, v->y + v->h / 2);
	bool here = v->w && (v->desk == wm.cur || v->desk == STICKY);
	outline(!here ? (struct rect){ 0 } : v->full && o ? o->r : win_frame(v));
}
void switch_step(int dir, bool all, uint32_t mods) {
	if (!sw.on) {
		if (overview_active()) overview_close();
		menu_close();
		tasks_close();
		switch_build(all);
		if (!sw.n) return;
		struct win *f = root_of(wm.focus);
		sw.i = -1;
		for (int i = 0; i < sw.n; i++) if (sw.v[i] == f) sw.i = i;
		if (sw.i < 0 && dir < 0) sw.i = 0;
		sw.on = true;
		sw.all = all;
		sw.mods = mods & (8 | 64);
	}
	sw.i = (sw.i + dir + sw.n) % sw.n;
	if (!sw.mods) { switch_end(true); return; } // chamado sem teclado: troca direto
	if (!sw.s) sw.s = popup_new(H_SWITCH, NULL, SW_W, SW_H, -1, -1);
	if (sw.s) surf_paint(sw.s, draw_switch, NULL);
	switch_mark();
	dirty();
}
bool switch_active(void) { return sw.on; }
void switch_end(bool commit) {
	if (!sw.on) return;
	struct win *w = sw.v[sw.i];
	sw.on = false;
	surf_free(&sw.s);
	outline((struct rect){ 0 });
	if (commit) win_focus(top_child(w));
	dirty();
}
void switch_mods(uint32_t now) { if (sw.on && !(now & sw.mods)) switch_end(true); }
void switch_manage(void) {
	uint32_t want = sw.on ? sw.mods : 0;
	if (want != sw.watching) switch_watch(want);
	sw.watching = want;
}
void switch_next(void) { // Alt+Esc do 3.1: manda a atual para tras e ativa a proxima
	switch_build(false);
	if (sw.n < 2) return;
	struct win *f = root_of(wm.focus), *next = sw.v[0] == f ? sw.v[1] : sw.v[0];
	if (f) win_lower(f);
	win_focus(top_child(next));
}

// ---- dialogos: lista de tarefas e confirmacao de saida

enum { TL_W = 392, TL_ROWS = 12, TL_RH = 16, TL_H = 5 + 19 + 14 + TL_ROWS * 16 + 2 + 12 + 26 + 8 + 26 + 12 + 5, BT_W = 116, BT_H = 26 };
enum { EX_W = 336, EX_H = 132 };
static struct { struct surf *s; bool exit; struct win *v[256]; int n, sel, top, focus, press; } tl;
static const int tl_ly = 5 + 19 + 14;

static int nbuttons(void) { return tl.exit ? 2 : 6; }
static const char *button_label(int i) {
	if (tl.exit) return i ? _("Cancel", "Cancelar") : "OK";
	switch (i) {
	case 0: return _("&Switch To", "&Alternar");
	case 1: return _("&End Task", "&Finalizar");
	case 2: return _("Cancel", "Cancelar");
	case 3: return _("&Cascade", "&Cascata");
	case 4: return _("&Tile", "&Lado a Lado");
	default: return _("Arrange &Icons", "Organizar &Ícones");
	}
}
static struct rect button_rect(int i) {
	if (tl.exit) return (struct rect){ EX_W / 2 + (i ? 10 : -10 - 84), EX_H - 5 - 14 - BT_H, 84, BT_H };
	return (struct rect){ 14 + 5 + i % 3 * (BT_W + 3), tl_ly + TL_ROWS * TL_RH + 2 + 12 + i / 3 * (BT_H + 8), BT_W, BT_H };
}

static void draw_tasks(cairo_t *c, double W, double H, void *data) {
	d_frame(c, W, H, tl.exit ? _("Exit Session", "Encerrar a Sessão") : _("Task List", "Lista de Tarefas"), FR_ACTIVE | FR_DIALOG, 0);
	d_rect(c, COL(WINDOW), 5, 24, W - 10, H - 29);
	if (tl.exit) {
		d_rect(c, C_BLACK, 24, 44, 32, 32); // placa de aviso desenhada a mao
		d_rect(c, 0xFFFF00, 25, 45, 30, 30);
		d_rect(c, C_BLACK, 38, 50, 4, 12);
		d_rect(c, C_BLACK, 38, 66, 4, 4);
		d_rgb(c, COL(WINDOWTEXT));
		d_text(c, _("This will end your session.", "Isto encerrará a sua sessão."), FT_BOLD, 72, 42, W - 90, 18, AL_LEFT);
		d_text(c, _("All applications will be closed.", "Todos os programas serão fechados."), FT_BOLD, 72, 60, W - 90, 18, AL_LEFT);
	} else {
		int x = 19, w = W - 38, lw = tl.n > TL_ROWS ? w - 18 : w;
		d_box(c, COL(FRAME), x, tl_ly - 1, w, TL_ROWS * TL_RH + 2);
		for (int r = 0; r < TL_ROWS && tl.top + r < tl.n; r++) {
			int i = tl.top + r, y = tl_ly + r * TL_RH;
			struct win *v = tl.v[i];
			bool sel = i == tl.sel;
			if (sel) d_rect(c, COL(HILITE), x + 1, y, lw - 2, TL_RH);
			d_rgb(c, sel ? COL(HILITETEXT) : COL(WINDOWTEXT));
			char *t = v->min ? fmt("(%s)", win_name(v)) : strdup(win_name(v)), *k = v->desk == STICKY ? strdup("*") : fmt("%d", v->desk + 1);
			d_text(c, t, FT_BOLD, x + 4, y, lw - 36, TL_RH, AL_LEFT);
			d_text(c, k, FT_BOLD, x + lw - 30, y, 24, TL_RH, AL_RIGHT);
			free(t); free(k);
		}
		if (tl.n > TL_ROWS) d_scrollbar(c, x + w - 18, tl_ly, TL_ROWS * TL_RH, tl.top, TL_ROWS, tl.n);
	}
	for (int i = 0; i < nbuttons(); i++) {
		struct rect r = button_rect(i);
		bool f = tl.focus == i + 1;
		d_button(c, r.x, r.y, r.w, r.h, button_label(i), tl.press == i + 1, f || (!tl.focus && i == 0), f);
	}
}
static void tasks_paint(void) { if (tl.s) surf_paint(tl.s, draw_tasks, NULL); }

static void tasks_fill(void) {
	struct win *keep = tl.n && tl.sel < tl.n ? tl.v[tl.sel] : NULL, *w;
	int old = tl.sel;
	tl.n = 0;
	wl_list_for_each_reverse(w, &wm.wins, link) if (!w->parent && !w->closed && !w->bar && tl.n < 256) tl.v[tl.n++] = w;
	tl.sel = old < tl.n ? old : tl.n - 1;
	for (int i = 0; i < tl.n; i++) if (tl.v[i] == keep) tl.sel = i;
	if (tl.sel < 0) tl.sel = 0;
	if (tl.top > tl.n - TL_ROWS) tl.top = tl.n > TL_ROWS ? tl.n - TL_ROWS : 0;
	tasks_paint();
}
void tasks_refresh(void) { if (tl.s && !tl.exit) tasks_fill(); }
void tasks_close(void) { surf_free(&tl.s); }

static void dialog_open(bool exit) {
	overview_close();
	menu_close();
	tasks_close();
	tl.exit = exit;
	tl.n = tl.sel = tl.top = tl.press = 0;
	tl.focus = exit ? 1 : 0;
	tl.s = popup_new(H_TASKS, NULL, exit ? EX_W : TL_W, exit ? EX_H : TL_H, -1, -1);
	if (!tl.s) return;
	if (exit) tasks_paint();
	else tasks_fill();
	take_keyboard(tl.s);
}
void tasks_toggle(void) { if (tl.s && !tl.exit) tasks_close(); else dialog_open(false); }
void confirm_exit(void) { dialog_open(true); snd_play("question"); }

static void tasks_button(int i) {
	struct win *w = tl.sel < tl.n ? tl.v[tl.sel] : NULL;
	if (tl.exit) {
		tasks_close();
		if (i == 0) action_run("quit", "now");
		return;
	}
	if (i == 1) { if (w) win_close(w); return; } // continua aberta para finalizar outras
	tasks_close();
	if (i == 0 && w) win_focus(top_child(w));
	if (i == 3 || i == 4) windows_arrange(i == 4 ? AR_TILE : AR_CASCADE);
	if (i == 5) icons_arrange(wm.cur);
}
static void tasks_show_sel(void) {
	if (tl.sel < tl.top) tl.top = tl.sel;
	if (tl.sel >= tl.top + TL_ROWS) tl.top = tl.sel - TL_ROWS + 1;
	tasks_paint();
}
void tasks_wheel(int dir) {
	int max = tl.n > TL_ROWS ? tl.n - TL_ROWS : 0;
	tl.top += 3 * dir;
	tl.top = tl.top < 0 ? 0 : tl.top > max ? max : tl.top;
	tasks_paint();
}
void tasks_click(double x, double y, bool down, bool dbl) {
	int hit = 0;
	for (int i = 0; i < nbuttons(); i++) {
		struct rect r = button_rect(i);
		if (x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h) hit = i + 1;
	}
	if (!down) {
		int was = tl.press;
		if (!was) return;
		tl.press = 0;
		tasks_paint();
		if (was == hit) tasks_button(hit - 1);
		return;
	}
	if (y < 24 && x < 24) { tasks_close(); return; }
	if (hit) { tl.press = tl.focus = hit; tasks_paint(); return; }
	int r = (int)((y - tl_ly) / TL_RH);
	if (tl.exit || y < tl_ly || r >= TL_ROWS || x < 20) return;
	if (tl.n > TL_ROWS && x >= TL_W - 19 - 18) {
		double h = TL_ROWS * TL_RH, yy = y - tl_ly;
		if (yy < 17) tasks_wheel(-1);
		else if (yy >= h - 17) tasks_wheel(1);
		else { tl.top = (int)((yy - 17) / (h - 34) * (tl.n - TL_ROWS) + .5); tasks_paint(); }
		return;
	}
	if (x < TL_W - 19 && tl.top + r < tl.n) {
		tl.sel = tl.top + r;
		tl.focus = 0;
		if (dbl) tasks_button(0);
		else tasks_paint();
	}
}
void tasks_key(uint32_t sym) {
	int nb = nbuttons();
	switch (sym) {
	case XKB_KEY_Escape: tasks_close(); return;
	case XKB_KEY_Return: case XKB_KEY_KP_Enter: tasks_button(tl.focus ? tl.focus - 1 : 0); return;
	case XKB_KEY_space: if (tl.focus) tasks_button(tl.focus - 1); return;
	case XKB_KEY_Tab: tl.focus = (tl.focus + 1) % (nb + 1); if (tl.exit && !tl.focus) tl.focus = 1; tasks_paint(); return;
	case XKB_KEY_ISO_Left_Tab: tl.focus = (tl.focus + nb) % (nb + 1); if (tl.exit && !tl.focus) tl.focus = nb; tasks_paint(); return;
	case XKB_KEY_Left: case XKB_KEY_Right: if (tl.exit) { tl.focus = 3 - tl.focus; tasks_paint(); } return;
	}
	if (tl.exit) return;
	int n = tl.sel;
	if (sym == XKB_KEY_Up) n--;
	else if (sym == XKB_KEY_Down) n++;
	else if (sym == XKB_KEY_Prior) n -= TL_ROWS;
	else if (sym == XKB_KEY_Next) n += TL_ROWS;
	else if (sym == XKB_KEY_Home) n = 0;
	else if (sym == XKB_KEY_End) n = tl.n - 1;
	else if (sym == XKB_KEY_Delete) { tasks_button(1); return; }
	else if (sym < 128 && isalnum(sym)) {
		for (int k = 1; k <= tl.n; k++) {
			int i = (tl.sel + k) % tl.n;
			if (tolower((unsigned char)*win_name(tl.v[i])) == tolower(sym)) { n = i; break; }
		}
	}
	tl.sel = n < 0 || !tl.n ? 0 : n >= tl.n ? tl.n - 1 : n;
	tasks_show_sel();
}

// ---- aviso de troca de desktop

static struct surf *osd;
static uint32_t osd_until;
static void draw_osd(cairo_t *c, double w, double h, void *data) {
	d_rect(c, COL(FACE), 0, 0, w, h);
	d_box(c, COL(FRAME), 0, 0, w, h);
	d_relief(c, COL(LIGHT), COL(SHADOW), 1, 1, w - 2, h - 2);
	char *t = fmt("Desktop %d", wm.cur + 1);
	d_rgb(c, COL(BTNTEXT));
	d_text(c, t, FT_BOLD, 4, 4, w - 8, 18, AL_CENTER);
	free(t);
	double x = (w - (wm.ndesk * 16 - 4)) / 2;
	for (int d = 0; d < wm.ndesk; d++) {
		bool used = false;
		struct win *v;
		wl_list_for_each(v, &wm.wins, link) if (v->desk == d) used = true;
		d_box(c, COL(FRAME), x + d * 16, 28, 12, 9);
		d_rect(c, d == wm.cur ? COL(HILITE) : used ? COL(SHADOW) : COL(LIGHT), x + d * 16 + 1, 29, 10, 7);
	}
}
void osd_desk(void) {
	surf_free(&osd);
	int w = wm.ndesk * 16 + 24;
	osd = popup_new(H_OSD, NULL, w < 140 ? 140 : w, 46, -1, -1);
	if (!osd) return;
	surf_deaf(osd);
	surf_paint(osd, draw_osd, NULL);
	osd_until = now_ms() + 700;
}

// ---- a borda que mostra onde algo vai parar: a janela do Alt+Tab, ou o encaixe da que esta sendo arrastada. Quatro tiras finas, na cor do titulo ativo

enum { OL = 6 };
static struct { struct surf *s[4]; struct rect r; int x[4], y[4]; } ol;
static void draw_outline(cairo_t *c, double w, double h, void *data) {
	const int i = (int)((struct surf **)data - ol.s);
	const double z = g_zoom, W = ol.r.w / z, H = ol.r.h / z;
	cairo_translate(c, -ol.x[i] / z, -ol.y[i] / z);
	d_rect(c, C_WHITE, 0, 0, W, H);
	d_rect(c, COL(TITLE), 1, 1, W - 2, H - 2);
	d_rect(c, C_WHITE, OL - 1, OL - 1, W - 2 * OL + 2, H - 2 * OL + 2);
}
void outline(struct rect r) {
	if (!memcmp(&r, &ol.r, sizeof r)) return;
	for (int i = 0; i < 4; i++) surf_free(&ol.s[i]);
	ol.r = r;
	const int t = zi(OL);
	if (r.w < 3 * t || r.h < 3 * t) return;
	const struct rect p[4] = { { 0, 0, r.w, t }, { 0, t, t, r.h - 2 * t }, { r.w - t, t, t, r.h - 2 * t }, { 0, r.h - t, r.w, t } };
	for (int i = 0; i < 4; i++) {
		ol.x[i] = p[i].x; ol.y[i] = p[i].y;
		ol.s[i] = surf_new(H_OSD, NULL, r.x + p[i].x, r.y + p[i].y, p[i].w, p[i].h);
		surf_deaf(ol.s[i]);
		surf_paint(ol.s[i], draw_outline, &ol.s[i]);
	}
}

// ---- o clarao da foto de tela: um ponto branco esticado pelo compositor, que some em seguida

enum { FLASH = 260, FL_STEP = 33 };
static struct { struct surf *s; uint32_t t0, last; } fl;
static void flash_paint(double a) {
	struct buf *b = buf_new(1, 1, WL_SHM_FORMAT_ARGB8888, true);
	*(uint32_t *)b->data = (uint32_t)(a * 255) * 0x01010101u;
	wl_surface_attach(fl.s->s, b->wl, 0, 0);
	wl_surface_damage_buffer(fl.s->s, 0, 0, 1, 1);
	wl_surface_commit(fl.s->s);
}
void flash(struct rect r) {
	surf_free(&fl.s);
	if (r.w < 1 || r.h < 1 || wm.locked) return;
	fl.s = surf_new(H_MENU, NULL, r.x, r.y, r.w, r.h);
	if (!fl.s->sc.vp) { surf_free(&fl.s); return; }
	surf_deaf(fl.s);
	scaler_size(&fl.s->sc, r.w, r.h);
	fl.t0 = fl.last = now_ms();
	flash_paint(anim_ms() ? .75 : .5);
}
static void flash_tick(void) {
	if (!fl.s) return;
	uint32_t now = now_ms();
	double t = (double)(now - fl.t0) / (anim_ms() ? FLASH : FLASH / 2);
	if (t >= 1) { surf_free(&fl.s); return; }
	if (!anim_ms() || (int)(now - fl.last) < FL_STEP) return; // sem animacoes: um clarao fraco, de uma vez so
	fl.last = now;
	flash_paint(.75 * (1 - anim_ease(t)));
}
int popups_timeout(void) {
	int d = osd ? (int)(osd_until - now_ms()) : -1, f = fl.s ? (int)(anim_ms() ? fl.last + FL_STEP - now_ms() : fl.t0 + FLASH / 2 - now_ms()) : -1;
	if (osd && d < 0) d = 0;
	if (fl.s && f < 0) f = 0;
	return d < 0 ? f : f < 0 || d < f ? d : f;
}
void popups_tick(void) {
	if (osd && (int)(osd_until - now_ms()) <= 0) surf_free(&osd);
	flash_tick();
}

void popups_forget(struct win *w) {
	if (menu_win == w) menu_close();
	if (sw.on) {
		for (int i = 0; i < sw.n; i++) if (sw.v[i] == w) {
			memmove(sw.v + i, sw.v + i + 1, (--sw.n - i) * sizeof *sw.v);
			if (sw.i > i) sw.i--;
			i--;
		}
		if (!sw.n) { sw.on = false; surf_free(&sw.s); outline((struct rect){ 0 }); }
		else { if (sw.i >= sw.n) sw.i = 0; if (sw.s) surf_paint(sw.s, draw_switch, NULL); switch_mark(); }
	}
	for (int i = 0; i < tl.n; i++) if (tl.v[i] == w) { // a lista e refeita quando wm.changed for tratado
		memmove(tl.v + i, tl.v + i + 1, (--tl.n - i) * sizeof *tl.v);
		if (tl.sel > i) tl.sel--;
		break;
	}
}
