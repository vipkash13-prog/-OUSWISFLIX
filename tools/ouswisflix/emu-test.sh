#!/usr/bin/env bash
# OUSWISFLIX: the app on an Android emulator, driven by the remote's keys (adb's D-pad events, as the TV remote sends):
# installs the APK, opens it without an account (the default rows: SB_SKIP_LOGIN, a debug build only), walks Home,
# a title page, Search and Settings with the D-pad, in English and then in Arabic (right to left), and saves a picture
# of each screen. Fails when the app is not running at the end of a walk, or when it crashed (logcat).
# Usage: tools/ouswisflix/emu-test.sh <debug.apk> <out-dir> [part: all (the default), home-player, live-guide, story-subs,
# addons-torrent]; HEAVY= the long tests to run (emu-heavy.sh; unset: all)
set -uo pipefail
# a check that a pattern is in what comes down a pipe: it reads all of it (grep -q stops at the first match, the writer is
# then cut off, and with pipefail the check fails though the pattern was there: a big log or page did that)
has() { grep "$@" >/dev/null; }
# the app's log once it has settled: what the last keys set off has all come in (its own lines, the ones it writes every
# few seconds by themselves left out of the count, unchanged for 2 s; 12 s at most). Every check that reads the log once,
# after a wait of its own, reads it through these: a slower moment on the emulator then waits longer, the check the same
settle() { local a b i; a=$(nlines); for i in 1 2 3 4 5 6; do sleep 2; b=$(nlines); [ "$a" = "$b" ] && return 0; a=$b; done; return 0; }
nlines() { adb logcat -d 2>/dev/null | grep "StremioOrigin" | grep -cvE "\[(mem|img|frame|fps|gfx|perf|warm)\]"; }
snap() { settle; adb logcat -d > "$1" 2>/dev/null; }
APK="$1"; OUT="$2"; mkdir -p "$OUT"
PKG=io.ouswis.flix; ACT=app.stremioorigin.tv.MainActivity
fail=0
# Gemini: the test's own stand-in on this machine (made-up replies, reached from the emulator at 10.0.2.2), never
# Google: the emulator's build carries no real key and asks here (tools/build.sh SB_GEMINI_TESTBUILD), so no test
# spends the owner's key or its daily allowance
GMPORT=8091; python3 "$(dirname "$0")/gemini-mock.py" "$GMPORT" > "$OUT/../geminimock.log" 2>&1 &
GMPID=$!
# the app's own server (Gemini, Groq, OpenRouter, SubDL, Subsource: their keys there, never in the app): its own code
# (tools/ouswisflix/proxy/local.mjs) run here with the test's stand-in keys, every service behind it the stand-in above;
# the emulator's build asks it at 10.0.2.2:8092 (tools/build.sh). Its day's limits set high: one test run asks more than
# a TV's day (the limits are tested on their own: tests/proxy/test.mjs)
PXPORT=8092; PXPID=""
px_start() {
  GEMINI_API_KEY=ouswisflix-emulator-stand-in-key-not-real GROQ_API_KEY=ouswisflix-emulator-groq-stand-in-not-real OPENROUTER_API_KEY=ouswisflix-emulator-openrouter-stand-in-not-real \
  SUBDL_API_KEY=ouswisflix-emulator-subdl-stand-in-not-real SUBSOURCE_API_KEY=ouswisflix-emulator-subsource-stand-in-not-real \
  GEMINI_BASE="http://127.0.0.1:$GMPORT" GROQ_BASE="http://127.0.0.1:$GMPORT/groq" OPENROUTER_BASE="http://127.0.0.1:$GMPORT/openrouter" SUBDL_BASE="http://127.0.0.1:$GMPORT/subdl" SUBSOURCE_BASE="http://127.0.0.1:$GMPORT/subsource" \
  DEVICE_DAILY=1000000 node "$(dirname "$0")/proxy/local.mjs" "$PXPORT" >> "$OUT/../proxy.log" 2>&1 &
  PXPID=$!; for i in $(seq 1 20); do curl -s -m 2 -o /dev/null "http://127.0.0.1:$PXPORT/health" && return 0; sleep 0.5; done; echo "warning: the server's copy didn't start"; }
px_stop() { [ -n "$PXPID" ] && kill "$PXPID" 2>/dev/null; wait "$PXPID" 2>/dev/null; PXPID=""; }
trap 'kill $GMPID 2>/dev/null; [ -n "$PXPID" ] && kill $PXPID 2>/dev/null' EXIT; sleep 1; px_start
shot() { [ "${SHOTQ:-0}" = 1 ] && return 0; adb exec-out screencap -p > "$OUT/$1.png" 2>/dev/null; echo "picture: $1"; }
key() { adb shell input keyevent "$1"; sleep "${2:-1.2}"; }
# the player's controls hide 5 s after the last key while the film plays, and a slow emulator can pass that while it
# takes a picture: Play (MEDIA_PLAY) brings them back as they were (the same focus) and changes nothing else (it
# plays on), so each step after a picture starts with the controls up; it moves no focus and logs nothing
wake() { adb shell input keyevent MEDIA_PLAY; sleep 0.4; }
alive() { adb shell pidof "$PKG" >/dev/null 2>&1; }
start() { # lang
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo SB_SKIP_LOGIN=1 > files/test.env'" || echo "warning: could not write the test settings"
  adb shell am start -W -n "$PKG/$ACT" --es env "SB_SKIP_LOGIN=1"
  sleep 45   # the first start: assets copied, the default catalogs and their posters fetched
}
walk() { # tag
  local t="$1"
  shot "$t-01-home"
  key DPAD_DOWN; shot "$t-02-row1"
  key DPAD_RIGHT; key DPAD_RIGHT; shot "$t-03-row1-card3"
  key DPAD_DOWN; key DPAD_DOWN; shot "$t-04-row3"
  key DPAD_CENTER 6; shot "$t-05-detail"
  key DPAD_DOWN; shot "$t-06-detail-down"
  key BACK 3; shot "$t-07-back-home"
  local bt; settle; bt=$(adb logcat -d | grep -o '\[home\] back from a title: [a-z]*' | tail -1 | sed 's/.*title: //')
  if adb logcat -d | has '\[detail\] open'; then # (a title's page opened; on some layouts this row is the genres, whose page is Home's own)
    echo "$t: back from a title: $bt"
    [ "$bt" = rows ] || { echo "error: $t: Back from a title's page should come back to the same row, not the top (got: $bt)"; fail=1; }
  else echo "$t: back from a title: (a genre page opened here, not a title's)"; fi
  for i in 1 2 3 4 5 6; do key DPAD_UP 0.6; done; shot "$t-08-topbar"
  key DPAD_LEFT; shot "$t-09-topbar-left"
  key DPAD_LEFT; key DPAD_CENTER 4; shot "$t-10-search-or-settings"
  key BACK 2; shot "$t-11-after-back"
  # the other pages from the top bar (its order: the one watching, Search, Settings, Home, Series, Movies, My Space; Arabic: right to left)
  local fw=DPAD_RIGHT bk=DPAD_LEFT; [ "$t" = ar ] && { fw=DPAD_LEFT; bk=DPAD_RIGHT; }
  tobar() { for i in 1 2 3 4 5 6; do key DPAD_UP 0.5; done; for i in 1 2 3 4 5 6 7; do key "$bk" 0.5; done; }
  tobar; key "$fw"; key DPAD_CENTER 4; shot "$t-12-search"; key BACK 2
  tobar; key "$fw"; key "$fw"; key DPAD_CENTER 4; shot "$t-13-settings"; key BACK 2
  tobar; for i in 1 2 3 4 5 6; do key "$fw" 0.6; done; key DPAD_CENTER 4; shot "$t-14-myspace"; key BACK 2
  tobar; key DPAD_CENTER 4; shot "$t-15-profile"; key BACK 2
  if alive; then echo "$t: the app is running after the walk"; else echo "error: $t: the app is not running after the walk"; fail=1; fi
  snap "$OUT/$t-logcat.txt"
  echo "---- $t: the app's log (last lines) ----"; grep -E "StremioOrigin|SDL|io.ouswis.flix|AndroidRuntime|DEBUG  |libc  |ActivityManager: (Start|Kill|Process)|ActivityTaskManager: (START|Displayed)" "$OUT/$t-logcat.txt" | tail -80 | cut -c1-240; echo "----"
  if grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT/$t-logcat.txt" | grep -v "SB_JAVA" | head -5; then echo "error: $t: a crash in the log"; fail=1; fi
}

# Home's rows one after another (the genres' tiles and Coming soon among them)
hwalk() { # tag
  local t="$1"; start
  for i in 1 2 3 4 5 6 7; do key DPAD_DOWN 2.5; shot "$t-3$i-home-row$i"; done
}

# the player on a series' episode: Up from the buttons to the bar over them, then seeking along it
swalk() { # tag
  local t="$1" fw=DPAD_RIGHT; [ "$t" = ar ] && fw=DPAD_LEFT
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_PLAY=https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4;SB_PLAY_TITLE=Sample;SB_PLAY_TYPE=series;SB_PLAY_ID=tt0903747;SB_PLAY_VID=tt0903747:1:2'"
  sleep 40
  key DPAD_DOWN 1.5; shot "$t-40-series-controls"
  wake; key DPAD_UP 1.5; shot "$t-41-series-bar"
  wake; key DPAD_RIGHT 1; key DPAD_RIGHT 1.5; shot "$t-42-series-seek"
  wake; key DPAD_CENTER 2; key DPAD_DOWN 1.5   # (OK here pauses the film: no wake after it, Play would play it again)
  local w=0; for i in 1 2; do adb logcat -d | has '\[player\] focus: buttons' && { w=1; break; }; key DPAD_DOWN 1.5; done   # (a key lost while the pause comes in: once more)
  [ "$w" = 1 ] || { sleep 1.5; adb logcat -d | has '\[player\] focus: buttons' && w=1; }   # (the last Down above looked at too: on a slow emulator it is the one that gets there)
  shot "$t-43-series-buttons"
  if [ "$w" = 1 ]; then
    # along the buttons' row to Episodes: the episodes row in the player; then to More info: its card, its round buttons (Up), along them, Down back, Back closes it
    local e=0; for i in 1 2 3 4 5 6 7 8; do adb logcat -d | has '\[player\] button: eps' && { e=1; break; }; key "$fw" 1.2; done
    [ "$e" = 1 ] || { echo "error: $t: in the series the focus did not reach Episodes along the buttons"; fail=1; }
    key DPAD_CENTER 3; shot "$t-45-series-episodes"; key BACK 1.5
    local m=0; for i in 1 2 3 4 5 6 7 8; do adb logcat -d | has '\[player\] button: inf' && { m=1; break; }; key "$fw" 1.2; done
    [ "$m" = 1 ] || { echo "error: $t: in the series the focus did not reach More info along the buttons"; fail=1; }
    key DPAD_CENTER 2; shot "$t-46-series-info-card"
    key DPAD_UP 1.2; shot "$t-47-series-info-buttons"; key "$fw" 1.2; shot "$t-48-series-info-next"; key DPAD_DOWN 1; key BACK 1.5; shot "$t-49-series-info-closed"
    local ic; ic=$(adb logcat -d | grep -o '\[player\] info card: [a-z]*' | awk '{printf "%s ", $4}')
    echo "$t: More info card: $ic"
    case "$ic" in "open buttons "*closed\ ) ;; *) echo "error: $t: the More info card should open, take Up to its buttons and close on Back (got: $ic)"; fail=1;; esac
  else echo "error: $t: in the series the focus did not reach the buttons under the bar"; fail=1; fi
  key BACK 1; sleep 8; key DPAD_RIGHT 1.5; shot "$t-44-series-hidden-seek"   # the controls gone: Left / Right seek at once
  if alive; then echo "$t: the app is running after the series"; else echo "error: $t: the app is not running after the series"; fail=1; fi
  snap "$OUT/$t-series-logcat.txt"; grep -E "\[player\]" "$OUT/$t-series-logcat.txt" | tail -12 | cut -c1-200
}

# the player, on a sample film, its buttons under the bar as the original: the controls come up on play / pause, Left /
# Right along the buttons (never onto the bar), forward to Subtitles (its cards: the subtitles and their look), then
# Audio (its card: the audio languages alone); then Up and Down as the screen shows them: the bar over the buttons
pwalk() { # tag
  local t="$1" fw=DPAD_RIGHT; [ "$t" = ar ] && fw=DPAD_LEFT
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_PLAY=https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4;SB_PLAY_TITLE=Sample'"
  sleep 40
  key DPAD_DOWN 1.5; shot "$t-20-player-controls"
  wake; key "$fw" 0.8; key "$fw" 0.8; key "$fw" 1.2; shot "$t-21-player-on-subs"
  wake; key DPAD_CENTER 2.5; shot "$t-22-player-cards"
  if adb logcat -d | has '\[player\] subtitles list:'; then # a long list: All languages (N) on top
    for i in 1 2 3 4 5 6; do key DPAD_UP 0.6; done; key DPAD_CENTER 1.5; shot "$t-22b-player-all-languages"; key BACK 1.2; fi
  echo "$t: subtitles all languages: $(adb logcat -d | grep -o '\[player\] subtitles: [a-z ]*' | sed 's/.*subtitles: //' | tr '\n' '/')"
  key "$fw" 1.2; shot "$t-23-player-look-card"
  key DPAD_DOWN 1.2; shot "$t-24-player-look-size"
  # Audio: its own button beside Subtitles, its card the audio languages alone
  key BACK 2; wake; key "$fw" 1.2; shot "$t-24b-player-on-audio"; wake; key DPAD_CENTER 2.5; shot "$t-24c-player-audio-card"
  local cs; cs=$(adb logcat -d | grep -o '\[player\] cards: [a-z]*' | awk '{printf "%s ", $3}')
  echo "$t: player cards opened: $cs"
  [ "$cs" = "subtitles audio " ] || { echo "error: $t: Subtitles and Audio should each open their own cards (got: $cs)"; fail=1; }
  # (OUSWISFLIX: the player's whole log from the film's start kept before it is cleared, so a film that never played
  # says why: its opening, the reads of its file and the player's own words; the same keys and checks as before)
  adb logcat -d > "$OUT/$t-player-start-logcat.txt" 2>/dev/null
  echo "$t: the film's start: $(grep -oE '\[(video|player)\] (ev first picture after [0-9]+ ms|picture running after [0-9.]+ s)' "$OUT/$t-player-start-logcat.txt" | head -2 | tr '\n' ' ')"
  grep -E "StremioOrigin: \[(video|player|ctx|range|play)\]" "$OUT/$t-player-start-logcat.txt" | grep -iE "error|fail|refus|timeout|HTTP [3-5][0-9][0-9]|closed|gave up|back to|first picture|running after" | head -12 | cut -c1-220
  key BACK 2; adb logcat -c; wake; key DPAD_UP 1.2; shot "$t-25-player-bar"
  wake; key DPAD_RIGHT 1.5; shot "$t-26-player-seek"   # the bar: Right forward in every language
  wake; key DPAD_DOWN 1.5; shot "$t-27-player-buttons"
  wake; key DPAD_UP 1.2; shot "$t-28-player-bar-again"; wake; key DPAD_DOWN 1.2; shot "$t-29-player-buttons-again"
  local fs; fs=$(adb logcat -d | grep -o '\[player\] focus: [a-z]*' | awk '{printf "%s ", $3}')
  echo "$t: player Up / Down moves: $fs"
  [ "$fs" = "bar buttons bar buttons " ] || { echo "error: $t: in the player Up / Down should go buttons > bar > buttons and back (got: $fs)"; fail=1; }
  if alive; then echo "$t: the app is running after the player"; else echo "error: $t: the app is not running after the player"; fail=1; fi
  snap "$OUT/$t-player-logcat.txt"; grep -E "\[player\]" "$OUT/$t-player-logcat.txt" | tail -15 | cut -c1-200
  if grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT/$t-player-logcat.txt" | grep -v "SB_JAVA" | head -5; then echo "error: $t: a crash in the player"; fail=1; fi
}

# a TV that kept Classic from an earlier version (homeStyle 0 in its saved settings): Home opens in the new rows once
owalk() { # tag
  local t="$1" sj="$OUT/$1-state.json"
  adb shell am force-stop "$PKG"; sleep 2
  adb exec-out run-as "$PKG" cat files/data/state.json > "$sj" 2>/dev/null
  python3 -I - "$sj" <<'PY' || { echo "error: $t: could not set the old layout in the saved settings"; fail=1; }
import json, sys
p = sys.argv[1]
try: d = json.load(open(p, encoding='utf-8'))
except Exception: d = {}
d['homeStyle'] = '0'; d.pop('ouswisUf1', None)
json.dump(d, open(p, 'w', encoding='utf-8'))
PY
  adb push "$sj" /data/local/tmp/ouswis-state.json >/dev/null && adb shell chmod 644 /data/local/tmp/ouswis-state.json
  adb shell "run-as $PKG sh -c 'cat /data/local/tmp/ouswis-state.json > files/data/state.json'"
  echo "$t: saved layout before: $(adb exec-out run-as "$PKG" cat files/data/state.json | python3 -I -c 'import json,sys; print(json.load(sys.stdin).get("homeStyle"))')"
  start; shot "$t-50-old-layout-home"
  key DPAD_DOWN 2.5; shot "$t-51-old-layout-row1"
  key DPAD_DOWN 2.5; shot "$t-52-old-layout-row2"
  sleep 5; local now; now=$(adb exec-out run-as "$PKG" cat files/data/state.json | python3 -I -c 'import json,sys; d=json.load(sys.stdin); print(d.get("homeStyle"), d.get("ouswisUf1"))')
  echo "$t: saved layout after: $now"
  [ "$now" = "3 1" ] || { echo "error: $t: the old layout was not moved to the new rows"; fail=1; }
  if alive; then echo "$t: the app is running after the old layout"; else echo "error: $t: the app is not running after the old layout"; fail=1; fi
}

# the remote's arrows as the screen shows the buttons (Arabic: the reading start on the right): Home's banner, Play and
# More info, then the exit question, Yes and No; each arrow must move toward the side it points to
rwalk() { # tag
  local t="$1" toward2=DPAD_RIGHT toward1=DPAD_LEFT; [ "$t" = ar ] && { toward2=DPAD_LEFT; toward1=DPAD_RIGHT; }
  start; adb logcat -c
  key "$toward1"; shot "$t-60-banner-play"
  key "$toward2"; shot "$t-61-banner-more-info"
  key "$toward1"; shot "$t-62-banner-play-again"
  key BACK 1.5; key BACK 2; shot "$t-63-exit-question"
  key "$toward1"; shot "$t-64-exit-yes"
  key "$toward2"; shot "$t-65-exit-no"
  key BACK 2
  local lg; lg=$(adb logcat -d | grep -E "\[home\] banner button|\[exit\] focus"); echo "$lg" | cut -c1-160
  # (the banner opens on Play: toward Play stays, toward More info moves there, toward Play again comes back; the question opens on No)
  local hb ex; hb=$(echo "$lg" | grep -o "banner button: [a-z]*" | cut -d' ' -f3 | tr '\n' ' '); ex=$(echo "$lg" | grep -o "exit\] focus: [a-z]*" | cut -d' ' -f3 | tr '\n' ' ')
  echo "$t: banner moves: $hb / exit question moves: $ex"
  [ "$hb" = "info play " ] || { echo "error: $t: the banner's arrows do not move toward the side they point to"; fail=1; }
  [ "$ex" = "yes no " ] || { echo "error: $t: the exit question's arrows do not move toward the side they point to"; fail=1; }
  if alive; then echo "$t: the app is running after the arrows"; else echo "error: $t: the app is not running after the arrows (the exit question took a wrong key)"; fail=1; fi
}

# Home's genres: the tiles (colour, poster, name), one opened (its name over its banner, its own rows only), Back home
gwalk() { # tag
  local t="$1" fw=DPAD_RIGHT; [ "$t" = ar ] && fw=DPAD_LEFT
  start
  for i in 1 2 3 4; do key DPAD_DOWN 2.5; done; sleep 4; shot "$t-70-genres"
  key "$fw" 1.5; shot "$t-71-genres-second"
  key DPAD_CENTER 10; shot "$t-72-genre-page"
  key DPAD_DOWN 3; shot "$t-73-genre-page-row"
  key BACK 4; shot "$t-74-genres-back-home"
  local lg ga; lg=$(adb logcat -d); ga=$(echo "$lg" | grep -c "\[home\] genre art:"); echo "$t: genre tiles with a poster: $ga"
  [ "$ga" -ge 1 ] || echo "warning: $t: no genre tile got its poster (the film list may not have answered)"
  local gp; gp=$(echo "$lg" | grep -o "genre page: [A-Za-z()-]*" | cut -d' ' -f3 | tr '\n' ' '); echo "$t: genre pages: $gp"
  # (OK on the second tile opens Action's own page, Back on it comes home: not the title page of a genre)
  [ "$gp" = "Action (none) " ] || { echo "error: $t: OK on a genre's tile should open that genre's page and Back close it (got: $gp)"; fail=1; }
  if echo "$lg" | has "describes ox_genre"; then echo "error: $t: OK on a genre's tile opened a title's page"; fail=1; fi
  echo "$lg" > "$OUT/$t-genres-logcat.txt"
  if echo "$lg" | grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" | grep -v "SB_JAVA" | head -5 | grep .; then echo "error: $t: a crash with the genres"; fail=1; fi
  if alive; then echo "$t: the app is running after the genres"; else echo "error: $t: the app is not running after the genres"; fail=1; fi
}

# a title's ratings and reviews: their own button in the page's list, OK raises them into the page (the score, its
# spread and the comments, as Settings > Keys shows them), Down through them, Back lets them down, Back again home
# OUSWISFLIX Private Cinema: its own tab in the top bar after My Space, never a card under the banner of the Movies and
# the Series pages (two Downs from the bar there: the banner's buttons, then the rows); its tab opens its lobby, Down
# from the bar its cards, Back from it the page the bar was reached from (never My Space, which the walk along the bar
# passed); the banner's Genres button its menu only, never Private Cinema; Watch mood (a mood, the next, a pick's
# «Another one»), Back to the lobby, the Discover door and Back from it, Back out to the page.
# Every Back is checked by the screen it stands on now: the last "[nav] from -> to" line (SB_NAVLOG: 1 Home's page,
# 2 Discover, 9 Private Cinema) and Private Cinema's own last "[cinema] now:" line, never by a line from before
cur_scr() { adb logcat -d | grep -o "\[nav\] [0-9]* -> [0-9]*" | tail -1 | awk '{print $4}'; }
cur_cine() { adb logcat -d | grep -o "\[cinema\] now: [a-z ]*" | tail -1 | cut -d' ' -f3-; }
cin_start() { # type: the Movies or the Series page, as its tab opens it (the focus on the bar); the log so far kept and read for a crash first
  adb logcat -d >> "$OUT/cinema-all-logcat.txt" 2>/dev/null
  if adb logcat -d | grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" | grep -v "SB_JAVA" | head -5 | grep .; then echo "error: a crash in Private Cinema's walk"; fail=1; fi
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_OPEN=page:$1;SB_NAVLOG=1'" >/dev/null
  for w in $(seq 1 60); do adb logcat -d | has "\[dev\] opened page:$1" && break; sleep 1; done; sleep 6; }
