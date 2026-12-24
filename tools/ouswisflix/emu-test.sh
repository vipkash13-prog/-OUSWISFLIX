#!/usr/bin/env bash
# OUSWISFLIX: the app on an Android emulator, driven by the remote's keys (adb's D-pad events, as the TV remote sends):
# installs the APK, opens it without an account (the default rows: SB_SKIP_LOGIN, a debug build only), walks Home,
# a title page, Search and Settings with the D-pad, in English and then in Arabic (right to left), and saves a picture
# of each screen. Fails when the app is not running at the end of a walk, or when it crashed (logcat).
# Usage: tools/ouswisflix/emu-test.sh <debug.apk> <out-dir>
set -uo pipefail
APK="$1"; OUT="$2"; mkdir -p "$OUT"
PKG=io.ouswis.flix; ACT=app.stremioorigin.tv.MainActivity
fail=0
# Gemini: the test's own stand-in on this machine (made-up replies, reached from the emulator at 10.0.2.2), never
# Google: the emulator's build carries no real key and asks here (tools/build.sh SB_GEMINI_TESTBUILD), so no test
# spends the owner's key or its daily allowance
GMPORT=8091; python3 "$(dirname "$0")/gemini-mock.py" "$GMPORT" > "$OUT/../geminimock.log" 2>&1 &
GMPID=$!; trap 'kill $GMPID 2>/dev/null' EXIT; sleep 1
shot() { adb exec-out screencap -p > "$OUT/$1.png" 2>/dev/null; echo "picture: $1"; }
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
  local bt; bt=$(adb logcat -d | grep -o '\[home\] back from a title: [a-z]*' | tail -1 | sed 's/.*title: //')
  if adb logcat -d | grep -q '\[detail\] open'; then # (a title's page opened; on some layouts this row is the genres, whose page is Home's own)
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
  adb logcat -d > "$OUT/$t-logcat.txt" 2>/dev/null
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
  local w=0; for i in 1 2; do adb logcat -d | grep -q '\[player\] focus: buttons' && { w=1; break; }; key DPAD_DOWN 1.5; done   # (a key lost while the pause comes in: once more)
  shot "$t-43-series-buttons"
  if [ "$w" = 1 ]; then
    # along the buttons' row to Episodes: the episodes row in the player; then to More info: its card, its round buttons (Up), along them, Down back, Back closes it
    local e=0; for i in 1 2 3 4 5 6 7 8; do adb logcat -d | grep -q '\[player\] button: eps' && { e=1; break; }; key "$fw" 1.2; done
    [ "$e" = 1 ] || { echo "error: $t: in the series the focus did not reach Episodes along the buttons"; fail=1; }
    key DPAD_CENTER 3; shot "$t-45-series-episodes"; key BACK 1.5
    local m=0; for i in 1 2 3 4 5 6 7 8; do adb logcat -d | grep -q '\[player\] button: inf' && { m=1; break; }; key "$fw" 1.2; done
    [ "$m" = 1 ] || { echo "error: $t: in the series the focus did not reach More info along the buttons"; fail=1; }
    key DPAD_CENTER 2; shot "$t-46-series-info-card"
    key DPAD_UP 1.2; shot "$t-47-series-info-buttons"; key "$fw" 1.2; shot "$t-48-series-info-next"; key DPAD_DOWN 1; key BACK 1.5; shot "$t-49-series-info-closed"
    local ic; ic=$(adb logcat -d | grep -o '\[player\] info card: [a-z]*' | awk '{printf "%s ", $4}')
    echo "$t: More info card: $ic"
    case "$ic" in "open buttons "*closed\ ) ;; *) echo "error: $t: the More info card should open, take Up to its buttons and close on Back (got: $ic)"; fail=1;; esac
  else echo "error: $t: in the series the focus did not reach the buttons under the bar"; fail=1; fi
  key BACK 1; sleep 8; key DPAD_RIGHT 1.5; shot "$t-44-series-hidden-seek"   # the controls gone: Left / Right seek at once
  if alive; then echo "$t: the app is running after the series"; else echo "error: $t: the app is not running after the series"; fail=1; fi
  adb logcat -d > "$OUT/$t-series-logcat.txt" 2>/dev/null; grep -E "\[player\]" "$OUT/$t-series-logcat.txt" | tail -12 | cut -c1-200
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
  if adb logcat -d | grep -q '\[player\] subtitles list:'; then # a long list: All languages (N) on top
    for i in 1 2 3 4 5 6; do key DPAD_UP 0.6; done; key DPAD_CENTER 1.5; shot "$t-22b-player-all-languages"; key BACK 1.2; fi
  echo "$t: subtitles all languages: $(adb logcat -d | grep -o '\[player\] subtitles: [a-z ]*' | sed 's/.*subtitles: //' | tr '\n' '/')"
  key "$fw" 1.2; shot "$t-23-player-look-card"
  key DPAD_DOWN 1.2; shot "$t-24-player-look-size"
  # Audio: its own button beside Subtitles, its card the audio languages alone
  key BACK 2; wake; key "$fw" 1.2; shot "$t-24b-player-on-audio"; wake; key DPAD_CENTER 2.5; shot "$t-24c-player-audio-card"
  local cs; cs=$(adb logcat -d | grep -o '\[player\] cards: [a-z]*' | awk '{printf "%s ", $3}')
  echo "$t: player cards opened: $cs"
  [ "$cs" = "subtitles audio " ] || { echo "error: $t: Subtitles and Audio should each open their own cards (got: $cs)"; fail=1; }
  key BACK 2; adb logcat -c; wake; key DPAD_UP 1.2; shot "$t-25-player-bar"
  wake; key DPAD_RIGHT 1.5; shot "$t-26-player-seek"   # the bar: Right forward in every language
  wake; key DPAD_DOWN 1.5; shot "$t-27-player-buttons"
  wake; key DPAD_UP 1.2; shot "$t-28-player-bar-again"; wake; key DPAD_DOWN 1.2; shot "$t-29-player-buttons-again"
  local fs; fs=$(adb logcat -d | grep -o '\[player\] focus: [a-z]*' | awk '{printf "%s ", $3}')
  echo "$t: player Up / Down moves: $fs"
  [ "$fs" = "bar buttons bar buttons " ] || { echo "error: $t: in the player Up / Down should go buttons > bar > buttons and back (got: $fs)"; fail=1; }
  if alive; then echo "$t: the app is running after the player"; else echo "error: $t: the app is not running after the player"; fail=1; fi
  adb logcat -d > "$OUT/$t-player-logcat.txt" 2>/dev/null; grep -E "\[player\]" "$OUT/$t-player-logcat.txt" | tail -15 | cut -c1-200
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
  if echo "$lg" | grep -q "describes ox_genre"; then echo "error: $t: OK on a genre's tile opened a title's page"; fail=1; fi
  echo "$lg" > "$OUT/$t-genres-logcat.txt"
  if echo "$lg" | grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" | grep -v "SB_JAVA" | head -5 | grep .; then echo "error: $t: a crash with the genres"; fail=1; fi
  if alive; then echo "$t: the app is running after the genres"; else echo "error: $t: the app is not running after the genres"; fail=1; fi
}

