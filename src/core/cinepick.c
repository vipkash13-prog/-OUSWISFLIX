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

/* ---- a name in Arabic letters (cp_ar_letters) ---- */
static const char *const CP_AR_KNOWN[][2] = {
  { "michael", "مايكل" }, { "john", "جون" }, { "james", "جيمس" }, { "robert", "روبرت" }, { "david", "ديفيد" }, { "chris", "كريس" },
  { "christian", "كريستيان" }, { "christopher", "كريستوفر" }, { "tom", "توم" }, { "thomas", "توماس" }, { "brad", "براد" }, { "will", "ويل" },
  { "william", "ويليام" }, { "smith", "سميث" }, { "jennifer", "جينيفر" }, { "anna", "آنا" }, { "anne", "آن" }, { "mary", "ماري" },
  { "elizabeth", "إليزابيث" }, { "george", "جورج" }, { "jack", "جاك" }, { "paul", "بول" }, { "peter", "بيتر" }, { "daniel", "دانيال" },
  { "jason", "جيسون" }, { "ryan", "رايان" }, { "scarlett", "سكارليت" }, { "emma", "إيما" }, { "emily", "إيميلي" }, { "leonardo", "ليوناردو" },
  { "aaron", "آرون" }, { "cillian", "كيليان" }, { "keanu", "كيانو" }, { "reeves", "ريفز" }, { "johnny", "جوني" }, { "matthew", "ماثيو" },
  { "joseph", "جوزيف" }, { "charles", "تشارلز" }, { "richard", "ريتشارد" }, { "kevin", "كيفن" }, { "steve", "ستيف" }, { "steven", "ستيفن" },
  { "sarah", "سارة" }, { "kate", "كيت" }, { "jessica", "جيسيكا" }, { "natalie", "ناتالي" }, { "margot", "مارغو" }, { "zendaya", "زيندايا" },
  { "pedro", "بيدرو" }, { "oscar", "أوسكار" }, { "henry", "هنري" }, { "harry", "هاري" }, { "jr", "جونيور" }, { "sr", "الأب" },
  { "and", "و" }, { "de", "دي" }, { "van", "فان" }, { "von", "فون" }, { "mc", "ماك" },
};
static int cp_vowel(char c) { return c == 'a' || c == 'e' || c == 'i' || c == 'o' || c == 'u'; }
static int cp_put(char *out, int cap, int n, const char *s) { int l = (int)strlen(s); if (n + l >= cap) return n; memcpy(out + n, s, (size_t)l); out[n + l] = 0; return n + l; }
static int cp_word(const char *w, int L, char *out, int cap, int n) {
  for (size_t k = 0; k < sizeof CP_AR_KNOWN / sizeof CP_AR_KNOWN[0]; k++) if ((int)strlen(CP_AR_KNOWN[k][0]) == L && !strncmp(CP_AR_KNOWN[k][0], w, (size_t)L)) return cp_put(out, cap, n, CP_AR_KNOWN[k][1]);
  for (int i = 0; i < L; i++) {
    char c = w[i], d = i + 1 < L ? w[i + 1] : 0, e = i + 2 < L ? w[i + 2] : 0; int st = i == 0, end = i == L - 1;
    if (i > 0 && c == w[i - 1] && !cp_vowel(c)) continue; /* (a double consonant: once) */
    if (c == 't' && d == 'c' && e == 'h') { n = cp_put(out, cap, n, "تش"); i += 2; continue; }
    if (c == 's' && d == 'c' && e == 'h') { n = cp_put(out, cap, n, "ش"); i += 2; continue; }
    if (c == 's' && d == 'h') { n = cp_put(out, cap, n, "ش"); i++; continue; }
    if (c == 'c' && d == 'h') { n = cp_put(out, cap, n, e == 'r' ? "ك" : "تش"); i++; continue; }
    if (c == 't' && d == 'h') { n = cp_put(out, cap, n, "ث"); i++; continue; }
    if (c == 'p' && d == 'h') { n = cp_put(out, cap, n, "ف"); i++; continue; }
    if (c == 'k' && d == 'h') { n = cp_put(out, cap, n, "خ"); i++; continue; }
    if (c == 'g' && d == 'h') { if (st) n = cp_put(out, cap, n, "غ"); i++; continue; } /* (Hugh, Knight: not said) */
    if (c == 'c' && d == 'k') { n = cp_put(out, cap, n, "ك"); i++; continue; }
    if (c == 'q' && d == 'u') { n = cp_put(out, cap, n, "كو"); i++; continue; }
    if (c == 'w' && d == 'h') { n = cp_put(out, cap, n, "و"); i++; continue; }
    if (c == 'k' && d == 'n' && st) continue; /* (Knight: the k not said) */
    if (c == 'e' && d == 's' && i + 2 == L && i > 0 && !cp_vowel(w[i - 1]) && w[i - 1] != 's' && w[i - 1] != 'x' && w[i - 1] != 'z') { n = cp_put(out, cap, n, "ز"); i++; continue; } /* (Jones) */
    if (cp_vowel(c)) { /* the vowels: long where they sound long, a short e before r and a consonant (Robert) not written */
      if (c == 'o' && (d == 'u' || d == 'o')) { n = cp_put(out, cap, n, st ? "أو" : "و"); i++; continue; }
      if (c == 'o' && d == 'w') { n = cp_put(out, cap, n, i + 2 == L ? "و" : "او"); i++; continue; }
      if ((c == 'e' && (d == 'e' || d == 'a')) || (c == 'i' && d == 'e' && i + 2 == L)) { n = cp_put(out, cap, n, st ? "إي" : "ي"); i++; continue; }
      if (c == 'e' && d == 'y' && i + 2 == L) { n = cp_put(out, cap, n, "ي"); i++; continue; }
      if (c == 'a' && (d == 'i' || d == 'y')) { n = cp_put(out, cap, n, st ? "أي" : "اي"); i++; continue; }
      if (c == 'a' && (d == 'u' || d == 'w')) { n = cp_put(out, cap, n, st ? "أو" : "او"); i++; continue; }
      if (c == 'o' && d == 'a') { n = cp_put(out, cap, n, st ? "أو" : "و"); i++; continue; }
      if (c == 'a' && d == 'a') { n = cp_put(out, cap, n, st ? "آ" : "ا"); i++; continue; }
      int magic = d && !cp_vowel(d) && e == 'e' && i + 3 == L; /* (Kate, Mike, Stone: a vowel before one consonant and a last e) */
      if (c == 'e') { if (end && L > 2) continue; if (!st && d == 'r' && (i + 2 >= L || !cp_vowel(e))) continue; n = cp_put(out, cap, n, st ? "إ" : "ي"); continue; }
      if (c == 'a') { n = cp_put(out, cap, n, magic ? "ي" : st ? "أ" : "ا"); continue; }
      if (c == 'i') { n = cp_put(out, cap, n, magic ? "اي" : st ? "إي" : "ي"); continue; }
      n = cp_put(out, cap, n, st ? "أو" : "و"); continue; }
    switch (c) {
    case 'b': n = cp_put(out, cap, n, "ب"); break; case 'c': n = cp_put(out, cap, n, d == 'e' || d == 'i' || d == 'y' ? "س" : "ك"); break;
    case 'd': n = cp_put(out, cap, n, "د"); break; case 'f': n = cp_put(out, cap, n, "ف"); break;
    case 'g': n = cp_put(out, cap, n, d == 'e' || d == 'i' || d == 'y' ? "ج" : "غ"); break;
    case 'h': if (st || (d && cp_vowel(d) && cp_vowel(w[i - 1]))) n = cp_put(out, cap, n, "ه"); break; /* (a last h, or one after a consonant (Rhea): not said) */
    case 'j': n = cp_put(out, cap, n, "ج"); break; case 'k': case 'q': n = cp_put(out, cap, n, "ك"); break;
    case 'l': n = cp_put(out, cap, n, "ل"); break; case 'm': n = cp_put(out, cap, n, "م"); break; case 'n': n = cp_put(out, cap, n, "ن"); break;
    case 'p': n = cp_put(out, cap, n, "ب"); break; case 'r': n = cp_put(out, cap, n, "ر"); break; case 's': n = cp_put(out, cap, n, "س"); break;
    case 't': n = cp_put(out, cap, n, "ت"); break; case 'v': n = cp_put(out, cap, n, "ف"); break; case 'w': n = cp_put(out, cap, n, "و"); break;
    case 'x': n = cp_put(out, cap, n, "كس"); break; case 'z': n = cp_put(out, cap, n, "ز"); break;
    case 'y': n = cp_put(out, cap, n, st ? "ي" : (d && cp_vowel(d)) ? "ي" : end ? "ي" : "اي"); break;
    default: break; } }
  return n; }
