#pragma once
#include <glib.h>
#include <stdbool.h>
#include <stdint.h>

bool png_ok(const guchar *b, gsize n);                          // tem cara de miniatura: PNG de ate 2048 pontos
char *thumb_text(const guchar *b, gsize n, const char *key);    // o valor de um tEXt, ou NULL
GByteArray *thumb_tag(const guchar *b, gsize n, const char *uri, const char *mtime); // o mesmo PNG com a origem e a data dela; NULL se estiver estragado
