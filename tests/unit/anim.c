// Protetores de tela: desenham dentro da memoria, avisam tudo o que mexeram e nao param.
#include "t.h"
#include "../../src/common/w31.h"
#include "../../src/saver/anim.h"

int main(void) {
	char *home = tmpdir();
	static const int size[][2] = { { 166, 92 }, { 1, 1 }, { 65, 640 }, { 1366, 768 }, { 3440, 1440 } };
	util_init();
	for (int k = 1; k < 5; k++) for (int z = 0; z < 5; z++) {
		struct saver_opt o;
		saver_defaults(&o);
		strcpy(o.kind, saver_kinds[k]);
		snprintf(o.text, sizeof o.text, "Ação & <b>ÇÃO</b> \xff!"); // com UTF-8 quebrado
		o.text_random = z & 1; o.line_shapes = 4; o.line_count = z == 3 ? 20 : 3; o.star_speed = 1 + z * 2;
		int w = size[z][0], h = size[z][1], n = w > 3000 ? 40 : 300;
		struct anim *a = anim_new(&o, w, h);
		uint32_t *was = malloc((size_t)w * h * 4);
		bool told = true, moved = false;
		memset(a->dirty, 0, a->tw * a->th);
		memcpy(was, a->px, (size_t)w * h * 4);
		for (int i = 0; i < n; i++) {
			anim_step(a, i == 7 ? 3600 : 1. / a->fps); // uma pausa de uma hora no meio
			for (int y = 0; y < h; y++) {
				if (!memcmp(was + y * w, a->px + y * w, w * 4)) continue;
				for (int x = 0; x < w; x++) if (was[y * w + x] != a->px[y * w + x]) { moved = true; told &= a->dirty[y / TILE * a->tw + x / TILE]; }
				memcpy(was + y * w, a->px + y * w, w * 4);
			}
			memset(a->dirty, 0, a->tw * a->th);
		}
		char *t = fmt("%s %dx%d: avisa o que mudou", saver_kinds[k], w, h);
		ok(t, told);
		free(t);
		t = fmt("%s %dx%d: %s", saver_kinds[k], w, h, k == 1 ? "continua preta" : "se mexe");
		ok(t, moved == (k > 1) || w == 1);
		free(t);
		free(was);
		anim_free(a);
	}
	cleanup(home);
	return done();
}
