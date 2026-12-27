/* OUSWISFLIX: the Linux preview, for trying the app's own screens on a build machine with no Android (tools/build.sh
   linux, tools/build.sh linux-phone): the Mac preview's window, keys and simulated film, with Linux's own answers where the
   Mac's are its system's. Development only: no package people install has it. */
#include "../mac/plat_mac.c"
#include "../mac/dub_mac.c"
#include "platform/mem.h"
#include "ui/gfx.h"
int plat_mem_free_mb(void) { const char *e = getenv("SB_MEMFREE"); return e ? atoi(e) : 4096; }
void plat_mem_self(int *rssMb, int *swapMb) { long a = 0, b = 0; FILE *f = fopen("/proc/self/statm", "r"); if (f) { if (fscanf(f, "%ld %ld", &a, &b) != 2) b = 0; fclose(f); } *rssMb = (int)(b * 4 / 1024); *swapMb = -1; }
/* the film's place: a plain picture stands for it, so what is drawn over a film can be looked at */
void video_mac_hole(float x, float y, float w, float h, float r, float a) {
  gfx_rrect_v(x, y, w, h, r, RGBA(38, 70, 96, (int)(255 * a)), RGBA(120, 74, 46, (int)(255 * a))); }
int video_mac_real(void) { return 1; }
void video_mac_radius(float r) { (void)r; }
#include "core/video.h"
static float filmX, filmY, filmW, filmH;
void linux_film_window(float x, float y, float w, float h) { filmX = x; filmY = y; filmW = w; filmH = h; }
void video_mac_underlay(void) { if (video_state() != VID_IDLE && video_state() != VID_LOADING && filmW > 0 && filmH > 0) video_mac_hole(filmX, filmY, filmW, filmH, 0, 1); }