cin_tab() { local i; for i in 1 2 3 4 5 6 7 8; do key "$fw" 0.6; [ "$(cur_scr)" = 9 ] && break; done; sleep 4; } # (from the page's own tab, forward along the bar to its end: Private Cinema)
cinwalk() { # tag
  local t="$1" fw=DPAD_RIGHT ty lg nb i; [ "$t" = ar ] && fw=DPAD_LEFT
  for ty in movie series; do
    cin_start "$ty"; shot "$t-160-cinema-page-$ty"
    key DPAD_DOWN 2; shot "$t-161-cinema-no-card-$ty"; key DPAD_DOWN 2   # (Down from the bar: the banner's buttons; Down again: the rows, no card between)
    lg=$(adb logcat -d)
    ! echo "$lg" | has "\[home\] cinema card" && ! echo "$lg" | has "\[cinema\] opened" && [ "$(cur_scr)" != 9 ] && echo "$t: no Private Cinema card on the $ty page" || { echo "error: $t: the $ty page still has Private Cinema's card (the screen now: $(cur_scr))"; fail=1; }
    # its tab, after My Space: its lobby; Down its cards; Back the page the bar was reached from
    cin_start "$ty"; cin_tab; shot "$t-162-cinema-lobby-$ty"
    [ "$(cur_scr)" = 9 ] && adb logcat -d | has "\[cinema\] opened ($ty, lobby)" || { echo "error: $t: Private Cinema's tab did not open its lobby ($ty; the screen now: $(cur_scr))"; fail=1; }
    key DPAD_DOWN 2; adb logcat -d | has "\[cinema\] from the bar: the lobby's cards" || { echo "error: $t: Down from Private Cinema's tab did not come to its cards ($ty)"; fail=1; }
    key BACK 3; shot "$t-163-cinema-back-to-page-$ty"
    [ "$(cur_scr)" = 1 ] && adb logcat -d | has "\[nav\] Private Cinema over the page the bar was reached from (1)" && echo "$t: Back from the lobby went back to the $ty page" || { echo "error: $t: Back from the lobby did not go back to the $ty page (the screen now: $(cur_scr))"; fail=1; }
    # the banner's Genres button: its menu, nothing of Private Cinema
    cin_start "$ty"; key DPAD_DOWN 2; key "$fw" 1.2; key "$fw" 1.5; shot "$t-164-cinema-genres-button-$ty"
    key DPAD_CENTER 3; shot "$t-165-cinema-genres-menu-$ty"
    lg=$(adb logcat -d)
    echo "$lg" | has "\[home\] genres menu opened ($ty)" && ! echo "$lg" | has "\[cinema\] opened" && [ "$(cur_scr)" = 1 ] && echo "$t: the Genres button opened its menu only ($ty)" || { echo "error: $t: the Genres button did not open its own menu alone ($ty; the screen now: $(cur_scr))"; fail=1; }
    key BACK 2; done
  # Watch mood, from the Series page by its tab
  cin_start series; cin_tab; key DPAD_DOWN 2
  key "$fw" 1.5; shot "$t-166-cinema-mood-card"
  key DPAD_CENTER 6; shot "$t-167-cinema-watch-mood"
  [ "$(cur_cine)" = "watch mood" ] || { echo "error: $t: OK on the Watch mood card did not open it (now: $(cur_cine))"; fail=1; }
  key "$fw" 6; shot "$t-168-cinema-mood-second"
  key "$fw" 1.5; key "$fw" 1.5; shot "$t-169-cinema-another-focused"
  key DPAD_CENTER 3; shot "$t-170-cinema-another-one"
  lg=$(adb logcat -d); echo "$lg" | grep -E "\[cinema\] (mood|another)" | head -6
  echo "$lg" | has "\[cinema\] mood [A-Za-z -]*: [1-9]" || echo "warning: $t: no picks for the moods here (the test's account has no history; the buttons need a pick)"
  for i in 1 2; do key BACK 2; [ "$(cur_cine)" = lobby ] && break; done; shot "$t-171-cinema-back-lobby"   # (from a pick's buttons a Back goes to the moods first)
  [ "$(cur_cine)" = lobby ] && [ "$(cur_scr)" = 9 ] || { echo "error: $t: Back from Watch mood did not come back to the lobby (now: $(cur_cine), screen $(cur_scr))"; fail=1; }
  key DPAD_DOWN 1.5; shot "$t-172-cinema-discover-door"   # (from the Watch mood card: Down goes to the door below it)
  key DPAD_CENTER 8; shot "$t-173-cinema-discover"
  [ "$(cur_scr)" = 2 ] && adb logcat -d | has "\[cinema\] Discover opened" || { echo "error: $t: the lobby's Discover door did not open Discover (the screen now: $(cur_scr))"; fail=1; }
  key BACK 3; shot "$t-174-cinema-back-from-discover"
  [ "$(cur_scr)" = 9 ] && echo "$t: Back from Discover came back to the lobby" || { echo "error: $t: Back from Discover did not come back to Private Cinema's lobby (the screen now: $(cur_scr))"; fail=1; }
  for i in 1 2; do key BACK 3; [ "$(cur_scr)" = 1 ] && break; done; shot "$t-175-cinema-back-out"   # (back from Discover the focus is on the door: a Back takes it up to the cards first, as on Home)
  [ "$(cur_scr)" = 1 ] && echo "$t: Back from the lobby went back to the Series page" || { echo "error: $t: Back from the lobby did not go back to the Series page (the screen now: $(cur_scr))"; fail=1; }
  lg=$(adb logcat -d); echo "$lg" > "$OUT/$t-cinema-logcat.txt"
  if echo "$lg" | grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" | grep -v "SB_JAVA" | head -5 | grep .; then echo "error: $t: a crash in Private Cinema"; fail=1; fi
  if alive; then echo "$t: the app is running after Private Cinema"; else echo "error: $t: the app is not running after Private Cinema"; fail=1; fi
}
# Private Cinema on a test account with a watch history (OUSWISFLIX, Majid 372; the stand-in for Stremio's server,
# tools/ouswisflix/stremio-mock.py MOCK_LIB=1: eight films and series watched, never a real account): its stars and
# moods from what was watched; opening it and looking through its moods counts no mood (only OK counts one) and
# leaving it puts nothing in Discover's place; the Romantic, Epic and True story picks; Play light with dark words
cinacctwalk() { # tag
  local t="$1" fw=DPAD_RIGHT SP=8094 st="$OUT/../cine-acct-state.json" lg L i n0 n1; [ "$t" = ar ] && fw=DPAD_LEFT
  rm -f "$st"; MOCK_LIB=1 python3 "$(dirname "$0")/stremio-mock.py" "$SP" "$st" > "$OUT/../stremiomock-cine.log" 2>&1 & local sp=$!; sleep 2
  adb shell am force-stop "$PKG"; adb logcat -c
  local env="SB_SKIP_LOGIN=1;SB_STREMIO_API=http://10.0.2.2:$SP;SB_TEST_SIGNIN=1;SB_OPEN=page:series;SB_NAVLOG=1"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 90); do adb logcat -d | has "\[taste\] built:" && break; sleep 2; done; sleep 4
  cin_tab; for i in $(seq 1 40); do adb logcat -d | has "\[cinema\] stars: [0-9]* from" && break; sleep 1; done; sleep 6; shot "$t-176-cinacct-lobby"
  lg=$(adb logcat -d); echo "$lg" | grep -E "\[lib\] sync:|\[taste\] built:|\[cinema\] stars: [0-9]* from|\[cinema\] opened" | head -5 | cut -c1-200
  echo "$lg" | has "\[cinema\] stars: [1-9][0-9]* from" && echo "$t: Private Cinema on a watched account: its stars from what was watched" || { echo "error: $t: Private Cinema found no stars on an account with a watch history"; fail=1; }
  # Watch mood: through Romantic, Epic and True story by the arrows (no OK): nothing counted
  key DPAD_DOWN 2; key "$fw" 1.5; key DPAD_CENTER 6; shot "$t-177-cinacct-mood-first"
  key DPAD_DOWN 2; key DPAD_DOWN 5; shot "$t-178-cinacct-romantic"; key "$fw" 5; shot "$t-179-cinacct-epic"; key DPAD_DOWN 5; shot "$t-180-cinacct-true-story"
  L="$OUT/$t-176-cinacct-logcat.txt"; snap "$L"; n0=$(grep -c "\[taste\] mood counted" "$L")
  grep -E "\[cinema\] mood (Romantic|Epic|True story)" "$L" | cut -c1-240
  [ "$n0" = 0 ] && echo "$t: opening Private Cinema and looking through its moods counted none" || { echo "error: $t: opening Private Cinema or looking through its moods counted a mood ($n0)"; fail=1; }
  for m in Romantic Epic; do grep -q "\[cinema\] mood $m: [1-9]" "$L" && echo "$t: the $m mood has picks on a watched account" || { echo "error: $t: the $m mood has no picks on a watched account"; fail=1; }; done
  grep -q "\[cinema\] mood True story: [1-9]" "$L" || echo "$t: (note) True story has no picks on this account"
  # OK on a mood: counted once; its pick's buttons, Play first
  key DPAD_CENTER 4; shot "$t-181-cinacct-play"; snap "$L"; n1=$(grep -c "\[taste\] mood counted" "$L")
  [ "$n1" = 1 ] && echo "$t: OK on a mood counted it once" || { echo "error: $t: OK on a mood counted $n1, not 1"; fail=1; }
  # leaving: Discover's moment as it was
  for i in 1 2 3; do key BACK 2; [ "$(cur_scr)" = 1 ] && break; done; sleep 2; snap "$L"
  grep -o "\[cinema\] left: the moment [0-9-]* (it was [0-9-]*)" "$L" | tail -1
  grep -o "\[cinema\] left: the moment [0-9-]* (it was [0-9-]*)" "$L" | tail -1 | awk '{ gsub(/\)/, "", $NF); exit !($5 == $NF) }' && echo "$t: leaving Private Cinema left Discover's mood as it was" || { echo "error: $t: leaving Private Cinema changed Discover's mood"; fail=1; }
  # every mood (Majid 376: «غيره» silent on Romantic): ten picks at least in each, and «غيره» brings the second
  local rv=DPAD_LEFT mi nm ln an; [ "$t" = ar ] && rv=DPAD_RIGHT
  local MW=("Mystery" "Action" "Thrill" "Funny" "Romantic" "Epic" "Scary" "True story" "Feel-good" "Surprise me")
  adb shell am force-stop "$PKG"; adb logcat -c; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null   # (the app again as at the walk's start, its focus on the page's tab: the bar's way to Private Cinema as before)
  for i in $(seq 1 90); do adb logcat -d | has "\[taste\] built:" && break; sleep 2; done; sleep 4
  cin_tab; [ "$(cur_scr)" = 9 ] || { echo "error: $t: Private Cinema's tab did not open again for the ten moods (the screen now: $(cur_scr))"; fail=1; }
  key DPAD_DOWN 2; key "$fw" 1.5; key DPAD_CENTER 6
  for mi in 0 1 2 3 4 5 6 7 8 9; do nm="${MW[$mi]}"; sleep 2
    for i in $(seq 1 25); do ln=$(adb logcat -d | grep "\[cinema\] mood [A-Za-z -]*: [0-9]* picks" | tail -1 | grep -o "mood .*")   # (a mood under ten waits for TMDB's fill: Majid 378)
      case "$ln" in "mood $nm: "[1-9][0-9]*) break ;; esac; sleep 1; done
    key DPAD_CENTER 3; key "$fw" 1.5; key DPAD_CENTER 3; shot "$t-182-cinacct-another-$mi"; snap "$L"
    ln=$(grep "\[cinema\] mood [A-Za-z -]*: [0-9]* picks" "$L" | tail -1 | grep -o "mood .*"); an=$(grep -o "\[cinema\] another one: [0-9]* of [0-9]*" "$L" | tail -1)
    echo "$t: $ln; $an"
    case "$ln" in "mood $nm: "*) ;; *) echo "error: $t: the mood in focus is not $nm ($ln)"; fail=1 ;; esac
    [ "$(echo "$ln" | sed -E 's/.*: ([0-9]+) picks.*/\1/')" -ge 10 ] 2>/dev/null || { echo "error: $t: the $nm mood has under ten picks ($ln)"; fail=1; }
    echo "$an" | grep -qE "another one: 2 of ([2-9]|[1-9][0-9]+)$" && echo "$t: «غيره» brought another pick on $nm" || { echo "error: $t: «غيره» brought no other pick on $nm ($an)"; fail=1; }   # («غيره» checked on its own; the ten picks above, each mood)
    key DPAD_UP 1.5; if [ $((mi % 2)) = 0 ]; then key "$fw" 3; else key "$rv" 1.5; key DPAD_DOWN 3; fi; done
  for i in 1 2 3 4; do key BACK 2; [ "$(cur_scr)" = 1 ] && break; done; snap "$L"
  # the inner pages (Majid 379), from the lobby's small doors beside Discover: the harvest, Guess the scene, the last film
  adb shell am force-stop "$PKG"; adb logcat -c; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 90); do adb logcat -d | has "\[taste\] built:" && break; sleep 2; done; sleep 4
  cin_tab; key DPAD_DOWN 2; key "$fw" 1.5; key DPAD_DOWN 1.5; key "$rv" 1.5   # (Watch mood, Down: Discover; back one: the harvest)
  key DPAD_CENTER 8; shot "$t-183-cinacct-harvest"; key DPAD_CENTER 6; shot "$t-183b-cinacct-harvest-year"; key DPAD_CENTER 3
  adb logcat -d | has "\[cinema\] now: harvest" && adb logcat -d | grep -o "\[cinema\] harvest (month): .*" | tail -1 | sed "s/^/$t: /" || { echo "error: $t: the harvest did not open from its door"; fail=1; }
  key BACK 2; key "$rv" 1.5; key DPAD_CENTER 3
  for i in $(seq 1 30); do adb logcat -d | has "\[cinema\] guess: question 1 of 10" && break; sleep 1; done; sleep 5; shot "$t-184-cinacct-guess"
  adb logcat -d | has "\[cinema\] guess: question 1 of 10" && echo "$t: Guess the scene: its first scene" || { echo "error: $t: Guess the scene showed no scene"; fail=1; }
  key DPAD_CENTER 1.5; shot "$t-185-cinacct-guess-answered"; adb logcat -d | grep -o "\[cinema\] guess: answered .*" | tail -1 | sed "s/^/$t: /"
  adb logcat -d | has "\[cinema\] guess: answered" || { echo "error: $t: OK on a title did not answer"; fail=1; }
  key BACK 2; key "$rv" 1.5; key DPAD_CENTER 6; shot "$t-186-cinacct-after"; key DPAD_DOWN 4; shot "$t-187-cinacct-after-next"   # (a key stops the count before the next one plays)
  adb logcat -d | grep -o "\[cinema\] now: after ([a-z0-9]*)" | tail -1 | sed "s/^/$t: /"; adb logcat -d | grep -o "\[cinema\] after: .*" | sed "s/^/$t: /" | head -4
  adb logcat -d | has "\[cinema\] now: after (tt" || { echo "error: $t: the last film's page did not open from its door"; fail=1; }
  adb logcat -d | has "\[cinema\] after: the next one plays" && { echo "error: $t: a key did not stop the count on the last film's page"; fail=1; }
  key BACK 2; snap "$L"; grep -q "\[cinema\] now: lobby" "$L" && echo "$t: Back from the inner pages: the lobby" || { echo "error: $t: Back from the last film's page did not come to the lobby"; fail=1; }
  # the cinema's own sub-navigation (Majid 382): Up from the lobby's top, its sections; OK opens the one in focus
  key DPAD_UP 1.5; key DPAD_UP 1.5; shot "$t-188-cinacct-subnav"; key "$fw" 1.5; key DPAD_CENTER 4; shot "$t-189-cinacct-subnav-opened"
  adb logcat -d | grep -o "\[cinema\] sub: .*" | tail -1 | sed "s/^/$t: /"; adb logcat -d | has "\[cinema\] sub: " || { echo "error: $t: the cinema's sub-navigation opened no section"; fail=1; }
  key BACK 2
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash in Private Cinema on a watched account"; fail=1; }
  kill "$sp" 2>/dev/null; adb shell am force-stop "$PKG"
  adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_TEST_SIGNOUT=1'" >/dev/null; sleep 10; adb shell am force-stop "$PKG"   # (signed out of the test account: the walks after it as before)
}
vwalk() { # tag
  local t="$1"
  start
  key DPAD_DOWN; key DPAD_RIGHT; key DPAD_RIGHT; key DPAD_DOWN; key DPAD_DOWN
  key DPAD_CENTER 8; shot "$t-80-detail"
  local i; for i in 1 2 3; do key DPAD_DOWN 1.5; adb logcat -d | has "\[detail\] button: reviews" && break; done
  shot "$t-81-reviews-button"
  key DPAD_CENTER 10; shot "$t-82-reviews"
  key DPAD_DOWN 3; shot "$t-83-reviews-down"
  # the tabs (All, TMDB, Trakt) and the seasons run from the reading start: in Arabic, Left goes to the next one on the left, Right comes back
  local mv; key DPAD_LEFT 2; mv=$(adb logcat -d | grep -oE "\[reviews\] (tab|season): [0-9]+" | tail -1)
  if [ -z "$mv" ]; then key DPAD_DOWN 2; key DPAD_LEFT 2; mv=$(adb logcat -d | grep -oE "\[reviews\] (tab|season): [0-9]+" | tail -1); fi
  shot "$t-83b-reviews-left"
  if [ -n "$mv" ]; then key DPAD_RIGHT 2; local back; back=$(adb logcat -d | grep -oE "\[reviews\] (tab|season): [0-9]+" | tail -1); shot "$t-83c-reviews-right"
    echo "$t: reviews arrows: left -> ${mv#\[reviews\] } / right -> ${back#\[reviews\] }"
    [ "${mv##* }" = 1 ] || { echo "error: $t: Left on the reviews' first tab did not go to the next one"; fail=1; }
    [ "${back##* }" = 0 ] || { echo "error: $t: Right did not come back to the first tab"; fail=1; }
  else echo "$t: reviews arrows: no tabs or seasons to move along (no comments came)"; fi
  key BACK 3; shot "$t-84-reviews-back"
  key BACK 4; shot "$t-85-back-home"
  local lg; lg=$(adb logcat -d)
  local fb rp; fb=$(echo "$lg" | grep -c "\[detail\] button: reviews"); rp=$(echo "$lg" | grep -o "reviews page: tt[0-9]*" | head -1)
  echo "$t: reviews button reached: $fb / opened: ${rp:-none}"
  [ "$fb" -ge 1 ] || { echo "error: $t: the title page has no ratings and reviews button"; fail=1; }
  [ -n "$rp" ] || { echo "error: $t: OK on the ratings and reviews button did not open them"; fail=1; }
  echo "$lg" > "$OUT/$t-reviews-logcat.txt"
  if echo "$lg" | grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" | grep -v "SB_JAVA" | head -5 | grep .; then echo "error: $t: a crash with the reviews"; fail=1; fi
  if alive; then echo "$t: the app is running after the reviews"; else echo "error: $t: the app is not running after the reviews"; fail=1; fi
}

# the banner on its own: a new title from its row after the wait (five minutes in the app; 20 seconds here)
bwalk() { # tag
  local t="$1" n
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo \"SB_SKIP_LOGIN=1;SB_HB_EVERY=20\" > files/test.env'" || echo "warning: could not write the test settings"
  adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_HB_EVERY=20'"
  sleep 30; shot "$t-60-banner-first"   # the banner focused (Home opens on it): it waits
  n=$(adb logcat -d | grep -c "\[home\] banner: the next title")
  echo "$t: banner turns while focused: $n"
  [ "$n" -eq 0 ] || { echo "error: $t: the banner moved while it had the focus"; fail=1; }
  key DPAD_UP 1.5; sleep 30; shot "$t-61-banner-next"   # the top bar focused, the banner still in view: it turns
  n=$(adb logcat -d | grep -c "\[home\] banner: the next title")
  echo "$t: banner changed on its own: $n"
  [ "$n" -ge 1 ] || { echo "error: $t: the banner did not move to the next title"; fail=1; }
  if alive; then echo "$t: the app is running after the banner wait"; else echo "error: $t: the app is not running after the banner wait"; fail=1; fi
}

