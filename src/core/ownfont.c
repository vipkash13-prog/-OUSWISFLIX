/* OUSWISFLIX: the viewer's own subtitle font (see ownfont.h) */
#include "core/ownfont.h"
#include "core/httpd.h"
#include "core/store.h"
#include "ui/text.h"
#include "ui/subfonts.h"
#include <stdio.h>
#include <string.h>
#include <pthread.h>
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static char pendName[128]; static int pendFlags, pending, gen;
int ownfont_take(const unsigned char *data, long n) {
  char name[128]; int f = text_font_name(data, n, name, sizeof name); if (!f) { fprintf(stderr, "[subs] a file from the phone isn't a font (%ld bytes): turned down\n", n); return 415; }
  char p[700], tmp[720]; snprintf(p, sizeof p, "%s/subfont.ttf", store_data_dir()); snprintf(tmp, sizeof tmp, "%s.part", p);
  FILE *o = fopen(tmp, "wb"); if (!o) return 500; size_t w = fwrite(data, 1, (size_t)n, o); if (fclose(o) || w != (size_t)n || rename(tmp, p)) { remove(tmp); return 500; }
  pthread_mutex_lock(&mu); snprintf(pendName, sizeof pendName, "%s", name[0] ? name : "Your font"); pendFlags = f; pending = 1; pthread_mutex_unlock(&mu);
  fprintf(stderr, "[subs] the viewer's own font came from the phone: \"%s\" (%ld bytes; Latin %s, Arabic %s)\n", name, n, f & 2 ? "yes" : "no", f & 4 ? "yes" : "no"); return 204; }
void ownfont_pump(void) {
  pthread_mutex_lock(&mu); int got = pending, fl = pendFlags; char nm[128]; snprintf(nm, sizeof nm, "%s", pendName); pending = 0; pthread_mutex_unlock(&mu);
  if (!got) return;
  subf_own_added(nm); char v[4]; snprintf(v, sizeof v, "%d", TEXT_SUB_OWN);
  if (fl & 4) store_set("subsFontAr", v); if (fl & 2) store_set("subsFont", v); /* (chosen where it has the letters: the other script keeps its own) */
  gen++; fprintf(stderr, "[subs] the own font \"%s\" chosen for the %s subtitles\n", nm, (fl & 6) == 6 ? "Arabic and Latin" : fl & 4 ? "Arabic" : "Latin"); }
int ownfont_gen(void) { return gen; }
void ownfont_init(void) { subf_own_init(store_data_dir()); httpd_set_font_handler(ownfont_take); }