# a title's ratings and reviews: their own button in the page's list, OK raises them into the page (the score, its
# spread and the comments, as Settings > Keys shows them), Down through them, Back lets them down, Back again home
vwalk() { # tag
  local t="$1"
  start
  key DPAD_DOWN; key DPAD_RIGHT; key DPAD_RIGHT; key DPAD_DOWN; key DPAD_DOWN
  key DPAD_CENTER 8; shot "$t-80-detail"
  local i; for i in 1 2 3; do key DPAD_DOWN 1.5; adb logcat -d | grep -q "\[detail\] button: reviews" && break; done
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
  adb logcat -d | grep -q "\[xtream\] an account was checked and kept" || { echo "error: $t: the test account was not checked and kept"; fail=1; }
  adb logcat -d | grep -qE "\[xtream\] [0-9]+ channels" || { echo "error: $t: the account's lists did not load"; fail=1; }
  adb logcat -d | grep -qE "\[xtream\] [0-9]+ channels.*; [2-9][0-9]* channel names in decorated letters shown plain" || { echo "error: $t: the names in decorated letters (SP⚽RTS, 𝐒𝐏𝐎𝐑𝐓𝐒) were not made plain"; fail=1; }
  key DPAD_CENTER 8; shot "$t-91-live-channels"            # OK on Channels: the categories, the channels, the preview
  key DPAD_DOWN 6; shot "$t-92-live-channel-2"             # the next channel: its picture in the window, what is on
  adb shell input keyevent --longpress DPAD_CENTER; sleep 2; shot "$t-93-live-favourite"
  adb logcat -d | grep -q "\[xlive\] favourite on" || { echo "error: $t: a long press did not add the channel to the favourites"; fail=1; }
  key DPAD_CENTER 12; shot "$t-94-live-full"                # OK: full screen
  adb logcat -d | grep -q "\[xlive\] a channel full screen" || { echo "error: $t: OK did not open the channel full screen"; fail=1; }
  key DPAD_DOWN 3; shot "$t-95-live-zap-slip"; sleep 9; shot "$t-95b-live-zap"   # Down: the next channel, its slip with what is on
  adb logcat -c; adb shell input keyevent 8; adb shell input keyevent 7; adb shell input keyevent 8; sleep 4; shot "$t-96-live-number"; sleep 8   # 1 0 1: channel 101
  adb logcat -d | grep -q "streams asked for xtl:1101" || { echo "error: $t: the number 101 did not open its channel over the player"; fail=1; }
  adb logcat -c; for i in 1 2 3 4 5; do key BACK 2.5; adb logcat -d | grep -q "\[xlive\] back from the player" && break; done; shot "$t-97-live-back"   # (a channel: Back goes to the channel before, then leaves)
  adb logcat -d | grep -q "\[xlive\] back from the player" || { echo "error: $t: Back did not leave the channel"; fail=1; }
  key DPAD_UP 1.2; key DPAD_UP 1.5; key DPAD_CENTER 5; shot "$t-98-live-guide"   # Up to the header, its TV guide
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
  adb logcat -d | grep -q "\[xtream\] a film list answered" || { echo "error: $t: no film list was answered"; fail=1; }
  adb logcat -d | grep -q "\[xtream\] a series list answered" || { echo "error: $t: no series list was answered"; fail=1; }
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
  local i; for i in $(seq 1 16); do adb logcat -d | grep -q "\[start\] the splash picture shows" && break; sleep 0.25; done; sleep 0.8; shot "$t-105-reopen-splash"
  adb logcat -d | grep "\[start\] the splash picture shows" || { echo "error: $t: the splash picture did not show within 4 s of opening the app"; fail=1; }
  [ -n "$tt" ] && [ "$tt" -gt 5000 ] && { echo "error: $t: the app took over 5 s to its first frame"; fail=1; }
  adb logcat -d | grep -q "\[xtream\] 1 account on this TV, one in use; nothing read from it as the app opens" || { echo "error: $t: the Xtream account is not on the TV after a restart"; fail=1; }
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
  key DPAD_CENTER 8; key $toCats 1.5; key DPAD_DOWN 1.2; key DPAD_DOWN 1.5; key DPAD_CENTER 2; key DPAD_CENTER 14   # Channels, the categories, Sports (past Favourites and Recent), its first channel full screen
  adb logcat -d | grep "\[xlive\] a channel full screen" | tail -1
  adb logcat -d | grep -qE "\[xlive\] a channel full screen \([2-9][0-9]* in its line-up\)" || { echo "error: $t: no channel of a category opened full screen for the two channels"; fail=1; }
  key 186 3; shot "$t-110-dual-pick"                         # the blue key: the picker (the cards of the main one's category)
  adb logcat -d | grep -q "\[dual\] picking the second channel" || { echo "error: $t: the blue key did not open the second channel's picker"; fail=1; }
  key DPAD_UP 1.5; key $far 1.5; shot "$t-110b-dual-pick-category"; key DPAD_CENTER 2   # Up to the categories' row, the next one (News): its cards below; OK on it
  adb logcat -d | grep -qE "\[dual\] picker: a category opened \([1-9][0-9]* channels\)" || { echo "error: $t: another category could not be opened in the picker"; fail=1; }
  key DPAD_CENTER 3                                           # its first channel: the second one
  adb logcat -d | grep -q "\[dual\] two channels: the second one picked" || { echo "error: $t: no second channel was picked"; fail=1; }
  adb logcat -d | grep -q "says 1 connections: tried all the same" || { echo "error: $t: a source whose answer says 1 connection was not tried (the stand-in server says 1, as the owner's)"; fail=1; }
  local i; for i in $(seq 1 25); do adb logcat -d | grep -q "\[dual\] second channel showing" && break; sleep 1; done; sleep 2; shot "$t-111-dual-pip"
  adb logcat -d | grep -q "\[dual\] second channel showing" || { echo "error: $t: the second channel's picture did not show"; fail=1; }
  key $far 2; shot "$t-112-dual-sound-second"                # the sound to the second one
  adb logcat -d | grep -q "\[dual\] sound: second" || { echo "error: $t: the remote's key did not take the sound to the second channel"; fail=1; }
  adb logcat -d | grep -q "main picture's sound off" || { echo "error: $t: the main picture's sound was not turned off"; fail=1; }
  adb logcat -c; key DPAD_CENTER 3                          # OK on the small one picked: it becomes the big one
  for i in $(seq 1 30); do adb logcat -d | grep -q "\[dual\] second channel showing" && break; sleep 1; done; sleep 2; shot "$t-113-dual-made-big"
  adb logcat -d | grep -q "\[dual\] the small one made big" || { echo "error: $t: OK on the small one did not make it big"; fail=1; }
  adb logcat -d | grep -q "\[dual\] the big one plays: the other one loads small" || { echo "error: $t: the old big one did not load small after the swap"; fail=1; }
  adb logcat -d | grep -q "\[dual\] second channel showing" || { echo "error: $t: the old big one did not show small after the swap"; fail=1; }
  key DPAD_CENTER 4; shot "$t-113b-dual-split"               # OK on the big one (picked, heard): split in two
  adb logcat -d | grep -q "\[dual\] layout: split in two" || { echo "error: $t: OK on the big one did not split the screen in two"; fail=1; }
  key $far 2                                                  # the small one picked again
  adb logcat -c; key DPAD_DOWN 2                              # Down: the second one's next channel
  for i in $(seq 1 25); do adb logcat -d | grep -q "\[dual\] second channel showing" && break; sleep 1; done; sleep 2; shot "$t-114-dual-second-next"
  adb logcat -d | grep -q "\[dual\] second channel: the next one" || { echo "error: $t: Down did not change the second channel"; fail=1; }
  adb logcat -d | grep -q "\[dual\] second channel showing" || { echo "error: $t: the second channel's next channel did not show"; fail=1; }
  key $near 2                                                 # the sound back to the main one
  adb logcat -d | grep -q "\[dual\] sound: main" || { echo "error: $t: the remote's key did not take the sound back to the main channel"; fail=1; }
  adb logcat -d | grep -q "main picture's sound on" || { echo "error: $t: the main picture's sound did not come back"; fail=1; }
  key BACK 5; shot "$t-115-dual-one-again"                    # Back: one channel again
  adb logcat -d | grep -q "\[dual\] back to one channel (Back, the main one heard)" || { echo "error: $t: Back did not go back to one channel"; fail=1; }
  adb logcat -d | grep -q "\[video2\] released" || { echo "error: $t: the second channel's player was not released"; fail=1; }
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
  local c; c=$(adb logcat -d | grep -o '\[home\] row [0-9]*, card [0-9]*' | tail -1 | sed 's/.*card //'); echo "$t: down and up again: card $c"
  [ "$c" = 5 ] || { echo "error: $t: after a row down and up again the row should be on its sixth card (card 5), got: $c"; fail=1; }
  key DPAD_DOWN 2.5; key DPAD_UP 2.5
  c=$(adb logcat -d | grep -o '\[home\] row [0-9]*, card [0-9]*' | tail -1 | sed 's/.*card //'); [ "$c" = 5 ] || { echo "error: $t: a second time down and up: card $c, not 5"; fail=1; }
  mylist() { local m=0; for i in 1 2 3 4 5 6 7 8; do adb logcat -d | grep -q '\[detail\] button: my list' && { m=1; break; }; key DPAD_DOWN 1.2; done
    [ "$m" = 1 ] && key DPAD_CENTER 2; echo "$m"; }
  adb logcat -c; key DPAD_CENTER 6
  if adb logcat -d | grep -q '\[detail\] open'; then
    local m; m=$(mylist); [ "$m" = 1 ] || { echo "error: $t: My List not reached on the title's page"; fail=1; }
    shot "$t-121-added-to-my-list"; adb logcat -c; key BACK 4; shot "$t-122-back-same-card"
    local bt; bt=$(adb logcat -d | grep -o '\[home\] back from a title: [a-z]* (row [0-9]*, card [0-9]*)' | tail -1); echo "$t: $bt"
    echo "$bt" | grep -q 'rows (row [0-9]*, card 5)' || { echo "error: $t: Back from a title added to My List should come back to the same row and card 5 (got: $bt)"; fail=1; }
    adb logcat -c; key DPAD_CENTER 6; m=$(mylist); [ "$m" = 1 ] || echo "warning: $t: My List not taken back off"; key BACK 4
  else echo "error: $t: the title's page did not open from the third row"; fail=1; fi
  if alive; then echo "$t: the app is running after the rows walk"; else echo "error: $t: the app is not running after the rows walk"; fail=1; fi
}

