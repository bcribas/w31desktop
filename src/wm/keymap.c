// Layout do teclado, trocado com a sessao aberta: [input] xkb-layout, xkb-variant, xkb-options, xkb-model.
#include <sys/mman.h>
#include <unistd.h>
#include <xkbcommon/xkbcommon.h>
#include "wm.h"
#include "river-input-management-v1-client-protocol.h"
#include "river-xkb-config-v1-client-protocol.h"

static struct river_xkb_config_v1 *cfg;
static struct river_xkb_keymap_v1 *map, *next;
static char *want[4], *have[4]; // layout, variante, opcoes, modelo; vazio: o do sistema (XKB_DEFAULT_*)
static bool numlock, changed;   // changed: o teclado ja saiu do padrao com que o river comecou
static int cur;
static char *cur_name;
static struct kb { struct river_xkb_keyboard_v1 *k; bool virt; struct kb *next; } *kbs;

bool keymap_conf(const char *k, const char *v) {
	static const char *const name[] = { "xkb-layout", "xkb-variant", "xkb-options", "xkb-model" };
	for (int i = 0; i < 4; i++) if (!strcmp(k, name[i])) { setstr(&want[i], v); return true; }
	if (!strcmp(k, "numlock")) { numlock = !strcmp(v, "1") || !strcmp(v, "true"); return true; }
	return false;
}
void keymap_reset(void) { for (int i = 0; i < 4; i++) setstr(&want[i], NULL); numlock = false; }

static void apply(struct kb *k) {
	if (k->virt) return; // teclados virtuais (wtype, OBS...) trazem o proprio mapa
	if (map) river_xkb_keyboard_v1_set_keymap(k->k, map);
	if (numlock) river_xkb_keyboard_v1_numlock_enable(k->k);
}
static void m_ok(void *d, struct river_xkb_keymap_v1 *m) {
	if (m != next) { river_xkb_keymap_v1_destroy(m); return; } // ja pediram outro
	if (map) river_xkb_keymap_v1_destroy(map);
	map = m;
	next = NULL;
	for (struct kb *k = kbs; k; k = k->next) apply(k);
}
static void m_bad(void *d, struct river_xkb_keymap_v1 *m, const char *e) {
	fprintf(stderr, "teclado: %s\n", e);
	if (next == m) next = NULL;
	river_xkb_keymap_v1_destroy(m);
}
static const struct river_xkb_keymap_v1_listener map_l = { m_ok, m_bad };

void keymap_apply(void) { // depois de ler a configuracao
	bool same = true, any = false;
	for (int i = 0; i < 4; i++) {
		const char *a = want[i] ? want[i] : "", *b = have[i] ? have[i] : "";
		same &= !strcmp(a, b);
		any |= *a != 0;
	}
	if (!cfg) return;
	if (numlock) for (struct kb *k = kbs; k; k = k->next) if (!k->virt) river_xkb_keyboard_v1_numlock_enable(k->k);
	if (same || (!any && !changed)) return;
	changed = true;
	for (int i = 0; i < 4; i++) setstr(&have[i], want[i]);
	struct xkb_context *x = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
#define V(i) (have[i] && *have[i] ? have[i] : NULL)
	struct xkb_rule_names r = { .model = V(3), .layout = V(0), .variant = V(0) ? (have[1] ? have[1] : "") : NULL, .options = have[2] };
	struct xkb_keymap *m = x ? xkb_keymap_new_from_names(x, &r, XKB_KEYMAP_COMPILE_NO_FLAGS) : NULL;
	char *s = m ? xkb_keymap_get_as_string(m, XKB_KEYMAP_FORMAT_TEXT_V1) : NULL;
	int fd = s ? memfd_create("w31-keymap", MFD_CLOEXEC) : -1;
	size_t n = s ? strlen(s) + 1 : 0;
	if (fd >= 0 && write(fd, s, n) == (ssize_t)n) {
		next = river_xkb_config_v1_create_keymap(cfg, fd, RIVER_XKB_CONFIG_V1_KEYMAP_FORMAT_TEXT_V1);
		river_xkb_keymap_v1_add_listener(next, &map_l, NULL);
	} else fprintf(stderr, "teclado: layout invalido: %s\n", have[0] ? have[0] : "");
	if (fd >= 0) close(fd);
	free(s);
	xkb_keymap_unref(m);
	xkb_context_unref(x);
}

void keymap_layout(const char *a) { // next, prev ou o numero
	int i = !strcmp(a, "prev") ? cur - 1 : *a && strcmp(a, "next") ? atoi(a) - 1 : cur + 1, n = 1;
	const char *l = have[0] && *have[0] ? have[0] : getenv("XKB_DEFAULT_LAYOUT") ?: "";
	for (; *l; l++) n += *l == ',';
	i = (i % n + n) % n;
	for (struct kb *k = kbs; k; k = k->next) if (!k->virt) river_xkb_keyboard_v1_set_layout_by_index(k->k, i);
}
void keymap_dump(FILE *f) { // layout <atual> <quantos> <codigo> <nome>
	const char *l = have[0] && *have[0] ? have[0] : getenv("XKB_DEFAULT_LAYOUT") ?: "us", *c = l;
	int n = 1;
	for (const char *p = l; *p; p++) if (*p == ',' && n++ == cur) c = p + 1;
	if (cur_name) fprintf(f, "layout %d %d %.*s %s\n", cur + 1, n, (int)strcspn(c, ",") ?: 1, *c && *c != ',' ? c : "?", cur_name);
}

static void kb_removed(void *d, struct river_xkb_keyboard_v1 *r) {
	struct kb *b = d;
	for (struct kb **p = &kbs; *p; p = &(*p)->next) if (*p == b) { *p = b->next; break; }
	river_xkb_keyboard_v1_destroy(r);
	free(b);
}
static void kb_dev(void *d, struct river_xkb_keyboard_v1 *r, struct river_input_device_v1 *i) {
	struct kb *b = d;
	b->virt = i && device_virtual(i);
	apply(b);
}
static void kb_layout(void *d, struct river_xkb_keyboard_v1 *r, uint32_t i, const char *name) {
	if (((struct kb *)d)->virt) return;
	if ((int)i == cur && cur_name && name && !strcmp(name, cur_name)) return;
	cur = i;
	setstr(&cur_name, name);
	wm.changed = true;
}
static void nop() {}
static struct river_xkb_keyboard_v1_listener kb_l;
static void c_finished(void *d, struct river_xkb_config_v1 *c) {}
static void c_kb(void *d, struct river_xkb_config_v1 *c, struct river_xkb_keyboard_v1 *r) {
	struct kb *b = calloc(1, sizeof *b);
	b->k = r;
	b->next = kbs;
	kbs = b;
	river_xkb_keyboard_v1_add_listener(r, &kb_l, b);
}
static const struct river_xkb_config_v1_listener cfg_l = { c_finished, c_kb };
void keymap_init(struct river_xkb_config_v1 *c) {
	void (**f)(void) = (void *)&kb_l;
	for (size_t i = 0; i < sizeof kb_l / sizeof *f; i++) f[i] = (void (*)(void))nop;
	kb_l.removed = kb_removed;
	kb_l.input_device = kb_dev;
	kb_l.layout = kb_layout;
	cfg = c;
	river_xkb_config_v1_add_listener(c, &cfg_l, NULL);
	keymap_apply();
}
