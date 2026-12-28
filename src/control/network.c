// Rede: Wi-Fi, com fio, VPN e enderecos, pelo NetworkManager. Senhas vao pelo D-Bus, nunca na linha de comando.
#include "control.h"

enum { F_WIFION = 10, F_STATUS, F_WIFI, F_CONNECT, F_FORGET, F_HIDDEN, F_HOTSPOT, F_CONS, F_UP, F_EDIT, F_IMPORT, F_MORE, F_RESCAN, F_DETAIL };
struct ap { char *ssid, *sec; int signal; bool on; char *uuid; }; // uuid: ja ha uma conexao salva
struct con { char *name, *uuid, *type, *dev, *state; };
static struct dlg *nd;
static struct ap *aps;
static struct con *cons;
static int naps, ncons;
static char *wdev;       // a placa Wi-Fi
static guint sub;
static bool busy;

static bool is_wifi(const char *t) { return !strcmp(t, "802-11-wireless") || !strcmp(t, "wifi"); }
static bool is_vpn(const char *t) { return !strcmp(t, "vpn") || !strcmp(t, "wireguard"); }
static int fields(char *l, char **v, int max) { // saida "terse" do nmcli: ':' separa e '\' protege
	int n = 0;
	char *o = l;
	v[n++] = l;
	for (char *p = l; ; p++) {
		if (*p == '\\' && p[1]) { *o++ = *++p; continue; }
		if (*p == ':' && n < max) { *o++ = 0; v[n++] = o; continue; }
		*o++ = *p;
		if (!*p) break;
	}
	return n;
}

// ---- telas
static const char *type_name(const char *t) {
	return is_wifi(t) ? "Wi-Fi" : !strcmp(t, "802-3-ethernet") ? _("Wired", "Com fio") : !strcmp(t, "wireguard") ? "WireGuard" : !strcmp(t, "vpn") ? "VPN" : !strcmp(t, "bluetooth") ? "Bluetooth" : !strcmp(t, "gsm") ? _("Mobile", "Celular") : t;
}
static struct ap *ap_sel(void) { int s = dlg_get(nd, F_WIFI)->sel; return s >= 0 && s < naps ? &aps[s] : NULL; }
static struct con *con_sel(void) { int s = dlg_get(nd, F_CONS)->sel; return s >= 0 && s < ncons ? &cons[s] : NULL; }
static void buttons(void) {
	struct ap *a = ap_sel();
	struct con *c = con_sel();
	setstr(&dlg_get(nd, F_CONNECT)->text, a && a->on ? _("&Disconnect", "&Desconectar") : _("&Connect...", "&Conectar..."));
	setstr(&dlg_get(nd, F_UP)->text, c && *c->state ? _("Dis&able", "Des&ativar") : _("&Activate", "&Ativar"));
	dlg_enable(nd, F_CONNECT, a && !busy);
	dlg_enable(nd, F_FORGET, a && a->uuid && !busy);
	dlg_enable(nd, F_HIDDEN, wdev && !busy);
	dlg_enable(nd, F_HOTSPOT, wdev && !busy);
	dlg_enable(nd, F_UP, c && !busy);
	dlg_enable(nd, F_EDIT, c != NULL);
	dlg_enable(nd, F_DETAIL, c && *c->state);
}
static void status(const char *s) { setstr(&dlg_get(nd, F_STATUS)->text, s); ui_dirty(nd->w); }
static void fill(void) {
	struct ap *a = ap_sel();
	struct con *c = con_sel();
	char *ka = a ? strdup(a->ssid) : NULL, *kc = c ? strdup(c->uuid) : NULL, **v = malloc((naps + ncons + 1) * sizeof *v);
	int sel = naps ? 0 : -1;
	(void)ka; (void)kc;
	for (int i = 0; i < naps; i++) v[i] = fmt("%s\t%d%%\t%s\t%s", aps[i].ssid, aps[i].signal, *aps[i].sec ? aps[i].sec : _("open", "aberta"), aps[i].on ? _("connected", "conectada") : aps[i].uuid ? _("saved", "salva") : "");
	dlg_items(nd, F_WIFI, v, naps);
	dlg_select(nd, F_WIFI, sel);
	for (int i = 0; i < naps; i++) free(v[i]);
	for (int i = 0; i < ncons; i++) v[i] = fmt("%s\t%s\t%s", cons[i].name, type_name(cons[i].type), !*cons[i].state ? "" : !strcmp(cons[i].state, "activated") ? _("connected", "conectada") : _("connecting...", "conectando..."));
	dlg_items(nd, F_CONS, v, ncons);
	dlg_select(nd, F_CONS, ncons ? 0 : -1);
	for (int i = 0; i < ncons; i++) free(v[i]);
	free(v); free(ka); free(kc);
}

