#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include "winres.h"

struct in { const uint8_t *d; size_t n; };
static uint32_t u8(struct in f, size_t o) { return o < f.n ? f.d[o] : 0; }
static uint32_t u16(struct in f, size_t o) { return u8(f, o) | u8(f, o + 1) << 8; }
static uint32_t u32(struct in f, size_t o) { return u16(f, o) | u16(f, o + 2) << 16; }
static bool part(struct in f, size_t off, size_t len, struct in *out) {
	if (!len || off >= f.n || len > f.n - off) return false;
	*out = (struct in){ f.d + off, len };
	return true;
}
enum { RT_ICON = 3, RT_GROUP = 14 };

// ---- NE: a tabela de recursos dos programas de 16 bits. Procura o nth-esimo do tipo, ou o de numero id; devolve quantos ha.
static int ne_find(struct in f, size_t ne, int type, int nth, int id, struct in *out) {
	size_t rt = ne + u16(f, ne + 0x24), p = rt + 2;
	uint32_t shift = u16(f, rt);
	int seen = 0;
	if (!u16(f, ne + 0x24) || shift > 15) return 0;
	for (int t = 0; t < 256 && p + 8 <= f.n; t++) {
		uint32_t ty = u16(f, p), n = u16(f, p + 2);
		if (!ty) break;
		p += 8;
		for (uint32_t i = 0; i < n && p + 12 <= f.n; i++, p += 12) {
			if (ty != (0x8000u | type)) continue;
			size_t off = (size_t)u16(f, p) << shift, len = (size_t)u16(f, p + 2) << shift;
			struct in r;
			if (off >= f.n) continue;
			if (!part(f, off, len < f.n - off ? len : f.n - off, &r)) continue; // o arredondamento do ultimo pode passar do fim
			if ((nth >= 0 && seen == nth) || (id >= 0 && u16(f, p + 6) == (0x8000u | id))) { *out = r; return seen + 1; }
			seen++;
		}
	}
	return nth >= 0 || id >= 0 ? 0 : seen;
}
// ---- PE: a arvore de recursos (tipo, numero, idioma)
static size_t pe_at(struct in f, size_t pe, uint32_t rva) { // posicao no arquivo; 0: nao achou
	size_t s = pe + 24 + u16(f, pe + 20);
	for (uint32_t i = 0, n = u16(f, pe + 6); i < n && i < 96; i++, s += 40) {
		uint32_t va = u32(f, s + 12), raw = u32(f, s + 16), vs = u32(f, s + 8), len = vs > raw ? vs : raw;
		if (rva >= va && rva - va < len) return (size_t)u32(f, s + 20) + (rva - va);
	}
	return 0;
}
static int pe_find(struct in f, size_t pe, int type, int nth, int id, struct in *out) {
	size_t opt = pe + 24, dir = opt + (u16(f, opt) == 0x20b ? 112 : 96) + 16;
	uint32_t rva = u32(f, dir);
	size_t root = rva ? pe_at(f, pe, rva) : 0;
	if (!root) return 0;
#define KIDS(o) (u16(f, (o) + 12) + u16(f, (o) + 14))
	for (uint32_t i = 0, n = KIDS(root); i < n && i < 256; i++) {
		size_t e = root + 16 + i * 8;
		if (u32(f, e) != (uint32_t)type || !(u32(f, e + 4) >> 31)) continue;
		size_t l2 = root + (u32(f, e + 4) & 0x7FFFFFFF);
		uint32_t m = KIDS(l2);
		int good = 0;
		if (m > 4096) m = 4096;
		for (uint32_t k = 0; k < m; k++) {
			size_t g = l2 + 16 + k * 8;
			if (!(u32(f, g + 4) >> 31)) continue;
			if ((nth >= 0 && good == nth) || (id >= 0 && u32(f, g) == (uint32_t)id)) {
				size_t l3 = root + (u32(f, g + 4) & 0x7FFFFFFF), leaf = root + (u32(f, l3 + 20) & 0x7FFFFFFF);
				if (!KIDS(l3) || u32(f, l3 + 20) >> 31) return 0;
				size_t at = pe_at(f, pe, u32(f, leaf));
				return at && part(f, at, u32(f, leaf + 4), out) ? good + 1 : 0;
			}
			good++;
		}
		return nth >= 0 || id >= 0 ? 0 : good;
	}
	return 0;
}
static int find(struct in f, int type, int nth, int id, struct in *out) {
	size_t h = u32(f, 0x3C);
	if (u16(f, 0) != 0x5A4D || h + 64 > f.n) return 0;
	if (u16(f, h) == 0x454E) return ne_find(f, h, type, nth, id, out);
	if (u32(f, h) == 0x4550) return pe_find(f, h, type, nth, id, out);
	return 0;
}
static bool is_ico(struct in f) { return f.n > 22 && !u16(f, 0) && u16(f, 2) == 1 && u16(f, 4) && u16(f, 4) < 512 && !u8(f, 9); }

