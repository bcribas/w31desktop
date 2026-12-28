// Bandeja: StatusNotifierWatcher + Host, com menus com.canonical.dbusmenu (Telegram, OBS, Nextcloud...).
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bar.h"

#define W_NAME "org.kde.StatusNotifierWatcher"
#define W_PATH "/StatusNotifierWatcher"
#define I_IF "org.kde.StatusNotifierItem"

struct titem {
	char *owner, *path;            // nome unico no barramento e caminho do objeto
	char *title, *icon, *theme, *menu, *status;
	cairo_surface_t *pix, *img;    // pixmap enviado pelo app e imagem final
	bool is_menu;
	sd_bus_slot *match, *call;
};
static struct titem *items[32];
static int nitems;
enum { SZ = 16 };

int tray_count(void) { return nitems; }
const char *tray_title(int i) { return i < nitems && items[i]->title ? items[i]->title : ""; }

// Converte imagens recebidas por D-Bus (tamanho qualquer) para uma superficie quadrada.
cairo_surface_t *pixmap_surface(const uint8_t *data, int w, int h, int stride, int ch, bool alpha, bool argb_be, int size) {
	cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
	if (cairo_surface_status(s)) { cairo_surface_destroy(s); return NULL; }
	uint32_t *d = (uint32_t *)cairo_image_surface_get_data(s);
	int ds = cairo_image_surface_get_stride(s) / 4;
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
		const uint8_t *p = data + (size_t)y * stride + x * ch;
		uint32_t a = argb_be ? p[0] : alpha ? p[3] : 255, r = p[argb_be], g = p[argb_be + 1], b = p[argb_be + 2];
		d[y * ds + x] = a << 24 | r * a / 255 << 16 | g * a / 255 << 8 | b * a / 255;
	}
	cairo_surface_mark_dirty(s);
	cairo_surface_t *o = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, size, size);
	cairo_t *c = cairo_create(o);
	double k = (double)size / (w > h ? w : h);
	cairo_translate(c, (size - w * k) / 2, (size - h * k) / 2);
	cairo_scale(c, k, k);
	cairo_set_source_surface(c, s, 0, 0);
	cairo_pattern_set_filter(cairo_get_source(c), CAIRO_FILTER_BEST);
	cairo_paint(c);
	cairo_destroy(c);
	cairo_surface_destroy(s);
	return o;
}

static void item_free(struct titem *t) {
	sd_bus_slot_unref(t->match);
	sd_bus_slot_unref(t->call);
	if (t->pix) cairo_surface_destroy(t->pix);
	if (t->img) cairo_surface_destroy(t->img);
	free(t->owner); free(t->path); free(t->title); free(t->icon); free(t->theme); free(t->menu); free(t->status);
	free(t);
}

static cairo_surface_t *named_icon(struct titem *t) {
	int px = zp(SZ * bar_q());
	if (!t->icon || !*t->icon) return NULL;
	cairo_surface_t *s = NULL;
	if (t->theme && *t->theme) for (int e = 0; e < 2 && !s; e++) { // tema proprio do app
		char *p = fmt("%s/%s.%s", t->theme, t->icon, e ? "svg" : "png");
		s = icon_load(p, px);
		free(p);
	}
	return s ? s : icon_load(t->icon, px);
}

static int read_pixmap(sd_bus_message *m, cairo_surface_t **out) { // a(iiay): fica com o menor que serve
	int r = sd_bus_message_enter_container(m, 'a', "(iiay)"), best = 0;
	if (r < 0) return r;
	while ((r = sd_bus_message_enter_container(m, 'r', "iiay")) > 0) {
		int w, h;
		const void *d;
		size_t n;
		if ((r = sd_bus_message_read(m, "ii", &w, &h)) < 0 || (r = sd_bus_message_read_array(m, 'y', &d, &n)) < 0) return r;
		bool ok = w > 0 && h > 0 && w <= 1024 && h <= 1024 && n >= (size_t)w * h * 4;
		int px = zp(SZ * bar_q());
		if (ok && (!best || (best < px && w > best) || (w >= px && w < best))) {
			if (*out) cairo_surface_destroy(*out);
			*out = pixmap_surface(d, w, h, w * 4, 4, true, true, px);
			best = w;
		}
		sd_bus_message_exit_container(m);
	}
	return r < 0 ? r : sd_bus_message_exit_container(m);
}