// ---- leitura: conexoes, depois as redes ao alcance
static char *keep_ssid, *keep_uuid;
static void wifi_got(struct dlg *d, int st, char *out, char *err, void *data) {
	char *l[512], *f[8];
	int n = st ? 0 : cmd_lines(out, l, 512);
	for (int i = 0; i < naps; i++) { free(aps[i].ssid); free(aps[i].sec); free(aps[i].uuid); }
	naps = 0;
	for (int i = 0; i < n; i++) {
		if (fields(l[i], f, 5) < 5 || !*f[1]) continue; // sem nome: rede oculta
		setstr(&wdev, f[4]);
		bool on = *f[0] == '*';
		int k = 0;
		while (k < naps && strcmp(aps[k].ssid, f[1])) k++; // varios pontos de acesso da mesma rede: um so
		if (k < naps) { if (on) aps[k].on = true; if (atoi(f[2]) > aps[k].signal) aps[k].signal = atoi(f[2]); continue; }
		aps = realloc(aps, (naps + 1) * sizeof *aps);
		aps[naps++] = (struct ap){ strdup(f[1]), strdup(!strcmp(f[3], "--") ? "" : f[3]), atoi(f[2]), on, NULL };
	}
	for (int i = 1; i < naps; i++) for (int j = i; j > 0 && (aps[j].on > aps[j - 1].on || (aps[j].on == aps[j - 1].on && aps[j].signal > aps[j - 1].signal)); j--) { struct ap t = aps[j]; aps[j] = aps[j - 1]; aps[j - 1] = t; }
	for (int i = 0; i < naps; i++) for (int j = 0; j < ncons; j++) if (is_wifi(cons[j].type) && !strcmp(cons[j].name, aps[i].ssid)) { setstr(&aps[i].uuid, cons[j].uuid); break; }
	fill();
	for (int i = 0; i < naps; i++) if (keep_ssid && !strcmp(aps[i].ssid, keep_ssid)) dlg_select(d, F_WIFI, i);
	for (int i = 0; i < ncons; i++) if (keep_uuid && !strcmp(cons[i].uuid, keep_uuid)) dlg_select(d, F_CONS, i);
	if (!busy) {
		char *t = NULL;
		for (int i = 0; i < ncons && !t; i++) if (!strcmp(cons[i].state, "activated") && !is_vpn(cons[i].type)) t = fmt(_("Connected: %s (%s)", "Conectado: %s (%s)"), cons[i].name, type_name(cons[i].type));
		status(t ? t : _("Not connected", "Sem conexão"));
		free(t);
	}
	buttons();
}
static void cons_got(struct dlg *d, int st, char *out, char *err, void *data) {
	char *l[512], *f[8];
	if (st) { status(*err ? err : _("NetworkManager is not answering.", "O NetworkManager não respondeu.")); return; }
	int n = cmd_lines(out, l, 512);
	for (int i = 0; i < ncons; i++) { free(cons[i].name); free(cons[i].uuid); free(cons[i].type); free(cons[i].dev); free(cons[i].state); }
	ncons = 0;
	for (int k = 0; k < 2; k++) for (int i = 0; i < n; i++) { // ativas primeiro
		char *c = strdup(l[i]);
		if (fields(c, f, 5) == 5 && strcmp(f[2], "loopback") && strcmp(f[2], "bridge") && strcmp(f[2], "tun") && (*f[4] != 0) == !k) {
			cons = realloc(cons, (ncons + 1) * sizeof *cons);
			cons[ncons++] = (struct con){ strdup(f[0]), strdup(f[1]), strdup(f[2]), strdup(f[3]), strdup(f[4]) };
		}
		free(c);
	}
	static const char *const w[] = { "nmcli", "-t", "-f", "IN-USE,SSID,SIGNAL,SECURITY,DEVICE", "device", "wifi", "list", "--rescan", "no", NULL };
	cmd_run(d, w, NULL, wifi_got, NULL);
}
static void radio_got(struct dlg *d, int st, char *out, char *err, void *data) { dlg_get(d, F_WIFION)->on = !strncmp(out, "enabled", 7); ui_dirty(d->w); }
static void refresh(void *x) {
	static const char *const a[] = { "nmcli", "-t", "-f", "NAME,UUID,TYPE,DEVICE,STATE", "connection", "show", "--order", "active:name", NULL };
	static const char *const r[] = { "nmcli", "radio", "wifi", NULL };
	if (!nd) return;
	struct ap *p = ap_sel();
	struct con *c = con_sel();
	setstr(&keep_ssid, p ? p->ssid : NULL);
	setstr(&keep_uuid, c ? c->uuid : NULL);
	cmd_run(nd, r, NULL, radio_got, NULL);
	cmd_run(nd, a, NULL, cons_got, NULL);
}
static void nm_signal(GDBusConnection *b, const gchar *s, const gchar *path, const gchar *i, const gchar *sig, GVariant *p, gpointer d) { ui_timer(400, refresh, NULL); }

