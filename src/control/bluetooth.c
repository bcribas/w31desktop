// Bluetooth pelo BlueZ (D-Bus): ligar, procurar, parear (com PIN), conectar e esquecer.
#include "control.h"

#define BZ "org.bluez"
enum { F_ON = 10, F_VIS, F_LIST, F_CONN, F_PAIR, F_REMOVE, F_SCAN, F_STATUS, F_PIN = 40 };
struct dev { char *path, *name, *icon; bool paired, conn; int rssi; };
static struct dlg *bd;
static struct dev *ds;
static int nds;
static char *adapter;
static bool powered, visible, scanning;
static GDBusConnection *bus;
static guint sub_id, agent_id;
static GDBusMethodInvocation *ask_inv; // o BlueZ espera a resposta de um pedido de PIN
static int ask_kind;                   // 1 confirmar, 2 PIN texto, 3 PIN numero

static struct dev *cur(void) { int s = dlg_get(bd, F_LIST)->sel; return s >= 0 && s < nds ? &ds[s] : NULL; }
static void status(const char *s) { if (bd) { setstr(&dlg_get(bd, F_STATUS)->text, s); ui_dirty(bd->w); } }
static const char *kind(const char *icon) {
	static const char *const t[][3] = { { "audio-headset", "Headset", "Headset" }, { "audio-headphones", "Headphones", "Fone" }, { "audio-card", "Speaker", "Caixa de som" }, { "input-keyboard", "Keyboard", "Teclado" }, { "input-mouse", "Mouse", "Mouse" }, { "input-gaming", "Gamepad", "Controle" }, { "phone", "Phone", "Celular" }, { "computer", "Computer", "Computador" } };
	for (size_t i = 0; i < sizeof t / sizeof *t; i++) if (icon && !strcmp(icon, t[i][0])) return _(t[i][1], t[i][2]);
	return "";
}
static void buttons(void) {
	struct dev *v = cur();
	setstr(&dlg_get(bd, F_CONN)->text, v && v->conn ? _("&Disconnect", "&Desconectar") : _("&Connect", "&Conectar"));
	dlg_enable(bd, F_CONN, v && v->paired);
	dlg_enable(bd, F_PAIR, v && !v->paired);
	dlg_enable(bd, F_REMOVE, v && v->paired);
	dlg_enable(bd, F_LIST, powered);
	dlg_enable(bd, F_VIS, powered);
	dlg_enable(bd, F_SCAN, powered);
	setstr(&dlg_get(bd, F_SCAN)->text, scanning ? _("&Stop", "Pa&rar") : _("&Search", "Procu&rar"));
}

