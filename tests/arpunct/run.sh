#!/bin/bash
# OUSWISFLIX: the Arabic subtitle's punctuation, on the build machine
set -e; cd "$(dirname "$0")/../.."; o=$(mktemp -d)
gcc -std=c11 -Wall -Wextra -fsanitize=address,undefined -g -I src tests/arpunct/test.c src/core/arpunct.c -o "$o/t" && "$o/t"; rm -rf "$o"
