#!/bin/bash
# OUSWISFLIX: the daily check of the app's own server, the real one (URL), with a small request for each feature that
# goes through it, made and read by the app's own code (probe.c): the Story World's names and its bonds, and machine
# translation of subtitles. Each must come back in the time the TV waits for it, and be what the TV needs. No key
# anywhere here: the server holds them; the answers are not printed, only what came in them.
set -uo pipefail
cd "$(dirname "$0")/../../.."
: "${URL:?no server address}"
cc -std=c11 -D_GNU_SOURCE -O1 -Isrc -Ithird_party/cjson tools/ouswisflix/probe/probe.c src/core/storyfmt.c src/core/subtrfmt.c third_party/cjson/cJSON.c -lm -o /tmp/ox-probe || { echo "error: the check couldn't be built"; exit 1; }
DEV=$(printf 'ouswisflix-daily-server-check' | sha256sum | cut -c1-32)   # (this check's own TV id: counted apart from the TVs)
fail=0; T=$(mktemp -d)
one() { # name what model thinking wait(s) label
  local nm="$1" what="$2" model="$3" think="$4" wait="$5" lb="$6"
  /tmp/ox-probe req "$what" > "$T/$nm.req" || { echo "error: $lb: the request couldn't be made"; fail=1; return; }
  if [ "$think" != - ]; then python3 -c 'import json,sys; j=json.load(open(sys.argv[1])); j.setdefault("generationConfig",{})["thinkingConfig"]={"thinkingBudget":int(sys.argv[2])}; open(sys.argv[1],"w").write(json.dumps(j,ensure_ascii=False))' "$T/$nm.req" "$think"; fi   # (as the TV adds it on the 2.5 models)
  local t0 t1 code; t0=$(date +%s.%N)
  code=$(curl -s -m $((wait + 10)) -o "$T/$nm.ans" -w '%{http_code}' -H 'content-type: application/json' -H "X-OX-Device: $DEV" --data-binary @"$T/$nm.req" "$URL/gemini/v1beta/models/$model:generateContent")
  t1=$(date +%s.%N); local secs; secs=$(python3 -c "print(round($t1-$t0,1))")
  local by; by=$(python3 tools/ouswisflix/probe/by.py "$T/$nm.ans")
  local got; got=$(/tmp/ox-probe check "$what" "$T/$nm.ans"); local ok=$?
  echo "$lb: HTTP $code in ${secs} s (the TV waits ${wait} s), answered by: $by; $got"
  if [ "$what" = bonds ] && [ "$code" = 200 ] && [ $ok != 0 ]; then   # (as the TV does: a short answer asked once more at once, the two joined)
    t0=$(date +%s.%N); code=$(curl -s -m $((wait + 10)) -o "$T/$nm.ans2" -w '%{http_code}' -H 'content-type: application/json' -H "X-OX-Device: $DEV" --data-binary @"$T/$nm.req" "$URL/gemini/v1beta/models/$model:generateContent")
    t1=$(date +%s.%N); secs=$(python3 -c "print(round($t1-$t0,1))"); cp "$T/$nm.ans" "$T/$nm.ans1"; python3 tools/ouswisflix/probe/join.py "$T/$nm.ans1" "$T/$nm.ans2" "$T/$nm.ans" >/dev/null
    got=$(/tmp/ox-probe check "$what" "$T/$nm.ans"); ok=$?; echo "$lb: short: asked once more, as the TV does: HTTP $code in ${secs} s; the two joined: $got"; fi
  if [ "$code" != 200 ] || [ $ok != 0 ] || python3 -c "import sys; sys.exit(0 if $secs > $wait else 1)"; then echo "error: $lb: not what the TV needs"; fail=1; fi
  grep -qE 'AIza|gsk_|sk-or-' "$T/$nm.ans" && { echo "error: $lb: something like a key in the answer"; fail=1; }
}
h=$(curl -s -m 15 "$URL/health"); echo "the server: $(printf '%s' "$h" | python3 -c 'import json,sys; d=json.load(sys.stdin); print("up, keys: " + ", ".join(k for k,v in d["keys"].items() if v))' 2>/dev/null || echo "no answer")"
one names names gemini-2.5-flash 0 25 "Story World: the names in Arabic"
one bonds bonds gemini-2.5-flash 1024 90 "Story World: the bonds"
one subs subs gemini-2.5-flash-lite - 45 "machine translation of subtitles"
rm -rf "$T"
[ $fail = 0 ] && echo "the server: every feature answered as the TV needs" || echo "error: the server: a feature didn't answer as the TV needs"
exit $fail
