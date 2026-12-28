// Icones e sons originais do Windows 3.1, tirados da copia do proprio usuario: a pasta WINDOWS, os disquetes de instalacao,
// as imagens deles ou um .zip/.7z/.iso com isso dentro. Nada vem no pacote. Ficam em ~/.local/share/w31/win31, com os nomes de fabrica.
// A leitura roda num processo a parte ("w31-control --import pasta"), e nenhum programa encontrado e' executado.
#include <dirent.h>
#include <ftw.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include "control.h"
#include "winres.h"

enum { MAXFILE = 16 << 20, MAXWAV = 4 << 20, MAXKEEP = 800, MAXSEEN = 60000 };
static int icons, files, sounds, seen;
static time_t until;
static char *dest;

static uint32_t le16(const uint8_t *p) { return p[0] | p[1] << 8; }
static uint32_t le32(const uint8_t *p) { return le16(p) | le16(p + 2) << 16; }

static void keep(const char *name, const uint8_t *d, size_t n, int nicons) {
	char base[64] = "", *p;
	size_t k = 0;
	for (const char *s = name; *s && k < 40; s++) base[k++] = g_ascii_isalnum(*s) || strchr("._-~!$", *s) ? g_ascii_toupper(*s) : '_';
	if (!k || *base == '.' || files + sounds >= MAXKEEP) return;
	for (int i = 1; i < 10; i++) { // mesmo nome e outro conteudo (duas versoes do Windows): guarda os dois
		char *dot = strrchr(base, '.');
		p = i == 1 ? fmt("%s/%s", dest, base) : fmt("%s/%.*s-%d%s", dest, (int)(dot ? dot - base : (int)k), base, i, dot ? dot : "");
		size_t m = 0;
		uint8_t *old = winres_read(p, MAXFILE, &m);
		if (!old) break;
		bool same = m == n && !memcmp(old, d, n);
		free(old);
		if (same) { if (nicons) { files++; icons += nicons; } else sounds++; free(p); return; }
		free(p);
		p = NULL;
	}
	if (!p) return;
	char *t = fmt("%s.novo", p);
	FILE *f = fopen(t, "we");
	bool ok = f && fwrite(d, 1, n, f) == n;
	if (f) ok = fclose(f) == 0 && ok;
	if (ok && rename(t, p) == 0) { if (nicons) { files++; icons += nicons; } else sounds++; }
	else unlink(t);
	free(t); free(p);
}
static void item(const char *name, const uint8_t *d, size_t n, int depth);

// ---- imagem de disquete: FAT12 ou FAT16, com as pastas
struct fat { const uint8_t *d; size_t n; uint32_t bpc, fat, data, nclus; bool f16; };
static uint32_t next(struct fat *f, uint32_t c) {
	size_t o = f->fat + (f->f16 ? c * 2 : c + c / 2);
	if (o + 2 > f->n) return 0xFFFF;
	uint32_t v = le16(f->d + o);
	if (f->f16) return v;
	v = c & 1 ? v >> 4 : v & 0xFFF;
	return v >= 0xFF7 ? 0xFFFF : v;
}
static uint8_t *chain(struct fat *f, uint32_t c, size_t max, size_t *got) {
	size_t cap = 0;
	uint8_t *r = NULL;
	*got = 0;
	for (uint32_t k = 0; c >= 2 && c < f->nclus + 2 && k <= f->nclus && *got < max; k++, c = next(f, c)) {
		size_t o = f->data + (size_t)(c - 2) * f->bpc, len = f->bpc;
		if (o >= f->n) break;
		if (len > f->n - o) len = f->n - o;
		if (len > max - *got) len = max - *got;
		if (*got + len > cap) r = realloc(r, cap = (*got + len) * 2);
		memcpy(r + *got, f->d + o, len);
		*got += len;
	}
	return r;
}
static void fatdir(struct fat *f, const uint8_t *e, size_t n, int depth) {
	for (; n >= 32 && *e; e += 32, n -= 32) {
		if (*e == 0xE5 || e[11] & 8 || *e == '.') continue; // apagado, rotulo ou nome longo, "." e ".."
		char name[13];
		int k = 0;
		for (int i = 0; i < 8 && e[i] != ' '; i++) name[k++] = e[i];
		if (e[8] != ' ') { name[k++] = '.'; for (int i = 8; i < 11 && e[i] != ' '; i++) name[k++] = e[i]; }
		name[k] = 0;
		bool dir = e[11] & 16;
		size_t size = le32(e + 28), got;
		if (dir ? depth > 6 : !size || size > MAXFILE) continue;
		uint8_t *c = chain(f, le16(e + 26), dir ? 1 << 20 : size, &got);
		if (c && dir) fatdir(f, c, got, depth + 1);
		else if (c) item(name, c, got, depth + 1);
		free(c);
	}
}
static bool floppy(const uint8_t *d, size_t n, int depth) {
	if (n < 160 * 1024 || n > 40 << 20 || (d[0] != 0xEB && d[0] != 0xE9) || le16(d + 11) != 512) return false;
	uint32_t spc = d[13], res = le16(d + 14), nf = d[16], root = le16(d + 17), tot = le16(d + 19) ? le16(d + 19) : le32(d + 32), sf = le16(d + 22);
	if (!spc || spc & (spc - 1) || !res || !nf || nf > 2 || !root || !sf || !tot) return false;
	struct fat f = { d, n, spc * 512, res * 512, 0, 0, false };
	size_t r = (size_t)(res + nf * sf) * 512, rl = (size_t)root * 32;
	f.data = r + rl;
	if (f.data >= n || tot <= f.data / 512) return false;
	f.nclus = (tot - f.data / 512) / spc;
	f.f16 = f.nclus >= 4085;
	fatdir(&f, d + r, rl, depth);
	return true;
}

