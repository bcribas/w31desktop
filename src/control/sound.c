// Som: saidas, entradas, volume de cada programa e perfil da placa, pelo pactl (PipeWire ou PulseAudio).
#include "control.h"
#include "json.h"

enum { F_OUT = 10, F_OVOL, F_OMUTE, F_IN, F_IVOL, F_IMUTE, F_APPS, F_AVOL, F_AMUTE, F_TRY, F_CARD, F_PROF, F_OPCT, F_IPCT, F_APCT, F_BOOST };
struct dev { char *name, *desc; int vol, idx; bool mute; };
struct card { char *name, *desc; struct { char *id, *desc; } prof[24]; int n, cur; };
static struct dlg *sd;
static struct dev *out, *in, *apps;
static struct card cards[16];
static int nout, nin, napp, ncard;
static GSubprocess *watch;
static uint32_t moved; // nao puxar a barra da mao de quem a esta arrastando

static void devs_free(struct dev **v, int *n) { for (int i = 0; i < *n; i++) { free((*v)[i].name); free((*v)[i].desc); } free(*v); *v = NULL; *n = 0; }
static int volume(JsonNode *n) { // a media dos canais
	JsonNode *v = j_get(n, "volume");
	int t = 0, c = 0;
	if (!v || !JSON_NODE_HOLDS_OBJECT(v)) return 0;
	GList *ks = json_object_get_members(json_node_get_object(v));
	for (GList *k = ks; k; k = k->next) { t += atoi(j_str(j_get(v, k->data), "value_percent")); c++; }
	g_list_free(ks);
	return c ? (t + c / 2) / c : 0;
}
static void devs_read(JsonNode *a, struct dev **v, int *n, int kind) {
	devs_free(v, n);
	*v = calloc(j_len(a) + 1, sizeof **v);
	for (int i = 0; i < j_len(a); i++) {
		JsonNode *o = j_at(a, i), *p = j_get(o, "properties");
		const char *d = kind == 2 ? j_str(p, "application.name") : j_str(o, "description");
		if (kind == 1 && *j_str(o, "monitor_source")) continue; // o "eco" de uma saida nao e' microfone
		if (kind == 2 && !*d) d = j_str(p, "node.name");
		(*v)[(*n)++] = (struct dev){ strdup(j_str(o, "name")), strdup(d), volume(o), j_int(o, "index"), j_bool(o, "mute") };
	}
}
static void combo(int id, struct dev *v, int n, const char *cur) {
	char **t = malloc((n + 1) * sizeof *t);
	int s = n ? 0 : -1;
	for (int i = 0; i < n; i++) { t[i] = v[i].desc; if (!strcmp(v[i].name, cur)) s = i; }
	dlg_items(sd, id, t, n);
	dlg_select(sd, id, s);
	free(t);
}
static struct dev *sel(int id, struct dev *v, int n) { int s = dlg_get(sd, id)->sel; return s >= 0 && s < n ? &v[s] : NULL; }
static void show(int vol, int mute, int pct, struct dev *v) {
	char t[8] = "";
	struct ctl *k = dlg_get(sd, vol);
	if (v) { k->val = v->vol > k->max ? k->max : v->vol; snprintf(t, sizeof t, "%d%%", v->vol); }
	dlg_get(sd, mute)->on = v && v->mute;
	setstr(&dlg_get(sd, pct)->text, t);
	dlg_enable(sd, vol, v != NULL);
	dlg_enable(sd, mute, v != NULL);
}
static void sliders(void) {
	show(F_OVOL, F_OMUTE, F_OPCT, sel(F_OUT, out, nout));
	show(F_IVOL, F_IMUTE, F_IPCT, sel(F_IN, in, nin));
	show(F_AVOL, F_AMUTE, F_APCT, sel(F_APPS, apps, napp));
}
static void profs(void) {
	int s = dlg_get(sd, F_CARD)->sel;
	char *v[24];
	int n = 0;
	if (s >= 0 && s < ncard) for (; n < cards[s].n; n++) v[n] = cards[s].prof[n].desc;
	dlg_items(sd, F_PROF, v, n);
	dlg_select(sd, F_PROF, n ? cards[s].cur : -1);
}
static JsonNode *part(char **p) { // cada pactl escreveu um JSON numa linha
	char *e = *p + strcspn(*p, "\n");
	if (*e) *e++ = 0;
	JsonNode *n = json_from_string(**p ? *p : "[]", NULL);
	*p = e;
	return n ? n : json_from_string("[]", NULL);
}
static void got(struct dlg *d, int st, char *text, char *err, void *data) {
	char *p = text, *keep = sel(F_APPS, apps, napp) ? strdup(sel(F_APPS, apps, napp)->desc) : NULL;
	int kc = dlg_get(d, F_CARD)->sel;
	if (now_ms() - moved < 400) { free(keep); return; } // o proprio arrasto gerou o aviso
	JsonNode *info = part(&p), *so = part(&p), *si = part(&p), *ap = part(&p), *ca = part(&p);
	devs_read(so, &out, &nout, 0); devs_read(si, &in, &nin, 1); devs_read(ap, &apps, &napp, 2);
	for (int i = 0; i < ncard; i++) { free(cards[i].name); free(cards[i].desc); for (int j = 0; j < cards[i].n; j++) { free(cards[i].prof[j].id); free(cards[i].prof[j].desc); } }
	ncard = 0;
	for (int i = 0; i < j_len(ca) && ncard < 16; i++) {
		JsonNode *o = j_at(ca, i), *pr = j_get(o, "profiles");
		struct card *c = &cards[ncard++];
		*c = (struct card){ strdup(j_str(o, "name")), strdup(j_str(j_get(o, "properties"), "device.description")) };
		GList *ks = pr && JSON_NODE_HOLDS_OBJECT(pr) ? json_object_get_members(json_node_get_object(pr)) : NULL;
		for (GList *k = ks; k && c->n < 24; k = k->next) {
			JsonNode *q = j_get(pr, k->data);
			if (!j_bool(q, "available") && strcmp(k->data, "off")) continue;
			if (!strcmp(k->data, j_str(o, "active_profile"))) c->cur = c->n;
			c->prof[c->n].id = strdup(k->data);
			c->prof[c->n++].desc = strdup(j_str(q, "description"));
		}
		g_list_free(ks);
	}
	combo(F_OUT, out, nout, j_str(info, "default_sink_name"));
	combo(F_IN, in, nin, j_str(info, "default_source_name"));
	combo(F_APPS, apps, napp, "\1");
	for (int i = 0; i < napp; i++) if (keep && !strcmp(keep, apps[i].desc)) { dlg_select(d, F_APPS, i); break; }
	char *v[16];
	for (int i = 0; i < ncard; i++) v[i] = cards[i].desc;
	dlg_items(d, F_CARD, v, ncard);
	dlg_select(d, F_CARD, kc < 0 || kc >= ncard ? (ncard ? 0 : -1) : kc);
	profs();
	sliders();
	free(keep);
	json_node_unref(info); json_node_unref(so); json_node_unref(si); json_node_unref(ap); json_node_unref(ca);
}
static void refresh(void *x) {
	static const char *const a[] = { "sh", "-c", "for i in info 'list sinks' 'list sources' 'list sink-inputs' 'list cards'; do pactl -f json $i 2>/dev/null | tr -d '\\n'; echo; done", NULL };
	if (sd) cmd_run(sd, a, NULL, got, NULL);
}
static void line(GObject *o, GAsyncResult *r, gpointer d) { // pactl subscribe: algo mudou
	char *l = g_data_input_stream_read_line_finish(G_DATA_INPUT_STREAM(o), r, NULL, NULL);
	if (!l || !sd || !watch) { g_free(l); g_object_unref(o); return; }
	if (strstr(l, "sink") || strstr(l, "source") || strstr(l, "card") || strstr(l, "server")) ui_timer(200, refresh, NULL);
	g_free(l);
	g_data_input_stream_read_line_async(G_DATA_INPUT_STREAM(o), 0, NULL, line, NULL);
}
static void pa(const char *cmd, const char *what, const char *val) { const char *const a[] = { "pactl", cmd, what, val, NULL }; cmd_run(sd, a, NULL, NULL, NULL); }

