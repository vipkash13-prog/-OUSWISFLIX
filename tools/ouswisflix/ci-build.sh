#!/usr/bin/env bash
# OUSWISFLIX: builds the Android TV APK on a Linux build machine (GitHub Actions, ubuntu-24.04), from nothing:
#   - lays out the private build folder ($ORIGIN_BUILD) the original scripts expect (NDK, sources, Gradle, keys)
#   - builds the native libraries for both processors (64-bit arm64-v8a and 32-bit armeabi-v7a): one APK carries both
#   - packs the APK, release-signed with the key from the repository secrets when it is there
# Usage: tools/ouswisflix/ci-build.sh
# Environment: ANDROID_HOME (the machine's SDK), JAVA_HOME (JDK 17), and optionally
#   RELEASE_KEYSTORE_BASE64, RELEASE_KEYSTORE_PASS, RELEASE_KEY_ALIAS, RELEASE_KEY_PASS   (the signing key)
#   TMDB_API_KEY, TRAKT_CLIENT_ID, FANART_API_KEY, GEMINI_API_KEY, SUBDL_API_KEY, SUBSOURCE_API_KEY, GROQ_API_KEY, OPENROUTER_API_KEY   (optional keys built into the app)
#   TORRENT_PIN   (optional: the torrent lock's 6 digits; only its hash goes into the app)
#   SB_ENGINE=0 / SB_FFMPEG=0       (skip the torrent engine / the sound converter and seek previews)
# Crash and device reports stay off: no relay address is ever given to this build.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
export ORIGIN_BUILD="${ORIGIN_BUILD:-$HOME/origin-build}"
NDKVER=27.2.12479018
mkdir -p "$ORIGIN_BUILD/android" "$ORIGIN_BUILD/src" "$ORIGIN_BUILD/mac"

say() { echo; echo "==== $*"; }

# ---- the SDK and the NDK ------------------------------------------------------------------------
[ -n "${ANDROID_HOME:-}" ] && [ -d "$ANDROID_HOME" ] || { echo "error: ANDROID_HOME not set" >&2; exit 1; }
if [ ! -d "$ANDROID_HOME/ndk/$NDKVER" ]; then
  say "NDK $NDKVER"
  SDKM="$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager"
  (yes 2>/dev/null || true) | "$SDKM" --install "ndk;$NDKVER" >/dev/null || true
  [ -x "$ANDROID_HOME/ndk/$NDKVER/toolchains/llvm/prebuilt/linux-x86_64/bin/clang" ] || { echo "error: NDK $NDKVER not installed" >&2; exit 1; }
fi
(yes 2>/dev/null || true) | "$ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager" --install "platforms;android-36" "build-tools;35.0.0" >/dev/null || true
ln -sfn "$ANDROID_HOME" "$ORIGIN_BUILD/android/sdk"
# the original scripts name the Mac toolchain folder; on Linux the same tools live in linux-x86_64
P="$ANDROID_HOME/ndk/$NDKVER/toolchains/llvm/prebuilt"
[ -e "$P/darwin-x86_64" ] || ln -s linux-x86_64 "$P/darwin-x86_64"

# ---- Gradle --------------------------------------------------------------------------------------
G="$ORIGIN_BUILD/android/gradle-8.11.1"
if [ ! -x "$G/bin/gradle" ]; then
  say "Gradle 8.11.1"
  curl -fsSL -o /tmp/gradle.zip https://services.gradle.org/distributions/gradle-8.11.1-bin.zip
  got=$(sha256sum /tmp/gradle.zip | cut -c1-64); echo "gradle: $got"
  [ "$got" = f397b287023acdba1e9f6fc5ea72d22dd63669d59ed4a289a29b1a76eee151c6 ] || { echo "error: Gradle checksum $got" >&2; exit 1; }
  unzip -q /tmp/gradle.zip -d "$ORIGIN_BUILD/android"; rm -f /tmp/gradle.zip