static void item(const char *name, const uint8_t *d, size_t n, int depth) {
	size_t m;
	char last;
	if (depth > 12 || n < 16 || time(NULL) > until) return;
	uint8_t *x = winres_expand(d, n, &m, &last);
	if (x) { // NOME.EX_: a letra que falta vem no cabecalho; se nao veio, pelo conteudo
		char *nn = strdup(name), *u = nn + strlen(nn) - 1;
		if (*u == '_') {
			const char *dot = strrchr(nn, '.');
			if (last) *u = last;
			else *u = dot && !strncasecmp(dot, ".wa", 3) ? 'V' : dot && !strncasecmp(dot, ".dl", 3) ? 'L' : dot && !strncasecmp(dot, ".cp", 3) ? 'L' : dot && !strncasecmp(dot, ".ic", 3) ? 'O' : dot && !strncasecmp(dot, ".sc", 3) ? 'R' : 'E';
		}
		item(nn, x, m, depth + 1);
		free(nn); free(x);
	} else if (!memcmp(d, "RIFF", 4) && !memcmp(d + 8, "WAVE", 4)) {
		const char *e = strrchr(name, '.');
		if (n <= MAXWAV && e && !strcasecmp(e, ".wav")) keep(name, d, n, 0);
	} else if (winres_name(name) && !strchr(name, ',')) {
		int c = winres_count(d, n);
		if (c > 0) keep(name, d, n, c);
	} else floppy(d, n, depth);
}

// ---- pastas e pacotes
static void walk(const char *dir, int depth);
static int rm_cb(const char *p, const struct stat *s, int t, struct FTW *f) { return remove(p); }
static void archive(const char *path, int depth) { // o bsdtar abre .zip, .7z, .iso, .rar e .tar
	char *tmp = fmt("%s/w31/import-XXXXXX", g_get_user_cache_dir()), *dir = g_path_get_dirname(tmp);
	g_mkdir_with_parents(dir, 0700);
	g_free(dir);
	if (mkdtemp(tmp)) {
		const char *const a[] = { "timeout", "60", "bsdtar", "-xf", path, "--no-same-owner", "--no-same-permissions", "-C", tmp, NULL };
		g_spawn_sync(NULL, (char **)a, NULL, G_SPAWN_SEARCH_PATH | G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL, NULL, NULL, NULL, NULL, NULL, NULL);
		walk(tmp, depth + 1);
		nftw(tmp, rm_cb, 16, FTW_DEPTH | FTW_PHYS);
	}
	free(tmp);
}
static void file(const char *path, int depth) {
	const char *name = strrchr(path, '/') + 1, *e = strrchr(name, '.');
	static const char *const packs[] = { ".zip", ".7z", ".iso", ".rar", ".tar", ".gz", ".tgz" }, *const good[] = { ".wav", ".img", ".ima", ".dsk", ".vfd", ".flp", ".bin", ".144" };
	struct stat s;
	if (!e || lstat(path, &s) || !S_ISREG(s.st_mode)) return;
	for (int i = 0; i < 7; i++) if (!strcasecmp(e, packs[i])) { if (depth < 3 && s.st_size <= 1LL << 30) archive(path, depth); return; }
	bool ok = winres_name(name) || name[strlen(name) - 1] == '_';
	for (int i = 0; i < 8; i++) ok |= !strcasecmp(e, good[i]);
	size_t n = 0;
	uint8_t *d = ok ? winres_read(path, 40 << 20, &n) : NULL;
	if (d) item(name, d, n, 0);
	free(d);
}
static void walk(const char *dir, int depth) {
	DIR *d = opendir(dir);
	struct dirent *e;
	while (d && depth < 10 && (e = readdir(d)) && ++seen < MAXSEEN && time(NULL) <= until) {
		if (*e->d_name == '.') continue;
		char *p = fmt("%s/%s", dir, e->d_name);
		struct stat s;
		if (lstat(p, &s) == 0 && S_ISDIR(s.st_mode)) walk(p, depth + 1);
		else file(p, depth);
		free(p);
	}
	if (d) closedir(d);
}
int win31_import(const char *from) {
	struct stat s;
	dest = data_path("win31");
	until = time(NULL) + 120;
	g_mkdir_with_parents(dest, 0700);
	char *abs = realpath(from, NULL);
	if (!abs || stat(abs, &s)) { perror(from); return 1; }
	if (S_ISDIR(s.st_mode)) walk(abs, 0);
	else file(abs, 0);
	printf("%d %d %d\n", icons, files, sounds);
	free(abs); free(dest);
	return 0;
}

