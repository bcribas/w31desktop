// Nitidez em monitores com escala (125%, 150%...): cada superficie e' desenhada nos pixels de verdade e mostrada no tamanho logico.
#pragma once
#include "w31.h"
struct wp_viewport;
struct wp_fractional_scale_v1;
struct scaler { struct wp_viewport *vp; struct wp_fractional_scale_v1 *fs; double k; void (*cb)(void *d); void *d; }; // k: pixels de verdade por pixel logico
void scale_global(struct wl_registry *r, uint32_t name, const char *iface);
void scaler_init(struct scaler *s, struct wl_surface *sf, void (*cb)(void *d), void *d); // cb: a escala mudou, desenhe de novo
void scaler_done(struct scaler *s);      // antes de destruir a superficie
void scaler_draw(struct scaler *s, struct wl_surface *sf, int w, int h, draw_fn fn, void *data); // w, h em pixels logicos
bool scaler_crop(struct scaler *s, double x, double y, double w, double h); // so este pedaco (pixels do buffer) estica pela superficie toda; w 0: tudo. false: nao da
void scaler_size(struct scaler *s, int w, int h); // para quem anexa o proprio buffer