# Live TV: a stand-in Xtream server on this machine (made-up account and channels), reached from the emulator at 10.0.2.2,
# the account added as the phone's page adds it (checked with the server first), then the section walked with the remote
XTPORT=8089; python3 "$(dirname "$0")/xtream-mock.py" "$XTPORT" "$OUT/../xtmock" > "$OUT/../xtmock.log" 2>&1 &
XTPID=$!; trap 'kill $XTPID $GMPID 2>/dev/null' EXIT
lwalk() { # tag
  local t="$1"
  for i in $(seq 1 60); do grep -q "Xtream stand-in" "$OUT/../xtmock.log" 2>/dev/null && break; sleep 2; done; head -3 "$OUT/../xtmock.log"
  adb shell am force-stop "$PKG"; adb logcat -c
  local env="SB_SKIP_LOGIN=1;SB_XT_ADD=http://10.0.2.2:$XTPORT|demo|demo|%D8%A7%D9%84%D8%A8%D9%8A%D8%AA;SB_OPEN=live"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" || echo "warning: could not write the test settings"
  adb shell am start -W -n "$PKG/$ACT" --es env "'$env'"
  sleep 40; shot "$t-90-live-hub"
  adb logcat -d | grep -E "\[xtream\]" | head -5
  adb logcat -d | has "\[xtream\] an account was checked and kept" || { echo "error: $t: the test account was not checked and kept"; fail=1; }
  adb logcat -d | has -E "\[xtream\] [0-9]+ channels" || { echo "error: $t: the account's lists did not load"; fail=1; }
  adb logcat -d | has -E "\[xtream\] [0-9]+ channels.*; [2-9][0-9]* channel names in decorated letters shown plain" || { echo "error: $t: the names in decorated letters (SP⚽RTS, 𝐒𝐏𝐎𝐑𝐓𝐒) were not made plain"; fail=1; }
  key DPAD_CENTER 8; shot "$t-91-live-channels"            # OK on Channels: the categories, the channels, the preview
  key DPAD_DOWN 6; shot "$t-92-live-channel-2"             # the next channel: its picture in the window, what is on
  # every channel stays (the owner: never one hidden): a category's list as many as its count, the same name again a backup
  adb logcat -d | grep "\[xlive\] list: " | tail -3
  adb logcat -d | has -E "\[xlive\] list: 1 84 of 84, 2 backups" || { echo "error: $t: Sports does not show its 84 channels with its 2 backups (the same name twice more)"; fail=1; }
  if adb logcat -d | grep -E "\[xlive\] list: " | awk '{ for (i = 2; i < NF; i++) if ($i == "of" && $(i - 1) + 0 != $(i + 1) + 0) bad = 1 } END { exit !bad }'; then echo "error: $t: a category's list has not as many channels as its count (above)"; fail=1; fi
  adb shell input keyevent --longpress DPAD_CENTER; sleep 2; shot "$t-93-live-favourite"
  adb logcat -d | has "\[xlive\] favourite on" || { echo "error: $t: a long press did not add the channel to the favourites"; fail=1; }
  key DPAD_CENTER 12; shot "$t-94-live-full"                # OK: full screen
  adb logcat -d | has "\[xlive\] a channel full screen" || { echo "error: $t: OK did not open the channel full screen"; fail=1; }
  key DPAD_DOWN 3; shot "$t-95-live-zap-slip"; sleep 9; shot "$t-95b-live-zap"   # Down: the next channel, its slip with what is on
  adb logcat -c; adb shell input keyevent 8; adb shell input keyevent 7; adb shell input keyevent 8; sleep 4; shot "$t-96-live-number"; sleep 8   # 1 0 1: channel 101
  adb logcat -d | has "streams asked for xtl:1101" || { echo "error: $t: the number 101 did not open its channel over the player"; fail=1; }
  adb logcat -c; for i in 1 2 3 4 5; do key BACK 2.5; adb logcat -d | has "\[xlive\] back from the player" && break; done; shot "$t-97-live-back"   # (a channel: Back goes to the channel before, then leaves)
  adb logcat -d | has "\[xlive\] back from the player" || { echo "error: $t: Back did not leave the channel"; fail=1; }
  key DPAD_UP 1.2; key DPAD_UP 1.2; key DPAD_UP 1.5; key DPAD_CENTER 5; shot "$t-98-live-guide"   # Up to the first channel, the category's title, the header: its TV guide
  key BACK 2; key BACK 2; key BACK 3; shot "$t-99-live-hub-recent"
  key DPAD_LEFT 1.5; key DPAD_CENTER 15; shot "$t-100-live-films"   # Films: a row per category
  key DPAD_DOWN 2; key DPAD_CENTER 10; shot "$t-101-live-film-page"
  # opened again on Live TV (the account's lists from the TV's copy now), then Series: a row per category
  adb shell am force-stop "$PKG"; local env2="SB_SKIP_LOGIN=1;SB_OPEN=live"
  adb shell "run-as $PKG sh -c 'echo \"$env2\" > files/test.env'" || echo "warning: could not write the test settings"
  adb shell am start -W -n "$PKG/$ACT" --es env "'$env2'" >/dev/null; sleep 25; shot "$t-102-live-hub-again"
  key DPAD_LEFT 1.5; key DPAD_LEFT 1.5; key DPAD_CENTER 15; shot "$t-103-live-series"
  key DPAD_DOWN 2; key DPAD_CENTER 10; shot "$t-104-live-series-page"
  key BACK 3; key BACK 3
  adb logcat -d | has "\[xtream\] a film list answered" || { echo "error: $t: no film list was answered"; fail=1; }
  adb logcat -d | has "\[xtream\] a series list answered" || { echo "error: $t: no series list was answered"; fail=1; }
  if adb logcat -d | grep "\[xtream\] the screen stopped"; then echo "error: $t: the screen froze (above) with an account as big as the owner's"; fail=1; fi
  echo "---- $t: Live TV's log ----"; adb logcat -d | grep -E "\[(xtream|xlive|live|board|home|player)\]" | tail -60
  if alive; then echo "$t: the app is running after Live TV"; else echo "error: $t: the app is not running after Live TV"; fail=1; fi
}
# the app opened again with the big account on the TV: the splash at once, nothing read from the account as it opens
lstart() { # tag
  local t="$1"
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo SB_SKIP_LOGIN=1 > files/test.env'" || echo "warning: could not write the test settings"
  local tt; tt=$(adb shell am start -W -n "$PKG/$ACT" --es env "SB_SKIP_LOGIN=1" | tr -d '\r' | awk -F': ' '/TotalTime/ {print $2}'); echo "$t: the app opened in ${tt:-?} ms (its first frame)"
  local i; for i in $(seq 1 16); do adb logcat -d | has "\[start\] the splash picture shows" && break; sleep 0.25; done; sleep 0.8; shot "$t-105-reopen-splash"
  adb logcat -d | grep "\[start\] the splash picture shows" || { echo "error: $t: the splash picture did not show within 4 s of opening the app"; fail=1; }
  [ -n "$tt" ] && [ "$tt" -gt 5000 ] && { echo "error: $t: the app took over 5 s to its first frame"; fail=1; }
  adb logcat -d | has "\[xtream\] 1 account on this TV, one in use; nothing read from it as the app opens" || { echo "error: $t: the Xtream account is not on the TV after a restart"; fail=1; }
  sleep 20; shot "$t-106-reopen-home"
  local rd ch; rd=$(adb logcat -d | grep -n "\[start\] ready in" | head -1 | cut -d: -f1); ch=$(adb logcat -d | grep -n "\[xtream\] [0-9]* channels in" | head -1 | cut -d: -f1)
  adb logcat -d | grep -E "\[start\] (the splash|ready)|\[xtream\]" | head -8
  [ -z "$rd" ] && { echo "error: $t: the app was not ready 24 s after opening"; fail=1; }
  [ -n "$ch" ] && [ -n "$rd" ] && [ "$ch" -lt "$rd" ] && { echo "error: $t: the account's lists were read before Home was ready"; fail=1; }
  if alive; then echo "$t: the app is running after opening again"; else echo "error: $t: the app is not running after opening again"; fail=1; fi
}
# What's new (screens/welcome.c), the way a person opens it: Settings, About, Up to its button, OK; GitHub's code alone
# there (no support code in this app). (SB_WHATSNEW can't open it here: the test's skipped sign-in marks the guide checked)
wwalk() { # tag
  local t="$1" fw=DPAD_RIGHT bk=DPAD_LEFT i; [ "$t" = ar ] && { fw=DPAD_LEFT; bk=DPAD_RIGHT; }
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo SB_SKIP_LOGIN=1 > files/test.env'" || echo "warning: could not write the test settings"
  adb shell am start -W -n "$PKG/$ACT" --es env "SB_SKIP_LOGIN=1" >/dev/null; sleep 25
  for i in 1 2 3 4 5 6; do key DPAD_UP 0.5; done; for i in 1 2 3 4 5 6 7; do key "$bk" 0.5; done
  key "$fw"; key "$fw"; key DPAD_CENTER 4                          # Settings
  for i in $(seq 1 14); do key DPAD_DOWN 0.5; done; key DPAD_UP 1   # the last category is Log out: About is the one above it
  key DPAD_CENTER 1.5; key DPAD_UP 1; key DPAD_CENTER 6            # About's rows, Up to What's new, OK
  shot "$t-120-whatsnew"
  adb logcat -d | grep -E "\[guide\]" | tail -3
  local wl; wl=$([ "$t" = ar ] && echo Arabic || echo English)   # (OUSWISFLIX: the version's notes in the app's language: English for a TV not in Arabic)
  adb logcat -d | grep -o "\[guide\] what's new: [0-9]* notes, in [A-Za-z]*" | tail -1 | has "notes, in $wl" && echo "$t: What's new: the version's notes in $wl" || { echo "error: $t: What's new isn't in $wl ($(adb logcat -d | grep -o "\[guide\] what's new: .*" | tail -1))"; fail=1; }
  key BACK 2; key BACK 2
  if alive; then echo "$t: the app is running after What's new"; else echo "error: $t: the app is not running after What's new"; fail=1; fi
}
# two channels at once (screens/dualview.c): a channel of a real category full screen, the blue key picks a second one
# (the first of its line-up but the one playing), its picture over the main one; the sound to it (the remote's key toward
# it), the layout split in two (OK), its channel changed (Down, as it is heard), the sound back, then Back: one channel
dwalk() { # tag
  local t="$1" far=DPAD_LEFT near=DPAD_RIGHT toCats=DPAD_RIGHT
  [ "$t" = en ] && { far=DPAD_RIGHT; near=DPAD_LEFT; toCats=DPAD_LEFT; }
  adb shell am force-stop "$PKG"; local env="SB_SKIP_LOGIN=1;SB_OPEN=live"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" || echo "warning: could not write the test settings"
  adb logcat -c; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null; sleep 25
  key DPAD_CENTER 8; key $toCats 1.5                           # Channels, then back to the category's title over the list
  key DPAD_CENTER 2; shot "$t-109-live-categories"             # OK on it: the list of all the categories
  adb logcat -d | has "\[xlive\] the categories opened" || { echo "error: $t: OK on the category's title did not open the categories"; fail=1; }
  key BACK 1.5; key $far 1.2; key $far 1.5; key DPAD_DOWN 2   # closed; the next category twice: Sports (past Favourites and Recent), its first channel
  local j; for j in 1 2 3 4 5 6 7 8; do key DPAD_DOWN 0.6; done; sleep 1; shot "$t-109b-live-backups"   # down to its channels of the same name: «احتياطي ١، ٢»
  for j in 1 2 3 4 5 6 7 8; do key DPAD_UP 0.6; done; key DPAD_CENTER 14   # back up to its first channel: full screen
  adb logcat -d | has -E "\[xlive\] category: [0-9]+ \([1-9][0-9]* channels\)" || { echo "error: $t: the two channels did not start from a category picked on the channels page's title"; fail=1; }
  if adb logcat -d | grep -E "\[xlive\] list: " | awk '{ for (i = 2; i < NF; i++) if ($i == "of" && $(i - 1) + 0 != $(i + 1) + 0) bad = 1 } END { exit !bad }'; then echo "error: $t: a category's list has not as many channels as its count"; fail=1; fi
  adb logcat -d | grep "\[xlive\] a channel full screen" | tail -1
  adb logcat -d | has -E "\[xlive\] a channel full screen \([2-9][0-9]* in its line-up\)" || { echo "error: $t: no channel of a category opened full screen for the two channels"; fail=1; }
  key 186 3; shot "$t-110-dual-pick"                         # the blue key: the picker (the cards of the main one's category)
  adb logcat -d | has "\[dual\] picking the second channel" || { echo "error: $t: the blue key did not open the second channel's picker"; fail=1; }
  key DPAD_UP 1.5; key $far 1.5; shot "$t-110b-dual-pick-category"; key DPAD_CENTER 2   # Up to the categories' row, the next one (News): its cards below; OK on it
  adb logcat -d | has -E "\[dual\] picker: a category opened \([1-9][0-9]* channels\)" || { echo "error: $t: another category could not be opened in the picker"; fail=1; }
  key DPAD_CENTER 3                                           # its first channel: the second one
  adb logcat -d | has "\[dual\] two channels: the second one picked" || { echo "error: $t: no second channel was picked"; fail=1; }
  adb logcat -d | has "says 1 connections: tried all the same" || { echo "error: $t: a source whose answer says 1 connection was not tried (the stand-in server says 1, as the owner's)"; fail=1; }
  local i; for i in $(seq 1 25); do adb logcat -d | has "\[dual\] second channel showing" && break; sleep 1; done; sleep 2; shot "$t-111-dual-pip"
  adb logcat -d | has "\[dual\] second channel showing" || { echo "error: $t: the second channel's picture did not show"; fail=1; }
  key $far 2; shot "$t-112-dual-sound-second"                # the sound to the second one
  adb logcat -d | has "\[dual\] sound: second" || { echo "error: $t: the remote's key did not take the sound to the second channel"; fail=1; }
  adb logcat -d | has "main picture's sound off" || { echo "error: $t: the main picture's sound was not turned off"; fail=1; }
  adb logcat -c; key DPAD_CENTER 3                          # OK on the small one picked: it becomes the big one
  for i in $(seq 1 30); do adb logcat -d | has "\[dual\] second channel showing" && break; sleep 1; done; sleep 2; shot "$t-113-dual-made-big"
  adb logcat -d | has "\[dual\] the small one made big" || { echo "error: $t: OK on the small one did not make it big"; fail=1; }
  adb logcat -d | has "\[dual\] the big one plays: the other one loads small" || { echo "error: $t: the old big one did not load small after the swap"; fail=1; }
  adb logcat -d | has "\[dual\] second channel showing" || { echo "error: $t: the old big one did not show small after the swap"; fail=1; }
  key DPAD_CENTER 4; shot "$t-113b-dual-split"               # OK on the big one (picked, heard): split in two
  adb logcat -d | has "\[dual\] layout: split in two" || { echo "error: $t: OK on the big one did not split the screen in two"; fail=1; }
  key $far 2                                                  # the small one picked again
  adb logcat -c; key DPAD_DOWN 2                              # Down: the second one's next channel
  for i in $(seq 1 25); do adb logcat -d | has "\[dual\] second channel showing" && break; sleep 1; done; sleep 2; shot "$t-114-dual-second-next"
  adb logcat -d | has "\[dual\] second channel: the next one" || { echo "error: $t: Down did not change the second channel"; fail=1; }
  adb logcat -d | has "\[dual\] second channel showing" || { echo "error: $t: the second channel's next channel did not show"; fail=1; }
  key $near 2                                                 # the sound back to the main one
  adb logcat -d | has "\[dual\] sound: main" || { echo "error: $t: the remote's key did not take the sound back to the main channel"; fail=1; }
  adb logcat -d | has "main picture's sound on" || { echo "error: $t: the main picture's sound did not come back"; fail=1; }
  key BACK 5; shot "$t-115-dual-one-again"                    # Back: one channel again
  adb logcat -d | has "\[dual\] back to one channel (Back, the main one heard)" || { echo "error: $t: Back did not go back to one channel"; fail=1; }
  adb logcat -d | has "\[video2\] released" || { echo "error: $t: the second channel's player was not released"; fail=1; }
  if adb logcat -d | grep -E "\[dual\] (second channel: no picture|back to one channel \(no picture|back to one channel \(stopped)"; then echo "error: $t: the two channels did not play together (above)"; fail=1; fi
  echo "---- $t: two channels' log ----"; adb logcat -d | grep -E "\[(dual|video2)\]" | tail -30
  key BACK 3; key BACK 3
  if alive; then echo "$t: the app is running after two channels"; else echo "error: $t: the app is not running after two channels"; fail=1; fi
}

# each Home row back on the card it was left on (as the streaming service's TV rows): along the third row, down a row and
# up again; then its title opened, added to My List, Back home: the same card; My List taken back off after
kwalk() { # tag
  local t="$1" fw=DPAD_RIGHT; [ "$t" = ar ] && fw=DPAD_LEFT
  start
  key DPAD_DOWN 2.5; key DPAD_DOWN 2.5; key DPAD_DOWN 2.5; for i in 1 2 3 4 5; do key "$fw" 1.2; done   # (the third row: past Continue watching, which can hold only a title or two here)
  adb logcat -c; key DPAD_DOWN 2.5; key DPAD_UP 2.5; shot "$t-120-row-kept-after-down-up"
  local c; settle; c=$(adb logcat -d | grep -o '\[home\] row [0-9]*, card [0-9]*' | tail -1 | sed 's/.*card //'); echo "$t: down and up again: card $c"
  [ "$c" = 5 ] || { echo "error: $t: after a row down and up again the row should be on its sixth card (card 5), got: $c"; fail=1; }
  key DPAD_DOWN 2.5; key DPAD_UP 2.5
  settle; c=$(adb logcat -d | grep -o '\[home\] row [0-9]*, card [0-9]*' | tail -1 | sed 's/.*card //'); [ "$c" = 5 ] || { echo "error: $t: a second time down and up: card $c, not 5"; fail=1; }
  mylist() { local m=0; for i in 1 2 3 4 5 6 7 8; do adb logcat -d | has '\[detail\] button: my list' && { m=1; break; }; key DPAD_DOWN 1.2; done
    [ "$m" = 1 ] && key DPAD_CENTER 2; echo "$m"; }
  adb logcat -c; key DPAD_CENTER 6
  if adb logcat -d | has '\[detail\] open'; then
    local m; m=$(mylist); [ "$m" = 1 ] || { echo "error: $t: My List not reached on the title's page"; fail=1; }
    shot "$t-121-added-to-my-list"; adb logcat -c; key BACK 4; shot "$t-122-back-same-card"
    local bt; bt=$(adb logcat -d | grep -o '\[home\] back from a title: [a-z]* (row [0-9]*, card [0-9]*)' | tail -1); echo "$t: $bt"
    echo "$bt" | has 'rows (row [0-9]*, card 5)' || { echo "error: $t: Back from a title added to My List should come back to the same row and card 5 (got: $bt)"; fail=1; }
    adb logcat -c; key DPAD_CENTER 6; m=$(mylist); [ "$m" = 1 ] || echo "warning: $t: My List not taken back off"; key BACK 4
  else echo "error: $t: the title's page did not open from the third row"; fail=1; fi
  if alive; then echo "$t: the app is running after the rows walk"; else echo "error: $t: the app is not running after the rows walk"; fail=1; fi
}

# the Story World (screens/storyw.c): its button in a series' title page (Game of Thrones), OK opens the characters' map
# (TMDB's characters, their names in Arabic once Gemini answers), the arrows move between the faces, OK opens a card,
# Back closes the card and then the map. Fails when the button or the characters aren't there, or the app stops; names
# that don't come in Arabic (no key in this build, the free allowance spent) are said, not failed
ywalk() { # tag
  lgq() { snap "$OUT/.storylog"; grep -qE "$1" "$OUT/.storylog"; }   # (the log read whole, then searched)
  local t="$1" fw=DPAD_RIGHT; [ "$t" = ar ] && fw=DPAD_LEFT
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_OPEN=detail:series:tt0944947'"
  sleep 40; shot "$t-130-story-title"
  local i b=0; for i in 1 2 3 4 5 6 7 8 9 10; do lgq '\[detail\] button: story world' && { b=1; break; }; key DPAD_DOWN 1.3; done
  shot "$t-131-story-button"
  [ "$b" = 1 ] || { echo "error: $t: the title page has no Story World button"; fail=1; return; }
  key DPAD_CENTER 8; shot "$t-132-story-map"
  for i in $(seq 1 20); do lgq '\[storyw\] (.*[0-9]+ of [0-9]+ names in Arabic|no names from Gemini|no Gemini key|names and introductions from the device)' && break; sleep 2; done
  for i in $(seq 1 30); do lgq '\[storyw\] (.*[0-9]+ bonds|no bonds from Gemini|no Gemini key)' && break; sleep 2; done
  sleep 3; shot "$t-133-story-names"
  key "$fw" 1.5; key DPAD_UP 1.5; shot "$t-134-story-focus"
  key DPAD_CENTER 6; shot "$t-135-story-card"; sleep 4; shot "$t-136-story-card-works"
  key BACK 2; shot "$t-137-story-card-closed"
  for i in 1 2 3 4 5; do lgq '\[storyw\] the point reached' && break; key DPAD_UP 1.3; done   # (up from the top face: the point reached)
  key "$fw" 1.3; key "$fw" 1.3; shot "$t-139-story-point-moved"; key DPAD_CENTER 3; shot "$t-140-story-next-season"
  key DPAD_DOWN 1.5
  # the actor's other works on the card: Down into them, one on, OK opens that work's own page (the map closes)
  key DPAD_CENTER 6; key DPAD_DOWN 1.5; key "$fw" 1.5; shot "$t-141-story-work-focus"; for i in 1 2 3 4 5 6; do key "$fw" 1.2; done; shot "$t-141b-story-works-scrolled"; key DPAD_CENTER 12; shot "$t-142-story-work-opened"   # (past the six that fit: the row scrolls)
  if ! lgq '\[storyw\] open work: tt'; then key BACK 2; key BACK 2; fi; shot "$t-138-story-closed"
  if lgq '\[storyw\] open work: tt'; then for i in $(seq 1 15); do sed -n '/\[storyw\] open work: tt/,$p' "$OUT/.storylog" | has '\[detail\] open' && break; sleep 2; lgq . ; done; fi   # (a slow emulator: the work's page given up to 30 s more to open)
  local lf="$OUT/$t-story-logcat.txt"; adb logcat -d > "$lf" 2>/dev/null   # (read from the file: a grep -q that stops early never fails the pipe it reads)
  grep -oE '\[storyw\] .*' "$lf" | head -14 | cut -c1-160
  grep -q '\[storyw\] open: tt0944947' "$lf" || { echo "error: $t: OK on the Story World button did not open the map"; fail=1; }
  local nc; nc=$(grep -oE '\[storyw\] [0-9]+ characters' "$lf" | tail -1 | grep -oE '[0-9]+'); echo "$t: story world characters: ${nc:-none}"
  [ "${nc:-0}" -ge 5 ] || { echo "error: $t: the Story World should show the series' characters (got: ${nc:-none})"; fail=1; }
  grep -q '\[storyw\] focus: ' "$lf" || { echo "error: $t: the arrows did not move between the characters"; fail=1; }
  grep -q '\[storyw\] card: ' "$lf" || { echo "error: $t: OK on a character did not open its card"; fail=1; }
  grep -q '\[storyw\] closed' "$lf" || { echo "error: $t: Back did not close the Story World"; fail=1; }
  local nwk lwf; nwk=$(grep -oE '\[storyw\] [0-9]+ works of the actor' "$lf" | tail -1 | grep -oE '[0-9]+' | head -1); lwf=$(grep -oE '\[storyw\] work focus: [0-9]+' "$lf" | tail -1 | grep -oE '[0-9]+$'); echo "$t: story world: the actor's works ${nwk:-none}, the last in focus ${lwf:-none}"
  if [ "${nwk:-0}" -gt 6 ]; then [ "${lwf:-0}" -ge 6 ] || { echo "error: $t: the actor has ${nwk} works but the row stopped at ${lwf:-none} (it should go past the six that fit)"; fail=1; }; fi
  grep -q '\[storyw\] work focus: 1' "$lf" || { echo "error: $t: Down and an arrow did not move along the actor's other works"; fail=1; }
  if grep -q '\[storyw\] open work: tt' "$lf"; then echo "$t: story world: a work opened, $(grep -o 'open work: tt[0-9]*' "$lf" | tail -1)"
    sed -n '/\[storyw\] open work: tt/,$p' "$lf" | has '\[detail\] open' || { echo "error: $t: the chosen work's own page did not open"; fail=1; }
  else echo "error: $t: OK on one of the actor's works did not open it ($(grep -oE '\[storyw\] (opening work|open work).*' "$lf" | tail -1))"; fail=1; fi
  grep -q '\[storyw\] the point reached' "$lf" || { echo "error: $t: Up from the top face did not reach the point reached (no spoilers past it)"; fail=1; }
  local np; np=$(grep -c '\[storyw\] point: tt0944947=' "$lf"); echo "$t: story world point changed $np times: $(grep -o 'point: tt0944947=[0-9:d]*' "$lf" | tr '\n' ' ')"
  [ "$np" -ge 2 ] || { echo "error: $t: the arrows and OK did not move the point reached"; fail=1; }
  if grep -qE '\[storyw\] .*[0-9]+ bonds' "$lf"; then echo "$t: story world bonds: $(grep -oE '[0-9]+ bonds( \([0-9]+ with words\)| from the device)' "$lf" | tail -1), wikidata: $(grep -oE 'wikidata: [0-9a-z ]+' "$lf" | tail -1)"
  else echo "warning: $t: no bonds came (no key in this build, or Gemini's allowance): the map shows the faces alone"; fi
  if grep -qE '\[storyw\] .*[0-9]+ of [0-9]+ names in Arabic|\[storyw\] names and introductions from the device' "$lf"; then echo "$t: story world names in Arabic: $(grep -oE '[0-9]+ of [0-9]+ names in Arabic, [0-9]+ introductions' "$lf" | tail -1)"
  else echo "warning: $t: no Arabic names came (no key in this build, or Gemini's allowance): the names wait, never shown in English"; fi
  if grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$lf" | grep -v "SB_JAVA" | head -5 | grep .; then echo "error: $t: a crash in the Story World"; fail=1; fi
  if alive; then echo "$t: the app is running after the Story World"; else echo "error: $t: the app is not running after the Story World"; fail=1; fi
}

# machine Arabic subtitles (core/subtr.c): a film with English subtitles only (tools/ouswisflix/fixtures/sample-en.srt, this
# commit's copy: 25 lines of 24 s each, over the whole film, wherever it resumes): «Arabic (machine translation)» in the subtitles' card, chosen (or on by itself when Arabic is the
# subtitles' language), and its lines on the film in Arabic once Gemini answers. Fails when the row isn't there or the
# app stops; a translation that doesn't come (no key in this build, the free allowance spent) is said, not failed:
# the original lines show then, as they should
mwalk() { # tag
  local t="$1" fw=DPAD_RIGHT; [ "$t" = ar ] && fw=DPAD_LEFT
  local srt="https://raw.githubusercontent.com/vipkash13-prog/-OUSWISFLIX/${GITHUB_SHA:-main}/tools/ouswisflix/fixtures/sample-en.srt"
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_PLAY=https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4;SB_PLAY_TITLE=Sample;SB_PLAY_VID=tt27369017;SB_PLAY_SUBS=$srt'"
  sleep 40
  if ! adb logcat -d | has '\[subs\] machine Arabic on'; then
    key DPAD_DOWN 1.5; wake; key "$fw" 0.8; key "$fw" 0.8; key "$fw" 1.2; wake; key DPAD_CENTER 2.5
    if adb logcat -d | has '\[subs\] chose external'; then key DPAD_DOWN 1.2; else key DPAD_UP 1.2; fi   # (the English row on: the row under it; nothing on: the row above Subtitles off)
    shot "$t-40-mt-row"; key DPAD_CENTER 2.5; shot "$t-41-mt-chosen"; key BACK 2
  else echo "$t: machine Arabic on by itself (Arabic is the subtitles' language)"; key DPAD_DOWN 1.5; wake; key "$fw" 0.8; key "$fw" 0.8; key "$fw" 1.2; wake; key DPAD_CENTER 2.5; shot "$t-41-mt-chosen"; key BACK 2; fi
  sleep 20; shot "$t-42-mt-lines"; sleep 6; shot "$t-43-mt-lines"
  snap "$OUT/$t-mt-logcat.txt"; grep -E "\[subtr\]|\[subs\]" "$OUT/$t-mt-logcat.txt" | tail -12 | cut -c1-200
  echo "$t: machine Arabic on screen: $(grep -o 'first line on screen.*' "$OUT/$t-mt-logcat.txt" | tail -1 | cut -c1-120)"
  if grep -q '\[subs\] machine Arabic on' "$OUT/$t-mt-logcat.txt"; then echo "$t: machine Arabic chosen"; else echo "error: $t: «Arabic (machine translation)» should be in the subtitles' card and turn on"; fail=1; fi
  if grep -q '\[subtr\] first lines in Arabic' "$OUT/$t-mt-logcat.txt"; then echo "$t: subtitles translated into Arabic: $(grep -o '\[subtr\] [0-9]* of [0-9]* lines in Arabic' "$OUT/$t-mt-logcat.txt" | tail -1)"
  else echo "warning: $t: no Arabic lines came (no key in this build, or Gemini's allowance): the English lines showed"; fi
  if alive; then echo "$t: the app is running after machine Arabic"; else echo "error: $t: the app is not running after machine Arabic"; fail=1; fi
  if grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT/$t-mt-logcat.txt" | grep -v "SB_JAVA" | head -5; then echo "error: $t: a crash with machine Arabic"; fail=1; fi
}

# every addon on the account in Settings > Addons (screens/settings.c, core/adfill.c): more than 40 (the old list stopped
# at 39), as an account would hold them, from stand-in sites: each one listed once, one with no name in the account's
# copy named with its catalogs from its own manifest, one lacking its catalogs given them, and one with no name whose
# site can't be reached shown by its site's name
awalk() { # tag
  local t="$1" L="$OUT/$1-170-addons-logcat.txt" AP=8090 lst="$OUT/../ox-addons.json"
  python3 "$(dirname "$0")/addon-mock.py" "$AP" "$lst" > "$OUT/../addonmock.log" 2>&1 & local mp=$!; sleep 2; head -1 "$OUT/../addonmock.log"
  local n; n=$(python3 -c "import json,sys; print(len({a['transportUrl'] for a in json.load(open(sys.argv[1]))}))" "$lst")
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo $(base64 -w0 "$lst") | base64 -d > files/data/ox-addons.json'"   # (into the app's own folder: the list as text in the command, no file to share)
  adb shell "run-as $PKG sh -c 'echo \"SB_SKIP_LOGIN=1;SB_TEST_ADDONS=ox-addons.json;SB_OPEN=settings:Addons\" > files/test.env'" || echo "warning: could not write the test settings"
  adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_TEST_ADDONS=ox-addons.json;SB_OPEN=settings:Addons'" >/dev/null
  sleep 40; shot "$t-170-addons"
  for i in $(seq 1 60); do adb shell input keyevent DPAD_DOWN; sleep 0.25; done; sleep 2; shot "$t-171-addons-last"
  adb logcat -d > "$L" 2>/dev/null; grep -E "\[addons\]|\[dev\] test" "$L" | head -40 | cut -c1-220
  grep -q "\[dev\] test addons from the file: $((n + 1))" "$L" && echo "$t: the account's list given: $((n + 1)) addons, $n different" || { echo "error: $t: the test's addon list wasn't given"; fail=1; }
  local last; last=$(grep -o '\[addons\] the list: .*' "$L" | tail -1)
  echo "$last" | has -E "the list: [0-9]+ addons shown \($n from the account\), 1 named by their site" && ! grep -o '\[addons\] the list: .*' "$L" | grep -vqE "\($n from the account\)" \
    && echo "$t: all $n addons listed, each once (more than 40); the unreachable one named by its site" || { echo "error: $t: not every addon listed once, or the names not as they should be ($last)"; fail=1; }
  grep -qE "\[addons\] «Named From Site» .*taken from its own manifest \([0-9]+ fields, 2 catalogs" "$L" && echo "$t: the one with no name named, with its 2 catalogs, from its own manifest" || { echo "error: $t: the one with no name wasn't completed from its manifest"; fail=1; }
  grep -qE "\[addons\] «Test No Catalogs» .*taken from its own manifest \([0-9]+ fields, 1 catalogs" "$L" && echo "$t: the one lacking its catalogs given them" || { echo "error: $t: the one lacking its catalogs wasn't given them"; fail=1; }
  grep -qE "\[addons\] «noname-down.invalid» .*couldn't be read .*shown by its site's name" "$L" && echo "$t: the unreachable one shown by its site's name" || { echo "error: $t: the unreachable one wasn't shown by its site's name"; fail=1; }
  grep -qE "\[addons\] «(Filler|Last|Cinemeta)" "$L" && { echo "error: $t: a complete addon was read again"; fail=1; } || echo "$t: complete addons left as the account has them"
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with the addons list"; fail=1; }
  if alive; then echo "$t: the app is running after the addons list"; else echo "error: $t: the app is not running after the addons list"; fail=1; fi
  kill "$mp" 2>/dev/null; adb shell am force-stop "$PKG"
}

