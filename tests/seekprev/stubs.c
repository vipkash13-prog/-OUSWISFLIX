/* stand-ins for what core/seekprev.c calls elsewhere (never reached by the test) */
#include <stddef.h>
int mkvWantCues; double best_net_mbps(void) { return 0; } int prev_enabled(void) { return 1; } const char *store_get(const char *k, const char *d) { (void)k; return d; }
const char *plat_data_dir(void) { return "/tmp"; } int plat_mem_total_mb(void) { return 2048; } void gfx_frame(void) {} unsigned gfx_tex_create(const void *p, int w, int h, int c, int f) { (void)p; (void)w; (void)h; (void)c; (void)f; return 0; } void gfx_tex_free(unsigned t) { (void)t; } void gfx_tex_update(unsigned t, const void *p, int w, int h, int c) { (void)t; (void)p; (void)w; (void)h; (void)c; }
int video_width(void) { return 0; } int video_height(void) { return 0; } int net_led_known(void) { return 0; }
void SDL_Delay(unsigned ms) { (void)ms; } char *SDL_GetBasePath(void) { return NULL; } void SDL_free(void *p) { (void)p; }
