// Os desenhos dos protetores de tela, em memoria: usados pelo w31-saver e pela miniatura do Painel de Controle.
#pragma once
#include <stdbool.h>
#include <stdint.h>

struct saver_opt { // ~/.config/w31/saver.ini
	char kind[16];                // none, blank, stars, marquee, lines
	int delay;                    // minutos sem uso
	bool password;                // pede a senha ao voltar
	int star_speed, star_count;   // 1 a 10; 10 a 200
	char text[256];
	int text_speed, text_size;    // 1 a 10; 0 a 3
	uint32_t text_fg, text_bg;
	bool text_random;             // altura sorteada a cada passada; senao, no meio
	int line_shapes, line_count, line_speed; // 1 a 4 figuras; 1 a 20 linhas em cada; 1 a 10
};
extern const char *const saver_kinds[5];
void saver_defaults(struct saver_opt *o);
void saver_set(struct saver_opt *o, const char *sec, const char *key, const char *val);
void saver_load(struct saver_opt *o);  // padroes e o arquivo do usuario por cima

enum { TILE = 64 };
struct anim {
	int w, h, tw, th;             // em pixels e em ladrilhos
	uint32_t *px;                 // a imagem, w * h, XRGB
	uint8_t *dirty;               // tw * th ladrilhos mexidos desde a ultima vez que alguem os limpou
	int fps;
	struct saver_opt o;
	void *data;
};
struct anim *anim_new(const struct saver_opt *o, int w, int h);
void anim_step(struct anim *a, double sec); // avanca esse tanto de tempo
void anim_free(struct anim *a);