# the welcome for a new user (screens/oxwelcome.c): its four steps, each with Skip, Start at the end; shown once (not
# again at the next start); its addons button opens Settings › Addons; Home with no addons: its card, Add an addon there
welwalk() { # tag
  local t="$1" fw=DPAD_RIGHT L env; [ "$t" = ar ] && fw=DPAD_LEFT
  wl_open() { # env-extra wait-for
    adb shell am force-stop "$PKG"; adb logcat -c; env="SB_SKIP_LOGIN=1$1"
    adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
    for i in $(seq 1 60); do adb logcat -d | has -E "$2" && break; sleep 1; done; sleep 2; }
  wl_open ";SB_WELCOME=1" '\[welcome\] the welcome steps open'; shot "$t-160-welcome-1"
  key DPAD_CENTER 1.5; shot "$t-161-welcome-2-addons"
  key "$fw" 0.8; key DPAD_CENTER 1.5; shot "$t-162-welcome-3-live"
  key "$fw" 0.8; key DPAD_CENTER 1.5; shot "$t-163-welcome-4-features"
  key DPAD_CENTER 2; shot "$t-164-welcome-done"; L="$OUT/$t-160-welcome-logcat.txt"; snap "$L"; grep -o '\[welcome\] .*' "$L" | head -8
  grep -q "\[welcome\] the welcome steps open: step 1 of 4" "$L" && grep -q "\[welcome\] step 2 of 4" "$L" && grep -q "\[welcome\] step 3 of 4" "$L" && grep -q "\[welcome\] step 4 of 4" "$L" && grep -q "\[welcome\] closed (start)" "$L" \
    && echo "$t: the welcome: its four steps, Start at the end" || { echo "error: $t: the welcome's steps didn't go as they should"; fail=1; }
  sleep 4   # (its "seen" kept on the TV: the store writes 1.5 s after a change)
  wl_open ";SB_WELCOME=1" '\[welcome\] (seen before|the welcome steps open)'; sleep 3; L="$OUT/$t-165-welcome-again-logcat.txt"; snap "$L"
  grep -q "\[welcome\] seen before: not shown again" "$L" && ! grep -q "\[welcome\] the welcome steps open" "$L" && echo "$t: the welcome shown once: not again at the next start" || { echo "error: $t: the welcome came again"; fail=1; }
  wl_open ";SB_WELCOME=2" '\[welcome\] the welcome steps open'; key DPAD_CENTER 1.5; key DPAD_CENTER 3; shot "$t-166-welcome-to-addons"; L="$OUT/$t-166-welcome-addons-logcat.txt"; snap "$L"
  grep -q "\[welcome\] closed (to the addons page)" "$L" && echo "$t: the welcome's button: Settings › Addons" || { echo "error: $t: the welcome's addons button didn't open the addons page"; fail=1; }
  wl_open ";SB_WELCOME=2" '\[welcome\] the welcome steps open'; key BACK 2; L="$OUT/$t-167-welcome-skip-logcat.txt"; snap "$L"
  grep -q "\[welcome\] closed (skip)" "$L" && echo "$t: the welcome skipped (Back)" || { echo "error: $t: Skip didn't close the welcome"; fail=1; }
  wl_open ";SB_WELCOME_EMPTY=1" '\[welcome\] Home with no addons'; shot "$t-168-no-addons"; key DPAD_CENTER 3; L="$OUT/$t-168-no-addons-logcat.txt"; snap "$L"
  grep -q "\[welcome\] Home with no addons: the card shown" "$L" && grep -q "\[welcome\] closed (to the addons page)" "$L" && echo "$t: Home with no addons: its card, Add an addon opens the addons page" || { echo "error: $t: the card for no addons didn't come or its button didn't work"; fail=1; }
  grep -hE "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT"/$t-16[0-8]-*logcat.txt | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash in the welcome"; fail=1; }
  if alive; then echo "$t: the app is running after the welcome"; else echo "error: $t: the app is not running after the welcome"; fail=1; fi
  adb shell am force-stop "$PKG"
}

# Share logs (screens/logcard.c, core/applog.c, core/httpd.c "/logs"): the reason picked, the log made ready on the TV's
# own phone page (its keys and passwords taken out), opened from a "phone" on the home network: the page and the file;
# nothing sent anywhere else (no outside service, no one's key)
logwalk() { # tag
  local t="$1" TOK=0123456789abcdef PP=18097 L="$OUT/$1-169-logs-logcat.txt" env page txt
  adb shell am force-stop "$PKG"; adb logcat -c; env="SB_SKIP_LOGIN=1;SB_PHONE_TOKEN=$TOK;SB_OPEN=logs"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 40); do adb logcat -d | has '\[dev\] opened logs' && break; sleep 1; done; sleep 3; shot "$t-169-logs-reasons"
  key DPAD_CENTER 1; for i in $(seq 1 30); do adb logcat -d | has -E '\[logs\] (the code to the TV.s log page shown|share failed)' && break; sleep 1; done; sleep 1; shot "$t-170-logs-code"
  adb logcat -d > "$L.pre" 2>/dev/null
  # (the port the TV's page listens on, as the system lists it: 8099, or the next free one the app says it took)
  local port=8099 lan nc; grep -o "\[httpd\] port 8099 busy: on [0-9]*" "$L.pre" 2>/dev/null | grep -o "[0-9]*$" | tail -1 | grep . >/dev/null && port=$(grep -o "\[httpd\] port 8099 busy: on [0-9]*" "$L.pre" | grep -o "[0-9]*$" | tail -1)
  echo "$t: the TV's page listening: $(adb shell cat /proc/net/tcp /proc/net/tcp6 2>/dev/null | awk -v p=$(printf '%04X' $port) '$4=="0A" && $2 ~ ":"p"$" {print "yes, on " p}' | head -1)"
  adb forward tcp:$PP tcp:$port >/dev/null; for i in 1 2 3; do page=$(curl -s -m 15 -w '\n@@%{http_code}' "http://127.0.0.1:$PP/t/$TOK/logs"); case "$page" in *@@200) break;; esac; echo "$t: the log page: attempt $i: ${page##*@@}"; sleep 2; done; page=${page%@@*}
  txt=$(curl -s -m 15 -D "$OUT/../logs-hdr.txt" "http://127.0.0.1:$PP/t/$TOK/logs.txt"); adb forward --remove tcp:$PP >/dev/null 2>&1
  # as a phone on the same network would: to the TV's own address on its network (not through the test's link), from the TV itself
  lan=$(adb shell ip -4 -o addr show 2>/dev/null | awk '$2!="lo" {sub(/\/.*/,"",$4); print $4; exit}' | tr -d '\r'); nc=$(adb shell 'command -v nc || command -v toybox' 2>/dev/null | tr -d '\r' | head -1)
  if [ -n "$lan" ] && [ -n "$nc" ]; then local lp; lp=$(adb shell "(printf 'GET /t/$TOK/logs HTTP/1.0\r\nHost: $lan\r\n\r\n'; sleep 6) | ${nc##*/} $( [ "${nc##*/}" = toybox ] && echo nc ) -w 10 $lan $port" 2>/dev/null)
    head -1 <<<"$lp" | has " 200 " && grep -q "سجل التلفزيون" <<<"$lp" && echo "$t: the log page opens at the TV's own address on its network ($lan:$port), as on a phone" || { echo "error: $t: the log page didn't open at the TV's address on its network ($lan:$port: $(echo "$lp" | head -1 | tr -d '\r'))"; fail=1; }
  else echo "$t: (the TV's address on its network or a way to ask it from the TV not found: $lan $nc)"; fi
  snap "$L"; grep -E "\[logs\]" "$L" | head -5 | cut -c1-200
  grep -q "\[logs\] ready on the TV's phone page" "$L" && grep -q "\[logs\] the code to the TV's log page shown" "$L" && echo "$t: Share logs: the log ready on the TV's own page, its code shown" || { echo "error: $t: Share logs didn't make the log ready on the TV's page"; fail=1; }
  grep -q "سجل التلفزيون" <<<"$page" && grep -q "\[logs\] sharing" <<<"$page" && echo "$t: the log page opens on the phone, in Arabic, with the log in it ($(printf '%s' "$txt" | wc -c) letters)" || { echo "error: $t: the log page didn't open on the phone with the log"; echo "  (the page: $(printf '%s' "$page" | wc -c) letters, its title $(echo "$page" | grep -c "سجل التلفزيون"), the share's mark $(echo "$page" | grep -c "\[logs\] sharing"); its start: $(printf '%s' "$page" | head -c 160 | tr '\n' ' '))"; fail=1; }
  grep -qi "content-disposition: attachment" "$OUT/../logs-hdr.txt" && grep -q "reason crash" <<<"$txt" && echo "$t: the log downloads as a file (the reason picked in it)" || { echo "error: $t: the log file didn't download"; echo "  (the file: $(printf '%s' "$txt" | wc -c) letters, its first line: $(printf '%s' "$txt" | head -1); its header: $(grep -i "^HTTP\|disposition" "$OUT/../logs-hdr.txt" 2>/dev/null | tr -d '\r' | tr '\n' ' '))"; fail=1; }
  grep -qE "stand-in-not-real|stand-in-key-not-real|AIza[0-9A-Za-z_-]{20}|gsk_[0-9A-Za-z]{20}" <<<"$txt" && { echo "error: $t: a key in the shared log"; fail=1; } || echo "$t: no key in the shared log"
  grep -qiE "telegra|api\.telegra|sealed to" "$L" && { echo "error: $t: the log went to an outside service"; fail=1; } || echo "$t: nothing sent outside (no outside service asked)"
  # OUSWISFLIX: Send to the developer: nothing leaves until OK; OK sends it to the app's server alone (the test's copy here),
  # a 6-letter code back on the card; read back on the server's own page with the code and the password: the log, no key
  grep -q "\[logs\] sending to the developer" "$L" && { echo "error: $t: the log was sent before OK"; fail=1; } || echo "$t: nothing sent to the developer before OK"
  key DPAD_CENTER 1; for i in $(seq 1 30); do adb logcat -d | has -E '\[logs\] (sent to the developer|sending to the developer failed)' && break; sleep 1; done; sleep 1; shot "$t-171-logs-sent-code"
  local lc; lc=$(adb logcat -d | grep -o "\[logs\] sent to the developer: code [A-Z0-9]*" | tail -1 | grep -o "[A-Z0-9]*$")
  if [ -n "$lc" ] && [ ${#lc} = 6 ]; then echo "$t: sent to the developer: the code $lc on the card"
    local back; back=$(curl -s -m 15 -X POST --data-urlencode "code=$lc" --data-urlencode "password=emulator-test-logs-password-not-real" "http://127.0.0.1:$PXPORT/logs/read")
    grep -q "reason crash" <<<"$back" && echo "$t: the server's page gives the log back by its code and the password ($(printf '%s' "$back" | wc -c) letters)" || { echo "error: $t: the log didn't come back from the server's page"; fail=1; }
    grep -qE "stand-in-not-real|stand-in-key-not-real|AIza[0-9A-Za-z_-]{20}|gsk_[0-9A-Za-z]{20}|[A-Za-z0-9._%+-]+@[A-Za-z0-9.-]+\.[A-Za-z]{2,}" <<<"$back" && { echo "error: $t: a key or an e-mail in the log on the server"; fail=1; } || echo "$t: no key, no e-mail in the log on the server"
    back=$(curl -s -m 15 -o /dev/null -w '%{http_code}' -X POST --data-urlencode "code=$lc" --data-urlencode "password=wrong" "http://127.0.0.1:$PXPORT/logs/read"); [ "$back" = 403 ] && echo "$t: a wrong password: nothing" || { echo "error: $t: the log came back without the password ($back)"; fail=1; }
  else echo "error: $t: Send to the developer gave no code ($(adb logcat -d | grep -o '\[logs\] send.*' | tail -1))"; fail=1; fi
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash in Share logs"; fail=1; }
  if alive; then echo "$t: the app is running after Share logs"; else echo "error: $t: the app is not running after Share logs"; fail=1; fi
  adb shell am force-stop "$PKG"
}

# the subtitles' look (OUSWISFLIX: screens/player.c, screens/settings.c, core/ownfont.c): in Arabic, the player's style
# cards go the way the arrow is pressed (Right to the right); the Arabic fonts (twenty) and the colours (ten for the words,
# eight for the outline, on its own); the same choices in Settings › Audio and subtitles, kept for every film; the
# viewer's own font sent from the phone (a font kept and chosen, a file that isn't one turned down)
stylewalk() { # tag
  local t="$1" TOK=0123456789abcdef PP=18095 L env k c1 c2 st
  local V=https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4
  for k in 8 2 7; do   # (8: the fonts' card, every font at once: the Arabic above, the English letters' below)
    adb shell am force-stop "$PKG"; adb logcat -c; env="SB_SKIP_LOGIN=1;SB_STYLECARD=$k;SB_PLAY=$V;SB_PLAY_TITLE=Sample"
    adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
    for i in $(seq 1 70); do adb logcat -d | has "\[dev\] the style card $k opened" && break; sleep 1; done
    # the film playing first (its previews, when they come first, made: "the film starts"), as a person opens the card from
    # the player's tray once it plays; then the keys
    for i in $(seq 1 90); do adb logcat -d > "$OUT/../style-wait.txt" 2>/dev/null; has "\[player\] picture running" "$OUT/../style-wait.txt" && { ! has "\[player\] previews first: waiting" "$OUT/../style-wait.txt" || has "\[player\] previews first: .*the film starts" "$OUT/../style-wait.txt"; } && break; sleep 1; done
    settle; sleep 2; shot "$t-230-style-$k-before"
    key DPAD_RIGHT 1.5; shot "$t-231-style-$k-right"; key DPAD_LEFT 1.5
    L="$OUT/$t-230-style-$k-logcat.txt"; snap "$L"; grep -E "\[subs\] style card|\[dev\] the style card" "$L" | head -4 | cut -c1-200
    if [ "$k" = 8 ]; then   # (the grid: Down through the Arabic rows to the English letters' first, Up back to the Arabic row it came from)
      key DPAD_DOWN 1; key DPAD_DOWN 1; key DPAD_DOWN 1; key DPAD_DOWN 1.5; shot "$t-231-style-8-english"; key DPAD_UP 1.5; snap "$L"
      grep -q "\[subs\] the fonts' card: Arabic 18 to English letters 0 of 11 (down, to the English letters)" "$L" && grep -q "\[subs\] the fonts' card: English letters 0 to Arabic 18 of 21 (up, to the Arabic)" "$L" \
        && echo "$t: the fonts' card: Down through the Arabic rows to the English letters' fonts, Up back" || { echo "error: $t: the fonts' card's Down and Up didn't go as they should ($(grep -o "\[subs\] the fonts' card: .*" "$L" | tail -2 | tr '\n' ' '))"; fail=1; }
      grep -q "\[subs\] the fonts' card: Arabic 0 to Arabic 1 of [0-9]* (to the right)" "$L" && grep -q "\[subs\] the fonts' card: Arabic 1 to Arabic 0 of [0-9]* (to the left)" "$L" && echo "$t: style card $k: Right went right, Left back left" || { echo "error: $t: style card $k: the arrows didn't go the way pressed ($(grep -o "\[subs\] the fonts' card.*" "$L" | head -2 | tr '\n' ' '))"; fail=1; }
      continue; fi
    grep -q "\[subs\] style card $k: 0 to 1 of [0-9]* (to the right)" "$L" && grep -q "\[subs\] style card $k: 1 to 0 of [0-9]* (to the left)" "$L" && echo "$t: style card $k: Right went right, Left back left" || { echo "error: $t: style card $k: the arrows didn't go the way pressed ($(grep -o '\[subs\] style card.*' "$L" | head -2 | tr '\n' ' '))"; fail=1; }
  done
  grep -q "\[subs\] the fonts' card: 21 Arabic fonts, 11 for English letters" "$OUT/$t-230-style-8-logcat.txt" && grep -q "\[subs\] the fonts' card: Arabic 0 to Arabic 1 of 21 " "$OUT/$t-230-style-8-logcat.txt" && grep -q "\[subs\] style card 2: 0 to 1 of 10 " "$OUT/$t-230-style-2-logcat.txt" && grep -q "\[subs\] style card 7: 0 to 1 of 8 " "$OUT/$t-230-style-7-logcat.txt" && echo "$t: twenty Arabic fonts, ten colours for the words, eight for the outline" || { echo "error: $t: the fonts' and colours' counts aren't as they should be"; fail=1; }
  # Settings › Audio and subtitles: the same rows; a choice there is the player's
  # (one setting a start: the test settings' ";" parts each their own, SB_OPEN takes the first: 300 kept only the first)
  setkv() { adb shell am force-stop "$PKG"; adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_OPEN=settings:Audio and subtitles:$1=$2'" >/dev/null; for w in $(seq 1 30); do adb logcat -d | has '\[dev\] opened settings:Audio' && break; sleep 1; done; sleep 10; adb shell am force-stop "$PKG"; }   # (10 s: past the app's first 6, so its start counts as done; stopped sooner, the next open shows the start's report)
  adb logcat -c; setkv subsOutlineColor "#0a1f5c"
  adb shell am force-stop "$PKG"; adb logcat -c; env="SB_SKIP_LOGIN=1;SB_PHONE_TOKEN=$TOK;SB_XT_PHONE=1;SB_OPEN=settings:Audio and subtitles:subsColor=#ff9f1a"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null; sleep 20; shot "$t-232-settings-subs-look"
  for i in 1 2 3; do key DPAD_DOWN 0.8; done; shot "$t-233-settings-subs-fonts"
  # (its one Font row: OK opens the fonts' card over the page, Right to the next font, Back closes it)
  key DPAD_CENTER 2; shot "$t-233-settings-fonts-card"; key DPAD_RIGHT 1.5; key BACK 1.5; snap "$OUT/$t-233-settings-fonts-logcat.txt"
  local fn; fn=$(grep -o "\[subs\] the fonts' card (Settings): 21 Arabic fonts, 11 for English letters, on Arabic [0-9]*" "$OUT/$t-233-settings-fonts-logcat.txt" | grep -o "[0-9]*$" | head -1)   # (on the Arabic font chosen by the walk above)
  [ -n "$fn" ] && grep -q "\[subs\] the fonts' card: Arabic $fn to Arabic $((fn + 1)) of 21 (to the right)" "$OUT/$t-233-settings-fonts-logcat.txt" \
    && echo "$t: Settings: one Font row; OK opens the fonts' card, Right to the next font" || { echo "error: $t: Settings' Font row didn't open the fonts' card ($(grep -o "\[subs\] the fonts' card.*" "$OUT/$t-233-settings-fonts-logcat.txt" | head -2 | tr '\n' ' '))"; fail=1; }
  # the own font from the phone: a font (one of the app's own files), then a file that isn't one
  adb forward tcp:$PP tcp:8099 >/dev/null; local B="http://127.0.0.1:$PP/t/$TOK"
  c1=$(curl -s -m 15 "$B/font" | grep -c "خطك للترجمة"); c2=$(curl -s -m 60 -o /dev/null -w '%{http_code}' -H 'Content-Type: application/octet-stream' --data-binary @"$(dirname "$0")/../../assets/fonts/subs/lalezar.ttf" "$B/font/set")
  st=$(printf 'not a font, only words' | curl -s -m 15 -o /dev/null -w '%{http_code}' -H 'Content-Type: application/octet-stream' --data-binary @- "$B/font/set"); adb forward --remove tcp:$PP >/dev/null 2>&1; sleep 3
  L="$OUT/$t-234-ownfont-logcat.txt"; snap "$L"; grep -E "\[subs\] (the viewer|the own font|a file from the phone)" "$L" | head -4 | cut -c1-200
  [ "$c1" -ge 1 ] && echo "$t: the phone's page for an own font opens, in Arabic" || { echo "error: $t: the phone's font page didn't open"; fail=1; }
  [ "$c2" = 204 ] && [ "$st" = 415 ] && grep -q '\[subs\] the own font "Lalezar" chosen for the Arabic' "$L" && grep -q "\[subs\] a file from the phone isn't a font" "$L" && echo "$t: an own font from the phone kept and chosen; a file that isn't a font turned down ($c2 $st)" || { echo "error: $t: the own font from the phone didn't go as it should ($c2 $st)"; fail=1; }
  local js; js=$(adb exec-out run-as "$PKG" cat files/data/state.json 2>/dev/null | python3 -I -c 'import json,sys; d=json.load(sys.stdin); print(d.get("subsFontAr"), d.get("subsOwnFont"), d.get("subsColor"), d.get("subsOutlineColor"))' 2>/dev/null)
  [ "$js" = "31 Lalezar #ff9f1a #0a1f5c" ] && echo "$t: kept for every film: the own font, the orange words, the navy outline ($js)" || { echo "error: $t: the subtitles' look wasn't kept ($js)"; fail=1; }
  adb shell "run-as $PKG ls files/data/subfont.ttf" >/dev/null 2>&1 || adb shell "run-as $PKG ls files/subfont.ttf" >/dev/null 2>&1 && echo "$t: the own font's file on the TV" || { echo "error: $t: the own font's file isn't on the TV"; fail=1; }
  # the player again: its Arabic font card opens on the own font, last in the list, drawn in it
  adb shell am force-stop "$PKG"; adb logcat -c; env="SB_SKIP_LOGIN=1;SB_STYLECARD=8;SB_PLAY=$V;SB_PLAY_TITLE=Sample"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 70); do adb logcat -d | has "\[dev\] the style card 8 opened" && break; sleep 1; done
  # (the film playing first, its previews made when they come first: as above)
  for i in $(seq 1 90); do adb logcat -d > "$OUT/../style-wait.txt" 2>/dev/null; has "\[player\] picture running" "$OUT/../style-wait.txt" && { ! has "\[player\] previews first: waiting" "$OUT/../style-wait.txt" || has "\[player\] previews first: .*the film starts" "$OUT/../style-wait.txt"; } && break; sleep 1; done
  settle; sleep 2; shot "$t-235-style-ownfont"; key DPAD_LEFT 1.5
  L="$OUT/$t-235-ownfont-player-logcat.txt"; snap "$L"
  grep -q "\[text\] the viewer's own subtitle font: read" "$L" && grep -q "\[subs\] the fonts' card: 22 Arabic fonts, 12 for English letters, on Arabic 21" "$L" && grep -q "\[subs\] the fonts' card: Arabic 21 to Arabic 20 of 22 (to the left)" "$L" && echo "$t: the player's Arabic fonts end with the own one, chosen, read from its file" || { echo "error: $t: the own font isn't the player's choice ($(grep -o "\[subs\] the fonts' card.*" "$L" | head -1))"; fail=1; }
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT"/$t-23[0-5]-*logcat.txt | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash in the subtitles' look"; fail=1; }
  if alive; then echo "$t: the app is running after the subtitles' look"; else echo "error: $t: the app is not running after the subtitles' look"; fail=1; fi
  adb shell am force-stop "$PKG"; adb shell "run-as $PKG sh -c 'rm -f files/data/subfont.ttf files/subfont.ttf'" 2>/dev/null
  setkv subsColor "#ffffff"; setkv subsOutlineColor "#000000"; setkv subsFontAr 0; setkv subsOwnFont ""   # (as before, for the walks after it)
}

# a series numbered by TMDB (OUSWISFLIX: core/stremio.c): the addons that take IMDb ids only asked with its IMDb id, found
# by the app (TMDB, else Wikidata): Spider-Noir (2026) as tmdb:220102, its first episode, Torrentio itself (the real addon,
# no account) gives its streams; an addon that doesn't answer shows as failed; the Sort by list says what each one did
tmdbwalk() { # tag
  local t="$1" lst="$OUT/../ox-tmdb.json" L="$OUT/$1-240-tmdb-sources-logcat.txt" env
  python3 -I -c 'import json,sys
tor={"id":"com.stremio.torrentio.addon","version":"0.0.14","name":"Torrentio","types":["movie","series"],"catalogs":[],"resources":["stream"],"idPrefixes":["tt","kitsu"]}
bad={"id":"ox.test.silent","version":"1.0.0","name":"Silent addon","types":["movie","series"],"catalogs":[],"resources":["stream"],"idPrefixes":["tt"]}
both={"id":"ox.test.both","version":"1.0.0","name":"Both ids","types":["movie","series"],"catalogs":[],"resources":["stream"],"idPrefixes":["tt","tmdb"]}
json.dump([{"transportUrl":"https://torrentio.strem.fun/manifest.json","transportName":"http","manifest":tor,"flags":{}},{"transportUrl":"http://10.0.2.2:9/manifest.json","transportName":"http","manifest":bad,"flags":{}},{"transportUrl":sys.argv[2]+"/both/manifest.json","transportName":"http","manifest":both,"flags":{}}],open(sys.argv[1],"w"))' "$lst" "http://10.0.2.2:$GMPORT"
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo $(base64 -w0 "$lst") | base64 -d > files/data/ox-tmdb.json'"
  env="SB_SKIP_LOGIN=1;SB_TEST_ADDONS=ox-tmdb.json;SB_OPEN=streams:series:tmdb:220102:1:1"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 90); do adb logcat -d | has '\[streams\] the addons: ' && break; sleep 1; done; snap "$L"; shot "$t-240-tmdb-sources"
  grep -E "\[streams\] (tmdb:|the addons:)|\[addon\] streams from" "$L" | head -6 | cut -c1-220
  grep -q "\[streams\] tmdb:220102 is tt30460310: 2 addons that take IMDb ids asked with it" "$L" && echo "$t: a title numbered by TMDB: its IMDb id found (tt30460310) and the IMDb-only addons asked with it" || { echo "error: $t: the IMDb id of tmdb:220102 wasn't found, or the addons weren't asked with it ($(grep -o '\[streams\] tmdb:.*' "$L" | head -2 | tr '\n' ' '))"; fail=1; }
  local nt; nt=$(grep -o "\[addon\] streams from Torrentio: [0-9]*" "$L" | tail -1 | grep -o "[0-9]*$"); [ "${nt:-0}" -ge 5 ] && echo "$t: Spider-Noir s1e1: Torrentio's streams on the page ($nt)" || { echo "error: $t: Torrentio gave no streams for Spider-Noir s1e1 (${nt:-none})"; fail=1; }
  # an addon that takes TMDB ids too (as Aradeb) gave nothing for the TMDB id: asked once more with the IMDb id, its stream there
  grep -q "\[streams\] Both ids: nothing for tmdb:220102:1:1, asked again with tt30460310:1:1" "$L" && grep -q "\[addon\] streams from Both ids: 1 " "$L" && echo "$t: an addon that takes both ids, nothing for the TMDB id: asked again with the IMDb id, its stream on the page" || { echo "error: $t: the addon that takes both ids wasn't asked again with the IMDb id ($(grep -E 'Both ids' "$L" | head -3 | tr '\n' ' ' | cut -c1-240))"; fail=1; }
  [ "$(grep -c "asked again with tt30460310" "$L")" = 1 ] && echo "$t: asked again once only" || { echo "error: $t: the addon that takes both ids was asked again more than once, or not at all"; fail=1; }
  grep -o "\[streams\] the addons: .*" "$L" | tail -1 | has "Torrentio: [0-9]* · Silent addon: failed (-1)" && echo "$t: what each addon did: $(grep -o '\[streams\] the addons: .*' "$L" | tail -1 | cut -c21-160)" || { echo "error: $t: the addons' states aren't as they should be ($(grep -o '\[streams\] the addons: .*' "$L" | tail -1 | cut -c1-200))"; fail=1; }
  # the Sort by list: up to it, open; the addon that failed with its words
  key DPAD_UP; key DPAD_UP; key DPAD_CENTER 2; shot "$t-241-tmdb-sources-addons"; key BACK 1
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash in the sources"; fail=1; }
  if alive; then echo "$t: the app is running after the TMDB-numbered sources"; else echo "error: $t: the app is not running after the TMDB-numbered sources"; fail=1; fi
  adb shell am force-stop "$PKG"
}

# a live channel after a film with Arabic subtitles (OUSWISFLIX: screens/player.c): the film's subtitles on screen;
# then a channel (beIN Sports 2's kind: type tv), the same subtitles offered to it: none looked for, none chosen by
# themselves, no machine Arabic, nothing on screen
livesubswalk() { # tag
  local t="$1" M="http://10.0.2.2:$GMPORT" L FILM="https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4"
  adb shell am force-stop "$PKG"; adb shell "run-as $PKG rm -rf files/data/cache/st" 2>/dev/null; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo SB_SKIP_LOGIN=1 > files/test.env'" 2>/dev/null
  adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_SUBS_LANG=ara;SB_PLAY=$FILM;SB_PLAY_TITLE=Sample;SB_PLAY_VID=tt27369017;SB_PLAY_SUBS=$M/subfile/good-ar.zip|ara'" >/dev/null
  for i in $(seq 1 80); do adb logcat -d | has '\[subs\] first line on screen' && break; sleep 1; done; snap "$OUT/$t-245-film-subs-logcat.txt"; shot "$t-245-film-subs"
  grep -q "\[dev\] test settings from the file\|\[player\] picture running" "$OUT/$t-245-film-subs-logcat.txt" || { echo "error: $t: the film didn't start ($(grep -o 'StartReport' "$OUT/$t-245-film-subs-logcat.txt" | head -1 | sed 's/StartReport/the start report opened in its place/'))"; fail=1; }
  grep -q "\[subs\] first line on screen" "$OUT/$t-245-film-subs-logcat.txt" && echo "$t: the film's Arabic subtitles on screen" || { echo "error: $t: the film's subtitles didn't show (the channel's check needs them first)"; fail=1; }
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_SUBS_LANG=ara;SB_PLAY=$FILM;SB_PLAY_TITLE=beIN-Sports-2;SB_PLAY_TYPE=tv;SB_PLAY_ID=xtl:102;SB_PLAY_VID=xtl:102;SB_PLAY_SUBS=$M/subfile/good-ar.zip|ara'" >/dev/null
  for i in $(seq 1 80); do adb logcat -d | has '\[subs\] a live channel' && break; sleep 1; done; sleep 25
  L="$OUT/$t-246-channel-subs-logcat.txt"; snap "$L"; shot "$t-246-channel-no-subs"; grep -E "\[subs\]|\[subtr\]" "$L" | head -6 | cut -c1-200
  grep -q "\[subs\] a live channel: no subtitles looked for, none chosen by themselves" "$L" && ! grep -qE "\[subs\] (first line on screen|chose external|chose embedded|machine Arabic on)|\[subtr\] first lines" "$L" && echo "$t: a channel after the film: no subtitles on it (none looked for, none chosen, no machine Arabic)" || { echo "error: $t: subtitles on the channel ($(grep -oE '\[subs\] (first line on screen|chose [a-z]+|machine Arabic on).*' "$L" | head -2 | tr '\n' ' ' | cut -c1-200))"; fail=1; }
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT"/$t-24[56]-*logcat.txt | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash in the channel after the film"; fail=1; }
  adb shell am force-stop "$PKG"
}

# the account's addons from the TV, signed in (OUSWISFLIX: core/acctaddons.c, screens/settings.c › Addons): a test
# account on a stand-in for Stremio's server (tools/ouswisflix/stremio-mock.py, never a real account): one added from
# the phone's page, saved to the account with the others exactly as they were; one removed from Settings after "Are you
# sure?" (its remove button, beside its switch), only that one; two removed together (Choose several, then "Are you
# sure?"), only those two; the list not readable: nothing written; "Bring back the list": the list as it was before
# the last change; Add an addon: one window with the phone's code and the link typed. Signed out of it at the end (the
# walks after it as before)
acctwalk() { # tag
  local t="$1" TOK=0123456789abcdef PP=18097 AP=8090 SP=8094 lst="$OUT/../ox-addons-acct.json" st="$OUT/../acct-state.json" L env c1 c2 s0 s1 s2 s3 s4 n0
  rm -f "$st"; python3 "$(dirname "$0")/addon-mock.py" "$AP" "$lst" > "$OUT/../addonmock-acct.log" 2>&1 & local mp=$!
  python3 "$(dirname "$0")/stremio-mock.py" "$SP" "$st" > "$OUT/../stremiomock.log" 2>&1 & local sp=$!; sleep 2
  local S="http://127.0.0.1:$SP" A="SB_SKIP_LOGIN=1;SB_STREMIO_API=http://10.0.2.2:$SP;SB_TEST_SIGNIN=1"   # (SB_SKIP_LOGIN: a test start, no welcome steps over the page)
  s0=$(curl -s -m 10 "$S/state")
  # the phone's page: an addon added, saved to the account
  adb shell am force-stop "$PKG"; adb logcat -c; env="$A;SB_PHONE_TOKEN=$TOK;SB_XT_PHONE=1;SB_OPEN=settings:Addons"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 40); do adb logcat -d | has '\[addons\] sync: 3 on the account' && break; sleep 1; done; sleep 3; shot "$t-260-acct-addons"
  adb forward tcp:$PP tcp:8099 >/dev/null; c1=$(curl -s -m 15 "http://127.0.0.1:$PP/t/$TOK/addon" | grep -c "حساب"); c2=$(curl -s -m 30 -o /dev/null -w '%{http_code}' "http://127.0.0.1:$PP/t/$TOK/addon/set?url=http%3A%2F%2F10.0.2.2%3A$AP%2Fnocat%2Fmanifest.json")
  for i in $(seq 1 30); do adb logcat -d | has '\[addons\] account: added' && break; sleep 1; done; sleep 4; L="$OUT/$t-260-acct-add-logcat.txt"; snap "$L"; s1=$(curl -s -m 10 "$S/state")
  grep -E "\[addons\] (account|sync)" "$L" | head -6 | cut -c1-200
  [ "$c1" -ge 1 ] && [ "$c2" = 204 ] && grep -q "\[addons\] account: added «Test No Catalogs» saved: 4 addons, 3 before, the others as they were" "$L" && printf '%s\n%s' "$s0" "$s1" | python3 -I -c '
import json,sys; a,b=[json.loads(x)["addons"] for x in sys.stdin.read().split("\n",1)]
sys.exit(0 if len(b)==4 and b[:3]==a and b[3]["transportUrl"].endswith("/nocat/manifest.json") else 1)' \
    && echo "$t: an addon from the phone saved to the account: one more, the three before it exactly as they were" || { echo "error: $t: the addon from the phone wasn't saved to the account as it should be ($c1 $c2)"; fail=1; }
  # the list can't be read: nothing written
  n0=$(echo "$s1" | python3 -I -c 'import json,sys; print(json.load(sys.stdin)["sets"])'); curl -s -m 5 -X POST "$S/fail-get?on=1" >/dev/null
  curl -s -m 30 -o /dev/null "http://127.0.0.1:$PP/t/$TOK/addon/set?url=http%3A%2F%2F10.0.2.2%3A$AP%2Fnoname%2Fmanifest.json"; adb forward --remove tcp:$PP >/dev/null 2>&1
  for i in $(seq 1 30); do adb logcat -d | has "\[addons\] account: the list couldn't be read" && break; sleep 1; done; sleep 2; snap "$L"; curl -s -m 5 -X POST "$S/fail-get?on=0" >/dev/null; s2=$(curl -s -m 10 "$S/state")
  grep -q "\[addons\] account: the list couldn't be read ([0-9]*): nothing written" "$L" && [ "$(echo "$s2" | python3 -I -c 'import json,sys; print(json.load(sys.stdin)["sets"])')" = "$n0" ] && [ "$(echo "$s2" | python3 -I -c 'import json,sys; print(json.dumps(json.load(sys.stdin)["addons"]))')" = "$(echo "$s1" | python3 -I -c 'import json,sys; print(json.dumps(json.load(sys.stdin)["addons"]))')" ] \
    && echo "$t: the account's list couldn't be read: nothing written" || { echo "error: $t: with the list unreadable, something was written"; fail=1; }
  # Settings › Addons: Keep B's remove button (beside its switch: Right in Arabic), after "Are you sure?" (Yes: the left
  # one, Right in Arabic). The rows: Sync, Add an addon, Choose several, Bring back the list, then the addons (Keep B 7th)
  adb shell am force-stop "$PKG"; adb logcat -c; env="$A;SB_OPEN=settings:Addons"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 40); do adb logcat -d | has '\[addons\] sync: 4 on the account' && break; sleep 1; done
  for i in $(seq 1 30); do adb logcat -d | has '\[dev\] opened settings:Addons' && break; sleep 1; done; settle; sleep 4   # (the page up and still before the keys: pressed while it opens, the first ones were lost)
  for i in 1 2 3 4 5 6; do key DPAD_DOWN 0.8; done; key DPAD_RIGHT 1; shot "$t-261-acct-remove-button"; key DPAD_CENTER 1.5; shot "$t-261-acct-remove-ask"; key DPAD_RIGHT 1; key DPAD_CENTER 1
  for i in $(seq 1 30); do adb logcat -d | has '\[addons\] account: removed' && break; sleep 1; done; sleep 4; L="$OUT/$t-261-acct-remove-logcat.txt"; snap "$L"; s3=$(curl -s -m 10 "$S/state")
  grep -E "\[ask\]|\[addons\] account" "$L" | head -6 | cut -c1-200
  grep -q "\[whos\] a test start on the stand-in's test account: not asked at the start" "$L" || echo "$t: (note) Who's watching may have opened over Settings"
  grep -q "\[addons\] remove button: «Keep B»" "$L" && grep -q "\[ask\] yes:" "$L" && grep -q "\[addons\] account: removed «Keep B» saved: 3 addons, 4 before, the others as they were" "$L" && printf '%s\n%s' "$s2" "$s3" | python3 -I -c '
import json,sys; a,b=[json.loads(x)["addons"] for x in sys.stdin.read().split("\n",1)]
sys.exit(0 if b==[e for e in a if e["manifest"]["name"]!="Keep B"] and len(b)==3 else 1)' \
    && echo "$t: one addon removed from the account after Are you sure?, only that one" || { echo "error: $t: removing an addon from the account didn't go as it should"; fail=1; }
  # Add an addon: one window (the phone's code and the link typed with the remote), closed with Back; then Choose several:
  # Keep A and Test No Catalogs ticked, "Remove the chosen" and "Are you sure? Two addons will be removed": those two only
  adb shell am force-stop "$PKG"; adb logcat -c; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 40); do adb logcat -d | has '\[addons\] sync: 3 on the account' && break; sleep 1; done
  for i in $(seq 1 30); do adb logcat -d | has '\[dev\] opened settings:Addons' && break; sleep 1; done; settle; sleep 4   # (the page up and still before the keys: pressed while it opens, the first ones were lost)
  key DPAD_DOWN 0.8; key DPAD_CENTER 2; shot "$t-263-acct-add-window"; key BACK 1.2
  key DPAD_DOWN 0.8; key DPAD_CENTER 1.5; key DPAD_CENTER 0.8; key DPAD_DOWN 0.8; key DPAD_CENTER 1; shot "$t-264-acct-choose"   # (choosing: the first that can be chosen focused, Keep A; then Test No Catalogs)
  key DPAD_UP 0.8; key DPAD_UP 0.8; key DPAD_UP 0.8; key DPAD_UP 0.8; key DPAD_CENTER 1.5; shot "$t-265-acct-choose-ask"; key DPAD_RIGHT 1; key DPAD_CENTER 1
  for i in $(seq 1 30); do adb logcat -d | has '\[addons\] account: removed together' && break; sleep 1; done; sleep 4; L="$OUT/$t-264-acct-choose-logcat.txt"; snap "$L"; s4=$(curl -s -m 10 "$S/state")
  grep -E "\[ask\]|\[addons\] (account|choose|add an)" "$L" | head -10 | cut -c1-220
  grep -q "\[addons\] add an addon: one window, the code for the phone and the link typed with the remote" "$L" && echo "$t: Add an addon: one window, the phone's code and the link typed" || { echo "error: $t: Add an addon didn't open its window"; fail=1; }
  grep -q "\[addons\] choose several: «Keep A» ticked (1 chosen)" "$L" && grep -q "\[addons\] choose several: «Test No Catalogs» ticked (2 chosen)" "$L" && grep -q "\[ask\] yes: متأكد؟ تنحذف إضافتين" "$L" \
    && grep -q "\[addons\] account: removed together (2) «Keep A» «Test No Catalogs» saved: 1 addons, 3 before, the others as they were" "$L" && printf '%s\n%s' "$s3" "$s4" | python3 -I -c '
import json,sys; a,b=[json.loads(x)["addons"] for x in sys.stdin.read().split("\n",1)]
sys.exit(0 if b==[e for e in a if e["manifest"]["name"] not in ("Keep A","Test No Catalogs")] and len(b)==1 else 1)' \
    && echo "$t: two addons chosen and removed together after Are you sure?, only those two" || { echo "error: $t: removing several addons together didn't go as it should"; fail=1; }
  # Bring back the list: as it was before the last change (with Keep A and Test No Catalogs). The rows: Sync, Add an
  # addon, Bring back the list (no Choose several: only Stremio's own is left, which can't be removed)
  adb shell am force-stop "$PKG"; adb logcat -c; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 40); do adb logcat -d | has '\[addons\] sync: 1 on the account' && break; sleep 1; done
  for i in $(seq 1 30); do adb logcat -d | has '\[dev\] opened settings:Addons' && break; sleep 1; done; settle; sleep 4   # (the page up and still before the keys: pressed while it opens, the first ones were lost)
  key DPAD_DOWN 0.8; key DPAD_DOWN 0.8; shot "$t-262-acct-restore-row"; key DPAD_CENTER 1.5; key DPAD_RIGHT 1; key DPAD_CENTER 1
  for i in $(seq 1 30); do adb logcat -d | has '\[addons\] account: the list brought back' && break; sleep 1; done; sleep 4; L="$OUT/$t-262-acct-restore-logcat.txt"; snap "$L"
  [ "$(curl -s -m 10 "$S/state" | python3 -I -c 'import json,sys; print(json.dumps(json.load(sys.stdin)["addons"]))')" = "$(echo "$s3" | python3 -I -c 'import json,sys; print(json.dumps(json.load(sys.stdin)["addons"]))')" ] && grep -q "\[addons\] account: the list brought back" "$L" \
    && echo "$t: Bring back the list: the account's addons as they were before the last change" || { echo "error: $t: Bring back the list didn't bring the list back"; fail=1; }
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT"/$t-26[0-4]-*logcat.txt | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash in the account's addons"; fail=1; }
  kill "$mp" "$sp" 2>/dev/null; adb shell am force-stop "$PKG"
  adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_TEST_SIGNOUT=1'" >/dev/null; sleep 10; adb shell am force-stop "$PKG"   # (signed out of the test account: the walks after it as before)
}

