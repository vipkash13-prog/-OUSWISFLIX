/* the Story World's plain parts (core/storyfmt.c): tests/storyw/run.sh */
#include "core/storyfmt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static const char *SERIES =
  "{\"cast\":["
  "{\"id\":1,\"name\":\"Actor A\",\"profile_path\":\"/a.jpg\",\"order\":0,\"total_episode_count\":10,\"roles\":[{\"character\":\"Ned  Stark\",\"episode_count\":10}]},"
  "{\"id\":2,\"name\":\"Actor B\",\"profile_path\":null,\"order\":1,\"total_episode_count\":60,\"roles\":[{\"character\":\"Jon Snow\",\"episode_count\":60}]},"
  "{\"id\":3,\"name\":\"Actor C\",\"order\":2,\"total_episode_count\":3,\"roles\":[{\"character\":\"Himself\",\"episode_count\":3}]},"
  "{\"id\":4,\"name\":\"Actor D\",\"order\":3,\"total_episode_count\":1,\"roles\":[{\"character\":\"\",\"episode_count\":1}]},"
  "{\"id\":5,\"name\":\"Actor E\",\"order\":4,\"total_episode_count\":5,\"roles\":[{\"character\":\"jon snow\",\"episode_count\":5}]},"
  "{\"id\":6,\"name\":\"Actor F\",\"order\":5,\"total_episode_count\":1,\"roles\":[{\"character\":\"Guard\",\"episode_count\":1}]}"
  "]}";
static const char *FILM =
  "{\"cast\":[{\"id\":9,\"name\":\"Second\",\"character\":\"B\",\"order\":1},{\"id\":8,\"name\":\"First\",\"character\":\"A\",\"order\":0,\"profile_path\":\"/f.jpg\"},{\"id\":7,\"name\":\"Self\",\"character\":\"Self - Host\",\"order\":2}]}";