static int on_props(sd_bus_message *m, void *data, sd_bus_error *e) {
	struct titem *t = data;
	if (sd_bus_message_is_method_error(m, NULL)) return 0;
	cairo_surface_t *pix = NULL, *apix = NULL;
	char *aicon = NULL;
	if (sd_bus_message_enter_container(m, 'a', "{sv}") < 0) return 0;
	while (sd_bus_message_enter_container(m, 'e', "sv") > 0) {
		const char *k, *sig, *s;
		if (sd_bus_message_read(m, "s", &k) < 0 || sd_bus_message_peek_type(m, NULL, &sig) < 0) break;
		if (sd_bus_message_enter_container(m, 'v', sig) < 0) break;
		int r = 0;
		if (!strcmp(sig, "s") || !strcmp(sig, "o")) {
			if ((r = sd_bus_message_read_basic(m, *sig, &s)) >= 0) {
				if (!strcmp(k, "IconName")) setstr(&t->icon, s);
				else if (!strcmp(k, "AttentionIconName")) setstr(&aicon, s);
				else if (!strcmp(k, "IconThemePath")) setstr(&t->theme, s);
				else if (!strcmp(k, "Title")) setstr(&t->title, s);
				else if (!strcmp(k, "Menu")) setstr(&t->menu, s);
				else if (!strcmp(k, "Status")) setstr(&t->status, s);
			}
		} else if (!strcmp(k, "ItemIsMenu") && !strcmp(sig, "b")) {
			int b = 0;
			r = sd_bus_message_read(m, "b", &b);
			t->is_menu = b;
		} else if (!strcmp(sig, "a(iiay)") && (!strcmp(k, "IconPixmap") || !strcmp(k, "AttentionIconPixmap"))) r = read_pixmap(m, *k == 'A' ? &apix : &pix);
		else r = sd_bus_message_skip(m, sig);
		if (r < 0) break;
		sd_bus_message_exit_container(m);
		sd_bus_message_exit_container(m);
	}
	bool att = t->status && !strcmp(t->status, "NeedsAttention");
	if (att && (apix || (aicon && *aicon))) {
		if (aicon && *aicon) setstr(&t->icon, aicon);
		if (apix) { if (pix) cairo_surface_destroy(pix); pix = apix; apix = NULL; }
	}
	if (apix) cairo_surface_destroy(apix);
	free(aicon);
	if (t->pix) cairo_surface_destroy(t->pix);
	t->pix = pix;
	if (t->img) cairo_surface_destroy(t->img);
	t->img = named_icon(t);
	if (!t->img && t->pix) t->img = cairo_surface_reference(t->pix);
	if (!t->img) t->img = icon_generic(zp(SZ * bar_q()));
	bar_layout();
	return 0;
}
static void fetch(struct titem *t) {
	t->call = sd_bus_slot_unref(t->call);
	sd_bus_call_method_async(bus, &t->call, t->owner, t->path, "org.freedesktop.DBus.Properties", "GetAll", on_props, t, "s", I_IF);
}
void tray_reload(void) { for (int i = 0; i < nitems; i++) fetch(items[i]); }
static int on_item_signal(sd_bus_message *m, void *data, sd_bus_error *e) {
	if (sd_bus_message_get_member(m) && !strncmp(sd_bus_message_get_member(m), "New", 3)) fetch(data);
	return 0;
}

