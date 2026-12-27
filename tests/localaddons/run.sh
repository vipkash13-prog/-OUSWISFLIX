#!/bin/bash
# tests/localaddons/run.sh : a guest's addons kept on the TV (core/localaddons.c), with stand-ins for the store and the network
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build"
cc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter -g -fsanitize=address,undefined -I"$ROOT/src" -I"$ROOT/third_party/cjson" "$ROOT/tests/localaddons/test.c" "$ROOT/third_party/cjson/cJSON.c" -lpthread -o "$ROOT/build/localaddons_test"
"$ROOT/build/localaddons_test"
