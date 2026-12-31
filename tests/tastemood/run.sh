#!/bin/bash
# tests/tastemood/run.sh : the Private Cinema's moods (src/core/tastemood.h): each a title's own leading genre
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
cc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -O2 -g ${SB_ASAN:+-fsanitize=address,undefined} \
  -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$ROOT/tests/tastemood/test_tastemood.c" -o "$ROOT/build/tastemood_test"
"$ROOT/build/tastemood_test"
