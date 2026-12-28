#!/usr/bin/env bash
# OUSWISFLIX: core/acctlist.c on the build machine
set -e; d=$(cd "$(dirname "$0")/../.." && pwd); o=$(mktemp -d)
cj=$(ls -d "$d"/third_party/cjson 2>/dev/null || ls -d "$d"/third_party/cJSON)
gcc -O1 -Wall -Wno-misleading-indentation -Werror -I"$d/src" -I"$cj" -o "$o/t" "$d/tests/acctlist/test.c" "$d/src/core/acctlist.c" "$cj/cJSON.c"
"$o/t"; rm -rf "$o"
