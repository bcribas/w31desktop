#pragma once
#include "w31.h"
enum { KM_SHIFT = 1, KM_CTRL = 4, KM_ALT = 8, KM_SUPER = 64 }; // os bits do river
struct combo { uint32_t mods, sym, button; bool tap; }; // tap: so a modificadora, tocada e solta. button: 1 esq, 2 meio, 3 dir
bool combo_parse(const char *s, struct combo *c);        // "Super+Shift+t"
bool combo_eq(const struct combo *a, const struct combo *b);
char *combo_name(const struct combo *c);
extern const char *const key_defaults[][2];              // combinacao, acao
extern const int key_ndefaults;
const char *key_action(const char *what);                // a acao de hoje para um comando de versoes antigas; os outros voltam como vieram
