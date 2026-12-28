#include <string.h>
#include "scale.h"
#include "viewporter-client-protocol.h"
#include "fractional-scale-v1-client-protocol.h"

static struct wp_viewporter *vpm;
static struct wp_fractional_scale_manager_v1 *fsm;
void scale_global(struct wl_registry *r, uint32_t n, const char *i) {
	if (!strcmp(i, wp_viewporter_interface.name)) vpm = wl_registry_bind(r, n, &wp_viewporter_interface, 1);
	if (!strcmp(i, wp_fractional_scale_manager_v1_interface.name)) fsm = wl_registry_bind(r, n, &wp_fractional_scale_manager_v1_interface, 1);
}
static void preferred(void *d, struct wp_fractional_scale_v1 *f, uint32_t v) {
	struct scaler *s = d;
	double k = v / 120.;
	if (k <= 0 || k == s->k) return;
	s->k = g_dens = k; // as proximas superficies ja nascem nesta escala
	if (s->cb) s->cb(s->d);
}
static const struct wp_fractional_scale_v1_listener fs_l = { preferred };
void scaler_init(struct scaler *s, struct wl_surface *sf, void (*cb)(void *), void *d) {
	*s = (struct scaler){ .k = 1, .cb = cb, .d = d };
	if (!vpm || !fsm) return;
	s->k = g_dens;
	s->vp = wp_viewporter_get_viewport(vpm, sf);
	s->fs = wp_fractional_scale_manager_v1_get_fractional_scale(fsm, sf);
	wp_fractional_scale_v1_add_listener(s->fs, &fs_l, s);
}
void scaler_done(struct scaler *s) {
	if (s->fs) wp_fractional_scale_v1_destroy(s->fs);
	if (s->vp) wp_viewport_destroy(s->vp);
	*s = (struct scaler){ .k = 1 };
}
bool scaler_crop(struct scaler *s, double x, double y, double w, double h) {
	if (!s->vp) return false;
	if (w <= 0) { wl_fixed_t n = wl_fixed_from_int(-1); wp_viewport_set_source(s->vp, n, n, n, n); }
	else wp_viewport_set_source(s->vp, wl_fixed_from_double(x), wl_fixed_from_double(y), wl_fixed_from_double(w), wl_fixed_from_double(h));
	return true;
}
void scaler_size(struct scaler *s, int w, int h) { if (s->vp) wp_viewport_set_destination(s->vp, w < 1 ? 1 : w, h < 1 ? 1 : h); }
void scaler_draw(struct scaler *s, struct wl_surface *sf, int w, int h, draw_fn fn, void *data) {
	surface_draw(sf, w, h, s->k, fn, data);
	scaler_size(s, w, h);
}