# the Story World (screens/storyw.c): its button in a series' title page (Game of Thrones), OK opens the characters' map
# (TMDB's characters, their names in Arabic once Gemini answers), the arrows move between the faces, OK opens a card,
# Back closes the card and then the map. Fails when the button or the characters aren't there, or the app stops; names
# that don't come in Arabic (no key in this build, the free allowance spent) are said, not failed
ywalk() { # tag
  lgq() { adb logcat -d > "$OUT/.storylog" 2>/dev/null; grep -qE "$1" "$OUT/.storylog"; }   # (the log read whole, then searched)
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
  if lgq '\[storyw\] open work: tt'; then for i in $(seq 1 15); do sed -n '/\[storyw\] open work: tt/,$p' "$OUT/.storylog" | grep -q '\[detail\] open' && break; sleep 2; lgq . ; done; fi   # (a slow emulator: the work's page given up to 30 s more to open)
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
    sed -n '/\[storyw\] open work: tt/,$p' "$lf" | grep -q '\[detail\] open' || { echo "error: $t: the chosen work's own page did not open"; fail=1; }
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

# the Story World of series newer than Gemini knows («Taşacak Bu Deniz», October 2025; «Dexter: Resurrection», July
# 2025): their bonds asked with the work's Wikipedia page (its opening, plot and characters). The point reached is set
# (S2E12, the whole series) so the lines up to it show in the picture. What Gemini finds is said, not failed (it varies);
# the map has to open, its names be Arabic letters alone, and the app keep running
ynew() { # tag type imdb name point(sNeM|done) shot
  lgq() { adb logcat -d > "$OUT/.storylog2" 2>/dev/null; grep -qE "$1" "$OUT/.storylog2"; }
  local t="$1" ty="$2" im="$3" nm="$4" pt="$5" sh="$6" i b=0 fw=DPAD_RIGHT; [ "$t" = ar ] && fw=DPAD_LEFT
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_OPEN=detail:$ty:$im'"
  sleep 40; for i in 1 2 3 4 5 6 7 8 9 10; do lgq '\[detail\] button: story world' && { b=1; break; }; key DPAD_DOWN 1.3; done
  [ "$b" = 1 ] || { echo "warning: $t: no Story World button on «$nm» (TMDB may not know it)"; return; }
  key DPAD_CENTER 8; for i in $(seq 1 75); do lgq '\[storyw\] (.*[0-9]+ bonds|no bonds from Gemini|no Gemini key)' && break; sleep 2; done
  for i in 1 2 3 4 5; do lgq '\[storyw\] the point reached' && break; key DPAD_UP 1.3; done   # (the point reached: up from the top face)
  if [ "$pt" = done ]; then for i in 1 2 3 4 5 6 7 8 9 10; do lgq "\[storyw\] point: $im=d" && break; key DPAD_CENTER 1.5; done   # (OK: the next season, then the whole work; a film: seen)
  else local ps="${pt#s}"; ps="${ps%e*}"; local pe="${pt#*e}"; for i in $(seq 2 "$ps"); do key DPAD_CENTER 1.5; done; for i in $(seq 2 "$pe"); do key "$fw" 0.9; done; fi
  key DPAD_DOWN 2; sleep 3; shot "$t-$sh"
  local lf="$OUT/$t-story-$im-logcat.txt"; adb logcat -d > "$lf" 2>/dev/null
  grep -oE '\[storyw\] (wikipedia: .*|asking .*|gemini .*|.*names in Arabic.*|.*bonds.*|bond: .*|quick names.*)' "$lf" | head -40 | cut -c1-200
  echo "$t: «$nm»: the point reached $(grep -oE "point: $im=[0-9:d]*" "$lf" | tail -1)"
  echo "$t: «$nm»: the Wikipedia page: $(grep -oE '\[storyw\] wikipedia: [0-9]+ letters.*|\[storyw\] wikipedia: (no|not) .*' "$lf" | tail -1)"
  if grep -q 'bonds ([0-9]* with words)' "$lf"; then echo "$t: «$nm»: $(grep -oE '\[storyw\] [^ ]+( \(with the Wikipedia page\))?: [0-9]+ bonds' "$lf" | tail -1)"
  else echo "warning: $t: no bonds came for «$nm» (no key in this build, or Gemini's allowance)"; fi
  key BACK 2; key BACK 2
  if grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$lf" | grep -v "SB_JAVA" | head -5 | grep .; then echo "error: $t: a crash in the Story World of «$nm»"; fail=1; fi
  if alive; then echo "$t: the app is running after the Story World of «$nm»"; else echo "error: $t: the app is not running after the Story World of «$nm»"; fail=1; fi
}

adb wait-for-device
adb shell getprop ro.product.cpu.abilist
adb install -r -g "$APK" || { echo "error: install failed"; exit 1; }
adb shell dumpsys package "$PKG" | grep -E "versionName|versionCode|primaryCpuAbi" | head -3

for i in $(seq 1 30); do adb shell ping -c1 -W2 v3-cinemeta.strem.io >/dev/null 2>&1 && break; sleep 2; done; echo "network: $(adb shell ping -c1 -W2 v3-cinemeta.strem.io >/dev/null 2>&1 && echo up || echo down)"
start; walk en; pwalk en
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
  if ! adb logcat -d | grep -q '\[subs\] machine Arabic on'; then
    key DPAD_DOWN 1.5; wake; key "$fw" 0.8; key "$fw" 0.8; key "$fw" 1.2; wake; key DPAD_CENTER 2.5
    if adb logcat -d | grep -q '\[subs\] chose external'; then key DPAD_DOWN 1.2; else key DPAD_UP 1.2; fi   # (the English row on: the row under it; nothing on: the row above Subtitles off)
    shot "$t-40-mt-row"; key DPAD_CENTER 2.5; shot "$t-41-mt-chosen"; key BACK 2
  else echo "$t: machine Arabic on by itself (Arabic is the subtitles' language)"; key DPAD_DOWN 1.5; wake; key "$fw" 0.8; key "$fw" 0.8; key "$fw" 1.2; wake; key DPAD_CENTER 2.5; shot "$t-41-mt-chosen"; key BACK 2; fi
  sleep 20; shot "$t-42-mt-lines"; sleep 6; shot "$t-43-mt-lines"
  adb logcat -d > "$OUT/$t-mt-logcat.txt" 2>/dev/null; grep -E "\[subtr\]|\[subs\]" "$OUT/$t-mt-logcat.txt" | tail -12 | cut -c1-200
  echo "$t: machine Arabic on screen: $(grep -o 'first line on screen.*' "$OUT/$t-mt-logcat.txt" | tail -1 | cut -c1-120)"
  if grep -q '\[subs\] machine Arabic on' "$OUT/$t-mt-logcat.txt"; then echo "$t: machine Arabic chosen"; else echo "error: $t: «Arabic (machine translation)» should be in the subtitles' card and turn on"; fail=1; fi
  if grep -q '\[subtr\] first lines in Arabic' "$OUT/$t-mt-logcat.txt"; then echo "$t: subtitles translated into Arabic: $(grep -o '\[subtr\] [0-9]* of [0-9]* lines in Arabic' "$OUT/$t-mt-logcat.txt" | tail -1)"
  else echo "warning: $t: no Arabic lines came (no key in this build, or Gemini's allowance): the English lines showed"; fi
  if alive; then echo "$t: the app is running after machine Arabic"; else echo "error: $t: the app is not running after machine Arabic"; fail=1; fi
  if grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT/$t-mt-logcat.txt" | grep -v "SB_JAVA" | head -5; then echo "error: $t: a crash with machine Arabic"; fail=1; fi
}