static void refresh(void *x);
static void got(GObject *o, GAsyncResult *r, gpointer x) {
	GError *e = NULL;
	GVariant *v = g_dbus_connection_call_finish(bus, r, &e), *objs;
	if (!bd) { if (v) g_variant_unref(v); g_clear_error(&e); return; }
	if (!v) { status(_("No Bluetooth service on this computer.", "Este computador não tem o serviço de Bluetooth.")); g_clear_error(&e); return; }
	struct dev *k = cur();
	char *keep = k ? strdup(k->path) : NULL;
	for (int i = 0; i < nds; i++) { free(ds[i].path); free(ds[i].name); free(ds[i].icon); }
	nds = 0;
	setstr(&adapter, NULL);
	GVariantIter i1, i2;
	const char *path, *iface;
	GVariant *ifs, *props;
	objs = g_variant_get_child_value(v, 0);
	g_variant_iter_init(&i1, objs);
	while (g_variant_iter_next(&i1, "{&o@a{sa{sv}}}", &path, &ifs)) {
		g_variant_iter_init(&i2, ifs);
		while (g_variant_iter_next(&i2, "{&s@a{sv}}", &iface, &props)) {
			gboolean b;
			if (!strcmp(iface, BZ ".Adapter1") && !adapter) {
				setstr(&adapter, path);
				powered = visible = scanning = false;
				if (g_variant_lookup(props, "Powered", "b", &b)) powered = b;
				if (g_variant_lookup(props, "Discoverable", "b", &b)) visible = b;
				if (g_variant_lookup(props, "Discovering", "b", &b)) scanning = b;
			} else if (!strcmp(iface, BZ ".Device1")) {
				const char *n = NULL, *ic = NULL;
				gint16 rs = -200;
				struct dev d = { .path = strdup(path) };
				bool named = g_variant_lookup(props, "Name", "&s", &n);
				if (!named) g_variant_lookup(props, "Alias", "&s", &n);
				g_variant_lookup(props, "Icon", "&s", &ic);
				if (g_variant_lookup(props, "Paired", "b", &b)) d.paired = b;
				if (g_variant_lookup(props, "Connected", "b", &b)) d.conn = b;
				g_variant_lookup(props, "RSSI", "n", &rs);
				d.rssi = rs;
				d.name = strdup(n ? n : "?");
				d.icon = ic ? strdup(ic) : NULL;
				if (!named && !d.paired) { free(d.path); free(d.name); free(d.icon); } // aparelhos anonimos por perto so atrapalham
				else { ds = realloc(ds, (nds + 1) * sizeof *ds); ds[nds++] = d; }
			}
			g_variant_unref(props);
		}
		g_variant_unref(ifs);
	}
	g_variant_unref(objs);
	g_variant_unref(v);
#define RANK(d) ((d).conn * 4000 + (d).paired * 2000 + (d).rssi)
	for (int i = 1; i < nds; i++) for (int j = i; j > 0 && RANK(ds[j]) > RANK(ds[j - 1]); j--) { struct dev t = ds[j]; ds[j] = ds[j - 1]; ds[j - 1] = t; }
	char **l = malloc((nds + 1) * sizeof *l);
	int sel = nds ? 0 : -1;
	for (int i = 0; i < nds; i++) {
		if (keep && !strcmp(keep, ds[i].path)) sel = i;
		l[i] = fmt("%s\t%s\t%s", ds[i].name, kind(ds[i].icon), ds[i].conn ? _("connected", "conectado") : ds[i].paired ? _("paired", "pareado") : _("new", "novo"));
	}
	dlg_items(bd, F_LIST, l, nds);
	dlg_select(bd, F_LIST, sel);
	for (int i = 0; i < nds; i++) free(l[i]);
	free(l); free(keep);
	dlg_get(bd, F_ON)->on = powered;
	dlg_get(bd, F_VIS)->on = visible;
	dlg_enable(bd, F_ON, adapter != NULL);
	status(!adapter ? _("No Bluetooth adapter found.", "Nenhum adaptador Bluetooth encontrado.") : !powered ? _("Bluetooth is off.", "O Bluetooth está desligado.") : scanning ? _("Searching for devices...", "Procurando aparelhos...") : _("Ready.", "Pronto."));
	buttons();
}
static void refresh(void *x) {
	if (bd && bus) g_dbus_connection_call(bus, BZ, "/", "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", NULL, G_VARIANT_TYPE("(a{oa{sa{sv}}})"), 0, 5000, NULL, got, NULL);
}
static void on_signal(GDBusConnection *b, const gchar *s, const gchar *p, const gchar *i, const gchar *sig, GVariant *v, gpointer d) { ui_timer(250, refresh, NULL); }

static void called(GObject *o, GAsyncResult *r, gpointer msg) {
	GError *e = NULL;
	GVariant *v = g_dbus_connection_call_finish(bus, r, &e);
	if (v) g_variant_unref(v);
	if (e && bd && msg && !strstr(e->message, "Canceled") && !strstr(e->message, "AlreadyConnected") && !strstr(e->message, "already-connected")) { // muitos fones se conectam sozinhos ao parear
		g_dbus_error_strip_remote_error(e); failed(bd->w, "Bluetooth", e->message);
	}
	g_clear_error(&e);
	refresh(NULL);
}
static void call(const char *path, const char *iface, const char *m, GVariant *args) { g_dbus_connection_call(bus, BZ, path, iface, m, args, NULL, 0, 60000, NULL, called, (gpointer)1); }
static void set(const char *path, const char *iface, const char *k, bool on) { call(path, "org.freedesktop.DBus.Properties", "Set", g_variant_new("(ssv)", iface, k, g_variant_new_boolean(on))); }
static void paired_cb(GObject *o, GAsyncResult *r, gpointer path) { // pareou: confiar (reconecta sozinho) e conectar
	GError *e = NULL;
	GVariant *v = g_dbus_connection_call_finish(bus, r, &e);
	if (v) {
		g_variant_unref(v);
		if (bd) { set(path, BZ ".Device1", "Trusted", true); call(path, BZ ".Device1", "Connect", NULL); }
	} else if (bd) { g_dbus_error_strip_remote_error(e); failed(bd->w, "Bluetooth", e->message); }
	g_clear_error(&e);
	free(path);
	refresh(NULL);
}

// ---- agente: responde aos pedidos de PIN
static const char agent_xml[] = "<node><interface name='org.bluez.Agent1'><method name='Release'/><method name='Cancel'/>"
	"<method name='RequestPinCode'><arg type='o' direction='in'/><arg type='s' direction='out'/></method>"
	"<method name='DisplayPinCode'><arg type='o' direction='in'/><arg type='s' direction='in'/></method>"
	"<method name='RequestPasskey'><arg type='o' direction='in'/><arg type='u' direction='out'/></method>"
	"<method name='DisplayPasskey'><arg type='o' direction='in'/><arg type='u' direction='in'/><arg type='q' direction='in'/></method>"
	"<method name='RequestConfirmation'><arg type='o' direction='in'/><arg type='u' direction='in'/></method>"
	"<method name='RequestAuthorization'><arg type='o' direction='in'/></method>"
	"<method name='AuthorizeService'><arg type='o' direction='in'/><arg type='s' direction='in'/></method></interface></node>";
