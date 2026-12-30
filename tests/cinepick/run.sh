#!/bin/bash
# tests/cinepick/run.sh : Private Cinema's choices (src/core/cinepick.c): the stars of a taste, the moods, the reasons
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
cc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Werror -Wno-unused-parameter -O2 -g ${SB_ASAN:+-fsanitize=address,undefined} \
  -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$ROOT/tests/cinepick/test_cinepick.c" "$ROOT/src/core/cinepick.c" -o "$ROOT/build/cinepick_test"
"$ROOT/build/cinepick_test"
