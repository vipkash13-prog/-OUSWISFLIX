/* the AI chain after Gemini (core/aichain.c): driven with made-up answers, no network: tests/aichain/run.sh */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cJSON.h"
typedef void (*NetCb)(int status, const unsigned char *body, size_t len, void *ud);
static double NOW = 1000;
double app_now(void) { return NOW; }
const char *store_data_dir(void) { return "/tmp"; }
void httpd_set_aikey_handler(int (*fn)(int, const char *)) { (void)fn; }
struct cJSON *net_json(const unsigned char *b) { return b ? cJSON_Parse((const char *)b) : NULL; }
void net_json_free(struct cJSON *j) { cJSON_Delete(j); }
unsigned char *net_fetch_sync_hdr(const char *u, const char *h, size_t *l, int *st, int t) { (void)u; (void)h; (void)t; *l = 0; *st = 200; return NULL; }
/* the posts: kept, answered by the test */
static struct { char url[300], hdr[300], *body; NetCb cb; void *ud; } Q[16]; static int nq;
unsigned net_post_hdr_t(const char *url, const char *body, const char *ct, const char *hdr, int t, NetCb cb, void *ud) { (void)ct; (void)t;
  snprintf(Q[nq].url, 300, "%s", url); snprintf(Q[nq].hdr, 300, "%s", hdr); Q[nq].body = strdup(body); Q[nq].cb = cb; Q[nq].ud = ud; nq++; return (unsigned)nq; }