# a guest (no account: screens/login.c, core/localaddons.c): «ادخل كضيف» on the sign-in page, the welcome, Home; the
# next start straight to Home; addons added on the TV by their link (from the phone's page and typed on the TV), checked,
# kept on the TV only, their catalogs on Home; a wrong link, a page that isn't an addon, the same one twice: turned down
guestwalk() { # tag
  local t="$1" TOK=0123456789abcdef PP=18096 AP=8090 lst="$OUT/../ox-addons.json" L env c1 c2 c3 c4 c5
  python3 "$(dirname "$0")/addon-mock.py" "$AP" "$lst" > "$OUT/../addonmock3.log" 2>&1 & local mp=$!; sleep 2
  adb shell am force-stop "$PKG"; adb shell pm clear "$PKG" >/dev/null; adb logcat -c
  adb shell am start -W -n "$PKG/$ACT" >/dev/null; sleep 30; shot "$t-180-guest-sign-in"
  key DPAD_DOWN 0.8; key DPAD_DOWN 0.8; key DPAD_DOWN 1; shot "$t-181-guest-button"; key DPAD_CENTER 3
  for i in $(seq 1 30); do adb logcat -d | has '\[welcome\] the welcome steps open' && break; sleep 1; done; shot "$t-182-guest-welcome"; key BACK 4; shot "$t-183-guest-home"
  L="$OUT/$t-180-guest-logcat.txt"; adb logcat -d > "$L" 2>/dev/null; grep -E "\[login\]|\[welcome\]" "$L" | head -5 | cut -c1-160
  grep -q "\[login\] in as a guest (no account)" "$L" && grep -q "\[welcome\] the welcome steps open" "$L" && grep -q "\[welcome\] closed (skip)" "$L" && echo "$t: in as a guest: the welcome, then Home" || { echo "error: $t: «ادخل كضيف» didn't lead to the welcome and Home"; fail=1; }
  adb shell am force-stop "$PKG"; adb logcat -c; env="SB_PHONE_TOKEN=$TOK;SB_XT_PHONE=1;SB_OPEN=settings:Addons"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null; sleep 20; shot "$t-184-guest-addons-page"
  adb forward tcp:$PP tcp:8099 >/dev/null; local B="http://127.0.0.1:$PP/t/$TOK/addon/set?url="
  c1=$(curl -s -m 30 -o /dev/null -w '%{http_code}' "${B}http%3A%2F%2F10.0.2.2%3A$AP%2Fnoname%2Fmanifest.json"); c2=$(curl -s -m 30 -o /dev/null -w '%{http_code}' "${B}http%3A%2F%2F10.0.2.2%3A$AP%2Fnoname%2Fmanifest.json")
  c3=$(curl -s -m 30 -o /dev/null -w '%{http_code}' "${B}not-a-link"); c4=$(curl -s -m 30 -o /dev/null -w '%{http_code}' "${B}http%3A%2F%2F10.0.2.2%3A$AP%2Fnope%2Fmanifest.json")
  c5=$(curl -s -m 15 "http://127.0.0.1:$PP/t/$TOK/addon" | grep -c "رابط الإضافة"); adb forward --remove tcp:$PP >/dev/null 2>&1; sleep 3
  L="$OUT/$t-185-guest-addon-logcat.txt"; snap "$L"; grep -E "\[start\]|\[addons\] (added|already|not an|a link)" "$L" | head -6 | cut -c1-160
  grep -q "\[start\] a guest (no account): Home" "$L" && echo "$t: the next start: a guest, straight to Home" || { echo "error: $t: the next start didn't go to Home as a guest"; fail=1; }
  [ "$c5" -ge 1 ] && echo "$t: the phone's page to add an addon opens, in Arabic" || { echo "error: $t: the phone's addon page didn't open"; fail=1; }
  [ "$c1" = 204 ] && [ "$c2" = 409 ] && [ "$c3" = 400 ] && [ "$c4" = 422 ] && grep -q "\[addons\] added on this TV: «Named From Site» (1 on this TV)" "$L" && echo "$t: an addon added from the phone, kept on the TV; again: already there; a wrong link and a link that isn't an addon turned down ($c1 $c2 $c3 $c4)" || { echo "error: $t: adding an addon from the phone didn't go as it should ($c1 $c2 $c3 $c4)"; fail=1; }
  adb shell am force-stop "$PKG"; adb logcat -c; env="SB_OPEN=addaddon:http://10.0.2.2:$AP/nocat/manifest.json"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null; sleep 25; shot "$t-186-guest-home-addons"
  L="$OUT/$t-186-guest-typed-logcat.txt"; snap "$L"
  grep -q "\[addons\] a link typed on the TV: checked" "$L" && grep -q "\[addons\] added on this TV: «Test No Catalogs» (2 on this TV)" "$L" && echo "$t: an addon typed on the TV, kept beside the first" || { echo "error: $t: the addon typed on the TV wasn't added"; fail=1; }
  grep -o "\[home\] the addons. catalogs on Home: .*" "$L" | tail -1 | has "«Named From Site» 2 of 2" && grep -o "\[home\] the addons. catalogs on Home: .*" "$L" | tail -1 | has "«Test No Catalogs» 1 of 1" && echo "$t: both addons' catalogs on Home" || { echo "error: $t: the guest's addons' catalogs aren't on Home ($(grep -o 'catalogs on Home: .*' "$L" | tail -1 | cut -c1-200))"; fail=1; }
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT"/$t-18[0-6]-guest*logcat.txt | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash as a guest"; fail=1; }
  if alive; then echo "$t: the app is running as a guest"; else echo "error: $t: the app is not running as a guest"; fail=1; fi
  kill "$mp" 2>/dev/null; adb shell am force-stop "$PKG"; adb shell pm clear "$PKG" >/dev/null   # (the next walks: a TV as before, no guest)
}

