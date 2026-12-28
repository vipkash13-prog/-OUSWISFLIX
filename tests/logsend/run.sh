#!/bin/bash
# OUSWISFLIX: what leaves the TV with Send to the developer, on the build machine (the card's scrub alone, cut from its file)
set -e; cd "$(dirname "$0")/../.."; o=$(mktemp -d)
{ echo '#include <string.h>'; echo '#include <stddef.h>'; sed -n '/^static int em_ch(char c)/,/^  t\[o\] = 0; }$/p' src/screens/logcard.c; } > "$o/scrub.c"
gcc -std=c11 -Wall -fsanitize=address,undefined -g tests/logsend/test.c "$o/scrub.c" -o "$o/t" && "$o/t"; rm -rf "$o"
