/* OUSWISFLIX: Send to the developer: e-mails and network addresses taken out of the log before it leaves the TV (screens/logcard.c) */
#include <stdio.h>
#include <string.h>
void logsend_scrub(char *t);
static int bad, n;
static void ck(const char *in, const char *want) { char b[512]; snprintf(b, sizeof b, "%s", in); logsend_scrub(b); n++; if (strcmp(b, want)) { bad++; printf("FAIL: [%s] -> [%s], wanted [%s]\n", in, b, want); } }
int main(void) {
  ck("signed in as majid.x+tv@gmail.com today", "signed in as [e-mail] today");
  ck("from 192.168.1.20:8099 and 10.0.2.15", "from [address]:8099 and [address]");
  ck("local 127.0.0.1:8099 stays", "local 127.0.0.1:8099 stays");
  ck("version 1.5.7 and 2026.12.27 stay", "version 1.5.7 and 2026.12.27 stay");
  ck("a@b is not one, x@y.z neither", "a@b is not one, x@y.z neither");
  ck("[streams] 1) 1080p · Torrentio", "[streams] 1) 1080p · Torrentio");
  ck("قال علي@مثال.كوم ok", "قال علي@مثال.كوم ok");
  if (bad) { printf("logsend: %d of %d failed\n", bad, n); return 1; } printf("logsend: %d cases passed\n", n); return 0; }