fi
export GRADLE="$G/bin/gradle"

# ---- sources the dependency build unpacks -----------------------------------------------------------
fetch() { # url file sha256 (every download pinned by its checksum)
  [ -f "$2" ] || curl -fsSL -o "$2" "$1"
  got=$(sha256sum "$2" | cut -c1-64); echo "$(basename "$2"): $got"
  [ "$got" = "$3" ] || { echo "error: checksum of $2 is $got, expected $3" >&2; rm -f "$2"; exit 1; }
}
fetch https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.2/mbedtls-3.6.2.tar.bz2 "$ORIGIN_BUILD/src/mbedtls-3.6.2.tar.bz2" 8b54fb9bcf4d5a7078028e0520acddefb7900b3e66fec7f7175bb5b7d85ccdca
fetch https://curl.se/download/curl-8.11.1.tar.xz "$ORIGIN_BUILD/src/curl-8.11.1.tar.xz" c7ca7db48b0909743eaef34250da02c19bc61d4f1dcedd6603f109409536ab56
if [ ! -f "$ORIGIN_BUILD/mac/SDL2-2.30.12/CMakeLists.txt" ]; then
  fetch https://github.com/libsdl-org/SDL/releases/download/release-2.30.12/SDL2-2.30.12.tar.gz "$ORIGIN_BUILD/src/SDL2-2.30.12.tar.gz" ac356ea55e8b9dd0b2d1fa27da40ef7e238267ccf9324704850d5d47375b48ea
  tar -xzf "$ORIGIN_BUILD/src/SDL2-2.30.12.tar.gz" -C "$ORIGIN_BUILD/mac"
fi

# ---- the keys files (never committed) ---------------------------------------------------------------
# app keys: only the optional Trakt / TMDB ones; no CRASH_URL, no account secret
{ [ -n "${TRAKT_CLIENT_ID:-}" ] && echo "TRAKT_CLIENT_ID=$TRAKT_CLIENT_ID"; [ -n "${TMDB_API_KEY:-}" ] && echo "TMDB_API_KEY=$TMDB_API_KEY"; [ -n "${FANART_API_KEY:-}" ] && echo "FANART_API_KEY=$FANART_API_KEY"; [ -n "${GEMINI_API_KEY:-}" ] && echo "GEMINI_API_KEY=$GEMINI_API_KEY"; [ -n "${SUBDL_API_KEY:-}" ] && echo "SUBDL_API_KEY=$SUBDL_API_KEY"; [ -n "${SUBSOURCE_API_KEY:-}" ] && echo "SUBSOURCE_API_KEY=$SUBSOURCE_API_KEY"; [ -n "${GROQ_API_KEY:-}" ] && echo "GROQ_API_KEY=$GROQ_API_KEY"; [ -n "${OPENROUTER_API_KEY:-}" ] && echo "OPENROUTER_API_KEY=$OPENROUTER_API_KEY"; [ -n "${TORRENT_PIN:-}" ] && echo "TORRENT_PIN=$TORRENT_PIN"; true; } > "$ORIGIN_BUILD/keys.env"
unset SB_CRASH_URL SB_CRASH_SEND
MODE=debug
if [ -n "${RELEASE_KEYSTORE_BASE64:-}" ] && [ -n "${RELEASE_KEYSTORE_PASS:-}" ]; then
  K="$ORIGIN_BUILD/android/keys"; mkdir -p "$K"; ( umask 077; printf '%s' "$RELEASE_KEYSTORE_BASE64" | base64 -d > "$K/tv.jks" )
  ALIAS="${RELEASE_KEY_ALIAS:-}"
  if [ -z "$ALIAS" ]; then   # the keystore's one private key
    ALIAS=$("$JAVA_HOME/bin/keytool" -list -keystore "$K/tv.jks" -storepass "$RELEASE_KEYSTORE_PASS" 2>/dev/null | awk -F', ' '/PrivateKeyEntry/ {print $1; exit}')
  fi
  [ -n "$ALIAS" ] || { echo "error: no private key found in the keystore from the secrets (wrong password?)" >&2; exit 1; }
  ( umask 077; printf 'storeFile=%s\nstorePassword=%s\nkeyAlias=%s\nkeyPassword=%s\n' "$K/tv.jks" "$RELEASE_KEYSTORE_PASS" "$ALIAS" "${RELEASE_KEY_PASS:-$RELEASE_KEYSTORE_PASS}" > "$K/tv.properties" )
  FP=$("$JAVA_HOME/bin/keytool" -list -v -keystore "$K/tv.jks" -storepass "$RELEASE_KEYSTORE_PASS" -alias "$ALIAS" | sed -n 's/.*SHA256: //p' | head -1)
  echo "signing key: from the secrets (SHA-256 $FP)"
  MODE=release
