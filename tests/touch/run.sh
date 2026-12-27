#!/bin/bash
# tests/touch/run.sh : the phone's gestures (src/mobile/touch.c): taps, double taps, long presses, drags, flings, two fingers
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
cc -std=c11 -DSB_MOBILE=1 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -I"$ROOT/src" "$ROOT/tests/touch/test_touch.c" "$ROOT/src/mobile/touch.c" -lm -o "$ROOT/build/touch_test"
"$ROOT/build/touch_test"