// ---- acoes
static void acted(struct dlg *d, int st, char *out, char *err, void *data) {
	busy = false;
	if (st) failed(d->w, _("Network", "Rede"), *err ? err : out);
	refresh(NULL);
}
static void act(const char *msg, const char *const argv[]) { busy = true; status(msg); buttons(); cmd_run(nd, argv, NULL, acted, NULL); }

// Uma conexao nova: o NetworkManager guarda; se nao conectar, e' apagada e a senha pedida de novo.
struct wifi { char *ssid, *user, *pass; enum { SEC_OPEN, SEC_PSK, SEC_SAE, SEC_WEP, SEC_EAP } sec; bool hidden, ap; char uuid[40]; };
static struct wifi want;
static void ask_open(const char *ssid, int sec, bool hidden, bool hotspot, const char *why);
static void joined(struct dlg *d, int st, char *out, char *err, void *data) {
	busy = false;
	if (st) {
		const char *const del[] = { "nmcli", "connection", "delete", "uuid", want.uuid, NULL };
		cmd_run(d, del, NULL, NULL, NULL);
		if (want.sec != SEC_OPEN && !want.ap && !d->child) ask_open(want.ssid, want.sec, want.hidden, false, _("It did not connect. Check the password.", "Não conectou. Confira a senha."));
		else failed(d->w, _("Network", "Rede"), err);
	}
	refresh(NULL);
}
static void added(GObject *o, GAsyncResult *r, gpointer x) {
	GError *e = NULL;
	GVariant *v = g_dbus_connection_call_finish(G_DBUS_CONNECTION(o), r, &e);
	if (v) g_variant_unref(v);
	if (nd && e) { busy = false; failed(nd->w, _("Network", "Rede"), e->message); refresh(NULL); }
	else if (nd) {
		const char *const up[] = { "nmcli", "--wait", "40", "connection", "up", "uuid", want.uuid, NULL };
		cmd_run(nd, up, NULL, joined, NULL);
	}
	g_clear_error(&e);
}
static void join(void) {
	GDBusConnection *bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL);
	if (!bus) return;
	char *uu = g_uuid_string_random();
	snprintf(want.uuid, sizeof want.uuid, "%s", uu);
	g_free(uu);
	GVariantBuilder all, c, w, s, x, i4, i6;
	g_variant_builder_init(&all, G_VARIANT_TYPE("a{sa{sv}}"));