else
  echo "warning: no signing key in the secrets (RELEASE_KEYSTORE_BASE64, RELEASE_KEYSTORE_PASS): a debug-signed build" >&2
fi

# ---- native libraries, both processors ---------------------------------------------------------------
for ABI in arm64-v8a armeabi-v7a; do
  say "dependencies $ABI"; bash "$ROOT/tools/androidtv/build-deps.sh" "$ABI"
done
for T in atv-arm64 atv-armv7; do
  say "app $T"; bash "$ROOT/tools/build.sh" "$T"
done
if [ "${SB_ENGINE:-1}" = 1 ]; then
  for T in atv-arm64 atv-armv7; do say "torrent engine $T"; bash "$ROOT/tools/build-engine.sh" "$T"; done
fi
if [ "${SB_FFMPEG:-1}" = 1 ]; then
  rustup target add aarch64-linux-android armv7-linux-androideabi >/dev/null   # (the Dolby Vision part, tools/dovi: Rust)
  for T in atv-arm64 atv-armv7; do say "sound converter $T"; bash "$ROOT/tools/build-ffmpeg.sh" "$T"; done
  say "seek previews"; bash "$ROOT/tools/androidtv/build-prev.sh"
fi

# ---- the APK -------------------------------------------------------------------------------------
say "APK ($MODE)"
bash "$ROOT/tools/androidtv/apk.sh" "$MODE"
# the emulator's own APK: the app built again with the torrent lock test code's hash (core/tpin.c alone recompiled),
# after the APK people install is packed, so that one never has it
for T in atv-arm64 atv-armv7; do say "app $T (the emulator's, with the torrent lock test code and Gemini's stand-in)"; SB_TPIN_TESTBUILD=1 SB_GEMINI_TESTBUILD=1 bash "$ROOT/tools/build.sh" "$T"; done
say "APK (debug, for the emulator test only)"; bash "$ROOT/tools/androidtv/apk.sh" debug
# checked: the torrent lock test code's hash is in the emulator's APK and in no other (the one people install, the test
# pre-release's): a build that has it where it mustn't stops here
python3 - "$ROOT"/dist/ouswisflix-androidtv-*-*.apk <<'PY'
import hashlib, sys, zipfile
h = hashlib.pbkdf2_hmac('sha256', b'583027', hashlib.sha256(b'ouswisflix-torrent-pin-v1').digest()[:16], 120000); bad = 0
for apk in sys.argv[1:]:
    z = zipfile.ZipFile(apk); libs = [n for n in z.namelist() if n.endswith('/libmain.so')]; has = [n for n in libs if h in z.read(n)]
    dbg = apk.endswith('-debug.apk'); ok = (len(has) == len(libs) and libs) if dbg else not has
    print('== torrent lock test code in %s: %s (%s)' % (apk.rsplit('/', 1)[-1], 'yes' if has else 'no', 'as it should be' if ok else 'WRONG'))
    bad |= not ok
