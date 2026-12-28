// Dialogo "Procurar" do 3.1: arquivos a esquerda, pastas a direita.
#pragma once
#include "ui.h"
// start: pasta ou arquivo inicial (NULL: a pasta pessoal); mask: "*.png;*.jpg". cb recebe o caminho; nao e' chamado se cancelar.
void file_open(struct uiwin *parent, const char *title, const char *start, const char *type_name, const char *mask, void (*cb)(const char *path, void *d), void *d);
void dir_open(struct uiwin *parent, const char *title, const char *start, void (*cb)(const char *path, void *d), void *d); // escolhe uma pasta
void file_save(struct uiwin *parent, const char *title, const char *start, void (*cb)(const char *path, void *d), void *d); // o arquivo pode nao existir