// ---- quem recebe o que. So correspondencias certas: o primeiro icone de cada programa. O resto escolhe-se a mao.
static const char *const same[][2] = {
	{ "w31-progman", "PROGMAN.EXE" }, { "w31-fileman", "WINFILE.EXE" }, { "w31-control", "CONTROL.EXE" }, { "w31-mines", "WINMINE.EXE" },
	{ "printers", "PRINTMAN.EXE" }, { "org.gnome.Calculator", "CALC.EXE" }, { "org.gnome.TextEditor", "NOTEPAD.EXE" }, { "org.gnome.clocks", "CLOCK.EXE" },
	{ "org.gnome.Characters", "CHARMAP.EXE" }, { "org.gnome.Calendar", "CALENDAR.EXE" }, { "org.gnome.Yelp", "WINHELP.EXE" }, { "org.gnome.Contacts", "CARDFILE.EXE" } };
static const char *const wavs[][2] = { { "start", "TADA.WAV" }, { "exit", "CHIMES.WAV" }, { "notify", "DING.WAV" }, { "asterisk", "DING.WAV" }, { "question", "DING.WAV" }, { "exclamation", "CHORD.WAV" }, { "stop", "CHORD.WAV" } };
char *win31_file(const char *name) { // caminho do arquivo importado; NULL se nao ha
	char *rel = fmt("win31/%s", name), *p = data_path(rel);
	free(rel);
	if (access(p, R_OK) == 0) return p;
	free(p);
	return NULL;
}
bool win31_any(bool wav) {
	char *dir = data_path("win31");
	DIR *d = opendir(dir);
	struct dirent *e;
	bool r = false;
	while (d && !r && (e = readdir(d))) r = wav ? g_str_has_suffix(e->d_name, ".WAV") : winres_name(e->d_name);
	if (d) closedir(d);
	free(dir);
	return r;
}
int win31_use_icons(void) {
	int n = 0;
	for (size_t i = 0; i < sizeof same / sizeof *same; i++) {
		char *p = win31_file(same[i][1]);
		if (p) { char *v = fmt("%s,0", p); ini_set("icons.ini", "icons", same[i][0], v); free(v); n++; }
		free(p);
	}
	return n;
}
void win31_drop_icons(void) { for (size_t i = 0; i < sizeof same / sizeof *same; i++) ini_set("icons.ini", "icons", same[i][0], NULL); }
int win31_use_sounds(void) {
	int n = 0;
	for (size_t i = 0; i < sizeof wavs / sizeof *wavs; i++) {
		char *p = win31_file(wavs[i][1]);
		if (p) { ini_set("sounds.ini", "events", wavs[i][0], p); n++; }
		free(p);
	}
	return n;
}