static void remove_at(int i) {
	char *id = fmt("%s%s", items[i]->owner, items[i]->path);
	sd_bus_emit_signal(bus, W_PATH, W_NAME, "StatusNotifierItemUnregistered", "s", id);
	free(id);
	item_free(items[i]);
	memmove(items + i, items + i + 1, (--nitems - i) * sizeof *items);
	bar_layout();
}
static int m_register(sd_bus_message *m, void *d, sd_bus_error *e) {
	const char *arg, *who = sd_bus_message_get_sender(m), *path = "/StatusNotifierItem";
	int r = sd_bus_message_read(m, "s", &arg);
	if (r < 0) return r;
	if (*arg == '/') path = arg;
	for (int i = 0; i < nitems; i++) if (!strcmp(items[i]->owner, who) && !strcmp(items[i]->path, path)) { fetch(items[i]); return sd_bus_reply_method_return(m, ""); }
	if (nitems < 32) {
		struct titem *t = calloc(1, sizeof *t);
		setstr(&t->owner, who);
		setstr(&t->path, path);
		sd_bus_match_signal_async(bus, &t->match, who, path, I_IF, NULL, on_item_signal, NULL, t);
		items[nitems++] = t;
		fetch(t);
		char *id = fmt("%s%s", who, path);
		sd_bus_emit_signal(bus, W_PATH, W_NAME, "StatusNotifierItemRegistered", "s", id);
		free(id);
	}
	return sd_bus_reply_method_return(m, "");
}
static int m_host(sd_bus_message *m, void *d, sd_bus_error *e) { return sd_bus_reply_method_return(m, ""); }
static int p_items(sd_bus *b, const char *path, const char *i, const char *p, sd_bus_message *reply, void *d, sd_bus_error *e) {
	int r = sd_bus_message_open_container(reply, 'a', "s");
	for (int k = 0; k < nitems && r >= 0; k++) {
		char *id = fmt("%s%s", items[k]->owner, items[k]->path);
		r = sd_bus_message_append(reply, "s", id);
		free(id);
	}
	return r < 0 ? r : sd_bus_message_close_container(reply);
}
static int p_true(sd_bus *b, const char *path, const char *i, const char *p, sd_bus_message *reply, void *d, sd_bus_error *e) { return sd_bus_message_append(reply, "b", 1); }
static int p_zero(sd_bus *b, const char *path, const char *i, const char *p, sd_bus_message *reply, void *d, sd_bus_error *e) { return sd_bus_message_append(reply, "i", 0); }
static const sd_bus_vtable vt[] = {
	SD_BUS_VTABLE_START(0),
	SD_BUS_METHOD("RegisterStatusNotifierItem", "s", "", m_register, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_METHOD("RegisterStatusNotifierHost", "s", "", m_host, SD_BUS_VTABLE_UNPRIVILEGED),
	SD_BUS_PROPERTY("RegisteredStatusNotifierItems", "as", p_items, 0, SD_BUS_VTABLE_PROPERTY_EMITS_CHANGE),
	SD_BUS_PROPERTY("IsStatusNotifierHostRegistered", "b", p_true, 0, 0),
	SD_BUS_PROPERTY("ProtocolVersion", "i", p_zero, 0, 0),
	SD_BUS_SIGNAL("StatusNotifierItemRegistered", "s", 0),
	SD_BUS_SIGNAL("StatusNotifierItemUnregistered", "s", 0),
	SD_BUS_SIGNAL("StatusNotifierHostRegistered", "", 0),
	SD_BUS_VTABLE_END
};

static int on_owner(sd_bus_message *m, void *d, sd_bus_error *e) { // app saiu do barramento
	const char *name, *old, *now;
	if (sd_bus_message_read(m, "sss", &name, &old, &now) < 0 || *now) return 0;
	for (int i = nitems - 1; i >= 0; i--) if (!strcmp(items[i]->owner, name)) remove_at(i);
	return 0;
}
void tray_init(void) {
	sd_bus_add_object_vtable(bus, NULL, W_PATH, W_NAME, vt, NULL);
	sd_bus_match_signal(bus, NULL, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "NameOwnerChanged", on_owner, NULL);
	int r = sd_bus_request_name(bus, W_NAME, SD_BUS_NAME_REPLACE_EXISTING | SD_BUS_NAME_QUEUE);
	if (r < 0) { fprintf(stderr, "w31-bar: bandeja: %s\n", strerror(-r)); return; }
	sd_bus_request_name(bus, "org.kde.StatusNotifierHost-w31", 0);
	sd_bus_emit_signal(bus, W_PATH, W_NAME, "StatusNotifierHostRegistered", "");
}

// ---- menus com.canonical.dbusmenu

struct mnode { int id, parent; char *label; bool off, check, sep, sub, hidden; };
static struct mnode *nodes;
static int nnodes;
static char *menu_owner, *menu_path;
static double menu_x;

static int parse_node(sd_bus_message *m, int parent) { // (ia{sv}av)
	int id, r;
	if ((r = sd_bus_message_enter_container(m, 'r', "ia{sv}av")) < 0 || (r = sd_bus_message_read(m, "i", &id)) < 0) return r;
	nodes = realloc(nodes, (nnodes + 1) * sizeof *nodes);
	int me = nnodes++;
	nodes[me] = (struct mnode){ .id = id, .parent = parent };
	if ((r = sd_bus_message_enter_container(m, 'a', "{sv}")) < 0) return r;
	while ((r = sd_bus_message_enter_container(m, 'e', "sv")) > 0) {
		const char *k, *sig, *s;
		int b;
		if ((r = sd_bus_message_read(m, "s", &k)) < 0 || (r = sd_bus_message_peek_type(m, NULL, &sig)) < 0 || (r = sd_bus_message_enter_container(m, 'v', sig)) < 0) return r;
		if (!strcmp(sig, "s")) {
			if ((r = sd_bus_message_read(m, "s", &s)) < 0) return r;
			if (!strcmp(k, "label")) { // "_" marca a letra de atalho, como o nosso "&"
				char *l = calloc(1, 2 * strlen(s) + 1), *o = l;
				bool mn = false;
				for (const char *p = s; *p; p++) {
					if (*p == '_' && p[1] == '_') *o++ = *p++;
					else if (*p == '_' && !mn) { *o++ = '&'; mn = true; }
					else if (*p != '_' && *p != '&') *o++ = *p;
				}
				free(nodes[me].label);
				nodes[me].label = l;
			} else if (!strcmp(k, "type")) nodes[me].sep = !strcmp(s, "separator");
			else if (!strcmp(k, "children-display")) nodes[me].sub = !strcmp(s, "submenu");
		} else if (!strcmp(sig, "b")) {
			if ((r = sd_bus_message_read(m, "b", &b)) < 0) return r;
			if (!strcmp(k, "enabled")) nodes[me].off = !b;
			if (!strcmp(k, "visible")) nodes[me].hidden = !b;
		} else if (!strcmp(sig, "i") && !strcmp(k, "toggle-state")) {
			if ((r = sd_bus_message_read(m, "i", &b)) < 0) return r;
			nodes[me].check = b == 1;
		} else if ((r = sd_bus_message_skip(m, sig)) < 0) return r;
		sd_bus_message_exit_container(m);
		sd_bus_message_exit_container(m);
	}
	if (r < 0) return r;
	sd_bus_message_exit_container(m);
	if ((r = sd_bus_message_enter_container(m, 'a', "v")) < 0) return r;
	while ((r = sd_bus_message_enter_container(m, 'v', "(ia{sv}av)")) > 0) {
		if ((r = parse_node(m, id)) < 0) return r;
		sd_bus_message_exit_container(m);
	}
	if (r < 0) return r;
	sd_bus_message_exit_container(m);
	return sd_bus_message_exit_container(m);
}

static void show_level(int parent);
static void picked(int id, void *d) {
	if (id < 1) return;
	id -= 1; // os ids do dbusmenu podem ser 0; somamos 1 ao montar
	for (int i = 0; i < nnodes; i++) if (nodes[i].id == id && nodes[i].sub) { show_level(id); return; }
	sd_bus_call_method_async(bus, NULL, menu_owner, menu_path, "com.canonical.dbusmenu", "Event", NULL, NULL, "isvu", id, "clicked", "s", "", now_ms());
}
static void show_level(int parent) {
	struct mitem *m = calloc(nnodes + 1, sizeof *m);
	int n = 0;
	char **tmp = calloc(nnodes + 1, sizeof *tmp);
	for (int i = 1; i < nnodes; i++) { // 0 e a raiz
		if (nodes[i].parent != parent || nodes[i].hidden) continue;
		if (nodes[i].sep) { if (n && m[n - 1].label) m[n++] = (struct mitem){ 0 }; continue; }
		tmp[i] = nodes[i].sub ? fmt("%s  \xC2\xBB", nodes[i].label ?: "") : strdup(nodes[i].label ?: "");
		m[n++] = (struct mitem){ tmp[i], NULL, nodes[i].id + 1, (nodes[i].off ? MF_OFF : 0) | (nodes[i].check ? MF_CHECK : 0) };
	}
	if (n && !m[n - 1].label) n--;
	if (n) ui_menu(bar, menu_x, bar->h, m, n, picked, NULL);
	for (int i = 0; i < nnodes; i++) free(tmp[i]);
	free(tmp);
	free(m);
}
static int on_layout(sd_bus_message *m, void *d, sd_bus_error *e) {
	uint32_t rev;
	if (sd_bus_message_is_method_error(m, NULL)) return 0;
	for (int i = 0; i < nnodes; i++) free(nodes[i].label);
	nnodes = 0;
	if (sd_bus_message_read(m, "u", &rev) >= 0 && parse_node(m, -1) >= 0 && nnodes) show_level(nodes[0].id);
	return 0;
}
static void open_menu(struct titem *t) {
	setstr(&menu_owner, t->owner);
	setstr(&menu_path, t->menu);
	sd_bus_call_method_async(bus, NULL, menu_owner, menu_path, "com.canonical.dbusmenu", "AboutToShow", NULL, NULL, "i", 0);
	sd_bus_call_method_async(bus, NULL, menu_owner, menu_path, "com.canonical.dbusmenu", "GetLayout", on_layout, NULL, "iias", 0, -1, 0);
}

void tray_click(int i, int b, double x) {
	if (i >= nitems) return;
	struct titem *t = items[i];
	menu_x = x;
	bool has = t->menu && *t->menu == '/' && t->menu[1] && strcmp(t->menu, "/NO_DBUSMENU");
	if (b == 3 || (b == 1 && t->is_menu)) {
		if (has) open_menu(t);
		else sd_bus_call_method_async(bus, NULL, t->owner, t->path, I_IF, "ContextMenu", NULL, NULL, "ii", 0, 0);
	} else sd_bus_call_method_async(bus, NULL, t->owner, t->path, I_IF, b == 2 ? "SecondaryActivate" : "Activate", NULL, NULL, "ii", 0, 0);
}
void tray_scroll(int i, int dir) {
	if (i < nitems) sd_bus_call_method_async(bus, NULL, items[i]->owner, items[i]->path, I_IF, "Scroll", NULL, NULL, "is", dir * 120, "vertical");
}
void tray_draw(cairo_t *c, int i, double x, double y) { d_icon(c, items[i]->img, x, y, SZ); }
