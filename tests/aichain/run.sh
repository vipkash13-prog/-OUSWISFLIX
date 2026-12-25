#!/bin/bash
# the AI chain after Gemini (core/aichain.c), driven with made-up answers (no network): tests/aichain/run.sh
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"; mkdir -p "$ROOT/build/aichain"
printf '#define SB_GEMINI_BASE "x"\nstatic const unsigned char SBK_GROQ_API_KEY[]={0},SBK_GROQ_API_KEY_PAD[32]={0};\n#define SBK_GROQ_API_KEY_LEN 0\n' > "$ROOT/build/aichain/sbkeys.h"
cc -std=c11 -D_GNU_SOURCE -Wall -Wextra -Wno-unused-parameter -Wno-misleading-indentation -Wno-format-truncation -Werror -O1 -g ${SB_ASAN:+-fsanitize=address,undefined} -I"$ROOT/build/aichain" -I"$ROOT/src" -I"$ROOT/third_party/cjson" -I"$ROOT/tests/profiles/stub" \
  "$ROOT/tests/aichain/test_aichain.c" "$ROOT/third_party/cjson/cJSON.c" -lm -lpthread -o "$ROOT/build/aichain_test"
"$ROOT/build/aichain_test"