static struct dlg *ad; // a pergunta aberta
static void answer(bool ok, const char *t) {
	GDBusMethodInvocation *i = ask_inv;
	ask_inv = NULL;
	if (!i) return;
	if (!ok) g_dbus_method_invocation_return_dbus_error(i, "org.bluez.Error.Rejected", "recusado");
	else if (ask_kind == 2) g_dbus_method_invocation_return_value(i, g_variant_new("(s)", t));
	else if (ask_kind == 3) g_dbus_method_invocation_return_value(i, g_variant_new("(u)", atoi(t)));
	else g_dbus_method_invocation_return_value(i, NULL);
}
static void ask_cb(struct dlg *d, int id) {
	if (id != ID_OK && id != ID_CANCEL) return;
	if (ask_kind) answer(id == ID_OK, dlg_get(d, F_PIN) ? dlg_get(d, F_PIN)->text : "");
	ad = NULL;
	dlg_close(d);
}
static void ask(int k, const char *text) {
	if (ad) { ask_kind = 0; ask_cb(ad, ID_CANCEL); }
	ask_kind = k;
	struct dlg *d = ad = dlg_open(bd->w, "Bluetooth", 400, k > 1 ? 130 : 110, ask_cb, NULL);
	dlg_add(d, CT_TEXT, -1, 16, 14, 270, 60, text);
	if (k > 1) dlg_add(d, CT_EDIT, F_PIN, 16, 84, 120, 22, "");
	dlg_add(d, CT_BUTTON, ID_OK, 302, 14, 84, 26, k == 1 ? _("&Yes", "&Sim") : "OK");
	if (k) dlg_add(d, CT_BUTTON, ID_CANCEL, 302, 46, 84, 26, k == 1 ? _("&No", "&Não") : _("Cancel", "Cancelar"));
}
static const char *dev_name(const char *path) { for (int i = 0; i < nds; i++) if (!strcmp(ds[i].path, path)) return ds[i].name; return "?"; }
static void agent_call(GDBusConnection *c, const gchar *s, const gchar *p, const gchar *i, const gchar *m, GVariant *v, GDBusMethodInvocation *inv, gpointer d) {
	const char *path = NULL, *str;
	guint32 u;
	char *t = NULL;
	if (g_variant_n_children(v)) g_variant_get_child(v, 0, "&o", &path);
	if (!bd) { g_dbus_method_invocation_return_dbus_error(inv, "org.bluez.Error.Rejected", "fechado"); return; }
	if (!strcmp(m, "RequestConfirmation")) {
		g_variant_get_child(v, 1, "u", &u);
		t = fmt(_("Does %s show the number %06u?", "%s está mostrando o número %06u?"), dev_name(path), u);
		answer(false, NULL); ask_inv = inv; ask(1, t);
	} else if (!strcmp(m, "RequestPinCode") || !strcmp(m, "RequestPasskey")) {
		t = fmt(_("Type the code of %s (often 0000 or 1234):", "Digite o código de %s (costuma ser 0000 ou 1234):"), dev_name(path));
		answer(false, NULL); ask_inv = inv; ask(!strcmp(m, "RequestPinCode") ? 2 : 3, t);
	} else if (!strcmp(m, "RequestAuthorization")) {
		t = fmt(_("Let %s pair with this computer?", "Deixar %s parear com este computador?"), dev_name(path));
		answer(false, NULL); ask_inv = inv; ask(1, t);
	} else if (!strncmp(m, "Display", 7)) {
		char num[16];
		if (!strcmp(m, "DisplayPinCode")) g_variant_get_child(v, 1, "&s", &str);
		else { g_variant_get_child(v, 1, "u", &u); snprintf(num, sizeof num, "%06u", u); str = num; }
		t = fmt(_("Type on %s: %s\nthen press Enter there.", "Digite em %s: %s\ne aperte Enter nele."), dev_name(path), str);
		if (!ad) ask(0, t); // DisplayPasskey se repete a cada tecla
		g_dbus_method_invocation_return_value(inv, NULL);
	} else { // Release, Cancel, AuthorizeService
		if (!strcmp(m, "Cancel")) { ask_inv = NULL; if (ad) { ask_kind = 0; ask_cb(ad, ID_CANCEL); } }
		g_dbus_method_invocation_return_value(inv, NULL);
	}
	free(t);
}
static const GDBusInterfaceVTable agent_vt = { agent_call, NULL, NULL, { 0 } };

