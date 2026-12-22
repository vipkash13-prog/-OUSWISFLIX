#!/bin/bash
# the Story World's plain parts (core/storyfmt.c): tests/storyw/run.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
cc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Wno-misleading-indentation -Werror -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} -I"$ROOT/src" -I"$ROOT/third_party/cjson" \
  "$ROOT/tests/storyw/test_storyw.c" "$ROOT/src/core/storyfmt.c" "$ROOT/third_party/cjson/cJSON.c" -lm -o "$ROOT/build/storyw_test"
"$ROOT/build/storyw_test"