static void cb(struct dlg *d, int id) {
	struct dev *o = sel(F_OUT, out, nout), *i = sel(F_IN, in, nin), *a = sel(F_APPS, apps, napp);
	char v[16], idx[16];
	snprintf(v, sizeof v, "%d%%", id == F_OVOL || id == F_IVOL || id == F_AVOL ? dlg_get(d, id)->val : 0);
	snprintf(idx, sizeof idx, "%d", a ? a->idx : 0);
	switch (id) {
	case F_OUT: if (o) pa("set-default-sink", o->name, NULL); sliders(); break;
	case F_IN: if (i) pa("set-default-source", i->name, NULL); sliders(); break;
	case F_APPS: sliders(); break;
	case F_OVOL: if (o) { o->vol = dlg_get(d, id)->val; pa("set-sink-volume", o->name, v); setstr(&dlg_get(d, F_OPCT)->text, v); moved = now_ms(); } break;
	case F_IVOL: if (i) { i->vol = dlg_get(d, id)->val; pa("set-source-volume", i->name, v); setstr(&dlg_get(d, F_IPCT)->text, v); moved = now_ms(); } break;
	case F_AVOL: if (a) { a->vol = dlg_get(d, id)->val; pa("set-sink-input-volume", idx, v); setstr(&dlg_get(d, F_APCT)->text, v); moved = now_ms(); } break;
	case F_OMUTE: if (o) pa("set-sink-mute", o->name, dlg_get(d, id)->on ? "1" : "0"); break;
	case F_IMUTE: if (i) pa("set-source-mute", i->name, dlg_get(d, id)->on ? "1" : "0"); break;
	case F_AMUTE: if (a) pa("set-sink-input-mute", idx, dlg_get(d, id)->on ? "1" : "0"); break;
	case F_BOOST: dlg_get(d, F_OVOL)->max = dlg_get(d, F_BOOST)->on ? 150 : 100; sliders(); break;
	case F_CARD: profs(); break;
	case F_PROF: { int c = dlg_get(d, F_CARD)->sel, p = dlg_get(d, F_PROF)->sel; if (c >= 0 && p >= 0) pa("set-card-profile", cards[c].name, cards[c].prof[p].id); break; }
	case F_TRY: spawn("f=/usr/share/sounds/freedesktop/stereo; for i in front-left front-right; do pw-play $f/audio-channel-$i.oga || paplay $f/audio-channel-$i.oga; done"); break;
	case ID_OK: case ID_CANCEL:
		if (watch) { g_subprocess_force_exit(watch); g_clear_object(&watch); }
		ui_timer(-1, refresh, NULL);
		sd = NULL;
		dlg_close(d);
		break;
	}
}
static void row(struct dlg *d, int y, const char *title, int combo_id, int vol, int mute, int pct, int h) {
	dlg_add(d, CT_GROUP, -1, 12, y, 400, h, title);
	dlg_add(d, CT_COMBO, combo_id, 24, y + 22, 376, 22, "");
	dlg_add(d, CT_LABEL, -1, 24, y + 52, 62, 19, _("Volume:", "Volume:"));
	dlg_add(d, CT_SCROLL, vol, 88, y + 52, 190, 19, "");
	dlg_add(d, CT_LABEL, pct, 286, y + 52, 44, 19, "");
	dlg_add(d, CT_CHECK, mute, 334, y + 52, 70, 19, _("Mute", "Mudo"));
}
void sound_open(struct uiwin *p) {
	if (sd) return;
	if (!cmd_has("pactl")) { need(p, "Install the package pulseaudio-utils.", "Instale o pacote pulseaudio-utils."); return; }
	struct dlg *d = sd = dlg_open(p, _("Volume", "Volume"), 520, 424, cb, NULL);
	row(d, 8, _("&Output", "&Saída"), F_OUT, F_OVOL, F_OMUTE, F_OPCT, 104);
	dlg_add(d, CT_CHECK, F_BOOST, 24, 86, 300, 19, _("Allow above &100% (may distort)", "Deixar passar de &100% (pode distorcer)"));
	row(d, 120, _("&Input", "&Entrada"), F_IN, F_IVOL, F_IMUTE, F_IPCT, 84);
	row(d, 212, _("&Programs Playing", "&Programas Tocando"), F_APPS, F_AVOL, F_AMUTE, F_APCT, 84);
	dlg_add(d, CT_GROUP, -1, 12, 304, 400, 108, _("Sound &Card", "P&laca de Som"));
	dlg_add(d, CT_LABEL, -1, 24, 328, 62, 22, _("Card:", "Placa:"));
	dlg_add(d, CT_COMBO, F_CARD, 88, 328, 312, 22, "");
	dlg_add(d, CT_LABEL, -1, 24, 362, 62, 22, _("Use as:", "Usar como:"));
	dlg_add(d, CT_COMBO, F_PROF, 88, 362, 312, 22, "");
	dlg_add(d, CT_BUTTON, ID_OK, 424, 14, 84, 26, _("Close", "Fechar"));
	dlg_add(d, CT_BUTTON, F_TRY, 424, 58, 84, 26, _("&Test", "&Testar"));
	sliders();
	refresh(NULL);
	watch = g_subprocess_new(G_SUBPROCESS_FLAGS_STDOUT_PIPE | G_SUBPROCESS_FLAGS_STDERR_SILENCE, NULL, "env", "LC_ALL=C", "pactl", "subscribe", NULL);
	if (watch) g_data_input_stream_read_line_async(g_data_input_stream_new(g_subprocess_get_stdout_pipe(watch)), 0, NULL, line, NULL);
}