static void unpair(void *d) { struct dev *v = bd ? cur() : NULL; if (v && adapter) call(adapter, BZ ".Adapter1", "RemoveDevice", g_variant_new("(o)", v->path)); }
static void cb(struct dlg *d, int id) {
	struct dev *v = cur();
	char *t;
	switch (id) {
	case F_LIST: buttons(); break;
	case F_ON: if (adapter) set(adapter, BZ ".Adapter1", "Powered", dlg_get(d, F_ON)->on); break;
	case F_VIS: if (adapter) set(adapter, BZ ".Adapter1", "Discoverable", dlg_get(d, F_VIS)->on); break;
	case F_SCAN: if (adapter) call(adapter, BZ ".Adapter1", scanning ? "StopDiscovery" : "StartDiscovery", NULL); break;
	case F_LIST | ID_DBL:
		if (!v) break;
		if (!v->paired) { cb(d, F_PAIR); break; } // fallthrough
	case F_CONN:
		if (!v) break;
		status(v->conn ? _("Disconnecting...", "Desconectando...") : _("Connecting...", "Conectando..."));
		call(v->path, BZ ".Device1", v->conn ? "Disconnect" : "Connect", NULL);
		break;
	case F_PAIR:
		if (!v) break;
		t = fmt(_("Pairing with %s...", "Pareando com %s..."), v->name);
		status(t);
		free(t);
		g_dbus_connection_call(bus, BZ, v->path, BZ ".Device1", "Pair", NULL, NULL, 0, 90000, NULL, paired_cb, strdup(v->path));
		break;
	case F_REMOVE:
		if (!v) break;
		t = fmt(_("Forget the device \"%s\"?", "Esquecer o aparelho \"%s\"?"), v->name);
		ui_ask(d->w, "Bluetooth", t, unpair, NULL);
		free(t);
		break;
	case ID_OK: case ID_CANCEL:
		if (scanning && adapter) call(adapter, BZ ".Adapter1", "StopDiscovery", NULL);
		answer(false, NULL);
		if (sub_id) g_dbus_connection_signal_unsubscribe(bus, sub_id);
		if (agent_id) { g_dbus_connection_call(bus, BZ, "/org/bluez", BZ ".AgentManager1", "UnregisterAgent", g_variant_new("(o)", "/w31/agent"), NULL, 0, -1, NULL, NULL, NULL); g_dbus_connection_unregister_object(bus, agent_id); }
		sub_id = agent_id = 0;
		ui_timer(-1, refresh, NULL);
		bd = NULL;
		ad = NULL;
		dlg_close(d);
		break;
	}
}
void bluetooth_open(struct uiwin *p) {
	if (bd) return;
	struct dlg *d = bd = dlg_open(p, "Bluetooth", 480, 300, cb, NULL);
	nds = 0;
	dlg_add(d, CT_CHECK, F_ON, 14, 12, 140, 19, _("&Bluetooth on", "&Bluetooth ligado"));
	dlg_add(d, CT_CHECK, F_VIS, 160, 12, 200, 19, _("&Visible to others", "&Visível para outros"));
	struct ctl *l = dlg_add(d, CT_LIST, F_LIST, 14, 40, 344, 13 * 16 + 2, "");
	l->tabs[0] = 180; l->tabs[1] = 262;
	dlg_add(d, CT_LABEL, F_STATUS, 14, 264, 340, 20, "");
	dlg_add(d, CT_BUTTON, ID_OK, 370, 12, 98, 26, _("Close", "Fechar"));
	dlg_add(d, CT_BUTTON, F_SCAN, 370, 56, 98, 26, _("&Search", "Procu&rar"));
	dlg_add(d, CT_BUTTON, F_PAIR, 370, 88, 98, 26, _("&Pair...", "&Parear..."));
	dlg_add(d, CT_BUTTON, F_CONN, 370, 120, 98, 26, _("&Connect", "&Conectar"));
	dlg_add(d, CT_BUTTON, F_REMOVE, 370, 152, 98, 26, _("&Forget...", "&Esquecer..."));
	buttons();
	if (!bus) bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL);
	if (!bus) { status(_("No system bus.", "Sem o D-Bus do sistema.")); return; }
	sub_id = g_dbus_connection_signal_subscribe(bus, BZ, NULL, NULL, NULL, NULL, 0, on_signal, NULL, NULL);
	GDBusNodeInfo *ni = g_dbus_node_info_new_for_xml(agent_xml, NULL);
	agent_id = g_dbus_connection_register_object(bus, "/w31/agent", ni->interfaces[0], &agent_vt, NULL, NULL, NULL);
	g_dbus_node_info_unref(ni);
	g_dbus_connection_call(bus, BZ, "/org/bluez", BZ ".AgentManager1", "RegisterAgent", g_variant_new("(os)", "/w31/agent", "KeyboardDisplay"), NULL, 0, -1, NULL, NULL, NULL);
	refresh(NULL);
}