#define SEC(b) g_variant_builder_init(&b, G_VARIANT_TYPE("a{sv}"))
#define STR(b, k, v) g_variant_builder_add(&b, "{sv}", k, g_variant_new_string(v))
	SEC(c); STR(c, "id", want.ssid); STR(c, "uuid", want.uuid); STR(c, "type", "802-11-wireless");
	if (want.ap) g_variant_builder_add(&c, "{sv}", "autoconnect", g_variant_new_boolean(FALSE));
	SEC(w); g_variant_builder_add(&w, "{sv}", "ssid", g_variant_new_fixed_array(G_VARIANT_TYPE_BYTE, want.ssid, strlen(want.ssid), 1));
	STR(w, "mode", want.ap ? "ap" : "infrastructure");
	if (want.hidden) g_variant_builder_add(&w, "{sv}", "hidden", g_variant_new_boolean(TRUE));
	g_variant_builder_add(&all, "{sa{sv}}", "connection", &c);
	g_variant_builder_add(&all, "{sa{sv}}", "802-11-wireless", &w);
	if (want.sec != SEC_OPEN) {
		SEC(s);
		if (want.sec == SEC_WEP) { STR(s, "key-mgmt", "none"); STR(s, "wep-key0", want.pass); }
		else if (want.sec == SEC_EAP) STR(s, "key-mgmt", "wpa-eap");
		else { STR(s, "key-mgmt", want.sec == SEC_SAE ? "sae" : "wpa-psk"); STR(s, "psk", want.pass); }
		g_variant_builder_add(&all, "{sa{sv}}", "802-11-wireless-security", &s);
		if (want.sec == SEC_EAP) {
			const char *eap[] = { "peap", NULL };
			SEC(x);
			g_variant_builder_add(&x, "{sv}", "eap", g_variant_new_strv(eap, 1));
			STR(x, "identity", want.user); STR(x, "password", want.pass); STR(x, "phase2-auth", "mschapv2");
			g_variant_builder_add(&x, "{sv}", "system-ca-certs", g_variant_new_boolean(FALSE));
			g_variant_builder_add(&all, "{sa{sv}}", "802-1x", &x);
		}
	}
	SEC(i4); STR(i4, "method", want.ap ? "shared" : "auto");
	SEC(i6); STR(i6, "method", want.ap ? "disabled" : "auto");
	g_variant_builder_add(&all, "{sa{sv}}", "ipv4", &i4);
	g_variant_builder_add(&all, "{sa{sv}}", "ipv6", &i6);
	busy = true;
	char *t = fmt(want.ap ? _("Starting %s...", "Ligando %s...") : _("Connecting to %s...", "Conectando a %s..."), want.ssid);
	status(t);
	free(t);
	buttons();
	g_dbus_connection_call(bus, "org.freedesktop.NetworkManager", "/org/freedesktop/NetworkManager/Settings", "org.freedesktop.NetworkManager.Settings", "AddConnection",
		g_variant_new("(a{sa{sv}})", &all), NULL, G_DBUS_CALL_FLAGS_NONE, -1, NULL, added, NULL);
	g_object_unref(bus);
}

enum { W_NAME = 50, W_SEC, W_USER, W_PASS, W_SHOW };
struct ask { bool hidden, hotspot; };
static void ask_sec(struct dlg *d) {
	int s = dlg_get(d, W_SEC)->sel;
	dlg_enable(d, W_PASS, s != SEC_OPEN);
	dlg_enable(d, W_USER, s == SEC_EAP);
}
static void ask_cb(struct dlg *d, int id) {
	struct ask *a = d->data;
	if (id == W_SEC) ask_sec(d);
	if (id == W_SHOW) { dlg_get(d, W_PASS)->secret = !dlg_get(d, W_SHOW)->on; ui_dirty(d->w); }
	if (id != ID_OK && id != ID_CANCEL) return;
	const char *ssid = dlg_get(d, W_NAME)->text, *pass = dlg_get(d, W_PASS)->text;
	int sec = dlg_get(d, W_SEC)->sel, n = strlen(pass);
	if (id == ID_OK) {
		if (!*ssid || strlen(ssid) > 32) { ui_message(d->w, _("Network", "Rede"), _("Type the name of the network.", "Digite o nome da rede.")); return; }
		if ((sec == SEC_PSK && (n < 8 || n > 64)) || (sec != SEC_OPEN && !n)) { ui_message(d->w, _("Network", "Rede"), _("The password must have 8 characters or more.", "A senha precisa ter 8 caracteres ou mais.")); return; }
		setstr(&want.ssid, ssid); setstr(&want.pass, pass); setstr(&want.user, dlg_get(d, W_USER)->text);
		want.sec = sec; want.hidden = a->hidden; want.ap = a->hotspot;
	}
	free(a);
	d->data = NULL;
	dlg_close(d);
	if (id == ID_OK) join();
}
static void ask_open(const char *ssid, int sec, bool hidden, bool hotspot, const char *why) {
	struct ask *a = malloc(sizeof *a);
	*a = (struct ask){ hidden, hotspot };
	struct dlg *d = dlg_open(nd->w, hotspot ? _("Hotspot", "Ponto de Acesso") : _("Connect to Wi-Fi", "Conectar ao Wi-Fi"), 420, 214, ask_cb, a);
	bool fixed = *ssid && !hidden && !hotspot;
	dlg_add(d, CT_LABEL, -1, 14, 14, 90, 22, _("&Network:", "&Rede:"));
	dlg_add(d, CT_EDIT, W_NAME, 106, 14, 200, 22, ssid)->dis = fixed;
	dlg_add(d, CT_LABEL, -1, 14, 46, 90, 22, _("&Security:", "&Segurança:"));
	dlg_add(d, CT_COMBO, W_SEC, 106, 46, 200, 22, "");
	char *v[] = { _("None (open)", "Nenhuma (aberta)"), "WPA/WPA2", "WPA3", "WEP", _("Enterprise (eduroam...)", "Empresarial (eduroam...)") };
	dlg_items(d, W_SEC, v, hotspot ? 2 : 5);
	dlg_select(d, W_SEC, sec);
	dlg_add(d, CT_LABEL, W_USER, 14, 78, 90, 22, _("&User:", "&Usuário:"));
	dlg_add(d, CT_EDIT, W_USER, 106, 78, 200, 22, want.ssid && !strcmp(want.ssid, ssid) && want.user ? want.user : "");
	dlg_add(d, CT_LABEL, W_PASS, 14, 110, 90, 22, _("&Password:", "Sen&ha:"));
	struct ctl *p = dlg_add(d, CT_EDIT, W_PASS, 106, 110, 200, 22, "");
	p->secret = true;
	dlg_add(d, CT_CHECK, W_SHOW, 106, 138, 200, 19, _("S&how password", "&Mostrar a senha"));
	dlg_add(d, CT_TEXT, -1, 14, 170, 300, 34, why ? why : "");
	dlg_okcancel(d, 322, 14);
	if (fixed) d->focus = p - d->c;
	if (fixed && sec == SEC_EAP) d->focus = dlg_get(d, W_USER) - d->c;
	ask_sec(d);
}
static int sec_of(const char *s) { return !*s ? SEC_OPEN : strstr(s, "802.1X") ? SEC_EAP : strstr(s, "WPA1") || strstr(s, "WPA2") ? SEC_PSK : strstr(s, "WPA3") ? SEC_SAE : strstr(s, "WEP") ? SEC_WEP : SEC_PSK; }

