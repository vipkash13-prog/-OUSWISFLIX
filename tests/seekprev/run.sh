#!/bin/bash
# OUSWISFLIX: the seek bar's previews beside a playing film, on the build machine (what it calls elsewhere: never reached)
set -e; cd "$(dirname "$0")/../.."; o=$(mktemp -d); S="${SB_STUB_DIR:-tests/seekprev}"
gcc -std=c11 -D_GNU_SOURCE -w -I src -I third_party/cjson -I third_party/stb -I tests/profiles/stub -I tests/seekprev/stub tests/seekprev/test.c tests/seekprev/stubs.c -o "$o/t" -lpthread -lm -ldl -Wl,--unresolved-symbols=ignore-all && "$o/t"; rm -rf "$o"