int winres_count(const uint8_t *d, size_t n) {
	struct in f = { d, n }, r;
	return is_ico(f) ? 1 : find(f, RT_GROUP, -1, -1, &r);
}

// ---- os desenhos

struct png { struct in f; size_t at; };
static cairo_status_t png_read(void *c, unsigned char *to, unsigned len) {
	struct png *p = c;
	if (len > p->f.n - p->at) return CAIRO_STATUS_READ_ERROR;
	memcpy(to, p->f.d + p->at, len);
	p->at += len;
	return CAIRO_STATUS_SUCCESS;
}
static cairo_surface_t *image(struct in f) { // BITMAPINFOHEADER + paleta + cores + mascara, ou um PNG nos .ico novos
	if (u32(f, 0) == 0x474E5089) {
		struct png p = { f };
		if (((u8(f, 16) << 24 | u8(f, 17) << 16 | u8(f, 18) << 8 | u8(f, 19)) > 1024) || ((u8(f, 20) << 24 | u8(f, 21) << 16 | u8(f, 22) << 8 | u8(f, 23)) > 1024)) return NULL;
		cairo_surface_t *s = cairo_image_surface_create_from_png_stream(png_read, &p);
		if (cairo_surface_status(s) == CAIRO_STATUS_SUCCESS) return s;
		cairo_surface_destroy(s);
		return NULL;
	}
	uint32_t hs = u32(f, 0), w = u32(f, 4), h = u32(f, 8) / 2, bpp = u16(f, 14), used = u32(f, 32);
	if (hs < 40 || hs > 256 || !w || !h || w > 256 || h > 256 || u32(f, 16) || (bpp != 1 && bpp != 4 && bpp != 8 && bpp != 24 && bpp != 32)) return NULL;
	size_t pal = hs, ncol = bpp > 8 ? 0 : used && used < 1u << bpp ? used : 1u << bpp, xs = (w * bpp + 31) / 32 * 4, as = (w + 31) / 32 * 4, xo = pal + ncol * 4, ao = xo + xs * h;
	if (ao > f.n) return NULL;
	bool alpha = false;
	for (uint32_t i = 0; bpp == 32 && i < w * h && !alpha; i++) alpha = u8(f, xo + i * 4 + 3) != 0;
	cairo_surface_t *s = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, w, h);
	uint8_t *o = cairo_image_surface_get_data(s);
	int st = cairo_image_surface_get_stride(s);
	for (uint32_t y = 0; y < h; y++) for (uint32_t x = 0; x < w; x++) { // de baixo para cima
		size_t row = xo + (h - 1 - y) * xs;
		uint32_t v, a = 255;
		if (bpp <= 8) {
			uint32_t b = u8(f, row + x * bpp / 8), i = bpp == 8 ? b : bpp == 4 ? (x & 1 ? b & 15 : b >> 4) : b >> (7 - (x & 7)) & 1;
			v = i < ncol ? u32(f, pal + i * 4) & 0xFFFFFF : 0;
		} else { v = u32(f, row + x * bpp / 8); if (alpha) a = v >> 24; v &= 0xFFFFFF; }
		size_t m = ao + (h - 1 - y) * as + x / 8;
		if (!alpha && u8(f, m) >> (7 - (x & 7)) & 1) a = 0; // "inverter o fundo" tambem fica transparente
		uint32_t r = (v >> 16) * a / 255, g = (v >> 8 & 255) * a / 255, b = (v & 255) * a / 255;
		((uint32_t *)(o + y * st))[x] = a << 24 | r << 16 | g << 8 | b;
	}
	cairo_surface_mark_dirty(s);
	return s;
}
cairo_surface_t *winres_icon(const uint8_t *d, size_t n, int idx, int px) {
	struct in f = { d, n }, g = f, r;
	bool ico = is_ico(f);
	if (ico ? idx != 0 : idx < 0 || !find(f, RT_GROUP, idx, -1, &g)) return NULL;
	int cnt = u16(g, 4), es = ico ? 16 : 14;
	bool tried[64] = { 0 };
	if (cnt > 64) cnt = 64;
	for (int k = 0; k < cnt; k++) { // da melhor para a pior, ate uma que abra
		int best = -1;
		long bs = 0;
		for (int i = 0; i < cnt; i++) {
			size_t e = 6 + i * es;
			if (tried[i] || e + es > g.n) continue;
			long w = u8(g, e) ? u8(g, e) : 256, bits = u16(g, e + 6) * (u16(g, e + 4) ? u16(g, e + 4) : 1), col = u8(g, e + 2);
			if (!bits) bits = !col ? 8 : col > 16 ? 8 : col > 2 ? 4 : 1;
			long s = (w >= px ? 100000 - (w - px) * 100 : w * 100) + (bits > 32 ? 32 : bits) + 1; // o menor que cobre px; senao o maior
			if (s > bs) { bs = s; best = i; }
		}
		if (best < 0) return NULL;
		tried[best] = true;
		size_t e = 6 + best * es;
		cairo_surface_t *s = (ico ? part(f, u32(g, e + 12), u32(g, e + 8), &r) : find(f, RT_ICON, -1, u16(g, e + 12), &r) > 0) ? image(r) : NULL;
		if (s) return s;
	}
	return NULL;
}

