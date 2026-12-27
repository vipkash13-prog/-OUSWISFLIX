#!/usr/bin/env bash
# OUSWISFLIX: core/homeroom.c on the build machine
set -e; d=$(cd "$(dirname "$0")/../.." && pwd); o=$(mktemp -d)
gcc -O1 -Wall -Wno-misleading-indentation -Werror -I"$d/src" -o "$o/t" "$d/tests/homeroom/test.c" "$d/src/core/homeroom.c"
"$o/t"; rm -rf "$o"
