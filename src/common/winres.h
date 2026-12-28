// Arquivos do Windows antigo: icones em .ICO, .EXE, .DLL e .CPL de 16 (NE) e 32 bits (PE), e arquivos comprimidos dos disquetes (SZDD).
// Tudo aqui vem de fora: cada leitura confere os limites.
#pragma once
#include <cairo.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

int winres_count(const uint8_t *d, size_t n);                             // quantos icones ha no arquivo
cairo_surface_t *winres_icon(const uint8_t *d, size_t n, int i, int px);  // o i-esimo, na melhor variante para px (tamanho original); NULL se nao der
uint8_t *winres_expand(const uint8_t *d, size_t n, size_t *out, char *last); // SZDD: conteudo aberto (free) e a ultima letra do nome; NULL: nao e' comprimido
bool winres_name(const char *name);                                       // tem extensao de arquivo com icones? (aceita ",3" no fim)
uint8_t *winres_read(const char *path, size_t max, size_t *n);            // arquivo inteiro; NULL se maior que max
cairo_surface_t *winres_load(const char *name, int px);                   // "/pasta/PROGMAN.EXE,3"
