#!/bin/bash
# OUSWISFLIX: the Story World of real works asked of the real server exactly as the TV asks it (core/storyw.c, with the
# app's own code: probe.c): the work found on TMDB by its IMDb number, its cast from TMDB's credits, its Wikipedia
# text (the English article and the work's own language's, as the TV reads them), then the names and the bonds, each
# timed against the TV's wait and read as the TV reads it. The TMDB key comes from the repository's secret (masked,
# never printed); the server holds the AI keys. Usage: works.sh IMDB...
set -uo pipefail
cd "$(dirname "$0")/../../.."
: "${URL:?no server address}" "${TMDB_API_KEY:?no TMDB key}"
TMDB_BASE="${TMDB_BASE:-https://api.themoviedb.org}"; WD_BASE="${WD_BASE:-https://www.wikidata.org}"; WP_FMT="${WP_FMT:-https://%s.wikipedia.org}"
cc -std=c11 -D_GNU_SOURCE -O1 -Isrc -Ithird_party/cjson tools/ouswisflix/probe/probe.c src/core/storyfmt.c src/core/subtrfmt.c third_party/cjson/cJSON.c -lm -o /tmp/ox-probe || { echo "error: the check couldn't be built"; exit 1; }
DEV=$(printf 'ouswisflix-daily-server-check' | sha256sum | cut -c1-32)
T=$(mktemp -d); fail=0
get() { curl -s -m 30 -A "OUSWISFLIX-check/1.0" -o "$2" -w '%{http_code}' "$1"; }   # (the URL is never printed: the TMDB key is in it)
enc() { python3 -c 'import sys,urllib.parse; print(urllib.parse.quote(sys.argv[1], safe=""))' "$1"; }
for IMDB in "$@"; do
  W="$T/$IMDB"; mkdir -p "$W"; T2=""
  c=$(get "$TMDB_BASE/3/find/$IMDB?external_source=imdb_id&api_key=$TMDB_API_KEY" "$W/find.json")
  read -r TID SERIES OLANG YEAR TITLE < <(python3 tools/ouswisflix/probe/find.py "$W/find.json")
  [ "$c" = 200 ] && [ -n "${TID:-}" ] && [ "$TID" != 0 ] || { echo "error: $IMDB: not found on TMDB (HTTP $c)"; fail=1; continue; }
  if [ "$SERIES" = 1 ]; then cp="tv/$TID/aggregate_credits"; else cp="movie/$TID/credits"; fi
  c=$(get "$TMDB_BASE/3/$cp?api_key=$TMDB_API_KEY" "$W/credits.json"); n=$(/tmp/ox-probe cast "$W/credits.json" "$SERIES")
  echo "== $IMDB «$TITLE» ($YEAR, $([ "$SERIES" = 1 ] && echo series || echo film), original language $OLANG): $n characters on the map"
  # its Wikipedia text, as the TV gathers it
  : > "$W/wiki.txt"
  get "$WD_BASE/w/api.php?action=query&list=search&srlimit=1&format=json&srsearch=haswbstatement%3AP345%3D$IMDB" "$W/wd.json" >/dev/null
  if Q=$(/tmp/ox-probe wiki qid "$W/wd.json"); then
    get "$WD_BASE/w/api.php?action=wbgetentities&props=sitelinks&format=json&ids=$Q" "$W/links.json" >/dev/null
    if P=$(/tmp/ox-probe wiki pick "$W/links.json" ar); then SITE=${P%%$'\t'*}; TT=${P#*$'\t'}
      get "$(printf "$WP_FMT" "$SITE")/w/api.php?action=query&prop=revisions&rvprop=content&rvslots=main&formatversion=2&redirects=1&format=json&titles=$(enc "$TT")" "$W/a1.json" >/dev/null
      if /tmp/ox-probe wiki text "$W/a1.json" > "$W/t1.txt"; then printf '[%s Wikipedia]\n' "$SITE" >> "$W/wiki.txt"; cat "$W/t1.txt" >> "$W/wiki.txt"; fi
      if [ -n "$OLANG" ] && [ "$OLANG" != "$SITE" ] && T2=$(/tmp/ox-probe wiki site "$W/links.json" "$OLANG"); then
        get "$(printf "$WP_FMT" "$OLANG")/w/api.php?action=query&prop=revisions&rvprop=content&rvslots=main&formatversion=2&redirects=1&format=json&titles=$(enc "$T2")" "$W/a2.json" >/dev/null
        if /tmp/ox-probe wiki text "$W/a2.json" > "$W/t2.txt"; then printf '\n\n[%s Wikipedia]\n' "$OLANG" >> "$W/wiki.txt"; cat "$W/t2.txt" >> "$W/wiki.txt"; fi; fi
      echo "   Wikipedia: $Q, $SITE «$TT»${T2:+, and $OLANG «$T2»}: $(wc -c < "$W/wiki.txt") letters"
    else echo "   Wikipedia: $Q has no article"; fi
  else echo "   Wikipedia: no item for $IMDB"; fi
  for what in names bonds; do
    if [ $what = names ]; then think=0; wait=25; else think=1024; wait=90; fi
    /tmp/ox-probe wreq $what "$W/credits.json" "$SERIES" "$TITLE" "$YEAR" "$W/wiki.txt" > "$W/$what.req" || { echo "error: $IMDB: the $what request couldn't be made"; fail=1; continue; }
    python3 -c 'import json,sys; j=json.load(open(sys.argv[1])); j.setdefault("generationConfig",{})["thinkingConfig"]={"thinkingBudget":int(sys.argv[2])}; open(sys.argv[1],"w").write(json.dumps(j,ensure_ascii=False))' "$W/$what.req" "$think"
    t0=$(date +%s.%N); code=$(curl -s -m $((wait + 10)) -o "$W/$what.ans" -w '%{http_code}' -H 'content-type: application/json' -H "X-OX-Device: $DEV" --data-binary @"$W/$what.req" "$URL/gemini/v1beta/models/gemini-2.5-flash:generateContent"); t1=$(date +%s.%N)
    secs=$(python3 -c "print(round($t1-$t0,1))"); by=$(python3 tools/ouswisflix/probe/by.py "$W/$what.ans"); got=$(/tmp/ox-probe wcheck $what "$W/credits.json" "$SERIES" "$W/$what.ans"); ok=$?
    echo "   $what: HTTP $code in ${secs} s (the TV waits ${wait} s; the request $(wc -c < "$W/$what.req") bytes), answered by: $by; $got"
    if [ $what = bonds ] && [ "$code" = 200 ] && [ $ok != 0 ]; then   # (as the TV does: a short answer asked once more at once, the two joined)
      local_t0=$(date +%s.%N); code=$(curl -s -m $((wait + 10)) -o "$W/$what.ans2" -w '%{http_code}' -H 'content-type: application/json' -H "X-OX-Device: $DEV" --data-binary @"$W/$what.req" "$URL/gemini/v1beta/models/gemini-2.5-flash:generateContent"); t1=$(date +%s.%N)
      secs=$(python3 -c "print(round($t1-$local_t0,1))"); cp "$W/$what.ans" "$W/$what.ans1"; python3 tools/ouswisflix/probe/join.py "$W/$what.ans1" "$W/$what.ans2" "$W/$what.ans" >/dev/null
      got=$(/tmp/ox-probe wcheck $what "$W/credits.json" "$SERIES" "$W/$what.ans"); ok=$?
      echo "   $what: short: asked once more, as the TV does: HTTP $code in ${secs} s; the two joined: $got"; fi
    if [ "$code" != 200 ] || [ $ok != 0 ] || python3 -c "import sys; sys.exit(0 if $secs > $wait else 1)"; then echo "error: $IMDB: the $what not as the TV needs"; fail=1; fi
  done
done
rm -rf "$T"; exit $fail