# Home Studio's Arrange rows with many rows (screens/board.c arr_*): the stand-in addons' 230 catalogs on Home; the last
# row carried to the first place key by key (Up, fast), set down: the order saved once, on the drop, and while it was
# carried nothing saved, Home's rows never made again and no catalog asked; then to the end and back to the top at
# once (Move to the end / Move to the top); Back puts a carried row back as it was, nothing saved
arrwalk() { # tag
  local t="$1" L="$OUT/$1-175-arrange-logcat.txt" AP=8090 lst="$OUT/../ox-addons.json" fw=DPAD_RIGHT bk=DPAD_LEFT env r p n last i k
  [ "$t" = ar ] && { fw=DPAD_LEFT; bk=DPAD_RIGHT; }
  python3 "$(dirname "$0")/addon-mock.py" "$AP" "$lst" > "$OUT/../addonmock.log" 2>&1 & local mp=$!; sleep 2
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo $(base64 -w0 "$lst") | base64 -d > files/data/ox-addons.json'"
  env="SB_SKIP_LOGIN=1;SB_TEST_ADDONS=ox-addons.json;SB_HOMEEDIT=25;SB_HOMEEDIT_ROWS=1"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 60); do adb logcat -d | has '\[home\] arrange rows: [0-9]' && break; sleep 1; done; sleep 3
  adb logcat -d | grep -o '\[home\] arrange rows: [0-9].*' | tail -1
  # down to the last row (the rows ahead asked as the focus comes: on until the last place stays the last)
  for r in 1 2 3 4 5 6 7 8; do for i in $(seq 1 60); do adb shell input keyevent DPAD_DOWN; done; sleep 4
    settle; last=$(adb logcat -d | grep -o '\[home\] arrange rows: on place [0-9]* of [0-9]*' | tail -1); p=$(echo "$last" | sed 's/.*place \([0-9]*\) of.*/\1/'); n=$(echo "$last" | sed 's/.* of //')
    [ -n "$p" ] && [ "$p" = "$n" ] && [ "${n:-0}" -ge 50 ] && [ "$r" -ge 3 ] && break; done
  echo "$t: Arrange rows: $last"; shot "$t-175-arrange-last"
  [ "${n:-0}" -ge 50 ] && [ "$p" = "$n" ] && echo "$t: Arrange rows with $n rows, the focus on the last" || { echo "error: $t: Arrange rows didn't reach the last of at least 50 rows ($last)"; fail=1; }
  # the last one carried to the first place, one place at a time, fast (as a key held down)
  key DPAD_CENTER 1.5; shot "$t-176-arrange-picked"; adb logcat -d | grep -o '\[home\] arrange rows: «.*picked up.*' | tail -1
  for i in $(seq 1 $(( ${n:-60} + 5 ))); do adb shell input keyevent DPAD_UP; done; sleep 3; shot "$t-177-arrange-carried-top"
  key DPAD_CENTER 3
  for i in $(seq 1 30); do adb logcat -d | has '\[home\] arrange rows: «.*set down' && break; sleep 1; done
  adb logcat -d > "$L" 2>/dev/null; grep -E "\[home\] arrange rows: («|the order saved)" "$L" | tail -4 | cut -c1-260
  k=$(grep -o '\[home\] arrange rows: «[^»]*» set down.*' "$L" | tail -1)
  echo "$k" | has -E "set down at place 1 of $n \(picked up at $n\)" && echo "$t: the last row carried to the first place and set down ($(echo "$k" | grep -o '[0-9]* moves'))" || { echo "error: $t: the last row didn't reach the first place ($k)"; fail=1; }
  echo "$k" | has "while carried: 0 saves, Home made again 0 times, 0 catalogs asked" && echo "$t: while carried: nothing saved, Home's rows not made again, no catalog asked (the longest frame: $(echo "$k" | grep -o 'the longest frame [0-9]* ms' | grep -o '[0-9]* ms'))" || { echo "error: $t: work done while the row was carried ($k)"; fail=1; }
  local ck; ck=$(echo "$k" | sed 's/.*«\([^»]*\)».*/\1/')
  [ "$(grep -c '\[home\] arrange rows: the order saved' "$L")" = 1 ] && grep -qF "the order saved (the first: $ck," "$L" && echo "$t: the order saved once, on the drop, the carried row first" || { echo "error: $t: the order not saved once on the drop with the carried row first ($(grep -c '\[home\] arrange rows: the order saved' "$L") saves)"; fail=1; }
  local ms; ms=$(echo "$k" | sed -n 's/.*the longest frame \([0-9]*\) ms.*/\1/p'); [ -n "$ms" ] && [ "$ms" -lt 5000 ] || { echo "error: $t: a frame of ${ms:-?} ms while the row was carried (the screen stood still)"; fail=1; }
  # at once to the end, then back to the top (the hint's Move to the end / Move to the top)
  adb logcat -c; key DPAD_CENTER 1.2; key "$fw" 1.5; shot "$t-178-arrange-to-end"; key DPAD_CENTER 3; snap "$L.2"
  grep -qE "\[home\] arrange rows: «[^»]*» set down at place $n of $n \(picked up at 1\), 1 moves" "$L.2" && echo "$t: Move to the end: the row at the last place at once" || { echo "error: $t: Move to the end didn't put it last ($(grep -o 'set down.*' "$L.2" | tail -1))"; fail=1; }
  adb logcat -c; key DPAD_CENTER 1.2; key "$bk" 1.5; key DPAD_CENTER 3; snap "$L.3"
  grep -qE "\[home\] arrange rows: «[^»]*» set down at place 1 of $n \(picked up at $n\), 1 moves" "$L.3" && echo "$t: Move to the top: back at the first place at once" || { echo "error: $t: Move to the top didn't put it first ($(grep -o 'set down.*' "$L.3" | tail -1))"; fail=1; }
  # Back while carried: put back where it was, nothing saved
  adb logcat -c; key DPAD_CENTER 1.2; key DPAD_DOWN 0.6; key DPAD_DOWN 0.6; key DPAD_DOWN 1.2; key BACK 2; snap "$L.4"
  grep -q "\[home\] arrange rows: «[^»]*» put back at place 1 (nothing saved)" "$L.4" && ! grep -q '\[home\] arrange rows: the order saved' "$L.4" && echo "$t: Back while carried: the row back at its place, nothing saved" || { echo "error: $t: Back while carried didn't put it back unsaved"; fail=1; }
  cat "$L.2" "$L.3" "$L.4" >> "$L"; rm -f "$L.2" "$L.3" "$L.4"
  # the addons named in Arabic: every catalog of theirs on Home and in this list, their Arabic names as they are; asked
  # while a slow addon before them still waits; the empty one said so
  local M2="$OUT/../addonmock.log" ac; ac=$(grep -o '\[home\] the addons. catalogs on Home: .*' "$L" | head -1); echo "$t: ${ac:0:400}"
  [ "$(echo "$ac" | grep -o '«بقالة جيهيو التجريبية» 5 of 5' | wc -l)" = 2 ] && echo "$t: the Arabic-named addon (installed twice): its 5 catalogs on Home, each copy" || { echo "error: $t: the Arabic-named addon's catalogs not all on Home"; fail=1; }
  for c in "/baqala/one/catalog/series/yadisk-default.json" "/baqala/two/catalog/series/yadisk-default.json" "/baqala/one/catalog/movie/%D8%A3%D9%81%D9%84%D8%A7%D9%85-%D8%B9%D8%B1%D8%A8%D9%8A%D8%A9.json" "/baqala/one/catalog/movie/genre-req/genre=%D8%AF%D8%B1%D8%A7%D9%85%D8%A7.json" "/baqala/one/catalog/series/long-ar.json"; do
    grep -qF "GET $c" "$M2" && echo "$t: asked: $c" || { echo "error: $t: the Arabic addon's catalog never asked: $c"; fail=1; }; done
  grep -q "asked while the slow ones still wait" "$M2" && echo "$t: the Arabic addon's rows asked while a slow addon before them still waited" || { echo "error: $t: a slow addon held back the rows after it"; fail=1; }
  grep -q "\[home\] «قائمة فاضية[^»]*»: the addon answered with an empty list" "$L" && echo "$t: the empty catalog: said so (in the log and in Arrange rows)" || { echo "error: $t: the empty catalog wasn't said"; fail=1; }
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT|ANR in" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash or the app not answering in Arrange rows"; fail=1; }
  if alive; then echo "$t: the app is running after Arrange rows"; else echo "error: $t: the app is not running after Arrange rows"; fail=1; fi
  kill "$mp" 2>/dev/null; adb shell am force-stop "$PKG"
}

