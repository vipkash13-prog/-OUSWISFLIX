#!/usr/bin/env bash
# OUSWISFLIX: the signed file an official release publishes, on the emulator before it is published: installed as it
# is, its version read back, opened, and still running after a while (no crash in logcat). The full walk (emu-test.sh)
# needs the debug build of the same run (it opens without an account and reads the app's files); this is the signed
# file itself, the one that goes out.
# Usage: tools/ouswisflix/release-check.sh <signed.apk> <version> <out-dir>
set -uo pipefail
APK="$1"; VER="$2"; OUT="$3"; mkdir -p "$OUT"
PKG=io.ouswis.flix; ACT=app.stremioorigin.tv.MainActivity; fail=0
adb wait-for-device
adb install -r -g "$APK" || { echo "error: the signed file did not install"; exit 1; }
got=$(adb shell dumpsys package "$PKG" | grep -o 'versionName=[^ ]*' | head -1 | cut -d= -f2 | tr -d '\r')
echo "installed version: $got (expected $VER)"
[ "$got" = "$VER" ] || { echo "error: the signed file says version $got, not $VER"; fail=1; }
adb logcat -c; adb shell am start -W -n "$PKG/$ACT"; sleep 40
adb exec-out screencap -p > "$OUT/release-open.png" 2>/dev/null
adb shell input keyevent DPAD_DOWN; sleep 3; adb exec-out screencap -p > "$OUT/release-key.png" 2>/dev/null
if adb shell pidof "$PKG" >/dev/null 2>&1; then echo "the signed file runs"; else echo "error: the signed file is not running"; fail=1; fi
adb logcat -d > "$OUT/release-logcat.txt" 2>/dev/null
if grep -E "FATAL EXCEPTION|Fatal signal|SIGSEGV|SIGABRT" "$OUT/release-logcat.txt" | grep -v SB_JAVA | head -5; then echo "error: a crash in the signed file"; fail=1; fi
exit $fail
