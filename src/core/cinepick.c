/* OUSWISFLIX: Private Cinema's own choices (see cinepick.h). */
#include "core/cinepick.h"
#include "core/taste.h"
#include <stdio.h>
#include <string.h>

void cp_stars_clear(CpStars *t) { memset(t, 0, sizeof *t); }
void cp_stars_add(CpStars *t, const Credit *c, int n, int top, int order) {
  if (!t || !c) return;
  int seen = 0; t->titles++;
  for (int i = 0; i < n && seen < top; i++) { const Credit *p = &c[i]; if (p->kind != CRED_CAST || p->tid <= 0 || !p->name[0]) continue; seen++;
    int k = -1; for (int j = 0; j < t->n; j++) if (t->s[j].tid == p->tid) { k = j; break; }
    if (k >= 0) { t->s[k].n++; if (order < t->s[k].first) t->s[k].first = order; if (!t->s[k].img[0] && p->img[0]) snprintf(t->s[k].img, sizeof t->s[k].img, "%s", p->img); continue; }
    if (t->n >= CP_MAXSTARS) { /* full: the weakest one met once makes room */
      int w = -1; for (int j = 0; j < t->n; j++) if (t->s[j].n == 1 && (w < 0 || t->s[j].first > t->s[w].first)) w = j;
      if (w < 0 || t->s[w].first <= order) continue;
      k = w; }
    else k = t->n++;
    CpStar *s = &t->s[k]; memset(s, 0, sizeof *s); s->tid = p->tid; s->n = 1; s->first = order;
    snprintf(s->name, sizeof s->name, "%s", p->name); snprintf(s->img, sizeof s->img, "%s", p->img); }
}
static int better(const CpStar *a, const CpStar *b) { /* a before b */
  int ma = a->n >= 2, mb = b->n >= 2; if (ma != mb) return ma > mb;
  if (a->n != b->n) return a->n > b->n;
  int pa = a->img[0] != 0, pb = b->img[0] != 0; if (pa != pb) return pa > pb; /* (a face over a blank one) */
  if (a->first != b->first) return a->first < b->first;
  return a->tid < b->tid; }
int cp_stars_rank(CpStars *t) {
  for (int i = 1; i < t->n; i++) { CpStar v = t->s[i]; int k = i - 1; while (k >= 0 && better(&v, &t->s[k])) { t->s[k + 1] = t->s[k]; k--; } t->s[k + 1] = v; }
  return t->n; }

static int seen_day(int tid, const int *seenTid, const int *seenDay, int nseen) { for (int i = 0; i < nseen; i++) if (seenTid[i] == tid) return seenDay[i]; return -1; }
int cp_stars_day(const CpStars *t, int today, const int *seenTid, const int *seenDay, int nseen, int fresh, int *out) {
  if (!t || !out || t->n <= 0) return 0;
  int n = t->n, used[CP_MAXSTARS] = { 0 }, k = 0; out[k++] = 0; used[0] = 1; /* the highest-scored first */
  for (int place = 0; place < fresh && k < n; place++) { int best = -1; float bp = 0; int bLast = 0, bRested = 0;
    for (int i = 1; i < n; i++) { if (used[i]) continue;
      int last = seen_day(t->s[i].tid, seenTid, seenDay, nseen), rested = !(last >= today - 2 && last <= today - 1);
      int age = last < 0 ? 8 : today - last; if (age < 0) age = 0; if (age > 8) age = 8; /* (never shown: as rested as can be) */
      float pri = 0.5f * (float)(t->s[i].n > 4 ? 4 : t->s[i].n) + 0.3f * (1.0f - (float)(t->s[i].first > 16 ? 16 : t->s[i].first) / 16.0f) + 0.4f * (float)age; /* (how long rested first, then how often in the history and how lately: the whole history goes round before a face comes back, the strong ones back first) */
      int take = best < 0 || (rested != bRested ? rested > bRested : rested ? pri > bp + 1e-4f : last < bLast); /* (short of rested ones: the one shown longest ago) */
      if (take) { best = i; bp = pri; bLast = last; bRested = rested; } }
    if (best < 0) break;
    out[k++] = best; used[best] = 1; }
  for (int i = 1; i < n; i++) if (!used[i]) out[k++] = i;
  return k; }

/* the approved order: Mystery, Action, Thrill, Funny, Romantic, Epic, Scary, True story, Feel-good, Surprise me */
static const int MOODS[CP_NMOODS] = { TMD_MIND, TMD_ACTION, TMD_THRILL, TMD_FUNNY, TMD_ROMANCE, TMD_EPIC, TMD_SCARY, TMD_TRUE, TMD_FEELGOOD, TMD_SURPRISE };
static const char *const WORDS[CP_NMOODS] = { "Mystery", "Action", "Thrill", "Funny", "Romantic", "Epic", "Scary", "True story", "Feel-good", "Surprise me" };
int cp_mood_engine(int i) { return i >= 0 && i < CP_NMOODS ? MOODS[i] : -1; }
const char *cp_mood_words(int i) { return i >= 0 && i < CP_NMOODS ? WORDS[i] : NULL; }
int cp_mood_place(int m) { for (int i = 0; i < CP_NMOODS; i++) if (MOODS[i] == m) return i; return -1; }

const char *cp_reason_key(int src, int cold) {
  if (cold) return "Why: among the best rated for this mood, until we learn your taste";
  switch (src) {
    case 1: case 2: return "Why: close to titles you watched";
    case 3: return "Why: a hidden gem for your taste";
    case 4: return "Why: new, and to your taste";
    default: return "Why: from your taste, what you watched and rated"; }
}
int cp_turns(const int *series, int n, int seriesFirst, int *out) {
  int at[2] = { 0, 0 }, kind[2] = { seriesFirst ? 1 : 0, seriesFirst ? 0 : 1 }, t = 0, k = 0; /* at: where each kind's next one is looked for */
  while (k < n) { int got = -1;
    for (int tries = 0; tries < 2 && got < 0; tries++) { int q = (t + tries) % 2;
      for (int i = at[q]; i < n; i++) if ((series[i] != 0) == kind[q]) { got = i; at[q] = i + 1; t = q; break; } }
    if (got < 0) break;
    out[k++] = got; t ^= 1; }
  return k; }
