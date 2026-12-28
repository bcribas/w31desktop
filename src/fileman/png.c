// Os textos de um PNG (de quem e' a miniatura, e de quando), sem abrir a imagem.
#include <string.h>
#include "png.h"

static uint32_t be(const guchar *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
bool png_ok(const guchar *b, gsize n) { // assinatura, IHDR e um tamanho de miniatura
	return n > 57 && !memcmp(b, "\x89PNG\r\n\x1a\n", 8) && be(b + 8) == 13 && !memcmp(b + 12, "IHDR", 4) && be(b + 16) - 1 < 2048 && be(b + 20) - 1 < 2048;
}
static bool png_each(const guchar *b, gsize n, gsize *at, const guchar **type, gsize *len) { // o pedaco em *at; anda para o seguinte
	if (*at + 12 > n || (*len = be(b + *at)) > n - *at - 12) return false;
	*type = b + *at + 4;
	*at += *len + 12;
	return true;
}
char *thumb_text(const guchar *b, gsize n, const char *key) { // o valor de um tEXt
	const guchar *t;
	gsize at = 8, len, k = strlen(key) + 1;
	while (png_ok(b, n) && png_each(b, n, &at, &t, &len)) if (!memcmp(t, "tEXt", 4) && len >= k && !memcmp(t + 4, key, k)) return g_strndup((const char *)t + 4 + k, len - k);
	return NULL;
}
static void put_text(GByteArray *o, const char *key, const char *val) {
	gsize k = strlen(key) + 1, v = strlen(val);
	guint32 len = GUINT32_TO_BE(k + v), crc = ~0u;
	g_byte_array_append(o, (guint8 *)&len, 4);
	guint from = o->len;
	g_byte_array_append(o, (const guint8 *)"tEXt", 4);
	g_byte_array_append(o, (const guint8 *)key, k);
	g_byte_array_append(o, (const guint8 *)val, v);
	for (guint i = from; i < o->len; i++) { crc ^= o->data[i]; for (int b = 0; b < 8; b++) crc = crc >> 1 ^ (crc & 1 ? 0xEDB88320 : 0); }
	crc = GUINT32_TO_BE(~crc);
	g_byte_array_append(o, (guint8 *)&crc, 4);
}
GByteArray *thumb_tag(const guchar *b, gsize n, const char *uri, const char *mtime) { // o mesmo PNG, com a origem e a data dela no padrao do freedesktop
	if (!png_ok(b, n)) return NULL;
	GByteArray *o = g_byte_array_new();
	const guchar *t;
	gsize at = 33, was, len;
	bool end = false;
	g_byte_array_append(o, b, 33);
	put_text(o, "Thumb::URI", uri); put_text(o, "Thumb::MTime", mtime); put_text(o, "Software", "w31-fileman");
	while (was = at, !end && png_each(b, n, &at, &t, &len)) {
		if (memcmp(t, "tEXt", 4)) g_byte_array_append(o, b + was, at - was); // textos de quem gerou nao interessam
		end = !memcmp(t, "IEND", 4);
	}
	if (!end) { g_byte_array_unref(o); return NULL; } // cortado
	return o;
}
