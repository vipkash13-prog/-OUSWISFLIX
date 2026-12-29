#!/usr/bin/env bash
# OUSWISFLIX: the signed file an official release publishes, on the emulator before it is published: installed as it
# is, its version read back, opened, and still running after a while (no crash in logcat). The full walk (emu-test.sh)
# needs the debug build of the same run (it opens without an account and reads the app's files); this is the signed
# file itself, the one that goes out.
# OUSWISFLIX: with the last published release's file as well, the update a TV gets: that release installed and opened,
# a mark left in its data, then this file installed over it (no uninstall); the update passes only when it stays the
# same install (its first install time unchanged), every file the old version had is still there, the mark too, and the
# new version opens and still has them. A fresh install alone never counts as the update passing.
# Usage: tools/ouswisflix/release-check.sh <signed.apk> <version> <out-dir> [last-release.apk]
set -uo pipefail
APK="$1"; VER="$2"; OUT="$3"; OLD="${4:-}"; mkdir -p "$OUT"
PKG=io.ouswis.flix; ACT=app.stremioorigin.tv.MainActivity; fail=0
adb wait-for-device
pinfo() { adb shell dumpsys package "$PKG" | grep -o "$1=[^ ]*" | head -1 | cut -d= -f2- | tr -d '\r'; }
if [ -n "$OLD" ]; then
  D=/data/data/$PKG
  adb root >/dev/null 2>&1; sleep 3; adb wait-for-device
  adb install -g "$OLD" || { echo "error: the update: the last release did not install"; exit 1; }
  ov=$(pinfo versionName); echo "the update: the last release installed: $ov"
  [ -n "$ov" ] && [ "$ov" != "$VER" ] || { echo "error: the update: the last release is not an older version ($ov)"; exit 1; }
  first=$(adb shell dumpsys package "$PKG" | grep -m1 'firstInstallTime=' | tr -d '\r' | sed 's/.*firstInstallTime=//')
  adb shell am start -W -n "$PKG/$ACT" >/dev/null; sleep 40
  adb exec-out screencap -p > "$OUT/update-old-open.png" 2>/dev/null
  adb shell am force-stop "$PKG"; sleep 2
  own=$(adb shell stat -c %u:%g "$D/files" 2>/dev/null | tr -d '\r')
  [ -n "$own" ] || { echo "error: the update can't be checked: the app's data can't be read on this emulator"; exit 1; }
  mark="ouswisflix-update-$(date +%s)-$RANDOM"
  adb shell "echo $mark > $D/files/update-mark.txt && chown $own $D/files/update-mark.txt" || { echo "error: the update can't be checked: no mark left in the app's data"; exit 1; }
  adb shell "cd $D && find . -type f ! -path './cache/*' ! -path './code_cache/*' | sort" | tr -d '\r' > "$OUT/update-files-before.txt"
  nb=$(grep -c . "$OUT/update-files-before.txt" || true); echo "the update: the last release's own files: $nb (the mark among them)"
  [ "${nb:-0}" -ge 2 ] || { echo "error: the update can't be checked: the last release left no data of its own"; exit 1; }
  adb install -r -g "$APK" || { echo "error: the update: the signed file did not install over the last release"; exit 1; }
  first2=$(adb shell dumpsys package "$PKG" | grep -m1 'firstInstallTime=' | tr -d '\r' | sed 's/.*firstInstallTime=//')
  echo "the update: first installed $first, after the update $first2"
  [ -n "$first" ] && [ "$first" = "$first2" ] || { echo "error: the update: not the same install (removed and installed again)"; fail=1; }
  adb shell "cd $D && find . -type f ! -path './cache/*' ! -path './code_cache/*' | sort" | tr -d '\r' > "$OUT/update-files-after.txt"
  gone=$(comm -23 "$OUT/update-files-before.txt" "$OUT/update-files-after.txt")
  if [ -n "$gone" ]; then echo "error: the update: files of the last release gone:"; echo "$gone" | head -20; fail=1; else echo "the update: every file of the last release still there"; fi
  [ "$(adb shell cat "$D/files/update-mark.txt" 2>/dev/null | tr -d '\r')" = "$mark" ] && echo "the update: the mark still there" || { echo "error: the update: the mark is gone"; fail=1; }
else
  adb install -r -g "$APK" || { echo "error: the signed file did not install"; exit 1; }
fi
got=$(adb shell dumpsys package "$PKG" | grep -o 'versionName=[^ ]*' | head -1 | cut -d= -f2 | tr -d '\r')
echo "installed version: $got (expected $VER)"
[ "$got" = "$VER" ] || { echo "error: the signed file says version $got, not $VER"; fail=1; }
adb logcat -c; adb shell am start -W -n "$PKG/$ACT"; sleep 40
adb exec-out screencap -p > "$OUT/release-open.png" 2>/dev/null
adb shell input keyevent DPAD_DOWN; sleep 3; adb exec-out screencap -p > "$OUT/release-key.png" 2>/dev/null
if adb shell pidof "$PKG" >/dev/null 2>&1; then echo "the signed file runs"; else echo "error: the signed file is not running"; fail=1; fi
adb logcat -d > "$OUT/release-logcat.txt" 2>/dev/null
if grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT/release-logcat.txt" | grep -v SB_JAVA | head -5; then echo "error: a crash in the signed file"; fail=1; fi
if [ -n "$OLD" ]; then # (the new version opened over the old one's data: the data still there after it ran)
  [ "$(adb shell cat "/data/data/$PKG/files/update-mark.txt" 2>/dev/null | tr -d '\r')" = "$mark" ] && echo "the update: the mark still there after the new version ran" || { echo "error: the update: the mark gone after the new version ran"; fail=1; }
  [ $fail = 0 ] && echo "the update from $ov to $VER: passed"; fi
exit $fail
