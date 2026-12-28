/* The subtitle fonts (see subfonts.h) */
#include "ui/subfonts.h"
#include "ui/text.h"
#include "core/store.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
const char *const SUBF_LAT[SUBF_NLAT] = { "Default", "Roboto", "Open Sans", "Noto Sans", "Lato", "Montserrat", "Source Sans 3", "Fira Sans", "Atkinson Hyperlegible", "Merriweather", "Roboto Slab" };
const char *const SUBF_AR[SUBF_NAR] = { "Default", "Noto Naskh", "Noto Kufi", "Cairo", "Tajawal", "Almarai", "Amiri", "IBM Plex Arabic", "Changa", "Readex Pro", "El Messiri",
  "Rubik", "Baloo Bhaijaan 2", "Markazi Text", "Reem Kufi", "Lalezar", "Harmattan", "Scheherazade New", "Mada", "Lemonada", "Marhey" };
/* OUSWISFLIX: each Arabic font's name in Arabic letters, written in it on the fonts' card (player.c) */
static const char *const SUBF_AR_NAME[SUBF_NAR] = { "", "نوتو نسخ", "نوتو كوفي", "القاهرة", "تجوّل", "المراعي", "أميري", "بلكس العربي", "تشانجا", "ريدكس", "المسيري",
  "روبيك", "بالو بهيجان", "مركزي", "ريم كوفي", "لاله زار", "هرمتان", "شهرزاد", "مدى", "ليمونادة", "مرحي" };
const char *subf_ar_name(int pos) { return pos > 0 && pos < SUBF_NAR ? SUBF_AR_NAME[pos] : ""; }
const char *subf_own_name(void) { return store_get("subsOwnFont", ""); }
static int base(int ar) { return ar ? SUBF_NAR : SUBF_NLAT; }
int subf_count(int ar) { return base(ar) + (subf_own_name()[0] ? 1 : 0); }
int subf_value(int ar, int pos) { return pos >= base(ar) ? TEXT_SUB_OWN : pos < 0 ? 0 : pos; }
const char *subf_label(int ar, int pos) { if (pos >= base(ar)) return subf_own_name(); return ar ? SUBF_AR[pos < 0 ? 0 : pos] : SUBF_LAT[pos < 0 ? 0 : pos]; }
static int pick(const char *k, int ar) { int i = atoi(store_get(k, "0")); if (i == TEXT_SUB_OWN) return subf_own_name()[0] ? i : 0; return i < 0 || i >= base(ar) ? 0 : i; }
int subfont_lat(void) { return pick("subsFont", 0); }
int subfont_ar(void) { return pick("subsFontAr", 1); }
int subf_pos(int ar) { int v = ar ? subfont_ar() : subfont_lat(); return v == TEXT_SUB_OWN ? base(ar) : v; }
int subfont_w(int weight) { return text_sub_weight(weight, subfont_lat(), subfont_ar()); }
static char ownFile[1100];
void subf_own_init(const char *dataDir) { snprintf(ownFile, sizeof ownFile, "%s/subfont.ttf", dataDir ? dataDir : "."); text_sub_own(ownFile); }
void subf_own_added(const char *name) { store_set("subsOwnFont", name && *name ? name : "Your font"); text_sub_own(ownFile); }