// ---- o dialogo
enum { F_DIR = 10, F_FILE, F_STATE, F_ICONS, F_SOUNDS };
struct imp { void (*done)(void *); void *data; };
static void status(struct dlg *d, const char *t) { setstr(&dlg_get(d, F_STATE)->text, t); ui_dirty(d->w); }
static void have(struct dlg *d) {
	bool i = win31_any(false), s = win31_any(true);
	dlg_enable(d, F_ICONS, i); dlg_enable(d, F_SOUNDS, s);
	dlg_get(d, F_ICONS)->on = i; dlg_get(d, F_SOUNDS)->on = s;
	dlg_enable(d, ID_OK, i || s);
}
static void got(struct dlg *d, int st, char *out, char *err, void *x) {
	int i = 0, f = 0, s = 0;
	dlg_enable(d, F_DIR, true); dlg_enable(d, F_FILE, true);
	if (st || sscanf(out, "%d %d %d", &i, &f, &s) != 3) { status(d, _("It was not possible to read this place.", "Não foi possível ler esse lugar.")); return; }
	have(d);
	if (!f && !s) { status(d, _("Nothing from Windows 3.1 was found there.", "Não achei nada do Windows 3.1 ali.")); return; }
	char *t = fmt(_("Found: %d icons in %d files, and %d sounds.", "Achei: %d ícones em %d arquivos, e %d sons."), i, f, s);
	status(d, t);
	free(t);
	dlg_focus(d, ID_OK); // Enter confirma, em vez de abrir a pasta outra vez
}
static void chosen(const char *path, void *data) {
	struct dlg *d = data;
	const char *const a[] = { "w31-control", "--import", path, NULL };
	dlg_enable(d, F_DIR, false); dlg_enable(d, F_FILE, false); dlg_enable(d, ID_OK, false);
	status(d, _("Looking...", "Procurando..."));
	cmd_run(d, a, NULL, got, NULL);
}
static void cb(struct dlg *d, int id) {
	struct imp *m = d->data;
	if (id == F_DIR) dir_open(d->w, _("Windows 3.1 Folder", "Pasta do Windows 3.1"), NULL, chosen, d);
	else if (id == F_FILE) file_open(d->w, _("Disk Image or Archive", "Imagem de Disquete ou Pacote"), NULL, _("Images and archives", "Imagens e pacotes"), "*.img;*.ima;*.dsk;*.vfd;*.flp;*.zip;*.7z;*.iso;*.rar", chosen, d);
	else if (id == ID_OK || id == ID_CANCEL) {
		if (id == ID_OK && dlg_get(d, ID_OK)->dis) return;
		if (id == ID_OK && dlg_get(d, F_ICONS)->on) win31_use_icons();
		if (id == ID_OK && dlg_get(d, F_SOUNDS)->on) win31_use_sounds();
		struct imp k = *m;
		free(m);
		dlg_close(d);
		if (k.done) k.done(k.data);
	}
}
void win31_open(struct uiwin *p, void (*done)(void *), void *data) {
	struct imp *m = malloc(sizeof *m);
	*m = (struct imp){ done, data };
	struct dlg *d = dlg_open(p, _("Bring from Windows 3.1", "Trazer do Windows 3.1"), 500, 270, cb, m);
	dlg_add(d, CT_TEXT, -1, 14, 12, 370, 80, _("Uses the original icons and sounds from your own copy of Windows 3.1, 3.11 or NT 3.51: the WINDOWS folder, the setup disks, their images (.img), or a .zip, .7z or .iso with them.\nThe files stay on this computer; nothing is run.",
		"Usa os ícones e sons originais da sua própria cópia do Windows 3.1, 3.11 ou NT 3.51: a pasta WINDOWS, os disquetes de instalação, as imagens deles (.img), ou um .zip, .7z ou .iso com isso.\nOs arquivos ficam neste computador; nada é executado."));
	dlg_add(d, CT_BUTTON, F_DIR, 14, 106, 170, 26, _("From a &folder...", "De uma &pasta..."));
	dlg_add(d, CT_BUTTON, F_FILE, 196, 106, 188, 26, _("From a file or &image...", "De um arquivo ou &imagem..."));
	dlg_add(d, CT_LABEL, F_STATE, 14, 144, 470, 20, "");
	dlg_add(d, CT_GROUP, -1, 14, 172, 370, 78, _("Use the originals", "Usar os originais"));
	dlg_add(d, CT_CHECK, F_ICONS, 28, 194, 350, 19, _("I&cons of the equivalent programs", "Í&cones dos programas equivalentes"));
	dlg_add(d, CT_CHECK, F_SOUNDS, 28, 218, 350, 19, _("&Sounds of the equivalent events", "&Sons dos eventos equivalentes"));
	dlg_okcancel(d, 400, 14);
	have(d);
	status(d, win31_any(false) || win31_any(true) ? _("Already brought before; you can bring more.", "Já há originais trazidos; você pode trazer mais.") : _("Nothing brought yet.", "Nada trazido ainda."));
}