# the AI after Gemini (core/aichain.c), with the test's stand-ins only (gemini-mock.py answers as each of them; never the
# owner's keys): Gemini made to fail, then Groq too, then OpenRouter: each time the next one answers the same subtitles;
# DeepSeek's key added from the phone's page (never built in: a wrong one refused, the test's one checked and kept), then
# asked last; every one failing: the subtitles stay as they are and the app runs on. No key in any log.
aiwalk() { # tag
  local t="$1" fw=DPAD_RIGHT TOK=0123456789abcdef PP=18098 M="http://127.0.0.1:$GMPORT" c i L; [ "$t" = ar ] && fw=DPAD_LEFT
  local srt="https://raw.githubusercontent.com/vipkash13-prog/-OUSWISFLIX/${GITHUB_SHA:-main}/tools/ouswisflix/fixtures/sample-en.srt"
  aiplay() { # name wait-for: the film with English subtitles only, their machine Arabic asked again (none kept on the TV)
    adb shell am force-stop "$PKG"; adb shell "run-as $PKG rm -rf files/data/cache/st" 2>/dev/null; adb logcat -c
    adb shell "run-as $PKG sh -c 'echo SB_SKIP_LOGIN=1 > files/test.env'" 2>/dev/null
    adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_PLAY=https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4;SB_PLAY_TITLE=Sample;SB_PLAY_VID=tt27369017;SB_PLAY_SUBS=$srt'" >/dev/null
    sleep 30
    if ! adb logcat -d | has '\[subs\] machine Arabic on'; then   # (as mwalk: «Arabic (machine translation)» chosen in the subtitles' card)
      key DPAD_DOWN 1.5; wake; key "$fw" 0.8; key "$fw" 0.8; key "$fw" 1.2; wake; key DPAD_CENTER 2.5
      if adb logcat -d | has '\[subs\] chose external'; then key DPAD_DOWN 1.2; else key DPAD_UP 1.2; fi; key DPAD_CENTER 2.5; key BACK 2; fi
    for i in $(seq 1 40); do adb logcat -d | has -E "$2" && break; sleep 1; done
    L="$OUT/$t-ai-$1-logcat.txt"; adb logcat -d > "$L" 2>/dev/null; grep -E "\[ai\]|\[subtr\] (first|stopped|[0-9]+ of)" "$L" | head -10 | cut -c1-200; }
  curl -s -m 5 "$M/mock/fail?who=gemini" >/dev/null; aiplay groq '\[ai\] subtr: (answered|none)'; shot "$t-190-ai-groq"
  grep -q "\[ai\] subtr: answered by groq" "$L" && grep -q "\[subtr\] first lines in Arabic" "$L" && echo "$t: Gemini made to fail: Groq answered the same subtitles, in Arabic on the film" || { echo "error: $t: with Gemini failing, Groq didn't answer the subtitles"; fail=1; }
  curl -s -m 5 "$M/mock/fail?who=gemini,groq" >/dev/null; aiplay openrouter '\[ai\] subtr: (answered by openrouter|none)'; shot "$t-191-ai-openrouter"
  grep -q "\[ai\] subtr: answered by openrouter" "$L" && grep -q "\[subtr\] first lines in Arabic" "$L" && echo "$t: Gemini and Groq made to fail: OpenRouter answered (its free model: $(grep -o 'answered by openrouter ([^)]*)' "$L" | head -1 | sed 's/.*(//; s/)//'))" || { echo "error: $t: with Gemini and Groq failing, OpenRouter didn't answer"; fail=1; }
  grep -q "\[ai\] subtr: answered by openrouter ([^)]*:free)\|\[ai\] subtr: answered by openrouter (openrouter/free)" "$L" || { echo "error: $t: OpenRouter was asked with a model that isn't free"; fail=1; }
  # DeepSeek: never built in; its key from the phone's page, checked before it is kept
  adb shell am force-stop "$PKG"; adb logcat -c; local env="SB_SKIP_LOGIN=1;SB_PHONE_TOKEN=$TOK;SB_XT_PHONE=1;SB_OPEN=settings:Keys"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null; sleep 25
  adb forward tcp:$PP tcp:8099 >/dev/null; local base="http://127.0.0.1:$PP/t/$TOK"
  adb logcat -d | grep -o "\[ai\] after Gemini: .*" | tail -1 | has "DeepSeek key: none" && echo "$t: no DeepSeek key in the build: $(adb logcat -d | grep -o '\[ai\] after Gemini: .*' | tail -1)" || { echo "error: $t: a DeepSeek key before one was added ($(adb logcat -d | grep -o '\[ai\] after Gemini: .*' | tail -1))"; fail=1; }
  curl -s -m 15 "$base/deepseek" | has "platform.deepseek.com" && curl -s -m 15 "$base/groq" | has "console.groq.com" && curl -s -m 15 "$base/openrouter" | has "openrouter.ai/keys" && echo "$t: the keys' pages (Groq, OpenRouter, DeepSeek) open on the phone" || { echo "error: $t: a key's page didn't open on the phone"; fail=1; }
  c=$(curl -s -m 25 -o /dev/null -w '%{http_code}' "$base/deepseek/set?key=sk-not-the-test-key-0123456789abcdef"); [ "$c" = 400 ] && echo "$t: a DeepSeek key the service refuses isn't kept" || { echo "error: $t: a refused DeepSeek key wasn't turned down (HTTP $c)"; fail=1; }
  c=$(curl -s -m 25 -o /dev/null -w '%{http_code}' "$base/deepseek/set?key=ouswisflix-emulator-deepseek-typed-on-the-phone"); [ "$c" = 204 ] && echo "$t: the DeepSeek key from the phone checked and kept" || { echo "error: $t: the DeepSeek key from the phone wasn't kept (HTTP $c)"; fail=1; }
  sleep 3; shot "$t-192-ai-keys"; snap "$OUT/$t-ai-keys-logcat.txt"; grep -o "\[ai\] a deepseek key from the phone: .*" "$OUT/$t-ai-keys-logcat.txt" | head -3
  adb forward --remove tcp:$PP >/dev/null 2>&1
  curl -s -m 5 "$M/mock/fail?who=gemini,groq,openrouter" >/dev/null; aiplay deepseek '\[ai\] subtr: (answered by deepseek|none)'; shot "$t-193-ai-deepseek"
  grep -q "\[ai\] subtr: answered by deepseek" "$L" && grep -q "\[subtr\] first lines in Arabic" "$L" && echo "$t: the free ones made to fail: DeepSeek (the phone's key) answered" || { echo "error: $t: with the free ones failing, DeepSeek didn't answer"; fail=1; }
  curl -s -m 5 "$M/mock/fail?who=gemini,groq,openrouter,deepseek" >/dev/null; aiplay none '\[ai\] [a-z]+: none of the others answered'; sleep 8; snap "$L"; shot "$t-194-ai-none"
  # (the first to ask finds every one failing, the subtitles or a description: after it the others rest, and Gemini's own failure goes back at once)
  grep -qE "\[ai\] [a-z]+: none of the others answered" "$L" && ! grep -q "\[subtr\] first lines in Arabic" "$L" && echo "$t: every one made to fail: the subtitles stay as they are" || { echo "error: $t: with every one failing, the chain didn't end as it should"; fail=1; }
  curl -s -m 5 "$M/mock/fail?who=" >/dev/null
  # a description translated once by the AI is kept on the TV (core/mtrans.c, cache/mt: never cut down by the cache's cap,
  # gone only with the app's data): asked again with every service failing, it still comes in Arabic, from the TV
  local PR="A quiet lighthouse keeper finds an old letter that changes everything for the whole village"
  mtk() { # round
    adb shell am force-stop "$PKG"; adb logcat -c; local e="SB_SKIP_LOGIN=1;SB_MT_PROBE=$PR"
    adb shell "run-as $PKG sh -c 'echo \"$e\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$e'" >/dev/null
    for i in $(seq 1 60); do adb logcat -d | has '\[mtrans\] probe in Arabic' && break; sleep 1; done
    sleep 15   # (the app's start finished before it is stopped: stopped in its first seconds, the next open shows the last start's log instead)
    L="$OUT/$t-mt-$1-logcat.txt"; adb logcat -d > "$L" 2>/dev/null; grep -E "\[mtrans\] (probe|translations kept)" "$L" | head -3 | cut -c1-160; }
  mtk asked
  grep -q "\[mtrans\] probe in Arabic (from a service)" "$L" && echo "$t: a description translated by the AI the first time" || { echo "error: $t: the description wasn't translated the first time"; fail=1; }
  curl -s -m 5 "$M/mock/fail?who=gemini,groq,openrouter,deepseek" >/dev/null; mtk kept
  grep -q "\[mtrans\] probe in Arabic (kept on the device)" "$L" && echo "$t: every service failing: the same description still in Arabic, from the TV ($(grep -o 'translations kept on the device: [0-9]*' "$L" | head -1))" || { echo "error: $t: with every service failing, the description translated before came back in English"; fail=1; }
  curl -s -m 5 "$M/mock/fail?who=" >/dev/null
  # the app's own server not answering at all (its copy stopped; DeepSeek, the phone's own key, made to fail too): the TV
  # says so in Arabic, the subtitles stay as they are, a description translated before still comes in Arabic from the
  # TV, and the app runs on; the server back after
  curl -s -m 5 "$M/mock/fail?who=deepseek" >/dev/null; px_stop; aiplay down '\[proxy\] the server isn.t answering'; sleep 2; shot "$t-195-server-down"
  grep -q "\[proxy\] no answer from the server (0)" "$L" && grep -q "\[proxy\] the server isn't answering (0): the Arabic message shown" "$L" && echo "$t: the server not answering: the Arabic message shown" || { echo "error: $t: with the server not answering, no message was shown"; fail=1; }
  ! grep -q "\[subtr\] first lines in Arabic" "$L" && echo "$t: the server not answering: the subtitles stay as they are" || { echo "error: $t: the server not answering, yet machine Arabic came"; fail=1; }
  if alive; then echo "$t: the app is running with the server not answering"; else echo "error: $t: the app stopped with the server not answering"; fail=1; fi
  mtk down
  grep -q "\[mtrans\] probe in Arabic (kept on the device)" "$L" && echo "$t: the server not answering: the description still in Arabic, from the TV" || { echo "error: $t: with the server not answering, the description translated before came back in English"; fail=1; }
  px_start; curl -s -m 5 "$M/mock/fail?who=" >/dev/null
  # the user's own Gemini key refused (an old one, no longer taken): the app's server at once, the same subtitles in
  # Arabic, and the Keys page says the key doesn't work (core/aichain.c, core/mtrans.c)
  adb shell am force-stop "$PKG"; adb logcat -c; env="SB_SKIP_LOGIN=1;SB_PHONE_TOKEN=$TOK;SB_XT_PHONE=1;SB_OPEN=settings:Keys"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null; sleep 20
  adb forward tcp:$PP tcp:8099 >/dev/null; c=$(curl -s -m 25 -o /dev/null -w '%{http_code}' "http://127.0.0.1:$PP/t/$TOK/gemini/set?key=ouswisflix-emulator-old-key-refused-not-real"); adb forward --remove tcp:$PP >/dev/null 2>&1
  [ "$c" = 204 ] && echo "$t: an own Gemini key put from the phone (the test's old one)" || { echo "error: $t: the own Gemini key wasn't kept (HTTP $c)"; fail=1; }
  aiplay ownkey '\[subtr\] (first lines in Arabic|stopped)'; shot "$t-196-own-key-refused"
  grep -qE "\[ai\] (subtr|mtrans): the own Gemini key refused \(400\): asked again on the app's server" "$L" &&   # (the subtitles' or the description's request: whichever Google refused first; then the app's server for both)
    grep -q "\[mtrans\] Google refused the own Gemini key: the app's server from now on" "$L" && grep -q "\[subtr\] first lines in Arabic" "$L" \
    && echo "$t: the own key refused: the app's server at once, the subtitles in Arabic" || { echo "error: $t: with the own key refused, the app didn't go to its server"; fail=1; }
  adb shell am force-stop "$PKG"; adb logcat -c; env="SB_SKIP_LOGIN=1;SB_OPEN=settings:Keys"; adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null; sleep 15
  L="$OUT/$t-ai-ownkey-again-logcat.txt"; snap "$L"; shot "$t-197-keys-own-key-warning"
  grep -q "\[mtrans\] the own Gemini key was refused before: the app's server instead" "$L" && echo "$t: after a restart the refused key stays aside (the server used), the Keys page says so" || { echo "error: $t: after a restart the refused key was used again"; fail=1; }
  adb shell "run-as $PKG rm -f files/data/gemini.key files/data/gemini.bad" 2>/dev/null   # (the test's key gone again)
  grep -hE "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT"/$t-ai-*logcat.txt "$OUT"/$t-mt-down-logcat.txt | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with the AI after Gemini"; fail=1; }
  if alive; then echo "$t: the app is running after the AI after Gemini"; else echo "error: $t: the app is not running after the AI after Gemini"; fail=1; fi
  if grep -lE "stand-in-not-real|stand-in-key-not-real|typed-on-the-phone|sk-not-the-test-key" "$OUT"/*logcat*.txt 2>/dev/null; then echo "error: $t: a key in the logs (above)"; fail=1; else echo "$t: no key in any of the logs"; fi
  adb shell am force-stop "$PKG"
}

# the Arabic store (core/tmdb.c, .github/workflows/ar-data.yml): a TV with no TMDB key and no Fanart.tv key at all
# (SB_TEST_NO_TMDB_KEY, this build only), the store served here (tools/ouswisflix/fixtures/ar-data): a series' Arabic name,
# story, genres and episodes from the store (by IMDb id and by TMDB's id), kept on the device; a work the store hasn't:
# its own words, nothing breaks; the store gone: what was kept still in Arabic. TMDB asked nothing.
ARPORT=8093; python3 -m http.server "$ARPORT" --bind 0.0.0.0 --directory "$(dirname "$0")/fixtures/ar-data" > "$OUT/../ardata.log" 2>&1 &
ardwalk() { # tag
  local t="$1" A="http://10.0.2.2:$ARPORT" L env c
  ard_open() { # what store, page, wait
    adb shell am force-stop "$PKG"; adb logcat -c; env="SB_SKIP_LOGIN=1;SB_TEST_NO_TMDB_KEY=1;SB_TMDB=http://10.0.2.2:$GMPORT/tmdb-not-to-be-called;SB_ARDATA=$1;SB_OPEN=$2"
    adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null; sleep "$3"; }
  adb shell "run-as $PKG rm -rf files/data/cache/loc" 2>/dev/null   # (nothing kept from before)
  ard_open "$A" detail:series:tt0903747 30; shot "$t-195-store-series"; L="$OUT/$t-store-series-logcat.txt"; snap "$L"
  grep -q "\[tmdb\] this run without any TMDB key" "$L" && echo "$t: this run has no TMDB key and no Fanart.tv key" || { echo "error: $t: the run still had a TMDB key"; fail=1; }
  grep -q "\[tmdb\] tt0903747: from the Arabic store (its story, 2 episodes)" "$L" && echo "$t: the series' Arabic name, story and episodes from the store: $(grep -o '\[tmdb\] tt0903747: from the Arabic store.*' "$L" | tail -1)" || { echo "error: $t: the series' Arabic didn't come from the store ($(grep -o '\[tmdb\] tt0903747: .*' "$L" | tail -2 | tr '\n' ';'))"; fail=1; }
  grep -q "GET /ar/47/tt0903747.json" "$OUT/../ardata.log" && grep -q "GET /ar/47/tt0903747.eps.json" "$OUT/../ardata.log" && echo "$t: the TV asked the store for that one work alone (its file and its episodes)" || { echo "error: $t: the store wasn't asked for the work's files"; fail=1; }
  c=$(adb shell "run-as $PKG cat files/data/cache/loc/ar_tt0903747.json" 2>/dev/null); echo "$c" | has "وصف عربي من المخزن" && echo "$c" | has "الحلقة الثانية من المخزن" && echo "$t: kept on the device (the story and the episodes)" || { echo "error: $t: the store's Arabic wasn't kept on the device"; fail=1; }
  ard_open "$A" detail:movie:tmdb:603 25; shot "$t-196-store-film-by-tmdb"; L="$OUT/$t-store-film-logcat.txt"; snap "$L"
  grep -q "\[tmdb\] tmdb:603: from the Arabic store (its story" "$L" && grep -q "GET /ar/03/movie-603.json" "$OUT/../ardata.log" && grep -q "GET /ar/93/tt0133093.json" "$OUT/../ardata.log" && echo "$t: a film by TMDB's id: the store led to its IMDb id's file" || echo "$t: (the film by TMDB's id wasn't opened here: $(grep -o '\[tmdb\] tmdb:603: .*' "$L" | tail -1))"
  ard_open "$A" detail:movie:tt0120338 25; shot "$t-197-store-not-in-it"; L="$OUT/$t-store-missing-logcat.txt"; snap "$L"
  grep -q "\[tmdb\] tt0120338: not in the Arabic store" "$L" && echo "$t: a work the store hasn't: its own words" || { echo "error: $t: a work the store hasn't wasn't seen as missing ($(grep -o '\[tmdb\] tt0120338: .*' "$L" | tail -1))"; fail=1; }
  ! adb shell "run-as $PKG ls files/data/cache/loc/ar_tt0120338.json" >/dev/null 2>&1 && echo "$t: nothing kept for it (the store asked again next time)" || { echo "error: $t: a work missing from the store was kept as missing"; fail=1; }
  if alive; then echo "$t: the app is running after a work the store hasn't"; else echo "error: $t: the app stopped on a work the store hasn't"; fail=1; fi
  ard_open "http://10.0.2.2:9" detail:series:tt0903747 25; shot "$t-198-store-gone-kept"; L="$OUT/$t-store-gone-logcat.txt"; snap "$L"
  ! grep -q "\[tmdb\] tt0903747: " "$L" && echo "$t: the store gone: the series still in Arabic from the device, asked nowhere" || { echo "error: $t: with the store gone, the series wasn't taken from the device ($(grep -o '\[tmdb\] tt0903747: .*' "$L" | tail -1))"; fail=1; }
  grep -hE "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT"/$t-store-*logcat.txt | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with the Arabic store"; fail=1; }
  grep -q "TMDB was called" "$OUT/../geminimock.log" && { echo "error: $t: TMDB was asked in a run with no key"; fail=1; } || echo "$t: TMDB asked nothing"
  adb shell am force-stop "$PKG"; adb shell "run-as $PKG rm -f files/test.env" 2>/dev/null
}

# debrid addons' streams (screens/streams.c, core/stremio.c), with stand-ins only (stream-mock.py: no account, no key):
# thirty plain addons giving 1,200 streams at once, then three debrid ones a few seconds later, in the shape of
# StremThru Torz, Store | RD and Torrentio RD: every addon giving streams asked; the debrid ones' streams on the sheet
# with the others (past the 24th addon, past the 1,000 kept); played, they ask no code (the torrent lock is on).
dbwalk() { # tag
  local t="$1" SP=8095 lst="$OUT/../ox-streams.json" L="$OUT/$1-180-debrid-logcat.txt" env n a
  python3 "$(dirname "$0")/stream-mock.py" "$SP" "$lst" > "$OUT/../streammock.log" 2>&1 & local mp=$!; sleep 2; head -1 "$OUT/../streammock.log"
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo $(base64 -w0 "$lst") | base64 -d > files/data/ox-streams.json'"
  env="SB_SKIP_LOGIN=1;SB_TPIN_TEST=1;SB_TEST_ADDONS=ox-streams.json;SB_OPEN=streams:movie:tt1375666"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 40); do adb logcat -d | has '\[streams\] Torrentio RD: ' && adb logcat -d | has '\[streams\] Store | RD: ' && adb logcat -d | has '\[streams\] StremThru Torz: ' && break; sleep 1; done
  sleep 3; shot "$t-180-debrid-sources"; adb logcat -d > "$L" 2>/dev/null; grep -E "\[addon\] streams from (StremThru|Store|Torrentio)|\[streams\] (StremThru|Store|Torrentio)|left out" "$L" | head -10 | cut -c1-200
  n=$(grep -c "\[addon\] streams from Plain [0-9]*: 40" "$L"); [ "$n" = 30 ] && echo "$t: all thirty plain addons asked, 40 streams each" || { echo "error: $t: not every addon giving streams was asked ($n of 30)"; fail=1; }
  for a in "StremThru Torz" "Store | RD" "Torrentio RD"; do
    grep -qF "[addon] streams from $a: 5" "$L" && grep -qF "[streams] $a: 5 of its 5 streams on the sheet" "$L" && echo "$t: $a: asked, its 5 streams on the sheet with the others" || { echo "error: $t: $a's streams didn't reach the sheet ($(grep -F "$a" "$L" | grep -E '\[addon\]|\[streams\]' | tail -2 | cut -c40-200 | tr '\n' ';'))"; fail=1; }; done
  grep -q "streams left out (more than" "$L" && { echo "error: $t: an addon's streams were left out"; fail=1; }
  grep -q "realdebrid=not-a-real-key|qualityfilter" "$OUT/../streammock.log" && echo "$t: Torrentio's setup with \"|\" in its address reached it as it is" || echo "$t: (Torrentio's request: $(grep 'Torrentio RD asked' "$OUT/../streammock.log" | head -1 | cut -c1-120))"
  for a in "Torrentio RD" "StremThru Torz"; do # played: a debrid link, no code (the lock on: SB_TPIN_TEST)
    adb shell am force-stop "$PKG"; adb logcat -c; adb shell "run-as $PKG rm -f no_backup/tpin.ok" 2>/dev/null
    env="SB_SKIP_LOGIN=1;SB_TPIN_TEST=1;SB_TEST_ADDONS=ox-streams.json;SB_PLAY_FROM=$a;SB_PLAY_TYPE=movie;SB_PLAY_ID=tt1375666;SB_PLAY_VID=tt1375666"
    adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null; sleep 30
    L="$OUT/$t-181-debrid-play-logcat.txt"; snap "$L"
    grep -q "\[tpin\] not a torrent: it plays without the code" "$L" && ! grep -q "\[tpin\] a torrent chosen" "$L" && grep -q "\[player\] picture running" "$L" && echo "$t: $a's stream plays, no code asked" || { echo "error: $t: $a's stream didn't play without the code ($(grep -E '\[tpin\]|\[dev\] no stream|picture running' "$L" | head -3 | cut -c40-160 | tr '\n' ';'))"; fail=1; }; done
  shot "$t-181-debrid-playing"
  grep -hE "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT"/$t-18[01]-debrid*logcat.txt | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with the debrid addons"; fail=1; }
  if alive; then echo "$t: the app is running after the debrid addons"; else echo "error: $t: the app is not running after the debrid addons"; fail=1; fi
  kill "$mp" 2>/dev/null; adb shell am force-stop "$PKG"; adb shell "run-as $PKG rm -f files/test.env files/data/ox-streams.json no_backup/tpin.ok" 2>/dev/null
}

# the long tests (emu-heavy.sh): HEAVY names the ones to run (tools/ouswisflix/ci-plan.sh: those whose code changed, all
# of them every night on main); unset, as on a computer, every one
. "$(dirname "$0")/emu-heavy.sh"
HEAVY="${HEAVY-all}"
# OUSWISFLIX: an Arabic subtitle that doesn't work (no file; a file with nothing to show in it): the next Arabic one by
# itself, the film playing on; every Arabic one failing: machine Arabic from another language; the machine Arabic row
# offered with Arabic there too, and plainly said when there is nothing to translate from (core and the files: the
# test's stand-ins, gemini-mock.py; machine Arabic through the server's copy)
subfallwalk() { # tag
  local t="$1" M="http://10.0.2.2:$GMPORT" L FILM="https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4"
  local en="https://raw.githubusercontent.com/vipkash13-prog/-OUSWISFLIX/${GITHUB_SHA:-main}/tools/ouswisflix/fixtures/sample-en.srt"
  sfplay() { # name subs extra-env wait-for
    adb shell am force-stop "$PKG"; adb shell "run-as $PKG rm -rf files/data/cache/st" 2>/dev/null; adb logcat -c
    adb shell "run-as $PKG sh -c 'echo SB_SKIP_LOGIN=1 > files/test.env'" 2>/dev/null
    adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_SUBS_LANG=ara;SB_PLAY=$FILM;SB_PLAY_TITLE=Sample;SB_PLAY_VID=tt27369017;SB_PLAY_SUBS=$2$3'" >/dev/null
    for i in $(seq 1 80); do adb logcat -d | has -E "$4" && break; sleep 1; done; sleep 4
    L="$OUT/$t-subfall-$1-logcat.txt"; adb logcat -d > "$L" 2>/dev/null; grep -E "\[subs\] (chose|external|the Arabic|every Arabic|machine Arabic|first line|\(test\))|\[subtr\] first" "$L" | head -12 | cut -c1-200; }
  sfplay next "$M/nosub/a.srt|ara,$M/subfile/good-ar.zip|ara,$en" "" '\[subs\] first line on screen'; shot "$t-206-subs-next"
  grep -q "\[subs\] the Arabic subtitle didn't load (1 tried): the next Arabic one by itself" "$L" && grep -q "\[subs\] chose external $M/subfile/good-ar.zip" "$L" && grep -q "\[subs\] first line on screen" "$L" && echo "$t: an Arabic subtitle with no file: the next Arabic one came on by itself, its lines on the film" || { echo "error: $t: the Arabic subtitle that didn't load wasn't followed by the next one"; fail=1; }
  sfplay empty "$M/emptysub/a.srt|ara,$M/subfile/good2-ar.zip|ara" "" '\[subs\] first line on screen'
  grep -q "\[subs\] external: failed (HTTP 200, nothing readable in it)" "$L" && grep -q "\[subs\] chose external $M/subfile/good2-ar.zip" "$L" && grep -q "\[subs\] first line on screen" "$L" && echo "$t: an Arabic file with nothing to show in it: the next Arabic one came on by itself" || { echo "error: $t: the Arabic file with nothing to show wasn't followed by the next one"; fail=1; }
  sfplay machine "$M/nosub/a.srt|ara,$M/nosub/b.srt|ara,$en" "" '\[subtr\] first lines in Arabic|\[subs\] every Arabic subtitle tried, nothing'; shot "$t-207-subs-machine"
  grep -q "\[subs\] every Arabic subtitle tried: machine Arabic" "$L" && grep -q "\[subs\] machine Arabic on (by itself)" "$L" && grep -q "\[subtr\] first lines in Arabic" "$L" && echo "$t: every Arabic subtitle failing: machine Arabic came on by itself, from the English" || { echo "error: $t: with every Arabic subtitle failing, machine Arabic didn't come on"; fail=1; }
  sfplay nothing "$M/subfile/good-ar.zip|ara" ";SB_SUBS_PICK_MT=1" '\[subs\] \(test\) the machine Arabic row'; shot "$t-208-mt-nothing"
  grep -q "\[subs\] (test) the machine Arabic row offered: yes" "$L" && echo "$t: the machine Arabic row offered with an Arabic subtitle there" || { echo "error: $t: the machine Arabic row wasn't offered with an Arabic subtitle there"; fail=1; }
  grep -q "\[subs\] machine Arabic: no subtitle in another language to translate from" "$L" && echo "$t: nothing to translate from: said plainly" || { echo "error: $t: choosing machine Arabic with nothing to translate from said nothing"; fail=1; }
  grep -q "\[toast\] ما فيه ترجمة بلغة ثانية نترجم منها" "$L" && echo "$t: nothing to translate from: the notice on the screen" || { echo "error: $t: nothing to translate from: no notice on the screen"; fail=1; }
  grep -hE "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT"/$t-subfall-*-logcat.txt | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with the subtitles' fallback"; fail=1; }
  if alive; then echo "$t: the app is running after the subtitles' fallback"; else echo "error: $t: the app is not running after the subtitles' fallback"; fail=1; fi
  adb shell am force-stop "$PKG"
}

# OUSWISFLIX: "Subtitles off" always in the subtitles' list (a long one, one still coming), and chosen by hand it stays off:
# nothing turns them back on by itself (the next Arabic one, machine Arabic, a list arriving late), and the next episode
# of the show starts with them off (SB_SUBS_TRAY_OFF: the list opened as its button does, Off chosen as OK does)
offwalk() { # tag
  local t="$1" M="http://10.0.2.2:$GMPORT" L FILM="https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4"
  local en="https://raw.githubusercontent.com/vipkash13-prog/-OUSWISFLIX/${GITHUB_SHA:-main}/tools/ouswisflix/fixtures/sample-en.srt"
  ofplay() { # name extra-env off-at wait
    adb shell am force-stop "$PKG"; adb logcat -c; adb shell "run-as $PKG sh -c 'echo SB_SKIP_LOGIN=1 > files/test.env'" 2>/dev/null
    adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_SUBS_LANG=ara;SB_PLAY=$FILM;SB_PLAY_TITLE=Sample;SB_SUBS_TRAY_OFF=$3$2'" >/dev/null
    [ "$3" != 999 ] && for i in $(seq 1 60); do adb logcat -d | has '\[subs\] (test) the subtitles. list opened' && break; sleep 1; done; sleep "$4"
    L="$OUT/$t-off-$1-logcat.txt"; adb logcat -d > "$L" 2>/dev/null; grep -E "\[subs\] (\(test\)|off by hand|chose|machine Arabic on|this show)|\[player\] the subtitles list" "$L" | head -8 | cut -c1-200; }
  stays_off() { # what
    grep -q "\[subs\] (test) the subtitles' list opened .*: Subtitles off there: chosen" "$L" && echo "$t: $1: Subtitles off in the list, chosen" || { echo "error: $t: $1: Subtitles off not in the list ($(grep -o '(test) the subtitles. list opened.*' "$L" | head -1))"; fail=1; }
    grep -q "\[subs\] off by hand: stays off" "$L" && ! sed -n '/off by hand: stays off/,$p' "$L" | has -E "\[subs\] (chose external|chose embedded|machine Arabic on)" && echo "$t: $1: it stayed off" || { echo "error: $t: $1: the subtitles came back on after Off ($(sed -n '/off by hand/,$p' "$L" | grep -E '\[subs\] (chose|machine)' | head -1 | cut -c1-140))"; fail=1; }; }
  ofplay long ";SB_PLAY_TYPE=series;SB_PLAY_ID=tt0903747;SB_PLAY_VID=tt0903747:1:2;SB_PLAY_SUBS=$M/subfile/a1.zip|ara,$M/subfile/a2.zip|ara,$M/subfile/a3.zip|ara,$en,$en|fre,$en|spa,$en|ger" 25 40
  shot "$t-212-subs-off"; stays_off "a long list, an Arabic one on"
  grep "\[player\] the subtitles list: " "$L" | tail -1 | has "Subtitles off row (the last)" && echo "$t: a long list: Subtitles off its last row" || { echo "error: $t: a long list: Subtitles off not its last row ($(grep -o 'the subtitles list: .*' "$L" | tail -1))"; fail=1; }
  grep -q "\[subs\] kept for this show" "$L" && echo "$t: Off kept for this show" || { echo "error: $t: Off not kept for this show"; fail=1; }
  ofplay next ";SB_PLAY_TYPE=series;SB_PLAY_ID=tt0903747;SB_PLAY_VID=tt0903747:1:3;SB_PLAY_SUBS=$M/subfile/a1.zip|ara,$en" 999 0
  sleep 30; snap "$L"
  grep -q "\[subs\] this show: subtitles off, as chosen" "$L" && ! grep -qE "\[subs\] (chose external|chose embedded|machine Arabic on)" "$L" && echo "$t: the next episode starts with the subtitles off" || { echo "error: $t: the next episode didn't keep the subtitles off"; fail=1; }
  ofplay failing ";SB_PLAY_VID=tt27369017;SB_PLAY_SUBS=$M/nosub/a.srt|ara,$M/nosub/b.srt|ara,$en" 4 40
  stays_off "Off before the Arabic ones failed"
  ofplay coming ";SB_PLAY_VID=tt27369017" 2 45
  grep -q "\[subs\] (test) the subtitles' list opened .*the lists still coming" "$L" && echo "$t: the lists still coming when Off was chosen" || echo "$t: (the lists were in already when Off was chosen)"
  stays_off "the lists still coming"
  grep -hE "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT"/$t-off-*-logcat.txt | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with Subtitles off"; fail=1; }
  if alive; then echo "$t: the app is running after Subtitles off"; else echo "error: $t: the app is not running after Subtitles off"; fail=1; fi
  adb shell am force-stop "$PKG"
}

# OUSWISFLIX: the same file (its name and size) from three addons on one card with each one's badge and how many; played
# from the first ready one, whose address doesn't play: the same file from the next addon by itself (stream-mock.py dups)
samewalk() { # tag
  local t="$1" SP=8097 lst="$OUT/../ox-dups.json" L="$OUT/$1-209-same-file-logcat.txt" env
  python3 "$(dirname "$0")/stream-mock.py" "$SP" "$lst" dups > "$OUT/../dupmock.log" 2>&1 & local mp=$!; sleep 2; head -1 "$OUT/../dupmock.log"
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo $(base64 -w0 "$lst") | base64 -d > files/data/ox-dups.json'"
  env="SB_SKIP_LOGIN=1;SB_TEST_ADDONS=ox-dups.json;SB_OPEN=streams:movie:tt1375666"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 40); do adb logcat -d | has '\[streams\] the list:' && break; sleep 1; done; sleep 3
  shot "$t-209-sources-same-file"; adb logcat -d > "$L" 2>/dev/null; grep -E "\[streams\] (the list|[0-9]\)|the same file)" "$L" | head -6 | cut -c1-200
  grep -q "\[streams\] the same file from more than one add-on: 1 cards hold 3 streams" "$L" && echo "$t: the same file from three addons: one card" || { echo "error: $t: the same file from three addons wasn't one card"; fail=1; }
  grep "\[streams\] [0-9]) " "$L" | tail -n +1 | has "· Same A + Same B, Same C$" && echo "$t: its card: Same A first (ready), then Same B, Same C" || { echo "error: $t: the same file's card not as it should be ($(grep '\[streams\] [0-9]) ' "$L" | head -2 | tr '\n' ' ' | cut -c1-200))"; fail=1; }
  [ "$(grep -c '\[streams\] [0-9]) ' "$L")" = 2 ] && echo "$t: the other file its own card (2 cards in all, 4 streams kept)" || { echo "error: $t: not 2 cards ($(grep -c '\[streams\] [0-9]) ' "$L"))"; fail=1; }
  key DPAD_CENTER 3; for i in $(seq 1 60); do adb logcat -d | has "the same file from the next addon" && break; sleep 1; done; sleep 15; shot "$t-210-same-file-next"; adb logcat -d > "$L" 2>/dev/null
  grep -q "\[streams\] the same file from 3 add-ons: Same A first" "$L" && grep -q "the same file from the next addon, Same B (2 of 3)" "$L" && echo "$t: Same A didn't play: the same file from Same B by itself" || { echo "error: $t: the same file from the next addon wasn't tried ($(grep -E '\[player\] .*(same file|\|)' "$L" | head -2 | cut -c1-160))"; fail=1; }
  ! sed -n '/the same file from the next addon, Same B/,$p' "$L" | has "\[player\] .* | movie tt1375666" && echo "$t: the same file from Same B plays (no failure after it)" || { echo "error: $t: the same file from Same B failed too"; fail=1; }
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with the same file's card"; fail=1; }
  if alive; then echo "$t: the app is running after the same file's card"; else echo "error: $t: the app is not running after the same file's card"; fail=1; fi
  kill "$mp" 2>/dev/null; adb shell am force-stop "$PKG"
}

# OUSWISFLIX: a series with no IMDb number (its own ids, as some addons' Chinese and Korean ones), its episodes named only
# by their numbers ("Season 1 Episode 2"): its subtitles found by its name and year (SubDL by name gives its IMDb number,
# then OpenSubtitles and Subsource by it), and in the player's episodes «الحلقة 2» under a season label that reads
dramawalk() { # tag
  local t="$1" SP=8098 lst="$OUT/../ox-drama.json" L="$OUT/$1-211-drama-logcat.txt" env fw=DPAD_RIGHT FILM="https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4"; [ "$t" = ar ] && fw=DPAD_LEFT
  python3 "$(dirname "$0")/stream-mock.py" "$SP" "$lst" dups > "$OUT/../dramamock.log" 2>&1 & local mp=$!; sleep 2
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo $(base64 -w0 "$lst") | base64 -d > files/data/ox-drama.json'"
  adb shell "run-as $PKG sh -c 'echo SB_SKIP_LOGIN=1 > files/test.env'" 2>/dev/null
  adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_TEST_ADDONS=ox-drama.json;SB_SUBS_LANG=ara;SB_PLAY=$FILM;SB_PLAY_TYPE=series;SB_PLAY_ID=mockdrama:77;SB_PLAY_VID=mockdrama:77:1:2;SB_PLAY_TITLE=Mock'" >/dev/null
  for i in $(seq 1 70); do adb logcat -d | has '\[subs\] by name and year' && break; sleep 1; done; sleep 10
  adb logcat -d > "$L" 2>/dev/null; grep -E "\[subs\] (no IMDb|by name|the built-in lists|chose external)" "$L" | head -5 | cut -c1-220
  grep -q '\[subs\] by name and year ("Mock Drama"' "$L" && grep -q "the IMDb number: tt0903747" "$L" && grep -qE '\[subs\] by name and year .*SubDL [1-9][0-9]* Arabic' "$L" && echo "$t: a series with no IMDb number: its subtitles found by its name ($(grep -o 'by name and year.*' "$L" | head -1 | cut -c1-200))" || { echo "error: $t: the series with no IMDb number: no subtitles by its name"; fail=1; }
  grep -qE "\[subs\] chose external .* \(ara," "$L" && echo "$t: an Arabic subtitle on the series with no IMDb number" || { echo "error: $t: no Arabic subtitle came on the series with no IMDb number"; fail=1; }
  # the player's episodes: the season label and the episodes' names (the buttons' row, Episodes, as the series walk)
  # (the controls may be hidden, or the film still starting, when the first key comes: each step starts with them up
  # (wake), Down until the focus is on the buttons' row (its log, or a button's), then along it to Episodes; twice)
  local w=0 e=0 r; for r in 1 2; do
    for i in 1 2 3 4 5; do adb logcat -d | has -E '\[player\] (focus: buttons|button: )' && { w=1; break; }; wake; key DPAD_DOWN 1.5; done
    for i in 1 2 3 4 5 6 7 8 9 10; do adb logcat -d | has '\[player\] button: eps' && { e=1; break; }; wake; key "$fw" 1.2; done
    [ "$e" = 1 ] && break; echo "$t: Episodes not reached along the buttons (focus on the buttons: $w): once more"; key DPAD_UP 1.2; adb logcat -c; w=0; done
  [ "$e" = 1 ] || { echo "error: $t: the focus didn't reach Episodes along the buttons (focus on the buttons: $w)"; fail=1; }
  wake
  key DPAD_CENTER 3; sleep 2; shot "$t-211-drama-episodes"; snap "$L"; grep -o "\[player\] the episodes tray: .*" "$L" | tail -1 | cut -c1-240
  grep "\[player\] the episodes tray: " "$L" | tail -1 | has 'tabs: "الموسم 1"' && echo "$t: the season label reads «الموسم 1»" || { echo "error: $t: the season label isn't «الموسم 1» ($(grep -o 'the episodes tray: tabs: [^;]*' "$L" | tail -1))"; fail=1; }
  grep "\[player\] the episodes tray: " "$L" | tail -1 | has '"الحلقة 1", "الحلقة 2"' && echo "$t: the episodes named only by their numbers read «الحلقة 1», «الحلقة 2»" || { echo "error: $t: the episodes' names not «الحلقة N» ($(grep -o 'episodes: .*' "$L" | tail -1 | cut -c1-160))"; fail=1; }
  key BACK 1.5
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with the series with no IMDb number"; fail=1; }
  if alive; then echo "$t: the app is running after the series with no IMDb number"; else echo "error: $t: the app is not running after the series with no IMDb number"; fail=1; fi
  kill "$mp" 2>/dev/null; adb shell am force-stop "$PKG"
}

# the Arabic auto-dub (screens/player.c dub_*, core/dubtts.c) with the stand-in speech engine (SB_TTS_FAKE): a series with
# Arabic subtitles (tools/ouswisflix/fixtures/sample-ar.srt): each line read in its time, what is between brackets and
# signs never read, a long line in a short time read faster, the film's sound down while it speaks and back to normal
# when the dub is turned off and when the player closes; kept for the series; no Arabic voice: the card with the steps
dubwalk() { # tag
  local t="$1" L srt="https://raw.githubusercontent.com/vipkash13-prog/-OUSWISFLIX/${GITHUB_SHA:-main}/tools/ouswisflix/fixtures/sample-ar.srt|ara"
  dubplay() { # name extra-env seconds
    adb shell am force-stop "$PKG"; adb logcat -c
    local e="SB_SKIP_LOGIN=1;SB_PLAY=https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4;SB_PLAY_TITLE=Sample;SB_PLAY_TYPE=series;SB_PLAY_ID=tt0903747;SB_PLAY_VID=tt0903747:1:1;SB_PLAY_SUBS=$srt$2"
    adb shell "run-as $PKG sh -c 'echo \"$e\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$e'" >/dev/null
    sleep "$3"; L="$OUT/$t-dub-$1-logcat.txt"; snap "$L"; grep -E "\[dub\]" "$L" | head -16 | cut -c1-200; }
  # on: the lines read in their time, the sound down; the player closed: the voice stops, the sound back to normal
  dubplay on ";SB_TTS_FAKE=1;SB_DUB_ON=1" 70; shot "$t-200-dub-on"
  key BACK 2; key BACK 2; key BACK 2; sleep 3; snap "$L"
  local rd; rd=$(grep -c "\[dub\] the stand-in read" "$L")
  grep -q "\[dub\] the voice ready: 2 Arabic voices" "$L" && echo "$t: the dub on: the TV's voice ready (the stand-in, two Arabic voices)" || { echo "error: $t: the dub's voice wasn't ready"; fail=1; }
  [ "${rd:-0}" -ge 4 ] && echo "$t: $rd Arabic lines read aloud in their time" || { echo "error: $t: the Arabic lines weren't read aloud ($rd)"; fail=1; }
  grep "\[dub\] the stand-in read" "$L" | has "صباح الخير" && ! grep "\[dub\] the stand-in read" "$L" | has -E "موسيقى|رياح|يضحك|♪|<i>|\\\\an8" && echo "$t: what is between brackets and the signs not read" || { echo "error: $t: a bracket or a sign was read, or the first line not"; fail=1; }
  grep "\[dub\] the stand-in read (rate 1\.[1-9]" "$L" | has "سطر طويل" && echo "$t: a long line in a short time read faster ($(grep -o 'stand-in read (rate [0-9.]*' "$L" | sort -u | tr '\n' ' '))" || { echo "error: $t: the long line wasn't read faster"; fail=1; }
  grep -q "\[dub\] the film's sound down to 25%" "$L" && echo "$t: the film's sound down to a quarter while the voice speaks" || { echo "error: $t: the film's sound didn't go down"; fail=1; }
  grep -q "\[subs\] first line on screen" "$L" && echo "$t: the subtitles still on the screen" || { echo "error: $t: no subtitles on the screen with the dub"; fail=1; }
  grep -q "\[dub\] the player closed" "$L" && grep "\[dub\] the film's sound" "$L" | tail -1 | has "back to 100%" && ! sed -n '/\[dub\] the player closed/,$p' "$L" | has "\[dub\] the stand-in read" && echo "$t: the player closed: the voice stopped, the film's sound back to normal" || { echo "error: $t: the sound wasn't back to normal as the player closed"; fail=1; }
  # kept for the series: on again by itself; turned off: the sound back to normal, nothing read after it
  dubplay kept ";SB_TTS_FAKE=1;SB_DUB_OFF_AT=40" 70; shot "$t-201-dub-off"
  grep -q "\[dub\] on for this series (kept)" "$L" && echo "$t: the dub kept for this series: on by itself" || { echo "error: $t: the dub wasn't kept for the series"; fail=1; }
  if grep -q "\[dub\] turned off now" "$L"; then
    grep "\[dub\] the film's sound" "$L" | tail -1 | has "back to 100%" && ! sed -n '/\[dub\] turned off now/,$p' "$L" | has "\[dub\] the stand-in read" && echo "$t: turned off: the film's sound back to normal, nothing read after" || { echo "error: $t: turned off, the sound not back to normal or still reading"; fail=1; }
  else echo "error: $t: the dub wasn't turned off"; fail=1; fi
  dubplay off ";SB_TTS_FAKE=1" 35
  ! grep -q "\[dub\] on" "$L" && ! grep -q "\[dub\] the stand-in read" "$L" && echo "$t: turned off, it stays off for this series" || { echo "error: $t: the dub came back on after it was turned off"; fail=1; }
  # no Arabic voice on the TV: the card with the steps, OK opens the speech settings
  dubplay novoice ";SB_TTS_FAKE=none;SB_DUB_ON=1" 30; shot "$t-202-dub-no-voice"; key DPAD_CENTER 2; snap "$L"
  grep -q "\[dub\] no Arabic voice on this TV: the card" "$L" && grep -q "\[dub\] the TV's speech settings opened" "$L" && echo "$t: no Arabic voice: the card with the steps, its button opens the speech settings" || { echo "error: $t: no Arabic voice: no card, or its button didn't open the settings"; fail=1; }
  grep -hE "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT"/$t-dub-*logcat.txt | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with the dub"; fail=1; }
  adb shell am force-stop "$PKG"
}

# the sources page as cards (screens/streams.c, core/best.c best_card): five addons each giving one stream written as real
# ones are (stream-mock.py showcase): each card's badges read from its own words, "best first" (ready first, then what this
# TV plays, Arabic dub before the rest, cameras and few-seed torrents last), the automatic best stream the same as the first
# card, "Sort by" opened and chosen, and kept for next time
srcwalk() { # tag
  local t="$1" SP=8096 lst="$OUT/../ox-show.json" L="$OUT/$1-185-sources-logcat.txt" env
  python3 "$(dirname "$0")/stream-mock.py" "$SP" "$lst" showcase > "$OUT/../showmock.log" 2>&1 & local mp=$!; sleep 2; head -1 "$OUT/../showmock.log"
  srcopen() { adb shell am force-stop "$PKG"; adb logcat -c
    adb shell "run-as $PKG sh -c 'echo $(base64 -w0 "$lst") | base64 -d > files/data/ox-show.json'"
    env="SB_SKIP_LOGIN=1;SB_TEST_ADDONS=ox-show.json;SB_OPEN=streams:movie:tt1375666"
    adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" 2>/dev/null; adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
    for i in $(seq 1 40); do adb logcat -d | has '\[streams\] the list:' && break; sleep 1; done; sleep 2; }
  srcopen; shot "$t-185-sources-cards"; adb logcat -d > "$L" 2>/dev/null; grep -E "\[streams\] (the list|[0-9]\)|the automatic)" "$L" | head -9 | cut -c1-200
  of() { grep "\[streams\] [0-9]) " "$L" | awk -v a="· $1" 'length($0) >= length(a) && substr($0, length($0) - length(a) + 1) == a'; } # (its own card's line: the addon's name at its end)
  ck() { of "$1" | head -1 | has -F "$2" && echo "$t: $1: its badges read ($2)" || { echo "error: $t: $1: its badges not as its words say (want \"$2\": $(of "$1" | head -1 | cut -c1-160))"; fail=1; }; }
  ck "Store | RD" "1080p HEVC ready ar-dub ar-subs plat:Shahid"; ck "StremThru Torz" "1080p x264 ready plat:Netflix"
  ck "Torrentio RD" "4K HEVC ready ar-subs plat:Blu-ray DV"; ck "Comet RD" "720p x264 not-ready plat:Amazon"; ck "Torrentio" "? cam few-seeds torrent"
  pos() { of "$1" | head -1 | grep -o "\[streams\] [0-9])" | grep -o "[0-9]"; }
  local a b c d; a=$(pos "Store | RD"); b=$(pos "StremThru Torz"); c=$(pos "Comet RD"); d=$(pos "Torrentio")
  [ -n "$a" ] && [ -n "$b" ] && [ -n "$c" ] && [ -n "$d" ] && [ "$a" -lt "$b" ] && [ "$b" -lt "$c" ] && [ "$c" -lt "$d" ] && echo "$t: best first: ready first, Arabic dub before the rest, not ready after, the camera torrent last ($a $b $c $d)" || { echo "error: $t: not in best-first order ($a $b $c $d)"; fail=1; }
  grep -q "\[streams\] the automatic best stream is the first card that plays here: yes" "$L" && echo "$t: the automatic best stream is the first card" || { echo "error: $t: the automatic best stream isn't the first card"; fail=1; }
  # Sort by: up to it, its list, Quality: 4K first; kept when the page opens again; back to Best
  key DPAD_UP; key DPAD_UP; key DPAD_CENTER; shot "$t-186-sources-sort"; key DPAD_DOWN; key DPAD_CENTER 2; snap "$L"
  for i in 1 2 3 4 5; do awk '/\[streams\] the list:/{q=/sorted by Quality/; f=""} q && f=="" && /\[streams\] 1\) /{f=$0} END{print f}' "$L" | has . && break; sleep 1; snap "$L"; done   # (the list's lines: other threads' lines can come between them)
  grep "\[streams\] the list:" "$L" | tail -1 | has "sorted by Quality" && awk '/\[streams\] the list:/{q=/sorted by Quality/; f=""} q && f=="" && /\[streams\] 1\) /{f=$0} END{print f}' "$L" | has "1) 4K" && echo "$t: sorted by quality: 4K first" || { echo "error: $t: Sort by Quality didn't sort ($(grep '\[streams\] the list:' "$L" | tail -1 | cut -c1-120); its first: $(awk '/\[streams\] the list:/{q=/sorted by Quality/; f=""} q && f=="" && /\[streams\] 1\) /{f=$0} END{print f}' "$L" | cut -c30-140))"; fail=1; }
  srcopen; snap "$L"
  grep "\[streams\] the list:" "$L" | tail -1 | has "sorted by Quality" && echo "$t: the sort kept for next time" || { echo "error: $t: the sort wasn't kept"; fail=1; }
  key DPAD_UP; key DPAD_UP; key DPAD_CENTER; key DPAD_UP; key DPAD_CENTER 2; snap "$L"
  grep "\[streams\] the list:" "$L" | tail -1 | has "sorted by Best" && echo "$t: back to best first" || { echo "error: $t: back to Best didn't take"; fail=1; }
  # Back in the list: up to the filters at once; then every filter by the remote: each shows what it should, "All" everything; Back there: closed
  srcopen; key DPAD_DOWN; key DPAD_DOWN; key BACK; snap "$L"
  grep -q "\[streams\] Back: up to the filters" "$L" && ! grep -q "\[streams\] the sheet closed" "$L" && echo "$t: Back in the list: up to the filters, the page still open" || { echo "error: $t: Back in the list didn't go up to the filters"; fail=1; }
  flt() { # name want-count keys...
    local nm="$1" want="$2" got; shift 2; for k in "$@"; do key "$k"; done; sleep 1; settle; got=$(adb logcat -d | grep "\[streams\] the list:" | tail -1 | grep -o "the list: [0-9]* streams, sorted by [A-Za-z-]*, filter [0-9]*")
    [ "$(echo "$got" | grep -o "the list: [0-9]*" | grep -o "[0-9]*")" = "$want" ] && echo "$t: the filter $nm: $want of 5 ($got)" || { echo "error: $t: the filter $nm: want $want, got: $got"; fail=1; }; }
  flt ready 3 DPAD_LEFT DPAD_CENTER; flt 4K 1 DPAD_LEFT DPAD_CENTER; flt 1080p 2 DPAD_LEFT DPAD_CENTER
  flt "platform (Netflix)" 1 DPAD_LEFT DPAD_CENTER DPAD_DOWN DPAD_CENTER
  flt "Arabic dub" 1 DPAD_LEFT DPAD_CENTER; flt "Arabic subtitles" 2 DPAD_LEFT DPAD_CENTER
  flt "All again" 5 DPAD_RIGHT DPAD_RIGHT DPAD_RIGHT DPAD_RIGHT DPAD_RIGHT DPAD_RIGHT DPAD_CENTER
  # "Sort by" lists the addons by name: one chosen: its streams only, the filters on it; "All add-ons" everything again
  key DPAD_UP; key DPAD_CENTER; for i in 1 2 3 4 5; do key DPAD_DOWN 0.6; done; shot "$t-187-sources-addons"; key DPAD_CENTER 2
  local ad; settle; ad=$(adb logcat -d | grep "\[streams\] the list:" | tail -1 | grep -o ", add-on .*" | sed 's/^, add-on //')
  [ -n "$ad" ] && [ "$(adb logcat -d | grep '\[streams\] the list:' | tail -1 | grep -o 'the list: [0-9]*' | grep -o '[0-9]*')" = 1 ] && echo "$t: one addon chosen in Sort by ($ad): its stream only" || { echo "error: $t: choosing an addon in Sort by didn't narrow the list ($(adb logcat -d | grep '\[streams\] the list:' | tail -1 | cut -c1-160))"; fail=1; }
  local wr=0; of "$ad" | has " ready" && wr=1; key DPAD_DOWN; flt "ready, on $ad" "$wr" DPAD_LEFT DPAD_CENTER; flt "All, on $ad" 1 DPAD_RIGHT DPAD_CENTER
  key DPAD_UP; key DPAD_CENTER; for i in 1 2 3 4; do key DPAD_DOWN 0.6; done; flt "All add-ons" 5 DPAD_CENTER
  key BACK; snap "$L"; grep -q "\[streams\] the sheet closed" "$L" && echo "$t: Back on the filters: the page closed" || { echo "error: $t: Back on the filters didn't close the page"; fail=1; }
  grep -hE "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash on the sources page"; fail=1; }
  kill "$mp" 2>/dev/null; adb shell am force-stop "$PKG"; adb shell "run-as $PKG rm -f files/test.env files/data/ox-show.json" 2>/dev/null
}

heavy() { case " $HEAVY " in *" all "*|*" $1 "*) return 0;; esac; echo "skipped: the long test «$1»: its code unchanged since the last build that passed in full (run every night on main)"; return 1; }
storynew() { ynew ar series tt38647499 'Taşacak Bu Deniz' s2e12 143-story-tasacak; ynew ar series tt33043892 'Dexter: Resurrection' done 144-story-dexter; ynew ar movie tt0120338 'Titanic' done 145-story-titanic; ynew ar series tt7035576 'Al Hayba' done 146-story-alhayba; }

adb wait-for-device
adb shell getprop ro.product.cpu.abilist
adb install -r -g "$APK" || { echo "error: install failed"; exit 1; }
adb shell dumpsys package "$PKG" | grep -E "versionName|versionCode|primaryCpuAbi" | head -3

# (OUSWISFLIX: the network asked the way the app reaches it, over TCP: a request to the catalogs' site, its answer read.
# ping never gets through on GitHub's machines (no ICMP from the emulator), so the old check waited its whole 2 minutes
# in every part and then said "down"; the same 30 tries at most, the same line after them)
netup() { local nc; nc=$(adb shell 'command -v nc || command -v toybox' 2>/dev/null | tr -d '\r' | head -1); [ -n "$nc" ] || return 1
  adb shell "(printf 'HEAD / HTTP/1.0\r\nHost: v3-cinemeta.strem.io\r\n\r\n'; sleep 3) | ${nc##*/} $( [ "${nc##*/}" = toybox ] && echo nc ) -w 5 v3-cinemeta.strem.io 80" 2>/dev/null | has "HTTP/"; }
