// Sistema: o que e' este computador, o nome dele e as atualizacoes.
#include <sys/statvfs.h>
#include <sys/sysinfo.h>
#include <sys/utsname.h>
#include "control.h"

enum { F_NAME = 10, F_RENAME, F_INFO, F_UPD, F_COPY, F_DISKS, F_USERS };
static void info_add(GString *s, const char *k, const char *v) { if (v && *v) g_string_append_printf(s, "%s\t%s\n", k, v); }
static char *field(const char *file, const char *key) { // "key : value" ou KEY="value"
	FILE *f = fopen(file, "re");
	char l[1024], *r = NULL;
	size_t n = strlen(key);
	while (f && !r && fgets(l, sizeof l, f)) if (!strncmp(l, key, n)) {
		char *v = l + n + strspn(l + n, " \t:=");
		v[strcspn(v, "\n")] = 0;
		if (*v == '"') { v++; v[strcspn(v, "\"")] = 0; }
		r = strdup(v);
	}
	if (f) fclose(f);
	return r;
}
static GString *collect(void) {
	GString *s = g_string_new(NULL);
	struct utsname u;
	struct sysinfo si;
	struct statvfs fs;
	char *t, *a, *b;
	info_add(s, _("System", "Sistema"), t = field("/etc/os-release", "PRETTY_NAME")); free(t);
	uname(&u);
	info_add(s, _("Kernel", "Núcleo"), u.release);
	info_add(s, _("Desktop", "Ambiente"), "W31 " W31_VERSION);
	a = read_line("/sys/class/dmi/id/sys_vendor"); b = read_line("/sys/class/dmi/id/product_name");
	t = fmt("%s %s", a ? a : "", b ? b : "");
	info_add(s, _("Model", "Modelo"), g_strstrip(t));
	free(t); free(a); free(b);
	a = field("/proc/cpuinfo", "model name");
	t = fmt("%s x %d", a ? a : u.machine, get_nprocs());
	info_add(s, _("Processor", "Processador"), t);
	free(t); free(a);
	sysinfo(&si);
	t = fmt("%.1f GB", si.totalram / 1073741824. * si.mem_unit); info_add(s, _("Memory", "Memória"), t); free(t);
	char *g = cmd_out("lspci 2>/dev/null | sed -nE 's/^[^ ]+ (VGA compatible|3D|Display) controller: (.*)/\\2/p'"), *l[8];
	int n = cmd_lines(g, l, 8);
	for (int i = 0; i < n; i++) info_add(s, i ? "" : _("Graphics", "Vídeo"), l[i]);
	free(g);
	const char *const at[] = { "/", getenv("HOME") ?: "/" };
	unsigned long id = 0;
	for (int i = 0; i < 2; i++) if (statvfs(at[i], &fs) == 0 && (!i || (fs.f_fsid != id && fs.f_fsid))) {
		id = fs.f_fsid;
		double tot = (double)fs.f_blocks * fs.f_frsize / 1e9, fr = (double)fs.f_bavail * fs.f_frsize / 1e9;
		t = fmt(_("%.0f GB free of %.0f GB", "%.0f GB livres de %.0f GB"), fr, tot);
		info_add(s, i ? _("Home folder", "Pasta pessoal") : _("Disk", "Disco"), t);
		free(t);
	}
	t = fmt(_("%ld days, %ld h %02ld min", "%ld dias, %ld h %02ld min"), si.uptime / 86400, si.uptime / 3600 % 24, si.uptime / 60 % 60);
	info_add(s, _("On for", "Ligado há"), t);
	free(t);
	return s;
}
static void renamed(struct dlg *d, int st, char *out, char *err, void *data) {
	if (st) failed(d->w, _("System", "Sistema"), err);
	else ui_message(d->w, _("System", "Sistema"), _("The computer has a new name.", "O computador tem um nome novo."));
}
static void cb(struct dlg *d, int id) {
	if (id == F_RENAME) {
		char *n = g_strstrip(dlg_get(d, F_NAME)->text);
		if (!*n) return;
		const char *const a[] = { "hostnamectl", "set-hostname", n, NULL };
		cmd_run(d, a, NULL, renamed, NULL);
	} else if (id == F_COPY) {
		GString *s = collect();
		struct clip c = { "text/plain;charset=utf-8", s->str };
		ui_copy(&c, 1);
		g_string_free(s, TRUE);
	} else if (id == F_UPD) {
		if (cmd_has("gnome-software")) spawn("gnome-software --mode=updates");
		else if (cmd_has("plasma-discover")) spawn("plasma-discover --mode update");
		else need(d->w, "Use \"sudo dnf upgrade\" in the terminal.", "Use \"sudo dnf upgrade\" no terminal.");
	} else if (id == F_DISKS) {
		if (cmd_has("gnome-disks")) spawn("gnome-disks");
		else need(d->w, "Install the package gnome-disk-utility.", "Instale o pacote gnome-disk-utility.");
	} else if (id == ID_OK || id == ID_CANCEL) dlg_close(d);
}
void system_open(struct uiwin *p) {
	struct dlg *d = dlg_open(p, _("System", "Sistema"), 540, 272, cb, NULL);
	GString *s = collect();
	char *l[32], *h = cmd_out("hostnamectl --pretty 2>/dev/null");
	int n = cmd_lines(s->str, l, 32);
	g_strstrip(h);
	dlg_add(d, CT_LABEL, -1, 14, 14, 130, 22, _("Computer &name:", "&Nome do computador:"));
	dlg_add(d, CT_EDIT, F_NAME, 150, 14, 176, 22, *h ? h : g_get_host_name());
	dlg_add(d, CT_BUTTON, F_RENAME, 334, 12, 80, 26, _("&Rename", "&Mudar"));
	dlg_add(d, CT_LIST, F_INFO, 14, 50, 400, 13 * 16 + 2, "")->tabs[0] = 100;
	dlg_items(d, F_INFO, l, n);
	dlg_add(d, CT_BUTTON, ID_OK, 428, 12, 98, 26, _("Close", "Fechar"));
	dlg_add(d, CT_BUTTON, F_UPD, 428, 60, 98, 26, _("&Updates...", "&Atualizar..."));
	dlg_add(d, CT_BUTTON, F_DISKS, 428, 92, 98, 26, _("&Disks...", "&Discos..."));
	dlg_add(d, CT_BUTTON, F_COPY, 428, 124, 98, 26, _("&Copy", "&Copiar"));
	free(h);
	g_string_free(s, TRUE);
}