# Arabic subtitles from the built-in sources (OpenSubtitles, SubDL, Subsource: the keys from the build's secrets): a film,
# a series' episode and a Live TV film (its IMDb number from the TMDB number the stand-in server gives), each with
# Arabic subtitles found and on, machine Arabic never on beside them; then a film with English subtitles inside the file
# only: machine Arabic from those (Gemini's lines when its allowance lets: said, not failed)
tplay() { # tag shot type id vid url
  local t="$1" sh="$2"; adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "am start -W -n $PKG/$ACT --es env 'SB_SKIP_LOGIN=1;SB_SUBS_LANG=ara;SB_PLAY=$6;SB_PLAY_TITLE=Sample;SB_PLAY_TYPE=$3;SB_PLAY_ID=$4;SB_PLAY_VID=$5'" >/dev/null
  sleep 45; shot "$t-$sh"; adb logcat -d > "$OUT/$t-$sh-logcat.txt" 2>/dev/null
  grep -E "\[subs\] (SubDL|Subsource|the built-in lists|chose external|machine Arabic|first line)|\[xtream\] (a film|a series|no IMDb)|\[subtr\] (on|first)" "$OUT/$t-$sh-logcat.txt" | head -12 | cut -c1-200; }
twalk() { # tag
  local t="$1" bbb="https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4" L
  for c in "film:movie:tt0133093:tt0133093:150-subs-film" "series:series:tt0903747:tt0903747%3A1%3A2:151-subs-series" "xtream:movie:xtv%3A5000:xtv%3A5000:152-subs-xtream"; do
    IFS=: read -r what ty id vid sh <<< "$c"; id="${id//%3A/:}"; vid="${vid//%3A/:}"
    tplay "$t" "$sh" "$ty" "$id" "$vid" "$bbb"; L="$OUT/$t-$sh-logcat.txt"
    if grep -qE "\[subs\] the built-in lists: [0-9]+ subtitles, [1-9][0-9]* Arabic" "$L"; then echo "$t: $what: Arabic subtitles found: $(grep -o 'the built-in lists:.*' "$L" | head -1)"; else echo "error: $t: $what: no Arabic subtitle from the built-in sources"; fail=1; fi
    for src in SubDL Subsource; do grep -qE "\[subs\] $src: [1-9][0-9]* Arabic" "$L" && echo "$t: $what: $src gave Arabic" || echo "warning: $t: $what: $src gave no Arabic ($(grep -o "\[subs\] $src: .*" "$L" | head -1))"; done
    if ! grep -qE "\[subs\] (SubDL|Subsource): [1-9][0-9]* Arabic" "$L"; then echo "error: $t: $what: neither SubDL nor Subsource gave an Arabic subtitle"; fail=1; fi
    grep -qE "\[subs\] chose external .* \(ara," "$L" && echo "$t: $what: an Arabic subtitle on: $(grep -oE 'chose external .* \(ara, [^)]*\)' "$L" | head -1 | sed 's/.* (ara, /from /; s/)$//')" || { echo "error: $t: $what: no Arabic subtitle came on the film"; fail=1; }
    if grep -q "\[subs\] machine Arabic on" "$L"; then echo "error: $t: $what: machine Arabic came on with Arabic subtitles there"; fail=1; fi
    [ "$what" = xtream ] && { grep -q "\[xtream\] a film's IMDb number, from its TMDB number" "$L" && echo "$t: the Live TV film found by its IMDb number" || { echo "error: $t: the Live TV film's IMDb number wasn't found"; fail=1; }; }
    grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: $what: a crash"; fail=1; }
  done
  tplay "$t" 153-mt-embedded movie mkvtest mkvtest "https://raw.githubusercontent.com/ietf-wg-cellar/matroska-test-files/master/test_files/test5.mkv"; L="$OUT/$t-153-mt-embedded-logcat.txt"
  if grep -q "\[subs\] machine Arabic on (by itself), from .*(the file's own subtitles)" "$L"; then echo "$t: machine Arabic from the file's own English subtitles"; else echo "error: $t: machine Arabic didn't take the file's own English subtitles"; fail=1; fi
  if grep -q "\[subtr\] first lines in Arabic" "$L"; then echo "$t: the file's own lines translated: $(grep -o '\[subtr\] [0-9]* of [0-9]* lines in Arabic' "$L" | tail -1)"; else echo "warning: $t: no Arabic lines came from Gemini (its allowance): the English lines showed"; fi
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with machine Arabic from the file"; fail=1; }
  if alive; then echo "$t: the app is running after the subtitle sources"; else echo "error: $t: the app is not running after the subtitle sources"; fail=1; fi
}

