/* tests/tastemood: the Private Cinema's moods (src/core/tastemood.h): each a title's own, never a side genre's */
#include <stdio.h>
#include "core/tastemood.h"
static int fails;
#define NG(...) (int)(sizeof((unsigned short[]){ __VA_ARGS__ }) / sizeof(unsigned short))
#define MD(ty, rt, v, ...) tm_mood_bits(ty, (unsigned short[]){ __VA_ARGS__ }, NG(__VA_ARGS__), rt, v, NULL, 0)
#define HAS(m, x) (((m) >> (x)) & 1u)
static void yes(const char *what, unsigned m, int mood) { if (!HAS(m, mood)) { printf("FAIL: %s should be in mood %d\n", what, mood); fails++; } }
static void no(const char *what, unsigned m, int mood) { if (HAS(m, mood)) { printf("FAIL: %s should not be in mood %d\n", what, mood); fails++; } }
int main(void) {
  /* Majid's case: an animated comedy that TMDB also files under Romance is not Romantic, but it is Funny */
  unsigned m = MD('m', 100, 7.5f, 16, 35, 10749, 10751); no("animated romantic comedy", m, TMD_ROMANCE); yes("animated romantic comedy", m, TMD_FUNNY);
  m = MD('m', 115, 7.8f, 10749, 18); yes("romance drama", m, TMD_ROMANCE); no("romance drama", m, TMD_FUNNY);
  m = MD('m', 105, 7.0f, 35, 10749); no("romantic comedy with no drama (Funny only, Majid 367)", m, TMD_ROMANCE); yes("romantic comedy", m, TMD_FUNNY);
  m = MD('m', 130, 7.0f, 28, 12, 10749); no("action film with a side romance", m, TMD_ROMANCE); yes("action film with a side romance", m, TMD_ACTION);
  m = MD('s', 60, 8.0f, 18, 10749); yes("romance series (keyword)", m, TMD_ROMANCE);
  m = MD('s', 60, 8.0f, 18, 80, 10749); no("crime drama series with a love story", m, TMD_ROMANCE);
  /* Mystery: a mystery, not any drama or science fiction */
  m = MD('m', 120, 7.5f, 9648, 53); yes("mystery thriller", m, TMD_MIND); yes("mystery thriller", m, TMD_THRILL);
  m = MD('m', 140, 7.5f, 878, 18); no("science fiction drama", m, TMD_MIND); no("science fiction drama", m, TMD_ROMANCE);
  m = MD('m', 95, 7.0f, 16, 9648, 10751); no("animated family mystery", m, TMD_MIND);
  m = MD('m', 100, 6.5f, 35, 9648); no("comedy mystery", m, TMD_MIND);
  /* Scary: horror, not a horror comedy, not a cartoon */
  m = MD('m', 100, 6.8f, 27, 53); yes("horror", m, TMD_SCARY); no("horror", m, TMD_THRILL); no("horror", m, TMD_MIND);
  m = MD('m', 95, 7.0f, 35, 27); no("horror comedy", m, TMD_SCARY);
  m = MD('m', 90, 6.5f, 16, 27, 10751); no("animated monster film", m, TMD_SCARY);
  /* Action: action, no cartoon, no comedy first */
  m = MD('m', 117, 8.4f, 16, 28, 12); no("animated action", m, TMD_ACTION);
  m = MD('m', 110, 6.5f, 35, 28); no("comedy with action second", m, TMD_ACTION); yes("comedy with action second", m, TMD_FUNNY); no("comedy with action second", m, TMD_SCARY);
  m = MD('s', 50, 8.0f, 10759, 18); yes("action series", m, TMD_ACTION);
  /* Thrill */
  m = MD('m', 120, 7.2f, 80, 53, 18); yes("crime thriller", m, TMD_THRILL);
  m = MD('m', 120, 7.2f, 35, 18, 53); no("comedy with a thriller tag", m, TMD_THRILL);
  /* Funny: a comedy first or second */
  m = MD('m', 128, 7.9f, 35, 18, 10749, 10402); yes("La La Land", m, TMD_ROMANCE); yes("La La Land", m, TMD_FUNNY); no("La La Land", m, TMD_THRILL);
  m = MD('m', 194, 7.9f, 18, 10749); yes("Titanic", m, TMD_ROMANCE); no("Titanic", m, TMD_ACTION);
  m = MD('s', 70, 8.7f, 35, 18, 10749); yes("Crash Landing on You", m, TMD_ROMANCE);
  m = MD('m', 148, 8.4f, 28, 878, 12, 9648, 53); no("Inception", m, TMD_ROMANCE); yes("Inception", m, TMD_MIND); yes("Inception", m, TMD_ACTION);
  /* Epic: grand, long, no cartoon */
  m = MD('m', 160, 8.2f, 12, 14, 28); yes("long fantasy adventure", m, TMD_EPIC);
  m = MD('m', 100, 8.0f, 16, 12, 14); no("animated adventure", m, TMD_EPIC);
  m = MD('s', 55, 8.5f, 18, 10765); yes("drama series with fantasy second", m, TMD_EPIC);
  /* True story */
  m = MD('m', 95, 7.5f, 99); yes("documentary", m, TMD_TRUE);
  m = MD('m', 90, 7.0f, 16, 99); no("animated documentary-ish", m, TMD_TRUE);
  m = MD('m', 150, 8.0f, 18, 36); yes("history drama", m, TMD_TRUE);
  /* Thrill and Mystery hold no horror title, Feel-good no epic or tragedy */
  m = MD('s', 60, 8.6f, 18, 9648, 27); yes("The Haunting of Hill House", m, TMD_SCARY); no("The Haunting of Hill House", m, TMD_THRILL); no("The Haunting of Hill House", m, TMD_MIND);
  m = MD('m', 166, 8.1f, 878, 12, 28); yes("Dune: Part Two", m, TMD_EPIC); no("Dune: Part Two", m, TMD_FEELGOOD);
  m = MD('m', 194, 7.9f, 18, 10749); no("Titanic", m, TMD_FEELGOOD);
  m = MD('s', 55, 7.8f, 10759, 9648, 18, 53); no("Squid Game", m, TMD_EPIC); yes("Squid Game", m, TMD_THRILL);
  m = MD('m', 100, 7.5f, 16, 35, 10751); yes("animated family comedy", m, TMD_FEELGOOD);
  /* Majid, 367: a comedy with only a love story is not Romantic; a police series is not Epic */
  m = MD('m', 105, 6.8f, 35, 10749); no("Focker-in-Law (comedy, romance)", m, TMD_ROMANCE); yes("Focker-in-Law (comedy, romance)", m, TMD_FUNNY);
  m = MD('m', 105, 6.8f, 35, 10751, 10749); no("family comedy with a romance tag", m, TMD_ROMANCE);
  m = MD('s', 43, 7.6f, 80, 10759, 18); no("FBI (crime, action & adventure, drama)", m, TMD_EPIC);
  m = MD('s', 45, 7.2f, 10759, 18); no("action & adventure series alone", m, TMD_EPIC);
  /* Majid, 372: Romantic only with romance leading or with drama; a romantic comedy (romance first, comedy, no drama) is Funny's */
  m = MD('m', 102, 7.0f, 10749, 35); no("romantic comedy, romance first (Funny's, 372)", m, TMD_ROMANCE); yes("romantic comedy, romance first", m, TMD_FUNNY);
  m = MD('m', 120, 7.4f, 10749); yes("a romance alone", m, TMD_ROMANCE);
  m = MD('m', 110, 7.2f, 35, 18, 10749); yes("comedy, drama and romance", m, TMD_ROMANCE);
  /* Epic: epic, history, fantasy, war; no crime, police or investigation */
  m = MD('s', 50, 8.1f, 10765, 9648, 18); no("fantasy series with an investigation (Mystery)", m, TMD_EPIC);
  m = MD('m', 150, 7.6f, 36, 10752, 18); yes("long history war film", m, TMD_EPIC);
  m = MD('s', 55, 8.0f, 10768, 18); yes("war series", m, TMD_EPIC);
  m = MD('m', 135, 7.4f, 37, 18); no("western (not one of epic, history, fantasy, war)", m, TMD_EPIC);
  m = MD('s', 57, 8.5f, 10765, 18, 10759); yes("Game of Thrones", m, TMD_EPIC);
  m = MD('m', 155, 8.0f, 36, 18, 10752); yes("long war history film", m, TMD_EPIC);
  /* Surprise: every title */
  m = MD('m', 90, 5.0f, 16); yes("anything", m, TMD_SURPRISE);
  /* OUSWISFLIX (Majid 376): the same kind a mood under ten is filled with (tm_mood_loose), Majid's lines kept */
  #define LO(m, ty, ...) tm_mood_loose(m, ty, (unsigned short[]){ __VA_ARGS__ }, NG(__VA_ARGS__))
  if (!LO(TMD_ROMANCE, 'm', 18, 10749)) { printf("FAIL: a romantic drama (drama first) should fill Romantic\n"); fails++; }
  if (!LO(TMD_ROMANCE, 's', 10765, 10749, 18)) { printf("FAIL: a fantasy romance drama series should fill Romantic\n"); fails++; }
  if (LO(TMD_ROMANCE, 'm', 35, 10749)) { printf("FAIL: a romantic comedy without drama should never fill Romantic\n"); fails++; }
  if (LO(TMD_ROMANCE, 'm', 16, 10749, 18)) { printf("FAIL: a cartoon should never fill Romantic\n"); fails++; }
  if (LO(TMD_ROMANCE, 'm', 80, 10749, 18)) { printf("FAIL: a crime title should never fill Romantic\n"); fails++; }
  if (!LO(TMD_EPIC, 'm', 12, 14)) { printf("FAIL: a short fantasy adventure film should fill Epic\n"); fails++; }
  if (LO(TMD_EPIC, 's', 10765, 9648)) { printf("FAIL: a fantasy investigation series should never fill Epic\n"); fails++; }
  if (LO(TMD_EPIC, 'm', 12, 80)) { printf("FAIL: an adventure with crime should never fill Epic\n"); fails++; }
  if (!LO(TMD_TRUE, 'm', 18, 10752)) { printf("FAIL: a war drama should fill True story\n"); fails++; }
  if (!LO(TMD_TRUE, 's', 99)) { printf("FAIL: a documentary series should fill True story\n"); fails++; }
  if (LO(TMD_TRUE, 'm', 16, 99)) { printf("FAIL: a cartoon should never fill True story\n"); fails++; }
  if (!LO(TMD_MIND, 's', 80, 18)) { printf("FAIL: a crime drama should fill Mystery\n"); fails++; }
  if (LO(TMD_SCARY, 'm', 35, 27)) { printf("FAIL: a horror comedy should never fill Scary\n"); fails++; }
  if (LO(TMD_FEELGOOD, 'm', 35, 27)) { printf("FAIL: a horror comedy should never fill Feel-good\n"); fails++; }
  if (!LO(TMD_SURPRISE, 'm', 99)) { printf("FAIL: Surprise me takes any title\n"); fails++; }
  #undef LO
  printf("tastemood %s: %d failed\n", fails ? "FAIL" : "ok", fails); return fails != 0; }
