#!/usr/bin/env bash
# OUSWISFLIX: the emulator's long tests (sourced by emu-test.sh, with its helpers): each runs when its own code changed
# (tools/ouswisflix/ci-plan.sh), and all of them every night on main. Their names for HEAVY: storynew (ynew: the Story
# World of series newer than Gemini knows), subsrc (twalk: Arabic subtitles from the built-in sources), tpin (pinwalk:
# the torrent lock), rows (cwalk: more than 200 catalogs on Home), guide (gdwalk: Live TV's full guide).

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

# Arabic subtitles from the built-in sources (OpenSubtitles; SubDL and Subsource through the app's own server, its test copy
# with the test's stand-ins behind it: emu-test.sh px_start, gemini-mock.py): a film,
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
  local np; np=$(echo "$made" | grep -oE 'of [0-9]+ rows in all' | grep -oE '[0-9]+'); np=$(( ${np:-228} + 80 ))   # (as many presses as Home has rows, and some: the test's addons grew past 260 rows, a slow one among them)
  local s0; s0=$(date +%s); for i in $(seq 1 $np); do adb shell input keyevent DPAD_DOWN; sleep 0.3; done; local s1; s1=$(date +%s); sleep 6; shot "$t-176-rows-bottom"
  adb logcat -d > "$L" 2>/dev/null; local last; last=$(grep -oE 'rows asked as the focus comes: .*' "$L" | tail -1); echo "$t: after $np presses down ($((s1 - s0)) s): $last"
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