sys.exit(1 if bad else 0)
PY
# checked: the owner's Gemini key is in no emulator build (the emulator's asks the test's stand-in, with a stand-in key),
# and the stand-in's address is in no other build; the key itself is never printed
python3 - "$ROOT"/dist/ouswisflix-androidtv-*-*.apk <<'PY'
import hashlib, os, sys, zipfile
pad = hashlib.sha256(b'sb:GEMINI_API_KEY').digest()
def scr(v): return bytes(c ^ pad[i % 32] for i, c in enumerate(v.encode()))
own = os.environ.get('GEMINI_API_KEY', '').strip().strip('"\''); own = scr(own) if len(own) >= 20 else None
stand, mock = scr('ouswisflix-emulator-stand-in-key-not-real'), b'http://10.0.2.2:8091'; bad = 0
for apk in sys.argv[1:]:
    z = zipfile.ZipFile(apk); libs = [z.read(n) for n in z.namelist() if n.endswith('/libmain.so')]; dbg = apk.endswith('-debug.apk')
    hasOwn = bool(own) and any(own in b for b in libs); hasMock = any(mock in b for b in libs); hasStand = any(stand in b for b in libs)
    ok = libs and ((not hasOwn and hasMock and hasStand and all(mock in b for b in libs)) if dbg else (not hasMock and not hasStand))
    print('== Gemini in %s: the owner\'s key %s, the test\'s stand-in %s (%s)' % (apk.rsplit('/', 1)[-1], 'yes' if hasOwn else 'no' if own else 'not checked (no key in this run)', 'yes' if hasMock else 'no', 'as it should be' if ok else 'WRONG'))
    bad |= not ok
sys.exit(1 if bad else 0)
PY
# checked the same way: the owner's Groq and OpenRouter keys are in no emulator build (stand-ins there, asking the test's
# stand-in), the stand-ins in no other build; and no DeepSeek key in any build (paid: only from the phone)
python3 - "$ROOT"/dist/ouswisflix-androidtv-*-*.apk <<'PY'
import hashlib, os, sys, zipfile
def scr(name, v): pad = hashlib.sha256(b'sb:' + name.encode()).digest(); return bytes(c ^ pad[i % 32] for i, c in enumerate(v.encode()))
bad = 0
for name, stand in (('GROQ_API_KEY', 'ouswisflix-emulator-groq-stand-in-not-real'), ('OPENROUTER_API_KEY', 'ouswisflix-emulator-openrouter-stand-in-not-real')):
    own = os.environ.get(name, '').strip().strip('"\''); own = scr(name, own) if len(own) >= 20 else None; st = scr(name, stand)
    for apk in sys.argv[1:]:
        z = zipfile.ZipFile(apk); libs = [z.read(n) for n in z.namelist() if n.endswith('/libmain.so')]; dbg = apk.endswith('-debug.apk')
        hasOwn = bool(own) and any(own in b for b in libs); hasStand = any(st in b for b in libs)
        ok = libs and ((not hasOwn and all(st in b for b in libs)) if dbg else not hasStand)
        print('== %s in %s: the owner\'s key %s, the test\'s stand-in %s (%s)' % (name.split('_')[0].title(), apk.rsplit('/', 1)[-1], 'yes' if hasOwn else 'no' if own else 'not checked (no key in this run)', 'yes' if hasStand else 'no', 'as it should be' if ok else 'WRONG'))
        bad |= not ok
for apk in sys.argv[1:]:
    z = zipfile.ZipFile(apk); libs = [z.read(n) for n in z.namelist() if n.endswith('/libmain.so')]
    ds = any(b'SBK_DEEPSEEK' in b for b in libs); print('== DeepSeek key in %s: %s' % (apk.rsplit('/', 1)[-1], 'WRONG: built in' if ds else 'none (as it should be)')); bad |= ds
sys.exit(1 if bad else 0)
PY
ls -l "$ROOT"/dist/*.apk
