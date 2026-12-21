#!/bin/bash
# the subtitles' machine translation into Arabic, its plain parts (core/subtrfmt.c): tests/subtr/run.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
cc -std=c11 -Wall -Wextra -Werror -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} -I"$ROOT/src" -I"$ROOT/third_party/cjson" \
  "$ROOT/tests/subtr/test_subtr.c" "$ROOT/src/core/subtrfmt.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/subtr_test"
"$ROOT/build/subtr_test"