// ---- enderecos de uma conexao
enum { E_AUTO = 60, E_M4, E_IP, E_GW, E_DNS, E_M6, E_MET, E_MAC };
struct edit { char *uuid; };
static const char *const m4[] = { "auto", "manual", "link-local", "shared", "disabled" };
static const char *const m6[] = { "auto", "dhcp", "link-local", "disabled" };
static void edit_en(struct dlg *d) { bool man = dlg_get(d, E_M4)->sel == 1; dlg_enable(d, E_IP, man); dlg_enable(d, E_GW, man); }
static void edit_up(struct dlg *d, int st, char *out, char *err, void *data) { if (st) failed(d->w, _("Network", "Rede"), err); refresh(NULL); }
static char *up_uuid;
static void edited(struct dlg *d, int st, char *out, char *err, void *data) {
	if (st) { failed(d->w, _("Network", "Rede"), err); return; }
	for (int i = 0; i < ncons; i++) if (!strcmp(cons[i].uuid, up_uuid) && *cons[i].state) { // em uso: reconecta para valer
		const char *const up[] = { "nmcli", "--wait", "30", "connection", "up", "uuid", up_uuid, NULL };
		cmd_run(d, up, NULL, edit_up, NULL);
		return;
	}
}
static void edit_cb(struct dlg *d, int id) {
	struct edit *e = d->data;
	if (id == E_M4) edit_en(d);
	if (id != ID_OK && id != ID_CANCEL) return;
	if (id == ID_OK) {
		int s4 = dlg_get(d, E_M4)->sel;
		char *ip = g_strstrip(dlg_get(d, E_IP)->text), *gw = g_strstrip(dlg_get(d, E_GW)->text), *dns = g_strdelimit(g_strstrip(dlg_get(d, E_DNS)->text), " ;", ',');
		if (s4 == 1 && !strchr(ip, '/')) { ui_message(d->w, _("Network", "Rede"), _("Type the address with its mask, as in 192.168.0.10/24.", "Digite o endereço com a máscara, como 192.168.0.10/24.")); return; }
		const char *argv[] = { "nmcli", "connection", "modify", "uuid", e->uuid, "connection.autoconnect", dlg_get(d, E_AUTO)->on ? "yes" : "no", "connection.metered", dlg_get(d, E_MET)->on ? "yes" : "unknown",
			"ipv4.dns", dns, "ipv4.ignore-auto-dns", *dns ? "yes" : "no", "ipv6.method", m6[dlg_get(d, E_M6)->sel],
			"ipv4.method", m4[s4], "ipv4.addresses", s4 == 1 ? ip : "", "ipv4.gateway", s4 == 1 ? gw : "", NULL };
		setstr(&up_uuid, e->uuid);
		cmd_run(nd, argv, NULL, edited, NULL);
	}
	free(e->uuid);
	free(e);
	d->data = NULL;
	dlg_close(d);
}
static void edit_got(struct dlg *nw, int st, char *out, char *err, void *data) {
	struct edit *e = data;
	char *l[16], *f[2], *v[8] = { "", "", "", "", "", "", "" };
	static const char *const k[] = { "connection.id", "connection.autoconnect", "connection.metered", "ipv4.method", "ipv4.addresses", "ipv4.gateway", "ipv4.dns", "ipv6.method" };
	if (st || nw->child) { if (st) failed(nw->w, _("Network", "Rede"), err); free(e->uuid); free(e); return; }
	for (int i = 0; i < 8; i++) v[i] = "";
	int n = cmd_lines(out, l, 16);
	for (int i = 0; i < n; i++) if (fields(l[i], f, 2) == 2) for (int j = 0; j < 8; j++) if (!strcmp(f[0], k[j]) && strcmp(f[1], "--")) v[j] = f[1];
	char *t = fmt(_("Settings of %s", "Configuração de %s"), v[0]);
	struct dlg *d = dlg_open(nw->w, t, 440, 290, edit_cb, e);
	free(t);
	int s = 0;
	char *a4[] = { _("Automatic (DHCP)", "Automático (DHCP)"), "Manual", _("Local network only", "Só rede local"), _("Shared with other computers", "Compartilhada com outros"), _("Off", "Desligado") }, *a6[] = { _("Automatic", "Automático"), "DHCP", _("Local network only", "Só rede local"), _("Off", "Desligado") };
	dlg_add(d, CT_CHECK, E_AUTO, 14, 12, 300, 19, _("&Connect automatically", "&Conectar automaticamente"))->on = !strcmp(v[1], "yes");
	dlg_add(d, CT_CHECK, E_MET, 14, 34, 300, 19, _("&Metered: limit background data", "Conexão li&mitada: economizar dados"))->on = !strcmp(v[2], "yes");
	dlg_add(d, CT_GROUP, -1, 12, 60, 316, 156, "IPv4");
	dlg_add(d, CT_LABEL, -1, 24, 82, 84, 22, _("M&ethod:", "M&étodo:"));
	dlg_add(d, CT_COMBO, E_M4, 110, 82, 206, 22, "");
	dlg_items(d, E_M4, a4, 5);
	for (int i = 0; i < 5; i++) if (!strcmp(v[3], m4[i])) s = i;
	dlg_select(d, E_M4, s);
	dlg_add(d, CT_LABEL, E_IP, 24, 114, 84, 22, _("&Address:", "&Endereço:"));
	dlg_add(d, CT_EDIT, E_IP, 110, 114, 206, 22, v[4]);
	dlg_add(d, CT_LABEL, E_GW, 24, 146, 84, 22, _("&Gateway:", "&Roteador:"));
	dlg_add(d, CT_EDIT, E_GW, 110, 146, 206, 22, v[5]);
	dlg_add(d, CT_LABEL, -1, 24, 178, 84, 22, "&DNS:");
	dlg_add(d, CT_EDIT, E_DNS, 110, 178, 206, 22, v[6]);
	dlg_add(d, CT_LABEL, -1, 24, 234, 84, 22, "IPv&6:");
	dlg_add(d, CT_COMBO, E_M6, 110, 234, 206, 22, "");
	dlg_items(d, E_M6, a6, 4);
	s = 0;
	for (int i = 0; i < 4; i++) if (!strcmp(v[7], m6[i])) s = i;
	dlg_select(d, E_M6, s);
	dlg_okcancel(d, 342, 14);
	edit_en(d);
}
static void edit_open(const char *uuid) {
	struct edit *e = malloc(sizeof *e);
	e->uuid = strdup(uuid);
	const char *const a[] = { "nmcli", "-t", "-f", "connection.id,connection.autoconnect,connection.metered,ipv4.method,ipv4.addresses,ipv4.gateway,ipv4.dns,ipv6.method", "connection", "show", "uuid", uuid, NULL };
	cmd_run(nd, a, NULL, edit_got, e);
}
static void detail_got(struct dlg *d, int st, char *out, char *err, void *data) {
	char *l[64], *f[2];
	int n = cmd_lines(out, l, 64);
	GString *t = g_string_new(NULL);
	static const char *const k[][3] = { { "GENERAL.DEVICE", "Device", "Placa" }, { "GENERAL.HWADDR", "Hardware address", "Endereço físico" }, { "CAPABILITIES.SPEED", "Speed", "Velocidade" }, { "IP4.ADDRESS", "IPv4 address", "Endereço IPv4" }, { "IP4.GATEWAY", "Gateway", "Roteador" }, { "IP4.DNS", "DNS", "DNS" }, { "IP6.ADDRESS", "IPv6 address", "Endereço IPv6" } };
	for (int i = 0; i < n; i++) if (fields(l[i], f, 2) == 2 && *f[1]) for (size_t j = 0; j < sizeof k / sizeof *k; j++) if (!strncmp(f[0], k[j][0], strlen(k[j][0]))) g_string_append_printf(t, "%s%s: %s", t->len ? "\n" : "", _(k[j][1], k[j][2]), f[1]);
	if (!d->child) ui_message(d->w, _("Connection Details", "Detalhes da Conexão"), t->len ? t->str : err);
	g_string_free(t, TRUE);
}