for i in $(seq 1 30); do netup && break; sleep 2; done; echo "network: $(netup && echo up || echo down)"

# English first, then the splash screen as the app opens again (its files already in place): pictures every 0.7 s
# OUSWISFLIX: the very first start, the TV in English: the app in Arabic before anything (its sign-in page too)
firstrun() {
  adb shell am force-stop "$PKG"; adb shell pm clear "$PKG" >/dev/null; adb logcat -c
  adb shell am start -W -n "$PKG/$ACT" >/dev/null; sleep 30; shot "first-00-sign-in"
  local L="$OUT/first-run-logcat.txt"; snap "$L"; grep -o "\[i18n\] the app's language: .*" "$L" | head -1
  grep -q "\[i18n\] the app's language: ar (chosen: none, Arabic by default; the TV's: en" "$L" && echo "first start, the TV in English: the app in Arabic" || { echo "error: the first start (the TV in English) wasn't in Arabic"; fail=1; }
  grep -q "\[login\] the code to Stremio's sign-up page shown" "$L" && echo "first start: the sign-in page offers a free account (its code to Stremio's sign-up page)" || { echo "error: the sign-in page didn't show the free account's code"; fail=1; }
  adb shell am force-stop "$PKG"
}
# the app's language picked as in Settings › Language, and seen kept in its saved settings before the walk goes on (a slow
# first start left it unsaved once: the English walk then ran in Arabic)
set_lang() { # en|ar
  local i got=""; for i in 1 2 3; do
    adb shell am force-stop "$PKG"; adb logcat -c; adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_OPEN=settings:Language:uiLang=$1'" >/dev/null
    for w in $(seq 1 45); do adb logcat -d | has '\[dev\] opened settings:Language' && break; sleep 1; done; sleep 4; adb shell am force-stop "$PKG"
    got=$(adb exec-out run-as "$PKG" cat files/data/state.json 2>/dev/null | python3 -I -c 'import json,sys; print(json.load(sys.stdin).get("uiLang",""))' 2>/dev/null)
    [ "$got" = "$1" ] && { echo "== the app's language: $1 (kept)"; return 0; }; echo "== the app's language not kept yet (try $i: \"$got\")"; done
  echo "error: the app's language $1 wasn't kept"; fail=1; }
english() {
  # (Arabic is the default now: the English walk picks English, as one would in Settings › Language)
  set_lang en
  start; walk en; pwalk en
  # (OUSWISFLIX: English chosen: a title's page all English: its name, its description, its logo the addon's, no Arabic)
  adb shell am force-stop "$PKG"; adb logcat -c; adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_OPEN=detail:movie:tt1375666'" >/dev/null   # (a title's own page: the walk's OK can land on a genre's)
  for w in $(seq 1 60); do adb logcat -d | has '\[detail\] the page in ' && break; sleep 1; done; snap "$OUT/en-detail-logcat.txt"; shot "en-29-title-page"
  local dl; dl=$(grep -o '\[detail\] the page in [a-z]*: .*' "$OUT/en-detail-logcat.txt" 2>/dev/null | tail -1); echo "en: $dl" | cut -c1-200
  if [ -n "$dl" ] && grep -q "the page in en:" <<<"$dl" && grep -q "its logo the addon's" <<<"$dl" && ! python3 -I -c 'import sys,re; sys.exit(0 if re.search("[\u0600-\u06ff]", sys.argv[1]) else 1)' "$dl"; then echo "en: a title's page in English: its name, description and logo (no Arabic)"; else echo "error: en: a title's page wasn't all English ($dl)"; fail=1; fi
  adb shell am force-stop "$PKG"; adb shell am start -n "$PKG/$ACT" --es env "SB_SKIP_LOGIN=1" >/dev/null; for i in 1 2 3 4 5 6; do sleep 0.7; shot "en-00-splash-$i"; done; sleep 8
}
# Arabic, right to left: the emulator's own language changed (as the TV's would be)
arabic() {
  adb root >/dev/null 2>&1; sleep 3
  # (the system restarted in Arabic: its old server's number gone, a new one up, and the TV's home in front, before the app starts;
  # sys.boot_completed alone stays 1 from before, and the walk went to the system's home while it was still starting)
  local ss0 ss i; ss0=$(adb shell pidof system_server | tr -d '\r')
  adb shell "setprop persist.sys.locale ar-SA; setprop ctl.restart zygote"; sleep 5; adb wait-for-device
  for i in $(seq 1 90); do ss=$(adb shell pidof system_server 2>/dev/null | tr -d '\r'); [ -n "$ss" ] && [ "$ss" != "$ss0" ] && break; sleep 2; done
  for i in $(seq 1 90); do [ "$(adb shell getprop sys.boot_completed | tr -d '\r')" = 1 ] && adb shell dumpsys activity activities 2>/dev/null | has "mResumedActivity\|topResumedActivity" && adb shell dumpsys activity activities 2>/dev/null | grep -E "mResumedActivity|topResumedActivity" | grep -vq FallbackHome && break; sleep 2; done
  echo "== the system in Arabic again (its server $ss0 → $ss, $(adb shell getprop persist.sys.locale | tr -d '\r'))"; sleep 10
  set_lang ar   # (back to Arabic after the English walk chose English)
}
# Live TV's account as the walks after it found it in the one long walk (lwalk: the account added, a channel made a
# favourite, channels watched, the film and series lists read), its checks again, its pictures taken by its own part
live_setup() { echo "== Live TV's account, as the walks after it found it"; SHOTQ=1; lwalk ar; SHOTQ=0; }
# what the player walks left on the TV before every walk after them (Continue watching: the sample film, the series'
# episode; Home's rows counted from it), with their checks again, their pictures taken by their own part
play_setup() { echo "== the films played, as the walks after them found the TV"; SHOTQ=1; pwalk ar; swalk ar; SHOTQ=0; }

# the part of the test this emulator runs: seven at once in CI (.github/workflows/build.yml), each on an emulator of its
# own; "all" (the default) every walk on one, in the order they always ran
PART="${3:-all}"; echo "== the test's part: $PART (the long tests: ${HEAVY:-none})"
case "$PART" in
  all)
    firstrun; english; arabic
    start; walk ar; pwalk ar; swalk ar; hwalk ar; owalk ar; rwalk ar; gwalk ar; cinwalk ar; cinacctwalk ar; set_lang en; cinwalk en; set_lang ar; vwalk ar; bwalk ar; ardwalk ar; welwalk ar; logwalk ar; lwalk ar; lstart ar; dwalk ar; mwalk ar
    heavy subsrc && twalk ar; kwalk ar; ywalk ar; heavy storynew && storynew; wwalk ar; set_lang en; wwalk en; set_lang ar; heavy tpin && pinwalk ar; awalk ar; arrwalk ar; acctwalk ar; aiwalk ar; dbwalk ar; srcwalk ar; samewalk ar; dramawalk ar; tmdbwalk ar; subfallwalk ar; livesubswalk ar; dubwalk ar
    heavy rows && cwalk ar; heavy guide && gdwalk ar; offwalk ar; guestwalk ar; stylewalk ar ;;
  home-player)     # Home and the player, in English and in Arabic, ratings and reviews, the banner, the Arabic store
    firstrun; english; arabic; start; walk ar; pwalk ar; vwalk ar; bwalk ar; ardwalk ar; welwalk ar; logwalk ar ;;
  live-guide)      # a series in the player, Home's rows and the old layout, Live TV, two channels at once, its full guide
    arabic; start; SHOTQ=1; pwalk ar; SHOTQ=0; swalk ar; hwalk ar; owalk ar; lwalk ar; lstart ar; dwalk ar; heavy guide && gdwalk ar ;;
  story-subs)      # the remote's arrows, the genres, machine Arabic and the subtitle sources
    arabic; start; play_setup; rwalk ar; gwalk ar; live_setup; mwalk ar; heavy subsrc && twalk ar; subfallwalk ar; offwalk ar; stylewalk ar; livesubswalk ar ;;
  story-world)     # the Story World, the Arabic auto-dub
    arabic; start; play_setup; live_setup; ywalk ar; heavy storynew && storynew; dubwalk ar ;;
  addons-torrent)  # the rows kept, What's new, the torrent lock, the addons
    arabic; start; play_setup; live_setup; kwalk ar; wwalk ar; set_lang en; wwalk en; set_lang ar; heavy tpin && pinwalk ar; awalk ar; arrwalk ar; guestwalk ar ;;
  cinema)          # Private Cinema in Arabic and in English, on a watched test account; the addons on a test account
    arabic; start; cinwalk ar; cinacctwalk ar; set_lang en; cinwalk en; set_lang ar; acctwalk ar ;;
  ai-debrid)       # the AI after Gemini, debrid addons' streams, 200 catalogs
    arabic; start; play_setup; live_setup; aiwalk ar; dbwalk ar; srcwalk ar; samewalk ar; dramawalk ar; tmdbwalk ar; heavy rows && cwalk ar ;;
  *) echo "error: no such part of the test: $PART"; exit 1 ;;
esac

# what is still in English on the screens the walks went through, in Arabic (ui/text.c: a test start only): listed, never a failure
adb exec-out run-as "$PKG" cat files/data/latin.txt > "$OUT/$PART-latin-logcat.txt" 2>/dev/null; [ -s "$OUT/$PART-latin-logcat.txt" ] || adb exec-out run-as "$PKG" cat files/latin.txt > "$OUT/$PART-latin-logcat.txt" 2>/dev/null
echo "lines in English letters alone on the screens (Arabic): $(sort -u "$OUT/$PART-latin-logcat.txt" 2>/dev/null | wc -l)"

# Gemini was only ever the test's stand-in: its questions answered there, none with another key (a part alone keeps its
# log for the check over all seven: some parts never ask it)
gmn=$(grep -c "gemini-mock: .* answered" "$OUT/../geminimock.log" 2>/dev/null); echo "Gemini's stand-in answered ${gmn:-0} questions: $(grep -o 'gemini-mock: [a-z ]* answered' "$OUT/../geminimock.log" | sort | uniq -c | tr -s ' ' | tr '\n' ';')"
if [ "$PART" = all ]; then [ "${gmn:-0}" -ge 1 ] || { echo "error: Gemini's stand-in was never asked (the app asked elsewhere, or nothing)"; fail=1; }
else cp "$OUT/../geminimock.log" "$OUT/gemini-mock-$PART.log" 2>/dev/null || : > "$OUT/gemini-mock-$PART.log"; fi
grep -q "gemini-mock: error" "$OUT/../geminimock.log" && { echo "error: Gemini's stand-in was asked with another key"; fail=1; }
# the app's own server's copy: what it was asked (never a key in its log), and no fault in it
echo "the server's copy was asked $(grep -c '^proxy-local: ' "$OUT/../proxy.log" 2>/dev/null) times: $(grep -o '^proxy-local: [A-Z]* /[a-z]*' "$OUT/../proxy.log" | sort | uniq -c | tr -s ' ' | tr '\n' ';')"
cp "$OUT/../proxy.log" "$OUT/proxy-local-$PART.log" 2>/dev/null || :
grep -q "^proxy: a fault" "$OUT/../proxy.log" && { echo "error: the server's copy had a fault ($(grep -m1 '^proxy: a fault' "$OUT/../proxy.log"))"; fail=1; }
grep -qE "stand-in-not-real|stand-in-key-not-real" "$OUT/../proxy.log" && { echo "error: a key in the server's log"; fail=1; }
grep -hE "\[(mtrans|subtr|storyw)\] gemini [^ ]+: " "$OUT"/*logcat*.txt 2>/dev/null | head -5 | cut -c1-160
if grep -lE "username=demo|password=demo|/demo/demo/" "$OUT"/*logcat*.txt 2>/dev/null; then echo "error: a link with the account's user name and password in the logs (above)"; fail=1; else echo "no link with the account's user name and password in this part's logs ($(ls "$OUT"/*logcat*.txt 2>/dev/null | wc -l) logs)"; fi

exit $fail