static void reply(int st, const char *b) { nq--; NetCb cb = Q[nq].cb; void *ud = Q[nq].ud; free(Q[nq].body); cb(st, (const unsigned char *)b, b ? strlen(b) : 0, ud); }
/* OUSWISFLIX: the app's own server (core/oxproxy.c), stood in: off unless a case turns it on */
static int PX; static int seen[8], nseen;
int oxp_on(void) { return PX; }
int oxp_is(const char *k) { return k && !strcmp(k, "@ouswisflix-server"); }
const char *oxp_base(void) { return "https://px"; }
int oxp_url(const char *u) { return u && !strncmp(u, "https://px", 10); }
void oxp_hdr(char *o, size_t c) { snprintf(o, c, "X-OX-Device: 0123"); }
void oxp_seen(int st) { if (nseen < 8) seen[nseen++] = st; }
static int refusedCalls; void mtrans_own_refused(void) { refusedCalls++; } /* (core/mtrans.c, stood in) */
#include "core/aichain.c"
static int gotSt; static char got[4000];
static void done(int st, const unsigned char *b, size_t n, void *ud) { (void)ud; gotSt = st; snprintf(got, sizeof got, "%.*s", (int)n, b ? (const char *)b : ""); }
static int fails;
#define CHECK(c, what) do { if (!(c)) { printf("FAIL: %s\n", what); fails++; } else printf("ok: %s\n", what); } while (0)
int main(void) {
  snprintf(key[AI_GROQ], 224, "groq-test-key-0123456789abc"); snprintf(key[AI_OPENROUTER], 224, "or-test-key-0123456789abcdef"); pthread_once(&once, init); /* (init reads no files here) */
  snprintf(key[AI_GROQ], 224, "groq-test-key-0123456789abc"); snprintf(key[AI_OPENROUTER], 224, "or-test-key-0123456789abcdef");
  const char *gbody = "{\"contents\":[{\"parts\":[{\"text\":\"You translate film, TV and anime subtitles\\n\\n[\\\"a\\\",\\\"b\\\"]\"}]}],\"generationConfig\":{\"temperature\":0.2,\"responseMimeType\":\"application/json\",\"responseSchema\":{\"type\":\"ARRAY\",\"items\":{\"type\":\"STRING\"}}}}";
  /* 1: Gemini answers: passed through */
  ai_post("t", "G", "x-goog-api-key: k", gbody, 1000, done, NULL); CHECK(nq == 1 && !strcmp(Q[0].url, "G"), "Gemini asked first");
  reply(200, "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"[\\\"\xd8\xa3\\\"]\"}]}}]}"); CHECK(gotSt == 200 && strstr(got, "candidates"), "Gemini's answer as it is");
  /* 2: Gemini 429: Groq takes it, its answer in Gemini's shape */
  ai_post("t", "G", "x-goog-api-key: k", gbody, 1000, done, NULL); reply(429, "{\"error\":{}}");
  CHECK(nq == 1 && strstr(Q[0].url, "/openai/v1/chat/completions") && strstr(Q[0].hdr, "Bearer groq-test"), "Groq asked after Gemini's 429");
  CHECK(strstr(Q[0].body, "openai/gpt-oss-120b") && strstr(Q[0].body, "JSON schema") && strstr(Q[0].body, "reasoning_effort"), "Groq's request: its best model, the schema in the question");
  reply(200, "{\"choices\":[{\"message\":{\"content\":\"<think>x</think>```json\\n[\\\"\xd8\xa8\\\",\\\"\xd8\xaa\\\"]\\n```\"}}]}");
  CHECK(gotSt == 200, "Groq's answer: 200"); { cJSON *j = cJSON_Parse(got); const char *t = cJSON_GetStringValue(cJSON_GetObjectItem(cJSON_GetArrayItem(cJSON_GetObjectItem(cJSON_GetObjectItem(cJSON_GetArrayItem(cJSON_GetObjectItem(j, "candidates"), 0), "content"), "parts"), 0), "text"));
    CHECK(t && !strcmp(t, "[\"\xd8\xa8\",\"\xd8\xaa\"]"), "in Gemini's shape, no thinking, no fences"); cJSON_Delete(j); }
  /* 3: Groq 429 too: its next model, then OpenRouter */
  ai_post("t", "G", "x-goog-api-key: k", gbody, 1000, done, NULL); reply(503, NULL); reply(429, "{}");
  CHECK(nq == 1 && strstr(Q[0].url, "/openai/") && strstr(Q[0].body, "llama-3.3-70b-versatile"), "Groq's next model after its first rests");
  reply(429, "{}"); reply(429, "{}"); CHECK(nq == 1 && strstr(Q[0].url, "/api/v1/chat/completions") && strstr(Q[0].body, ":free"), "OpenRouter's free model after Groq's are spent");
  reply(200, "{\"choices\":[{\"message\":{\"content\":\"[\\\"\xd8\xab\\\"]\"}}]}"); CHECK(gotSt == 200 && strstr(got, "\xd8\xab"), "OpenRouter's answer");
  /* 4: no DeepSeek key: never asked; every one fails: Gemini's own failure back */
  NOW += 1; ai_post("t", "G", "x-goog-api-key: k", gbody, 1000, done, NULL); reply(429, "{\"e\":\"PerDay\"}");
  while (nq) reply(429, "{}"); CHECK(gotSt == 429 && strstr(got, "PerDay"), "none answers: Gemini's own 429 back to the caller");
  /* 5: DeepSeek key added: asked last */
  snprintf(key[AI_DEEPSEEK], 224, "sk-deepseek-test-0123456789"); NOW += 1;
  ai_post("t", "G", "x-goog-api-key: k", gbody, 1000, done, NULL); reply(429, "{}");
  CHECK(nq == 1 && strstr(Q[0].url, "/chat/completions") && strstr(Q[0].body, "deepseek-v4-pro"), "DeepSeek asked when the free ones rest");
  reply(200, "{\"choices\":[{\"message\":{\"content\":\"[\\\"\xd8\xac\\\"]\"}}]}"); CHECK(gotSt == 200 && strstr(got, "\xd8\xac"), "DeepSeek's answer");
  /* 6: Gemini not asked (resting): straight to the others; Gemini 404: back to the caller */
  NOW += 70; ai_post("t", NULL, NULL, gbody, 1000, done, NULL); CHECK(nq == 1 && strstr(Q[0].url, "/openai/"), "Gemini resting: Groq at once"); reply(200, "{\"choices\":[{\"message\":{\"content\":\"[]\"}}]}");
  ai_post("t", "G", "h", gbody, 1000, done, NULL); reply(404, "{}"); CHECK(gotSt == 404 && nq == 0, "Gemini's 404 back to the caller (its next model)");
  /* 7: Gemini 200 with no text (refused): the others */
  ai_post("t", "G", "h", gbody, 1000, done, NULL); reply(200, "{\"promptFeedback\":{\"blockReason\":\"OTHER\"}}"); CHECK(nq == 1 && strstr(Q[0].url, "/openai/"), "Gemini's refusal: Groq"); reply(200, "{\"choices\":[{\"message\":{\"content\":\"[\\\"x\\\"]\"}}]}");
  /* 8: a plain text request (no JSON): the text as it came */
  const char *pb = "{\"contents\":[{\"parts\":[{\"text\":\"Translate this\"}]}],\"generationConfig\":{\"temperature\":0.2}}";
  ai_post("t", "G", "h", pb, 1000, done, NULL); reply(429, "{}"); CHECK(!strstr(Q[0].body, "JSON"), "no JSON asked: none in the question"); reply(200, "{\"choices\":[{\"message\":{\"content\":\"  \xd9\x86\xd8\xb5  \"}}]}");
  CHECK(strstr(got, "\"text\":\"\xd9\x86\xd8\xb5\""), "the plain answer trimmed");
  /* 9 (OUSWISFLIX): the app's server: Groq and OpenRouter with its mark, Gemini through it: no key of the app's in a request */
  NOW += 4000; for (int w = 0; w < AI_NALT; w++) { rest[w] = 0; for (int m = 0; m < 4; m++) { mrest[w][m] = 0; gone[w][m] = 0; } }
  snprintf(key[AI_GROQ], 224, "@ouswisflix-server"); snprintf(key[AI_OPENROUTER], 224, "@ouswisflix-server"); nseen = 0;
  ai_post("t", "https://px/gemini/v1beta/models/m:generateContent", "X-OX-Device: 0123", gbody, 1000, done, NULL);
  reply(200, "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"[\\\"\xd8\xa3\\\"]\"}]}}],\"oxBy\":\"groq openai/gpt-oss-120b\",\"oxAfter\":\"Gemini 429\"}");
  CHECK(gotSt == 200 && nq == 0 && nseen == 1 && seen[0] == 200, "through the server: its answer as it is, the server seen answering");
  ai_post("t", "https://px/gemini/v1beta/models/m:generateContent", "X-OX-Device: 0123", gbody, 1000, done, NULL); reply(429, "{\"error\":{\"message\":\"PerDay\"}}");
  CHECK(nq == 1 && strstr(Q[0].url, "/chat/completions") && strstr(Q[0].body, "deepseek") && strstr(Q[0].hdr, "Bearer sk-deepseek"), "the server's chain failed: Groq and OpenRouter not asked again, DeepSeek (the phone's key) straight");
  reply(200, "{\"choices\":[{\"message\":{\"content\":\"[]\"}}]}");
  key[AI_DEEPSEEK][0] = 0; ai_post("t", NULL, NULL, gbody, 1000, done, NULL);
  CHECK(nq == 1 && !strcmp(Q[0].url, "https://px/groq/openai/v1/chat/completions") && !strcmp(Q[0].hdr, "X-OX-Device: 0123"), "Gemini resting: Groq through the server, this TV's id, no key");
  reply(0, NULL); CHECK(nseen >= 2 && seen[nseen - 1] == 0, "no answer from the server: seen (the message)");
  for (int i = 0; i < nq; i++) CHECK(!strstr(Q[i].hdr, "Bearer @"), "the server's mark never sent as a key");
  while (nq) reply(503, NULL);
  /* OUSWISFLIX: the user's own Gemini key refused by Google: the server from then on, and the same request asked of it at once */
  PX = 1; NOW += 200; nq = 0; gotSt = 0; const char *GU = "https://generativelanguage.googleapis.com/v1beta/models/gemini-2.5-flash:generateContent";
  ai_post("storyw", GU, "x-goog-api-key: own-old-key-0123456789", gbody, 1000, done, NULL);
  reply(400, "{\"error\":{\"code\":400,\"message\":\"API key not valid. Please pass a valid API key.\",\"details\":[{\"reason\":\"API_KEY_INVALID\"}]}}");
  CHECK(refusedCalls == 1 && nq == 1 && !strcmp(Q[0].url, "https://px/gemini/v1beta/models/gemini-2.5-flash:generateContent") && !strcmp(Q[0].hdr, "X-OX-Device: 0123") && strstr(Q[0].body, "You translate"), "own key refused: the same request at once on the server, same model, no key");
  reply(200, "{\"candidates\":[{\"content\":{\"parts\":[{\"text\":\"[\\\"\xd8\xa3\\\"]\"}]}}]}"); CHECK(gotSt == 200 && strstr(got, "candidates"), "the server's answer to the caller");
  NOW += 1; refusedCalls = 0; ai_post("t", GU, "x-goog-api-key: own-0123456789abcdef", gbody, 1000, done, NULL); reply(429, "{\"error\":{\"message\":\"Resource exhausted\"}}");
  CHECK(refusedCalls == 0, "a busy own key (429) is not taken as refused"); while (nq) reply(503, NULL);
  printf(fails ? "%d FAILED\n" : "all passed\n", fails); return fails != 0; }