# the torrent lock (core/tpin.c, screens/tpinask.c), with the test's own code (SB_TPIN_TEST: never the owner's
# TORRENT_PIN, which stays for the release and test builds): a torrent asks for the code on the pad, a wrong one plays
# nothing, five wrong close it a while, the right one plays it and the TV keeps it (asked no more after a restart); a
# debrid link (an https address: a stand-in, as a debrid addon's own link is) plays with no code.
TPIN_TEST=583027  # (the test's own made-up code: tools/build.sh builds its hash in beside the owner's)
pin_type() { # digits lang (the pad in reading order: 1 2 3 / 4 5 6 / 7 8 9 / · 0 ⌫; first the cursor taken back to 1,
  # wherever the last presses left it: digits pressed while the pad is closed move it without a check that resets it)
  local d="$1" fw=DPAD_RIGHT bw=DPAD_LEFT cur=0 i ch tg r c; [ "$2" = ar ] && { fw=DPAD_LEFT; bw=DPAD_RIGHT; }
  for i in 1 2 3; do key DPAD_UP 0.3; done; for i in 1 2; do key "$bw" 0.3; done
  for ((i = 0; i < ${#d}; i++)); do ch=${d:i:1}; [ "$ch" = 0 ] && tg=10 || tg=$((ch - 1))
    r=$((tg / 3 - cur / 3)); c=$((tg % 3 - cur % 3))
    while [ $r -gt 0 ]; do key DPAD_DOWN 0.35; r=$((r - 1)); done; while [ $r -lt 0 ]; do key DPAD_UP 0.35; r=$((r + 1)); done
    while [ $c -gt 0 ]; do key "$fw" 0.35; c=$((c - 1)); done; while [ $c -lt 0 ]; do key "$bw" 0.35; c=$((c + 1)); done
    key DPAD_CENTER 0.45; cur=$tg; done; }
pinwalk() { # tag
  local t="$1" L="$OUT/$1-160-tpin-logcat.txt" TOR="p2p://08ada5a7a6183aae1e09d831df6748d566095a10/?" DEB="https://archive.org/download/BigBuckBunny_124/Content/big_buck_bunny_720p_surround.mp4"
  adb shell am force-stop "$PKG"; adb shell "run-as $PKG rm -f no_backup/tpin.ok" 2>/dev/null
  local wrong="${TPIN_TEST:0:5}$(( (${TPIN_TEST:5:1} + 1) % 10 ))"
  # a debrid link: no code
  adb logcat -c; adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_TPIN_TEST=1;SB_PLAY=$DEB;SB_PLAY_TITLE=Debrid'" >/dev/null; sleep 25; shot "$t-160-tpin-debrid"; adb logcat -d > "$L"
  grep -q "\[tpin\] a torrent chosen" "$L" && { echo "error: $t: a debrid link asked for the code"; fail=1; } || echo "$t: a debrid link asks for no code"
  grep -q "\[tpin\] not a torrent: it plays without the code" "$L" && echo "$t: the debrid link plays" || { echo "error: $t: the debrid link didn't play"; fail=1; }
  # a torrent: the pad; a wrong code plays nothing
  adb shell am force-stop "$PKG"; adb logcat -c; adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_TPIN_TEST=1;SB_PLAY=$TOR;SB_PLAY_TITLE=Torrent'" >/dev/null; sleep 15; shot "$t-161-tpin-pad"
  pin_type "$wrong" "$t"; sleep 3; shot "$t-162-tpin-wrong"; adb logcat -d > "$L"
  grep -q "\[tpin\] a torrent chosen: its code asked for" "$L" && echo "$t: a torrent asks for the code" || { echo "error: $t: a torrent didn't ask for the code"; fail=1; }
  grep -q "\[tpin\] a wrong code (1 of 5)" "$L" && echo "$t: a wrong code refused" || { echo "error: $t: the wrong code wasn't refused"; fail=1; }
  grep -qE "\[tpin\] a torrent, the code given|\[tpin\] the right code" "$L" && { echo "error: $t: a wrong code played the torrent"; fail=1; } || echo "$t: nothing played on a wrong code"
  # four more wrong: closed a while; the right code then refused until it opens again
  for i in 1 2 3 4; do pin_type "$wrong" "$t"; sleep 2.5; done; shot "$t-163-tpin-closed"; adb logcat -d > "$L"
  grep -q "\[tpin\] a wrong code, the fifth: closed for 30 s" "$L" && echo "$t: five wrong codes close it for 30 s" || { echo "error: $t: five wrong codes didn't close it"; fail=1; }
  pin_type "$TPIN_TEST" "$t"; sleep 2; adb logcat -d > "$L"
  grep -q "\[tpin\] the right code" "$L" && { echo "error: $t: a code was taken while closed"; fail=1; } || echo "$t: no code taken while closed"
  sleep 32; pin_type "$TPIN_TEST" "$t"; sleep 8; shot "$t-164-tpin-right"; adb logcat -d > "$L"
  grep -q "\[tpin\] the right code: torrents open on this TV from now on" "$L" && ! grep -q "not kept: asked again" "$L" && echo "$t: the right code taken and kept" || { echo "error: $t: the right code wasn't taken"; fail=1; }
  grep -q "\[tpin\] a torrent, the code given on this TV: it goes on to play" "$L" && echo "$t: the torrent plays after the right code" || { echo "error: $t: the torrent didn't play after the right code"; fail=1; }
  # opened again: the TV remembers, no pad
  adb shell am force-stop "$PKG"; adb logcat -c; adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_TPIN_TEST=1;SB_PLAY=$TOR;SB_PLAY_TITLE=Torrent'" >/dev/null; sleep 15; shot "$t-165-tpin-remembered"; adb logcat -d > "$OUT/$t-165-tpin-logcat.txt"; cat "$OUT/$t-165-tpin-logcat.txt" >> "$L"
  grep -q "\[tpin\] the torrent lock: the code was given on this TV before" "$OUT/$t-165-tpin-logcat.txt" && ! grep -q "\[tpin\] a torrent chosen" "$OUT/$t-165-tpin-logcat.txt" && grep -q "\[tpin\] a torrent, the code given on this TV: it goes on to play" "$OUT/$t-165-tpin-logcat.txt" && echo "$t: after a restart the TV remembers the code: no pad, it plays" || { echo "error: $t: after a restart the code was asked again, or nothing played"; fail=1; }
  grep -q "\[tpin\] the emulator test's own code in use" "$L" && echo "$t: the test's own code in use, not the owner's" || { echo "error: $t: the test's own code wasn't in use"; fail=1; }
  grep -h "\[tpin\]" "$L" | cut -c1-200 | head -30
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with the torrent lock"; fail=1; }
  if alive; then echo "$t: the app is running after the torrent lock"; else echo "error: $t: the app is not running after the torrent lock"; fail=1; fi
  adb shell am force-stop "$PKG"; adb shell "run-as $PKG rm -f no_backup/tpin.ok" 2>/dev/null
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
  echo "$last" | grep -qE "the list: [0-9]+ addons shown \($n from the account\), 1 named by their site" && ! grep -o '\[addons\] the list: .*' "$L" | grep -vqE "\($n from the account\)" \
    && echo "$t: all $n addons listed, each once (more than 40); the unreachable one named by its site" || { echo "error: $t: not every addon listed once, or the names not as they should be ($last)"; fail=1; }
  grep -qE "\[addons\] «Named From Site» .*taken from its own manifest \([0-9]+ fields, 2 catalogs" "$L" && echo "$t: the one with no name named, with its 2 catalogs, from its own manifest" || { echo "error: $t: the one with no name wasn't completed from its manifest"; fail=1; }
  grep -qE "\[addons\] «Test No Catalogs» .*taken from its own manifest \([0-9]+ fields, 1 catalogs" "$L" && echo "$t: the one lacking its catalogs given them" || { echo "error: $t: the one lacking its catalogs wasn't given them"; fail=1; }
  grep -qE "\[addons\] «noname-down.invalid» .*couldn't be read .*shown by its site's name" "$L" && echo "$t: the unreachable one shown by its site's name" || { echo "error: $t: the unreachable one wasn't shown by its site's name"; fail=1; }
  grep -qE "\[addons\] «(Filler|Last|Cinemeta)" "$L" && { echo "error: $t: a complete addon was read again"; fail=1; } || echo "$t: complete addons left as the account has them"
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with the addons list"; fail=1; }
  if alive; then echo "$t: the app is running after the addons list"; else echo "error: $t: the app is not running after the addons list"; fail=1; fi
  kill "$mp" 2>/dev/null; adb shell am force-stop "$PKG"
}

# more than 200 catalogs on Home (screens/board.c): five addons with 45 catalogs each beside the others (228 in all);
# every one has its row on Home and in Home Studio (they stopped at 128 rows in all), the rows asked for as the focus
# comes down to them, not all at once, and Home keeps answering the remote all the way down
cwalk() { # tag
  local t="$1" L="$OUT/$1-175-rows-logcat.txt" AP=8090 lst="$OUT/../ox-addons.json"
  python3 "$(dirname "$0")/addon-mock.py" "$AP" "$lst" > "$OUT/../addonmock2.log" 2>&1 & local mp=$!; sleep 2
  local want; want=$(grep -oE 'mock: [0-9]+ catalogs on the addons' "$OUT/../addonmock2.log" | grep -oE '[0-9]+'); echo "$t: catalogs on the test account's addons: ${want:-?}"
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo $(base64 -w0 "$lst") | base64 -d > files/data/ox-addons.json'"
  adb shell "run-as $PKG sh -c 'echo \"SB_SKIP_LOGIN=1;SB_TEST_ADDONS=ox-addons.json\" > files/test.env'" || echo "warning: could not write the test settings"
  adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_TEST_ADDONS=ox-addons.json'" >/dev/null
  sleep 40; shot "$t-175-rows-home"; adb logcat -d > "$L" 2>/dev/null
  local made first; made=$(grep -oE "\[board\] Home's rows: .*" "$L" | tail -1); echo "$t: $made"
  first=$(awk "/\\[board\\] Home's rows: /{f=1; next} f && /\\[home\\] rows asked as the focus comes/{l=\$0} END{print l}" "$L" | grep -oE 'rows asked as the focus comes: .*'); [ -n "$first" ] || first=$(grep -oE 'rows asked as the focus comes: .*' "$L" | tail -1); echo "$t: before moving: $first"
  echo "$made" | grep -qE "catalog rows made, ${want:-x} of them the addons'" && echo "$t: all ${want} catalogs have their row on Home" || { echo "error: $t: not every catalog has its row on Home ($made, ${want:-?} on the addons)"; fail=1; }
  local d0 c0; d0=$(echo "$first" | grep -oE '[0-9]+ of [0-9]+ catalog rows' | grep -oE '^[0-9]+'); c0=$(echo "$first" | grep -oE 'of [0-9]+ catalog rows' | grep -oE '[0-9]+')
  [ -n "$d0" ] && [ "${c0:-0}" -ge 200 ] && [ "$d0" -lt 40 ] && echo "$t: at the top only $d0 of $c0 rows asked for, not all at once" || { echo "error: $t: the rows were not asked for as the focus comes ($first)"; fail=1; }
  # all the way down with the remote: the rows come as the focus reaches them
  local s0; s0=$(date +%s); for i in $(seq 1 260); do adb shell input keyevent DPAD_DOWN; sleep 0.3; done; local s1; s1=$(date +%s); sleep 6; shot "$t-176-rows-bottom"
  adb logcat -d > "$L" 2>/dev/null; local last; last=$(grep -oE 'rows asked as the focus comes: .*' "$L" | tail -1); echo "$t: after 260 presses down ($((s1 - s0)) s): $last"
  local d1 c1 f1; d1=$(echo "$last" | grep -oE '[0-9]+ of [0-9]+ catalog rows' | grep -oE '^[0-9]+'); c1=$(echo "$last" | grep -oE 'of [0-9]+ catalog rows' | grep -oE '[0-9]+'); f1=$(echo "$last" | grep -oE 'focus on row [0-9]+' | grep -oE '[0-9]+')
  [ -n "$d1" ] && [ "$d1" = "$c1" ] && echo "$t: every row asked for by the bottom ($d1 of $c1)" || { echo "error: $t: not every row was asked for on the way down ($last)"; fail=1; }
  [ "${f1:-0}" -ge 200 ] && echo "$t: the focus went down to row $f1: Home answered the remote all the way" || { echo "error: $t: the focus stopped at row ${f1:-?} (Home stuck, or rows missing)"; fail=1; }
  grep -q "GET /big/5/catalog/series/big5-45" "$OUT/../addonmock2.log" && echo "$t: the last catalog (big5-45) asked for and shown" || { echo "error: $t: the last catalog was never asked for"; fail=1; }
  grep -qE "ANR in $PKG|Application Not Responding" "$L" && { echo "error: $t: Home stopped answering (ANR)"; fail=1; } || echo "$t: no freeze (no ANR)"
  grep -oE "\[perf\] a hiccup: .*" "$L" | tail -3
  # Home Studio: every row in its list
  adb shell am force-stop "$PKG"; adb logcat -c
  adb shell "run-as $PKG sh -c 'echo \"SB_SKIP_LOGIN=1;SB_TEST_ADDONS=ox-addons.json;SB_HOMEEDIT=30\" > files/test.env'" || echo "warning: could not write the test settings"
  adb shell am start -W -n "$PKG/$ACT" --es env "'SB_SKIP_LOGIN=1;SB_TEST_ADDONS=ox-addons.json;SB_HOMEEDIT=30'" >/dev/null
  sleep 45; shot "$t-177-rows-studio"; adb logcat -d >> "$L" 2>/dev/null
  local ns st; ns=$(grep -oE "\[board\] Home's rows: .* of [0-9]+ rows in all" "$L" | tail -1 | grep -oE 'of [0-9]+ rows in all' | grep -oE '[0-9]+'); st=$(grep -oE '\[studio\] (open: )?Arrange rows: [0-9]+ shown of [0-9]+' "$L" | tail -1)
  echo "$t: Home Studio: ${st:-nothing}"
  echo "$st" | grep -qE "of ${ns:-x}$" && [ "${ns:-0}" -gt "${want:-999}" ] && echo "$t: Home Studio lists all $ns rows" || { echo "error: $t: Home Studio doesn't list every row (${st:-nothing}, Home has ${ns:-?})"; fail=1; }
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with many rows"; fail=1; }
  if alive; then echo "$t: the app is running after the many rows"; else echo "error: $t: the app is not running after the many rows"; fail=1; fi
  kill "$mp" 2>/dev/null; adb shell am force-stop "$PKG"
}

# Live TV's full guide: the server's own (the stand-in's xmltv.php, as big as a real one) and the account's own guide
# link (a .xml.gz, set from the phone's page), a whole country hidden from the phone first (its guide never read); read
# in the background while the remote moves through Live TV (the screen never stops); then the categories shown on the
# TV, and the channels the short request leaves without a guide, their schedules in Arabic (Gemini's stand-in)
gdwalk() { # tag
  local t="$1" L="$OUT/$1-180-guide-logcat.txt" TOK=0123456789abcdef PP=18099 c i
  adb shell am force-stop "$PKG"; adb logcat -c
  local env="SB_SKIP_LOGIN=1;SB_PHONE_TOKEN=$TOK;SB_XT_PHONE=1;SB_GUIDE_NOW=1;SB_OPEN=live"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" || echo "warning: could not write the test settings"
  adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  sleep 25; adb forward tcp:$PP tcp:8099 >/dev/null; local base="http://127.0.0.1:$PP/t/$TOK"
  curl -s -m 15 "$base/xtepg" -o "$OUT/../xtepg.html"; grep -q "رابط دليل البرامج" "$OUT/../xtepg.html" && echo "$t: the guide link's page opened on the phone" || { echo "error: $t: the guide link's page didn't open on the phone"; fail=1; }
  c=$(curl -s -m 20 -o /dev/null -w '%{http_code}' "$base/xtepg/set?url=http%3A%2F%2F10.0.2.2%3A$XTPORT%2Fext%2Fguide.xml.gz"); [ "$c" = 204 ] && echo "$t: the guide link sent from the phone" || { echo "error: $t: the guide link wasn't taken from the phone (HTTP $c)"; fail=1; }
  c=$(curl -s -m 20 -o /dev/null -w '%{http_code}' "$base/xtepg/set?url=not-a-link"); [ "$c" = 400 ] && echo "$t: a guide link that isn't one refused" || { echo "error: $t: a guide link that isn't one wasn't refused (HTTP $c)"; fail=1; }
  c=$(curl -s -m 20 -o /dev/null -w '%{http_code}' "$base/xtepg/set?url=http%3A%2F%2F10.0.2.2%3A$XTPORT%2Fext%2Fguide.xml.gz")
  curl -s -m 15 "$base/xtcats" -o "$OUT/../xtcats.html"; grep -q "NL | Sport" "$OUT/../xtcats.html" && grep -q "الفئات اللي تطلع" "$OUT/../xtcats.html" && echo "$t: the categories shown, on the phone's page" || { echo "error: $t: the phone's page of the categories shown has no categories"; fail=1; }
  c=$(curl -s -m 20 -o /dev/null -w '%{http_code}' "$base/xtcats/set?g=NL&on=0"); [ "$c" = 204 ] && echo "$t: a whole country hidden from the phone" || { echo "error: $t: a whole country wasn't hidden from the phone (HTTP $c)"; fail=1; }
  sleep 3; adb logcat -d > "$L"
  grep -q "\[xtream\] the account's own guide link was kept from the phone" "$L" || { echo "error: $t: the TV didn't keep the guide link"; fail=1; }
  grep -qE "\[xtream\] a whole country's categories hidden: 3" "$L" && echo "$t: $(grep -oE 'channel categories shown: .*' "$L" | tail -1)" || { echo "error: $t: the Netherlands' 3 categories weren't hidden"; fail=1; }
  key DPAD_CENTER 6; shot "$t-180-guide-channels-while-reading"   # Channels, while the full guide is read in the background
  for i in $(seq 1 100); do adb logcat -d | grep -qE "\[guide\] (made|not made)" && break; adb shell input keyevent DPAD_DOWN; sleep 4; done   # (the remote moving down the channels meanwhile)
  shot "$t-181-guide-made"; adb logcat -d > "$L"
  grep -E "\[guide\]|\[xtream\] (the account's own|a whole|channel categories|a channel's schedule)" "$L" | head -24 | cut -c1-300
  grep -qE "\[guide\] the server's full guide: read \(HTTP 200\), [4-9][0-9] MB" "$L" && echo "$t: the server's full guide read: $(grep -oE '[0-9]+ MB in [0-9]+ s' "$L" | head -1)" || { echo "error: $t: the server's full guide wasn't read"; fail=1; }
  grep -qE "\[guide\] the server's full guide: .*[1-9][0-9]* channels found it \([1-9][0-9]* by their guide number, [1-9][0-9]* by their name\)" "$L" && echo "$t: channels found their programmes by their guide number and by their name" || { echo "error: $t: the channels didn't find their programmes both by their guide number and by their name"; fail=1; }
  grep -qE "\[guide\] the account's own guide link: read \(HTTP 200\).*; [1-9][0-9]* channels found it" "$L" && echo "$t: the guide link gave the channels still without one theirs" || { echo "error: $t: the account's own guide link gave nothing"; fail=1; }
  local made n hid; made=$(grep -oE "\[guide\] made: .*" "$L" | tail -1); n=$(echo "$made" | grep -oE 'made: [0-9]+' | grep -oE '[0-9]+'); hid=$(echo "$made" | grep -oE '[0-9]+ channels of hidden categories left out' | grep -oE '^[0-9]+'); echo "$t: ${made:-no guide made}"
  [ "${n:-0}" -ge 5000 ] || { echo "error: $t: too few channels have a schedule (${n:-0})"; fail=1; }
  [ "${hid:-0}" -ge 500 ] || { echo "error: $t: the hidden country's channels weren't left out of the guide (${hid:-0})"; fail=1; }
  grep -q "mock: the full guide asked" "$OUT/../xtmock.log" && grep -q "mock: the guide link asked" "$OUT/../xtmock.log" || { echo "error: $t: the stand-in wasn't asked for both guides"; fail=1; }
  if grep "\[xtream\] the screen stopped" "$L"; then echo "error: $t: the screen froze (above) while the full guide was read"; fail=1; fi
  if grep -E "username=|password=|xmltv\.php|guide\.xml\.gz|/demo/demo/" "$L"; then echo "error: $t: a link with the user name or password was printed (above)"; fail=1; else echo "$t: no link with the user name or password in the log"; fi
  # the categories shown, on the TV: Settings › Live TV, its row, a whole country shown again and hidden again
  adb shell am force-stop "$PKG"; adb logcat -c; env="SB_SKIP_LOGIN=1;SB_OPEN=settings:Live TV"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" || echo "warning: could not write the test settings"
  adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 30); do adb logcat -d | grep -qE "\[xtream\] [0-9]+ channels in" && break; sleep 2; done; sleep 4; shot "$t-182-guide-settings"
  for i in 1 2 3 4; do key DPAD_DOWN 0.8; done; key DPAD_CENTER 3; shot "$t-183-categories-shown"
  adb logcat -d | grep -qE "\[catpick\] open: [3-9][0-9]* countries" && echo "$t: $(adb logcat -d | grep -oE 'catpick\] open: .*' | tail -1)" || { echo "error: $t: the categories shown didn't open with the countries ($(adb logcat -d | grep -oE 'catpick\] open: .*' | tail -1))"; fail=1; }
  key DPAD_DOWN 1; key DPAD_CENTER 2; shot "$t-184-country-shown"
  adb logcat -d | grep -q "\[catpick\] a whole country shown (3 categories)" || { echo "error: $t: the Netherlands didn't show again from the TV"; fail=1; }
  key DPAD_CENTER 2; adb logcat -d | grep -q "\[catpick\] a whole country hidden (3 categories)" || { echo "error: $t: the Netherlands didn't hide again from the TV"; fail=1; }
  adb logcat -d | grep -oE "channel categories shown: .*" | tail -1 | grep -q "(3 hidden)" && echo "$t: only the Netherlands hidden: the Arabic ones (OSN, beIN, Shahid, MBC) shown" || { echo "error: $t: more than the Netherlands hidden ($(adb logcat -d | grep -oE 'channel categories shown: .*' | tail -1))"; fail=1; }
  key BACK 2; adb logcat -d >> "$L"
  # the channels the short request has no guide for: their schedules from the TV's copy, in Arabic; then the guide
  adb shell am force-stop "$PKG"; adb logcat -c; env="SB_SKIP_LOGIN=1;SB_OPEN=live;SB_XLIVE_CAT=100"
  adb shell "run-as $PKG sh -c 'echo \"$env\" > files/test.env'" || echo "warning: could not write the test settings"
  adb shell am start -W -n "$PKG/$ACT" --es env "'$env'" >/dev/null
  for i in $(seq 1 30); do adb logcat -d | grep -q "\[xlive\] development: a category's channels opened" && break; sleep 2; done
  for i in $(seq 1 30); do adb logcat -d | grep -qE "\[guide\] translation: [1-9][0-9]* of" && break; sleep 2; done; sleep 3; shot "$t-185-guide-channels-arabic"
  key DPAD_DOWN 3; shot "$t-186-guide-channel-2"
  key DPAD_UP 1.2; key DPAD_UP 1.2; key DPAD_CENTER 6; sleep 4; shot "$t-187-guide-grid-arabic"   # (up to the first channel, then the header's TV guide)
  adb logcat -d | grep -q "\[xlive\] the TV guide opened" && echo "$t: the TV guide opened" || { echo "error: $t: the TV guide didn't open"; fail=1; }
  key DPAD_DOWN 1.5; key DPAD_LEFT 2; shot "$t-188-guide-grid-moved"; key BACK 2
  adb logcat -d > "$OUT/$1-185-guide-arabic-logcat.txt"; local A="$OUT/$1-185-guide-arabic-logcat.txt"
  grep -E "\[guide\]|\[xtream\] a channel's schedule|\[xlive\] development" "$A" | head -12 | cut -c1-260
  grep -q "\[xtream\] a channel's schedule from the TV's copy of the full guide" "$A" && echo "$t: channels without the short guide show the full guide's schedule" || { echo "error: $t: no channel showed the full guide's schedule"; fail=1; }
  grep -qE "\[guide\] translation: [1-9][0-9]* of [0-9]+ in Arabic" "$A" && echo "$t: $(grep -oE 'translation: [0-9]+ of [0-9]+ in Arabic' "$A" | head -1) (the stand-in)" || { echo "error: $t: the schedules weren't translated into Arabic"; fail=1; }
  grep -q "gemini-mock: guide texts answered" "$OUT/../geminimock.log" || { echo "error: $t: Gemini's stand-in wasn't asked for the guide"; fail=1; }
  grep -q "\[guide\] \"no broadcast\" in another language shown as" "$A" && echo "$t: Geen uitzending shown as لا يوجد بث" || { echo "error: $t: Geen uitzending wasn't shown as لا يوجد بث"; fail=1; }
  if grep "\[xtream\] the screen stopped" "$A"; then echo "error: $t: the screen froze (above) in the guide"; fail=1; fi
  grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$L" "$A" | grep -v SB_JAVA | head -3 | grep . && { echo "error: $t: a crash with the full guide"; fail=1; }
  if alive; then echo "$t: the app is running after the full guide"; else echo "error: $t: the app is not running after the full guide"; fail=1; fi
  if grep -lE "username=demo|password=demo|/demo/demo/" "$OUT"/*logcat*.txt; then echo "error: $t: a link with the account's user name and password in the logs (above)"; fail=1; else echo "$t: no link with the account's user name and password in any of the run's logs ($(ls "$OUT"/*logcat*.txt | wc -l) logs)"; fi
  adb forward --remove tcp:$PP >/dev/null 2>&1; adb shell am force-stop "$PKG"
}

# the splash screen, as the app opens again (its files already in place): pictures every 0.7 s for the report
adb shell am force-stop "$PKG"; adb shell am start -n "$PKG/$ACT" --es env "SB_SKIP_LOGIN=1" >/dev/null; for i in 1 2 3 4 5 6; do sleep 0.7; shot "en-00-splash-$i"; done; sleep 8

# Arabic, right to left: the emulator's own language changed (as the TV's would be)
adb root >/dev/null 2>&1; sleep 3
adb shell "setprop persist.sys.locale ar-SA; setprop ctl.restart zygote"; sleep 25; adb wait-for-device
until [ "$(adb shell getprop sys.boot_completed | tr -d '\r')" = 1 ]; do sleep 2; done; sleep 10
start; walk ar; pwalk ar; swalk ar; hwalk ar; owalk ar; rwalk ar; gwalk ar; vwalk ar; bwalk ar; lwalk ar; lstart ar; dwalk ar; mwalk ar; twalk ar; kwalk ar; ywalk ar; ynew ar series tt38647499 'Taşacak Bu Deniz' s2e12 143-story-tasacak; ynew ar series tt33043892 'Dexter: Resurrection' done 144-story-dexter; ynew ar movie tt0120338 'Titanic' done 145-story-titanic; ynew ar series tt7035576 'Al Hayba' done 146-story-alhayba; wwalk ar; pinwalk ar; awalk ar; cwalk ar; gdwalk ar

# Gemini was only ever the test's stand-in: its questions answered there, none with another key
gmn=$(grep -c "gemini-mock: .* answered" "$OUT/../geminimock.log" 2>/dev/null); echo "Gemini's stand-in answered ${gmn:-0} questions: $(grep -o 'gemini-mock: [a-z ]* answered' "$OUT/../geminimock.log" | sort | uniq -c | tr -s ' ' | tr '\n' ';')"
[ "${gmn:-0}" -ge 1 ] || { echo "error: Gemini's stand-in was never asked (the app asked elsewhere, or nothing)"; fail=1; }
grep -q "gemini-mock: error" "$OUT/../geminimock.log" && { echo "error: Gemini's stand-in was asked with another key"; fail=1; }
grep -hE "\[(mtrans|subtr|storyw)\] gemini [^ ]+: " "$OUT"/*logcat*.txt 2>/dev/null | head -5 | cut -c1-160

exit $fail