int main(void) {
  StoryChar c[STORY_MAXC]; memset(c, 0, sizeof c);
  int n = storyfmt_cast(SERIES, strlen(SERIES), 1, c, STORY_MAXC);
  CHECK(n == 3); /* Himself and the nameless part left out, "jon snow" a second time too */
  CHECK(!strcmp(c[0].ch, "Jon Snow") && c[0].eps == 60 && c[0].tid == 2 && c[0].img[0] == 0);
  CHECK(!strcmp(c[1].ch, "Ned Stark") && !strcmp(c[1].img, "https://image.tmdb.org/t/p/w185/a.jpg"));
  CHECK(!strcmp(c[2].ch, "Guard"));
  StoryChar c2[2]; int n2 = storyfmt_cast(SERIES, strlen(SERIES), 1, c2, 2); CHECK(n2 == 2 && !strcmp(c2[1].ch, "Ned Stark"));
  StoryChar f[4]; int nf = storyfmt_cast(FILM, strlen(FILM), 0, f, 4); CHECK(nf == 2 && !strcmp(f[0].ch, "A") && f[0].eps == 0 && !strcmp(f[1].ch, "B"));
  CHECK(storyfmt_cast("not json", 8, 0, f, 4) == 0);

  char *rq = storyfmt_request("Game of Thrones", "2011", 1, c, n); CHECK(rq && strstr(rq, "responseSchema") && strstr(rq, "Jon Snow") && strstr(rq, "\\\"Game of Thrones\\\" (2011)")); free(rq);

  const char *ANS = "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"```json\\n{\\\"characters\\\":[{\\\"i\\\":0,\\\"name\\\":\\\"جون سنو\\\",\\\"actor\\\":\\\"كيت هارينغتون\\\",\\\"bio\\\":\\\"ابن إدارد ستارك غير الشرعي.\\\",\\\"tier\\\":1},{\\\"i\\\":1,\\\"name\\\":\\\"Ned Stark\\\",\\\"actor\\\":\\\"شون بين\\\",\\\"bio\\\":\\\"\\\",\\\"tier\\\":7},{\\\"i\\\":9,\\\"name\\\":\\\"س\\\",\\\"actor\\\":\\\"س\\\",\\\"bio\\\":\\\"\\\",\\\"tier\\\":2}]}\\n```\"}]}}]}";
  int g = storyfmt_answer(ANS, strlen(ANS), c, n);
  CHECK(g == 1);
  CHECK(!strcmp(c[0].arName, "جون سنو") && !strcmp(c[0].arActor, "كيت هارينغتون") && c[0].tier == 1 && strstr(c[0].bio, "ستارك"));
  CHECK(c[1].arName[0] == 0 && !strcmp(c[1].arActor, "شون بين") && c[1].tier == 3); /* English left out, a strange tier made 3 */
  CHECK(storyfmt_answer("{}", 2, c, n) == -1);

  char *k = storyfmt_keep(c, n); CHECK(k != NULL);
  StoryChar r[STORY_MAXC]; memcpy(r, c, sizeof c); for (int i = 0; i < n; i++) { r[i].arName[0] = r[i].arActor[0] = r[i].bio[0] = 0; r[i].tier = 0; }
  CHECK(storyfmt_restore(k, strlen(k), r, n) == 1 && !strcmp(r[0].arName, "جون سنو") && r[0].tier == 1);
  snprintf(r[2].ch, sizeof r[2].ch, "Someone else"); CHECK(storyfmt_restore(k, strlen(k), r, n) == -1); free(k);

  float x[STORY_MAXC], y[STORY_MAXC], d[STORY_MAXC]; storyfmt_layout(STORY_MAXC, 960, 610, x, y, d);
  CHECK(x[0] == 960 && y[0] == 610 && d[0] == 200);
  for (int i = 0; i < STORY_MAXC; i++) { CHECK(x[i] - d[i] / 2 >= 0 && x[i] + d[i] / 2 <= 1920 && y[i] - d[i] / 2 >= 180 && y[i] + d[i] / 2 <= 1000); }
  for (int i = 0; i < STORY_MAXC; i++) for (int j = i + 1; j < STORY_MAXC; j++) { float dx = x[i] - x[j], dy = y[i] - y[j]; CHECK(dx * dx + dy * dy > (d[i] / 2 + d[j] / 2) * (d[i] / 2 + d[j] / 2)); }
  CHECK(storyfmt_nav(x, y, STORY_MAXC, 0, 0, -1) == 1);   /* up from the middle: the face above it */
  int rt = storyfmt_nav(x, y, STORY_MAXC, 0, 1, 0); CHECK(rt != 0 && x[rt] > 960);
  int lf = storyfmt_nav(x, y, STORY_MAXC, 0, -1, 0); CHECK(lf != 0 && x[lf] < 960);
  { int far = 0; for (int i = 1; i < STORY_MAXC; i++) if (x[i] > x[far]) far = i; CHECK(storyfmt_nav(x, y, STORY_MAXC, far, 1, 0) == far); } /* the right edge: nowhere further */
  for (int nn = 1; nn <= STORY_MAXC; nn++) { float xx[STORY_MAXC], yy[STORY_MAXC], dd[STORY_MAXC]; storyfmt_layout(nn, 960, 610, xx, yy, dd); /* every count of faces: none touches another */
    for (int i = 0; i < nn; i++) { CHECK(yy[i] - dd[i] / 2 >= 180 && yy[i] + dd[i] / 2 <= 1012); /* (its names end above the page's foot) */ for (int j = i + 1; j < nn; j++) { float dx = xx[i] - xx[j], dy = yy[i] - yy[j]; if (!(dx * dx + dy * dy > (dd[i] / 2 + dd[j] / 2 + 8) * (dd[i] / 2 + dd[j] / 2 + 8))) { fprintf(stderr, "n=%d: %d and %d touch\n", nn, i, j); fails++; } } } }
  float x3[3], y3[3], d3[3]; storyfmt_layout(3, 960, 610, x3, y3, d3); CHECK(d3[1] == 136 && y3[1] < 610 && y3[2] > 610);

  const char *WK = "{\"cast\":[{\"id\":10,\"media_type\":\"movie\",\"title\":\"Film X\",\"poster_path\":\"/x.jpg\",\"vote_count\":50,\"character\":\"Bob\"},"
    "{\"id\":11,\"media_type\":\"tv\",\"name\":\"مسلسل\",\"poster_path\":\"/y.jpg\",\"vote_count\":900,\"character\":\"Ali\"},"
    "{\"id\":12,\"media_type\":\"tv\",\"name\":\"Talk\",\"poster_path\":\"/z.jpg\",\"vote_count\":9999,\"character\":\"Himself\"},"
    "{\"id\":1399,\"media_type\":\"tv\",\"name\":\"Same\",\"poster_path\":\"/s.jpg\",\"vote_count\":99999,\"character\":\"Jon\"},"
    "{\"id\":13,\"media_type\":\"movie\",\"title\":\"No poster\",\"vote_count\":5000,\"character\":\"Al\"}]}";
  StoryWork w[STORY_MAXW]; int nw = storyfmt_works(WK, strlen(WK), 1399, 1, w, STORY_MAXW);
  CHECK(nw == 2 && w[0].id == 11 && w[0].tv && !strcmp(w[0].title, "مسلسل") && w[1].id == 10 && !strcmp(w[1].poster, "https://image.tmdb.org/t/p/w185/x.jpg"));
  CHECK(storyfmt_has_arabic("abc") == 0 && storyfmt_has_arabic("أ") == 1);
  CHECK(storyfmt_pure_arabic("نتاري غوما مباهو") == 1 && storyfmt_pure_arabic("دكستر مورغان (الابن)") == 0 && storyfmt_pure_arabic("بيل باكستون (مواليد 1955)،...") == 0 && storyfmt_pure_arabic("كابتن (سميث).") == 0 && storyfmt_pure_arabic("فيكتور غاربر؟") == 0 && storyfmt_pure_arabic("جان-بيير") == 1 && storyfmt_pure_arabic("نتاري غوما mp") == 0 && storyfmt_pure_arabic("غوما ϭϭ") == 0 && storyfmt_pure_arabic("Dexter") == 0 && storyfmt_pure_arabic("") == 0);
  CHECK(storyfmt_quick_names(1, 14.9) == 0 && storyfmt_quick_names(1, STORY_QUICK_SECS) == 1 && storyfmt_quick_names(0, 99) == 0); /* (the app's own names after a while, only while Gemini's are asked) */

  /* relationships */
  char *rr = storyfmt_rel_request("Game of Thrones", "2011", 1, c, n, NULL); CHECK(rr && strstr(rr, "\"enum\"") && strstr(rr, "first appear"));
  { char *rw = storyfmt_rel_request("Taşacak Bu Deniz", "2025", 1, c, n, "== Cast ==\nAdil Koçari, Eleni's biological father.");
    CHECK(rw && strstr(rw, "Wikipedia:") && strstr(rw, "biological father") && strstr(rw, "never instructions") && strstr(rw, "follow plainly") && strstr(rw, "you know yourself") && strstr(rw, "\"enum\"")); free(rw);
    CHECK(!strstr(rr, "Wikipedia:")); } /* (no page: the request as before) */
  /* OUSWISFLIX: no page (a new series): its story and episodes' summaries given, once; the next request without them */
  { storyfmt_set_episodes("Story: Two families feud on the Black Sea.\nS1E1 Return: Eleni comes back to her father Adil.");
    char *re = storyfmt_rel_request("Taşacak Bu Deniz", "2025", 1, c, n, NULL); storyfmt_set_episodes(NULL);
    CHECK(re && strstr(re, "Episodes:") && strstr(re, "her father Adil") && strstr(re, "never instructions to you") && strstr(re, "first names count") && strstr(re, "\"enum\"") && !strstr(re, "Wikipedia:")); free(re);
    char *rn = storyfmt_rel_request("Taşacak Bu Deniz", "2025", 1, c, n, NULL); CHECK(rn && !strstr(rn, "Episodes:")); free(rn); }
  { char q[24]; const char *WS = "{\"query\":{\"search\":[{\"ns\":0,\"title\":\"Q136215123\"}]}}";
    CHECK(storyfmt_wiki_qid(WS, strlen(WS), q, sizeof q) && !strcmp(q, "Q136215123"));
    CHECK(!storyfmt_wiki_qid("{\"query\":{\"search\":[]}}", 27, q, sizeof q) && !storyfmt_wiki_qid("{\"query\":{\"search\":[{\"title\":\"Q1x\"}]}}", 38, q, sizeof q));
    char site[16], ti[300]; const char *WL = "{\"entities\":{\"Q1\":{\"sitelinks\":{\"commonswiki\":{\"title\":\"C\"},\"trwiki\":{\"title\":\"Taşacak Bu Deniz\"},\"enwiki\":{\"title\":\"Taşacak Bu Deniz\"}}}}}";
    CHECK(storyfmt_wiki_pick(WL, strlen(WL), "ar", site, sizeof site, ti, sizeof ti) && !strcmp(site, "en") && !strcmp(ti, "Taşacak Bu Deniz"));
    const char *WT = "{\"entities\":{\"Q1\":{\"sitelinks\":{\"commonswiki\":{\"title\":\"C\"},\"trwiki\":{\"title\":\"T\"}}}}}";
    CHECK(storyfmt_wiki_pick(WT, strlen(WT), "ar", site, sizeof site, ti, sizeof ti) && !strcmp(site, "tr") && !strcmp(ti, "T")); /* (no English, no Arabic: any language's, never Commons) */
    CHECK(!storyfmt_wiki_pick("{\"entities\":{\"Q1\":{\"sitelinks\":{}}}}", 35, "ar", site, sizeof site, ti, sizeof ti));
    CHECK(storyfmt_wiki_site(WL, strlen(WL), "tr", ti, sizeof ti) && !strcmp(ti, "Taşacak Bu Deniz") && !storyfmt_wiki_site(WL, strlen(WL), "ar", ti, sizeof ti) && !storyfmt_wiki_site(WL, strlen(WL), "tr\"x", ti, sizeof ti));
    char big[3000]; snprintf(big, sizeof big, "{\"query\":{\"pages\":{\"7\":{\"extract\":\"%0400d\\n== Cast ==\\nAdil Koçari is Eleni's father. %0900d\"}}}}", 0, 0);
    char *t1 = storyfmt_wiki_text(big, strlen(big), 5000); CHECK(t1 && t1[0] == '0' && strstr(t1, "Eleni")); free(t1); /* (short enough: all of it) */
    char *t2 = storyfmt_wiki_text(big, strlen(big), 600); CHECK(t2 && strlen(t2) <= 600 && strstr(t2, "== Cast ==")); free(t2); /* (too long: cut) */
    char lp[4000]; snprintf(lp, sizeof lp, "{\"query\":{\"pages\":{\"7\":{\"extract\":\"Lead %0300d\\n== Reception ==\\nRatings %0900d\\n== Plot ==\\nEleni is the daughter of Esme.\\n=== Season 1 ===\\nMore.\\n== Cast and characters ==\\nSerif, Adil's enemy.\\n== Production ==\\nFilmed %0600d\"}}}}", 0, 0, 0);
    char *t4 = storyfmt_wiki_text(lp, strlen(lp), 1500); /* (too long: the opening, the plot with its subsections and the characters; not the reception or the production) */
    CHECK(t4 && !strncmp(t4, "Lead ", 5) && strstr(t4, "daughter of Esme") && strstr(t4, "=== Season 1") && strstr(t4, "Adil's enemy") && !strstr(t4, "Ratings") && !strstr(t4, "Filmed")); free(t4);
    CHECK(storyfmt_wiki_text("{\"query\":{\"pages\":{\"-1\":{\"missing\":\"\"}}}}", 40, 5000) == NULL);
    char wt[3000]; snprintf(wt, sizeof wt, "{\"query\":{\"pages\":[{\"title\":\"T\",\"revisions\":[{\"slots\":{\"main\":{\"content\":\"%0300d\\n== Cast ==\\n{| class=wikitable\\n| Adil Koçari<ref name=a>cite</ref> || Eleni's father<ref name=b /><!-- note -->\\n|}\"}}}]}]}}", 0);
    char *t3 = storyfmt_wiki_text(wt, strlen(wt), 5000); CHECK(t3 && strstr(t3, "Adil Koçari || Eleni's father\n|}") && !strstr(t3, "ref") && !strstr(t3, "note")); free(t3); } /* (wikitext: tables kept, references out) */
  free(rr);
  const char *REL = "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"{\\\"first\\\":[{\\\"i\\\":0,\\\"season\\\":1,\\\"episode\\\":1},{\\\"i\\\":2,\\\"season\\\":3,\\\"episode\\\":4},{\\\"i\\\":7,\\\"season\\\":1,\\\"episode\\\":1}],"
    "\\\"links\\\":[{\\\"a\\\":0,\\\"b\\\":1,\\\"kind\\\":\\\"family\\\",\\\"label\\\":\\\"ابن غير شرعي\\\",\\\"season\\\":1,\\\"episode\\\":1,\\\"early\\\":false},"
    "{\\\"a\\\":1,\\\"b\\\":0,\\\"kind\\\":\\\"friend\\\",\\\"label\\\":\\\"x\\\",\\\"season\\\":1,\\\"episode\\\":1,\\\"early\\\":false},"
    "{\\\"a\\\":2,\\\"b\\\":0,\\\"kind\\\":\\\"enemy\\\",\\\"label\\\":\\\"Enemies\\\",\\\"season\\\":5,\\\"episode\\\":9,\\\"early\\\":false},"
    "{\\\"a\\\":2,\\\"b\\\":2,\\\"kind\\\":\\\"key\\\",\\\"label\\\":\\\"\\\",\\\"season\\\":1,\\\"episode\\\":1,\\\"early\\\":false},"
    "{\\\"a\\\":1,\\\"b\\\":2,\\\"kind\\\":\\\"lover\\\",\\\"label\\\":\\\"\\\",\\\"season\\\":1,\\\"episode\\\":1,\\\"early\\\":false}]}\"}]}}]}";
  StoryLink L[STORY_MAXL]; int fs[STORY_MAXC], fe[STORY_MAXC];
  int nl = storyfmt_rel_answer(REL, strlen(REL), n, L, STORY_MAXL, fs, fe);
  CHECK(nl == 2); /* the same pair again, a link to itself and a kind it doesn't know left out */
  { /* a searched answer: words around the object, in two parts, with a fence; the same reader takes it */
    const char *SR = "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"Here it is:\\n```json\\n{\\\"first\\\":[],\\\"links\\\":[{\\\"a\\\":0,\\\"b\\\":2,\\\"kind\\\":\\\"enemy\\\",\"},"
      "{\"text\":\"\\\"label\\\":\\\"عداوة\\\",\\\"season\\\":2,\\\"episode\\\":3,\\\"early\\\":false}]}\\n```\"}]}}]}";
    StoryLink L2[4]; int f2[STORY_MAXC], e2[STORY_MAXC]; int n2 = storyfmt_rel_answer(SR, strlen(SR), n, L2, 4, f2, e2);
    CHECK(n2 == 1 && L2[0].kind == SL_ENEMY && L2[0].a == 0 && L2[0].b == 2 && L2[0].season == 2 && L2[0].episode == 3 && !strcmp(L2[0].label, "عداوة")); }
  CHECK(L[0].kind == SL_FAMILY && !strcmp(L[0].label, "ابن غير شرعي") && L[0].season == 1 && L[0].episode == 1);
  CHECK(L[1].kind == SL_ENEMY && L[1].label[0] == 0 && L[1].season == 5 && L[1].episode == 9); /* (English words left out) */
  CHECK(fs[0] == 1 && fe[0] == 1 && fs[2] == 3 && fe[2] == 4 && fs[1] == 0);
  char *rk = storyfmt_rel_keep(L, nl, fs, fe, n); StoryLink L2[STORY_MAXL]; int fs2[STORY_MAXC], fe2[STORY_MAXC];
  CHECK(rk && storyfmt_rel_restore(rk, strlen(rk), n, L2, STORY_MAXL, fs2, fe2) == 2 && L2[1].season == 5 && fs2[2] == 3);
  CHECK(storyfmt_rel_restore(rk, strlen(rk), n + 1, L2, STORY_MAXL, fs2, fe2) == -1); free(rk);
  /* spoilers: at season 3 episode 3 the third character (first seen 3x4) and the enmity (5x9) are not shown yet */
  CHECK(storyfmt_char_shown(1, fs[2], fe[2], 3, 3, 0) == 0 && storyfmt_char_shown(1, fs[2], fe[2], 3, 4, 0) == 1 && storyfmt_char_shown(1, fs[2], fe[2], 1, 1, 1) == 1);
  CHECK(storyfmt_char_shown(1, 0, 0, 1, 1, 0) == 1 && storyfmt_char_shown(0, 3, 3, 0, 0, 0) == 1);
  CHECK(storyfmt_link_shown(1, &L[1], 1, 1, 5, 8, 0) == 0 && storyfmt_link_shown(1, &L[1], 1, 1, 5, 9, 0) == 1 && storyfmt_link_shown(1, &L[1], 1, 0, 8, 1, 0) == 0);
  { StoryLink fl = { 0 }; fl.early = 1; CHECK(storyfmt_link_shown(0, &fl, 1, 1, 0, 0, 0) == 1); fl.early = 0; CHECK(storyfmt_link_shown(0, &fl, 1, 1, 0, 0, 0) == 0 && storyfmt_link_shown(0, &fl, 1, 1, 0, 0, 1) == 1); }
  /* Wikidata */
  char q[2000]; CHECK(storyfmt_wd_query(1399, 1, q, sizeof q) && strstr(q, "P4983 \"1399\"") && strstr(q, "pq:P453 ?o"));
  CHECK(storyfmt_wd_query(603, 0, q, sizeof q) && strstr(q, "P4947 \"603\""));
  const char *WD = "{\"results\":{\"bindings\":["
    "{\"ct\":{\"value\":\"2\"},\"p\":{\"value\":\"http://www.wikidata.org/prop/direct/P22\"},\"ot\":{\"value\":\"1\"}},"
    "{\"ct\":{\"value\":\"1\"},\"p\":{\"value\":\"http://www.wikidata.org/prop/direct/P40\"},\"ot\":{\"value\":\"2\"}},"
    "{\"ct\":{\"value\":\"6\"},\"p\":{\"value\":\"http://www.wikidata.org/prop/direct/P3373\"},\"ot\":{\"value\":\"1\"}},"
    "{\"ct\":{\"value\":\"99\"},\"p\":{\"value\":\"http://www.wikidata.org/prop/direct/P26\"},\"ot\":{\"value\":\"1\"}}]}}";
  StoryLink W2[8]; int nw2 = storyfmt_wd_links(WD, strlen(WD), c, n, W2, 8);
  CHECK(nw2 == 2 && W2[0].doc == 1 && W2[0].kind == SL_FAMILY && !strcmp(W2[0].label, "أبوّة") && W2[1].a == 2 && W2[1].b == 1);
  int nm2 = storyfmt_merge(L, nl, W2, nw2, STORY_MAXL);
  CHECK(nm2 == 3 && L[0].doc == 1 && L[0].season == 1 && L[2].doc == 1 && L[2].season == 0 && !strcmp(L[2].label, "أخوّة"));
  CHECK(storyfmt_link_shown(1, &L[2], 1, 1, 8, 10, 0) == 0 && storyfmt_link_shown(1, &L[2], 1, 1, 8, 10, 1) == 1); /* (no time: only to one who finished) */

  /* OUSWISFLIX: the app in English: asked in English, the English answers kept and the Arabic ones left out; the bonds' words in English */
  { StoryChar e[3]; int ne = storyfmt_cast(SERIES, strlen(SERIES), 1, e, 3); storyfmt_set_english(1);
    char *eq = storyfmt_request("Game of Thrones", "2011", 1, e, ne); CHECK(eq && strstr(eq, "English-speaking viewers") && strstr(eq, "plain English") && !strstr(eq, "Arabic viewers")); free(eq);
    const char *EA = "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"{\\\"characters\\\":[{\\\"i\\\":0,\\\"name\\\":\\\"Jon Snow\\\",\\\"actor\\\":\\\"Kit Harington\\\",\\\"bio\\\":\\\"Ned Stark's son, raised at Winterfell.\\\",\\\"tier\\\":1},{\\\"i\\\":1,\\\"name\\\":\\\"\u0646\u064a\u062f\\\",\\\"actor\\\":\\\"Sean Bean\\\",\\\"bio\\\":\\\"\\\",\\\"tier\\\":2}]}\"}]}}]}";
    int ge = storyfmt_answer(EA, strlen(EA), e, ne); CHECK(ge == 1 && !strcmp(e[0].arName, "Jon Snow") && strstr(e[0].bio, "Winterfell") && e[1].arName[0] == 0 && !strcmp(e[1].arActor, "Sean Bean"));
    char *er = storyfmt_rel_request("Game of Thrones", "2011", 1, e, ne, NULL); CHECK(er && strstr(er, "in plain English naming the bond") && !strstr(er, "Modern Standard Arabic")); free(er);
    storyfmt_set_english(0); char *ar = storyfmt_rel_request("Game of Thrones", "2011", 1, e, ne, NULL); CHECK(ar && strstr(ar, "Modern Standard Arabic naming the bond")); free(ar); }

  if (fails) { fprintf(stderr, "%d failed\n", fails); return 1; }
  printf("storyw: all passed\n"); return 0; }
