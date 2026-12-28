/* OUSWISFLIX: core/acctlist.c: one change to the account's addon list, the others left exactly as they are */
#include "core/acctlist.h"
#include <stdio.h>
#include <string.h>
static int fails, cases;
#define CHECK(c, m) do { cases++; if (c) printf("ok: %s\n", m); else { printf("FAIL: %s\n", m); fails++; } } while (0)
static const char *LIST = "[{\"transportUrl\":\"https://v3-cinemeta.strem.io/manifest.json\",\"transportName\":\"http\",\"manifest\":{\"id\":\"com.linvo.cinemeta\",\"name\":\"Cinemeta\",\"version\":\"3\"},\"flags\":{\"official\":true,\"protected\":true}},"
  "{\"transportUrl\":\"https://a.example/manifest.json\",\"transportName\":\"http\",\"manifest\":{\"id\":\"a\",\"name\":\"A\",\"version\":\"1\",\"catalogs\":[{\"type\":\"movie\",\"id\":\"x\"}]},\"flags\":{}},"
  "{\"transportUrl\":\"https://b.example/cfg%7Bq%7D/manifest.json\",\"transportName\":\"http\",\"manifest\":{\"id\":\"b\",\"name\":\"B\",\"version\":\"2\"},\"flags\":{},\"extra\":{\"kept\":[1,2,3]}}]";
int main(void) {
  cJSON *fresh = cJSON_Parse(LIST); int why;
  cJSON *e = cJSON_Parse("{\"transportUrl\":\"https://c.example/manifest.json\",\"transportName\":\"http\",\"manifest\":{\"id\":\"c\",\"name\":\"C\",\"version\":\"1\"},\"flags\":{}}");
  cJSON *n = acct_list_change(fresh, ACCT_ADD, e, NULL, &why);
  CHECK(n && why == ACCT_OK && cJSON_GetArraySize(n) == 4, "added: one more");
  CHECK(n && acct_list_same(fresh, n) == 3, "added: the three before it exactly as they were (their order, settings and flags)");
  CHECK(n && !strcmp(cJSON_GetObjectItem(cJSON_GetArrayItem(n, 3), "transportUrl")->valuestring, "https://c.example/manifest.json"), "added: last");
  cJSON_Delete(n);
  n = acct_list_change(fresh, ACCT_ADD, cJSON_GetArrayItem(fresh, 1), NULL, &why); CHECK(!n && why == ACCT_ALREADY, "added again: nothing written (already there)");
  n = acct_list_change(fresh, ACCT_REMOVE, NULL, "https://b.example/cfg%7Bq%7D/manifest.json", &why);
  CHECK(n && why == ACCT_OK && cJSON_GetArraySize(n) == 2 && acct_list_same(n, fresh) == 2, "removed: that one only, the other two exactly as they were");
  cJSON_Delete(n);
  n = acct_list_change(fresh, ACCT_REMOVE, NULL, "https://v3-cinemeta.strem.io/manifest.json", &why); CHECK(!n && why == ACCT_KEPT_BY_STREMIO, "one Stremio keeps (protected): not removed");
  n = acct_list_change(fresh, ACCT_REMOVE, NULL, "https://zz.example/manifest.json", &why); CHECK(!n && why == ACCT_NOT_THERE, "not on the list: nothing written");
  cJSON *empty = cJSON_CreateArray(); n = acct_list_change(empty, ACCT_ADD, e, NULL, &why); CHECK(!n && why == ACCT_BAD, "an empty list read: never written over");
  n = acct_list_change(NULL, ACCT_REMOVE, NULL, "https://a.example/manifest.json", &why); CHECK(!n && why == ACCT_BAD, "no list read: nothing written");
  /* several at once (Choose several) */
  cJSON *us = cJSON_Parse("[\"https://a.example/manifest.json\",\"https://b.example/cfg%7Bq%7D/manifest.json\"]");
  n = acct_list_remove_many(fresh, us, &why);
  CHECK(n && why == ACCT_OK && cJSON_GetArraySize(n) == 1 && acct_list_same(n, fresh) == 1 && !strcmp(cJSON_GetObjectItem(cJSON_GetArrayItem(n, 0), "transportUrl")->valuestring, "https://v3-cinemeta.strem.io/manifest.json"), "several removed: those two only, the other exactly as it was");
  cJSON_Delete(n); cJSON_Delete(us);
  us = cJSON_Parse("[\"https://a.example/manifest.json\",\"https://v3-cinemeta.strem.io/manifest.json\"]"); n = acct_list_remove_many(fresh, us, &why); CHECK(!n && why == ACCT_KEPT_BY_STREMIO, "several, one of them kept by Stremio: nothing removed at all"); cJSON_Delete(us);
  us = cJSON_Parse("[\"https://a.example/manifest.json\",\"https://zz.example/manifest.json\"]"); n = acct_list_remove_many(fresh, us, &why); CHECK(!n && why == ACCT_NOT_THERE, "several, one no longer on the list: nothing written"); cJSON_Delete(us);
  us = cJSON_CreateArray(); n = acct_list_remove_many(fresh, us, &why); CHECK(!n && why == ACCT_BAD, "several, none chosen: nothing written"); cJSON_Delete(us);
  us = cJSON_Parse("[\"https://a.example/manifest.json\"]"); n = acct_list_remove_many(NULL, us, &why); CHECK(!n && why == ACCT_BAD, "several, no list read: nothing written"); cJSON_Delete(us);
  cJSON_Delete(empty); cJSON_Delete(e); cJSON_Delete(fresh);
  printf("%s: %d cases\n", fails ? "acctlist: FAILED" : "acctlist: all passed", cases); return fails != 0; }