static void vpn_picked(const char *path, void *d) {
	if (!nd) return;
	const char *ext = strrchr(path, '.');
	const char *const a[] = { "nmcli", "connection", "import", "type", ext && !strcmp(ext, ".conf") ? "wireguard" : "openvpn", "file", path, NULL };
	act(_("Importing...", "Importando..."), a);
}
static void forget(void *d) {
	struct ap *a = nd ? ap_sel() : NULL;
	if (!a || !a->uuid) return;
	const char *const v[] = { "nmcli", "connection", "delete", "uuid", a->uuid, NULL };
	act(_("Forgetting...", "Esquecendo..."), v);
}
static void rescan(void) {
	static const char *const a[] = { "nmcli", "device", "wifi", "rescan", NULL };
	cmd_run(nd, a, NULL, NULL, NULL);
	ui_timer(3000, refresh, NULL);
}
static void cb(struct dlg *d, int id) {
	struct ap *a = ap_sel();
	struct con *c = con_sel();
	char *t;
	switch (id) {
	case F_WIFI: case F_CONS: buttons(); break;
	case F_WIFION: {
		const char *const v[] = { "nmcli", "radio", "wifi", dlg_get(d, F_WIFION)->on ? "on" : "off", NULL };
		act(_("Please wait...", "Aguarde..."), v);
		if (dlg_get(d, F_WIFION)->on) ui_timer(4000, refresh, NULL);
		break;
	}
	case F_WIFI | ID_DBL: case F_CONNECT:
		if (!a || busy) break;
		if (a->on) { const char *const v[] = { "nmcli", "device", "disconnect", wdev, NULL }; act(_("Disconnecting...", "Desconectando..."), v); }
		else if (a->uuid) { const char *const v[] = { "nmcli", "--wait", "40", "connection", "up", "uuid", a->uuid, NULL }; act(_("Connecting...", "Conectando..."), v); }
		else if (sec_of(a->sec) == SEC_OPEN) { setstr(&want.ssid, a->ssid); want.sec = SEC_OPEN; want.hidden = want.ap = false; join(); }
		else ask_open(a->ssid, sec_of(a->sec), false, false, NULL);
		break;
	case F_FORGET:
		if (!a) break;
		t = fmt(_("Forget the network \"%s\" and its password?", "Esquecer a rede \"%s\" e a senha dela?"), a->ssid);
		ui_ask(d->w, _("Network", "Rede"), t, forget, NULL);
		free(t);
		break;
	case F_HIDDEN: ask_open("", SEC_PSK, true, false, NULL); break;
	case F_HOTSPOT: ask_open(g_get_host_name(), SEC_PSK, false, true, _("Other devices will use this computer's connection.", "Outros aparelhos usam a conexão deste computador.")); break;
	case F_RESCAN: if (wdev) rescan(); refresh(NULL); break;
	case F_CONS | ID_DBL: case F_EDIT: if (c) edit_open(c->uuid); break;
	case F_UP:
		if (!c) break;
		{ const char *const v[] = { "nmcli", "--wait", "40", "connection", *c->state ? "down" : "up", "uuid", c->uuid, NULL }; act(_("Please wait...", "Aguarde..."), v); }
		break;
	case F_DETAIL:
		if (!c || !*c->dev) break;
		{ const char *const v[] = { "nmcli", "-t", "device", "show", c->dev, NULL }; cmd_run(d, v, NULL, detail_got, NULL); }
		break;
	case F_IMPORT: file_open(d->w, _("Import VPN", "Importar VPN"), NULL, _("VPN files (*.conf;*.ovpn)", "Arquivos de VPN (*.conf;*.ovpn)"), "*.conf;*.ovpn", vpn_picked, NULL); break;
	case F_MORE:
		if (cmd_has("nm-connection-editor")) spawn("nm-connection-editor");
		else need(d->w, "Install the package nm-connection-editor for the detailed editor.", "Instale o pacote nm-connection-editor para o editor detalhado.");
		break;
	case ID_OK: case ID_CANCEL:
		if (sub) { GDBusConnection *b = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL); if (b) { g_dbus_connection_signal_unsubscribe(b, sub); g_object_unref(b); } sub = 0; }
		ui_timer(-1, refresh, NULL);
		nd = NULL;
		busy = false;
		dlg_close(d);
		break;
	}
}
void network_open(struct uiwin *p) {
	if (nd) return;
	if (!cmd_has("nmcli")) { need(p, "NetworkManager is not installed.", "O NetworkManager não está instalado."); return; }
	struct dlg *d = nd = dlg_open(p, _("Network", "Rede"), 600, 452, cb, NULL);
	struct ctl *c;
	naps = ncons = 0;
	dlg_add(d, CT_LABEL, F_STATUS, 14, 10, 330, 20, _("Reading...", "Lendo..."));
	dlg_add(d, CT_CHECK, F_WIFION, 350, 10, 110, 19, _("&Wi-Fi on", "&Wi-Fi ligado"));
	dlg_add(d, CT_GROUP, -1, 12, 34, 456, 204, _("Wi-Fi &Networks", "Redes Wi-F&i"));
	c = dlg_add(d, CT_LIST, F_WIFI, 22, 54, 436, 10 * 16 + 2, "");
	c->tabs[0] = 196; c->tabs[1] = 240; c->tabs[2] = 340;
	dlg_add(d, CT_GROUP, -1, 12, 246, 456, 192, _("Wired, VPN and Saved C&onnections", "Com Fio, VPN e Conexões Sa&lvas"));
	c = dlg_add(d, CT_LIST, F_CONS, 22, 266, 436, 10 * 16 + 2, "");
	c->tabs[0] = 220; c->tabs[1] = 320;
	dlg_add(d, CT_BUTTON, ID_OK, 480, 10, 108, 26, _("Close", "Fechar"));
	dlg_add(d, CT_BUTTON, F_CONNECT, 480, 54, 108, 26, _("&Connect...", "&Conectar..."));
	dlg_add(d, CT_BUTTON, F_FORGET, 480, 84, 108, 26, _("&Forget...", "&Esquecer..."));
	dlg_add(d, CT_BUTTON, F_HIDDEN, 480, 114, 108, 26, _("&Hidden...", "&Oculta..."));
	dlg_add(d, CT_BUTTON, F_HOTSPOT, 480, 144, 108, 26, _("Hot&spot...", "Co&mpartilhar..."));
	dlg_add(d, CT_BUTTON, F_RESCAN, 480, 174, 108, 26, _("&Refresh", "Atuali&zar"));
	dlg_add(d, CT_BUTTON, F_UP, 480, 266, 108, 26, _("&Activate", "&Ativar"));
	dlg_add(d, CT_BUTTON, F_EDIT, 480, 296, 108, 26, _("Addr&esses...", "E&ndereços..."));
	dlg_add(d, CT_BUTTON, F_DETAIL, 480, 326, 108, 26, _("De&tails...", "De&talhes..."));
	dlg_add(d, CT_BUTTON, F_IMPORT, 480, 356, 108, 26, _("&Import VPN...", "Impo&rtar VPN..."));
	dlg_add(d, CT_BUTTON, F_MORE, 480, 386, 108, 26, _("Ad&vanced...", "A&vançado..."));
	buttons();
	GDBusConnection *b = g_bus_get_sync(G_BUS_TYPE_SYSTEM, NULL, NULL);
	if (b) { sub = g_dbus_connection_signal_subscribe(b, "org.freedesktop.NetworkManager", NULL, NULL, NULL, NULL, G_DBUS_SIGNAL_FLAGS_NONE, nm_signal, NULL, NULL); g_object_unref(b); }
	refresh(NULL);
	rescan();
}