int cp_ar_letters(const char *latin, char *out, int cap) {
  if (!out || cap < 1) return 0;
  out[0] = 0; char w[64]; int L = 0, n = 0;
  if (!latin) return 0;
  for (const unsigned char *p = (const unsigned char *)latin;; p++) {
    unsigned char c = *p; char t = 0;
    if (c >= 'A' && c <= 'Z') t = (char)(c - 'A' + 'a'); else if (c >= 'a' && c <= 'z') t = (char)c;
    else if (c == 0xc3 && p[1]) { unsigned char x = p[1]; p++; /* (the accented Latin letters: their plain letter) */
      t = (x >= 0xa0 && x <= 0xa5) || (x >= 0x80 && x <= 0x85) ? 'a' : (x >= 0xa8 && x <= 0xab) || (x >= 0x88 && x <= 0x8b) ? 'e' : (x >= 0xac && x <= 0xaf) || (x >= 0x8c && x <= 0x8f) ? 'i'
        : (x >= 0xb2 && x <= 0xb6) || x == 0xb8 || (x >= 0x92 && x <= 0x96) || x == 0x98 ? 'o' : (x >= 0xb9 && x <= 0xbc) || (x >= 0x99 && x <= 0x9c) ? 'u' : x == 0xb1 || x == 0x91 ? 'n' : x == 0xa7 || x == 0x87 ? 'c' : 0; }
    else if (c >= 0x80) { if (c >= 0xd8 && c <= 0xdb && p[1]) { if (L) { n = cp_word(w, L, out, cap, n); L = 0; } char a2[3] = { (char)c, (char)p[1], 0 }; n = cp_put(out, cap, n, a2); p++; } continue; } /* (Arabic already: as it is; other scripts left out) */
    if (c >= '0' && c <= '9') { if (L) { n = cp_word(w, L, out, cap, n); L = 0; } char dg[2] = { (char)c, 0 }; n = cp_put(out, cap, n, dg); continue; }
    if (t) { if (L < (int)sizeof w - 1) w[L++] = t; if (L == 2 && w[0] == 'm' && w[1] == 'c' && p[1] >= 'A' && p[1] <= 'Z') { n = cp_word(w, L, out, cap, n); n = cp_put(out, cap, n, " "); L = 0; } continue; } /* (McAvoy: Mc its own) */
    if (c == '\'') continue;
    if (L) { n = cp_word(w, L, out, cap, n); L = 0; }
    if (!c) break;
    if ((c == ' ' || c == '-' || c == '.') && n && out[n - 1] != ' ') n = cp_put(out, cap, n, " "); }
  while (n > 0 && out[n - 1] == ' ') out[--n] = 0;
  return n; }