// ---- disquetes de instalacao: "SZDD" (COMPRESS.EXE, "NOME.EX_") e a variante "SZ " mais antiga. LZSS com janela de 4 KB.
uint8_t *winres_expand(const uint8_t *d, size_t n, size_t *out, char *last) {
	struct in f = { d, n };
	bool dd = n > 14 && !memcmp(d, "SZDD\x88\xF0\x27\x33", 8) && d[8] == 'A', sz = n > 12 && !memcmp(d, "SZ \x88\xF0\x27\x33\xD1", 8);
	if (!dd && !sz) return NULL;
	size_t size = u32(f, dd ? 10 : 8), i = dd ? 14 : 12, o = 0;
	if (!size || size > 32 << 20) return NULL;
	*last = dd && d[9] > 32 && d[9] < 127 ? (char)d[9] : 0;
	uint8_t win[4096], *r = malloc(size);
	unsigned p = dd ? 4096 - 16 : 4096 - 18;
	memset(win, ' ', sizeof win);
	while (o < size && i < n) {
		unsigned c = d[i++];
		for (int k = 0; k < 8 && o < size && i < n; k++, c >>= 1) {
			if (c & 1) { r[o++] = win[p] = d[i++]; p = (p + 1) & 4095; continue; }
			if (i + 1 >= n) { i = n; break; }
			unsigned m = d[i] | (d[i + 1] & 0xF0) << 4, len = (d[i + 1] & 15) + 3;
			i += 2;
			for (; len && o < size; len--) { r[o++] = win[p] = win[m]; p = (p + 1) & 4095; m = (m + 1) & 4095; }
		}
	}
	if (o < size) { free(r); return NULL; } // cortado
	*out = size;
	return r;
}

// ---- pelo nome

static const char *comma(const char *s) { // ",3" depois da extensao
	const char *c = strrchr(s, ',');
	return c && c[1] && strspn(c + 1, "0123456789") == strlen(c + 1) ? c : NULL;
}
bool winres_name(const char *s) {
	const char *c = comma(s), *e = c ? c : s + strlen(s);
	static const char *const ext[] = { ".ico", ".exe", ".dll", ".cpl", ".icl", ".scr" };
	for (int i = 0; i < 6; i++) if (e - s > 4 && !strncasecmp(e - 4, ext[i], 4)) return true;
	return false;
}
uint8_t *winres_read(const char *path, size_t max, size_t *n) {
	int fd = open(path, O_RDONLY | O_CLOEXEC | O_NONBLOCK);
	struct stat s;
	uint8_t *d = NULL;
	if (fd >= 0 && fstat(fd, &s) == 0 && S_ISREG(s.st_mode) && s.st_size > 0 && (size_t)s.st_size <= max) {
		d = malloc(s.st_size);
		size_t got = 0;
		ssize_t r;
		while (got < (size_t)s.st_size && (r = read(fd, d + got, s.st_size - got)) > 0) got += r;
		*n = got;
		if (!got) { free(d); d = NULL; }
	}
	if (fd >= 0) close(fd);
	return d;
}
cairo_surface_t *winres_load(const char *name, int px) {
	const char *c = comma(name);
	char *p = c ? strndup(name, c - name) : strdup(name);
	size_t n = 0;
	uint8_t *d = winres_read(p, 64 << 20, &n);
	cairo_surface_t *s = d ? winres_icon(d, n, c ? atoi(c + 1) : 0, px) : NULL;
	free(d); free(p);
	return s;
}
