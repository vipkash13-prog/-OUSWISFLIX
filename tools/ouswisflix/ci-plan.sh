#!/usr/bin/env bash
# OUSWISFLIX: what this run has to test on the emulator, from what changed since the last build that passed in full
# (on this branch, else on main; the build passed only when every test it had to run passed: so its code is tested).
#   mode=release  only pkg/appinfo.json's version and release-notes/ changed: the same code as that build, so no
#                 emulator walk again; the signed file alone is checked (tools/ouswisflix/release-check.sh)
#   mode=proxy    only the app's own server changed (tools/ouswisflix/proxy/, tests/proxy/): the app's code is the same,
#                 so no emulator walk; the server's own test and its check from outside (the proxy job) are enough
#   mode=full     the emulator's seven parts (emu-test.sh), each on its own emulator at the same time
#   heavy=...     the long tests (emu-heavy.sh) whose code changed ("all": every one; "": none). The nightly run on
#                 main (schedule) runs them all, whatever changed; so does a run with no build passed before it.
# Writes mode=, heavy=, base= to $GITHUB_OUTPUT (or prints them). Needs the repository's whole history (fetch-depth 0).
set -euo pipefail
R="${GITHUB_REPOSITORY:-vipkash13-prog/-OUSWISFLIX}"; BR="${GITHUB_REF_NAME:-$(git rev-parse --abbrev-ref HEAD)}"
EV="${GITHUB_EVENT_NAME:-push}"; HEAD=$(git rev-parse HEAD)
out() { echo "$1=$2"; [ -n "${GITHUB_OUTPUT:-}" ] && echo "$1=$2" >> "$GITHUB_OUTPUT"; return 0; }

if [ "$EV" = schedule ]; then out mode full; out heavy all; out base none; echo "the nightly run: every test, the long ones too"; exit 0; fi

# a merge into main whose code is exactly that of the merged branch's last commit, which passed in full before the merge:
# the same code, so no emulator walk again (as a release: the signed file checked before it is published)
if [ "$BR" = main ] && [ "$EV" = push ] && p2=$(git rev-parse -q --verify "HEAD^2" 2>/dev/null) && [ "$(git rev-parse "HEAD^{tree}")" = "$(git rev-parse "$p2^{tree}")" ]; then
  okn=$(gh api "repos/$R/actions/workflows/build.yml/runs?head_sha=$p2&status=success&per_page=1" --jq '.workflow_runs[0].run_number // empty' 2>/dev/null || true)
  if [ -n "$okn" ]; then out mode release; out heavy ""; out base "$p2"; echo "a merge whose code is exactly the branch's that passed in full (build $okn on ${p2:0:7}): the emulator's test not again"; exit 0; fi
  echo "a merge of ${p2:0:7}: no build passed in full on it: tested as usual"
fi

# the last build that passed in full, its commit in this one's history
base=""
for b in "$BR" main; do
  for s in $(gh api "repos/$R/actions/workflows/build.yml/runs?branch=$b&status=success&per_page=40" --jq '.workflow_runs[].head_sha' 2>/dev/null || true); do
    git cat-file -e "$s^{commit}" 2>/dev/null && git merge-base --is-ancestor "$s" "$HEAD" && { base="$s"; break 2; }
  done
done
if [ -z "$base" ]; then out mode full; out heavy all; out base none; echo "no build passed before this one in its history: every test"; exit 0; fi
run=$(gh api "repos/$R/actions/workflows/build.yml/runs?head_sha=$base&status=success&per_page=1" --jq '.workflow_runs[0] | "\(.run_number) (التشغيل \(.id))"' 2>/dev/null || echo "?")
out base "$base"; echo "the last build that passed in full: $run on ${base:0:7}"
CH=$(git diff --name-only "$base" "$HEAD"); echo "changed since: $(echo "$CH" | grep -c . || true) files"; echo "$CH" | head -60 | sed 's/^/  /'

# the version and the release's description alone: the same code
if [ -n "$CH" ] && ! echo "$CH" | grep -qvE '^(pkg/appinfo\.json|release-notes/[^/]+\.md)$'; then
  same=1
  if echo "$CH" | grep -qx 'pkg/appinfo.json'; then
    python3 -I - "$base" <<'PY' || same=0
import json, subprocess, sys
old = json.loads(subprocess.check_output(['git', 'show', sys.argv[1] + ':pkg/appinfo.json']))
new = json.load(open('pkg/appinfo.json', encoding='utf-8'))
old.pop('version', None); new.pop('version', None)
sys.exit(0 if old == new else 1)
PY
  fi
  if [ "$same" = 1 ]; then out mode release; out heavy ""; echo "only the version and the release's description changed: the signed file checked, no emulator walk again"; exit 0; fi
  echo "pkg/appinfo.json changed beyond its version: the full test"
fi

# the app's own server alone (its code, its test): the app's code is the same, the proxy job tests and checks the server
if [ -n "$CH" ] && ! echo "$CH" | grep -qvE '^(tools/ouswisflix/proxy/|tests/proxy/)'; then out mode proxy; out heavy ""; echo "only the app's own server changed: its test and its check from outside, no emulator walk"; exit 0; fi

# the long tests whose code changed; a change to what they all stand on runs them all
COMMON='^(src/core/(app|net|json|store|i18n|applog|logseal|logcreds|aichain|oxproxy)\.[ch]|tools/ouswisflix/proxy/|src/ui/(gfx|text|widgets|img|gl)\.[ch]|src/platform/|tools/build\.sh|tools/androidtv/|tools/ouswisflix/(ci-build\.sh|emu-heavy\.sh|emu-test\.sh)|\.github/workflows/build\.yml|assets/i18n/)'
declare -A P=(
  [guide]='^(src/core/(xtguide|xtream|httpd|mtrans|live)\.[ch]|src/screens/(catpick|xlive|livehub|settings)\.[ch]|src/ui/qrcard\.[ch]|tools/ouswisflix/(xtream-mock|gemini-mock)\.py)'
  [rows]='^(src/screens/(board|pstudio|settings)\.[ch]|src/screens/homeedit\.h|src/core/(addons|adfill|homeslots|stremio)\.[ch]|tools/ouswisflix/addon-mock\.py)'
  [storynew]='^(src/core/(storyw|storyfmt|tmdb|mtrans)\.[ch]|src/screens/(storyw|detail)\.[ch]|tools/ouswisflix/gemini-mock\.py)'
  [subsrc]='^(src/core/(subs|subkeys|subtr|subtrfmt|mkvsubs|textenc|xtream|tmdb)\.[ch]|src/screens/(player|streams)\.[ch]|tools/ouswisflix/(xtream-mock|gemini-mock)\.py)'
  [tpin]='^(src/core/(tpin|p2p)\.[ch]|src/screens/(tpinask|player|streams)\.[ch])'
)
if echo "$CH" | grep -qE "$COMMON"; then out mode full; out heavy all; echo "a change to what the long tests all stand on: every long test"; exit 0; fi
h=""; for k in guide rows storynew subsrc tpin; do echo "$CH" | grep -qE "${P[$k]}" && h="$h $k"; done
h="${h# }"; out mode full; out heavy "$h"; echo "the long tests whose code changed: ${h:-none}"
