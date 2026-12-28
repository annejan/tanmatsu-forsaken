#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# The tests that need no game: OUT=<folder> tests/run.sh
set -eu
here=$(cd "$(dirname "$0")" && pwd); : "${OUT:?}"; mkdir -p "$OUT"
flags="-m32 -msse2 -mfpmath=sse -g -O1 -Wall -Wno-unused-function -Wno-unused-result -Wno-misleading-indentation -fsanitize=address,undefined
 -fno-sanitize-recover=all -std=gnu17 -D_GNU_SOURCE -I$here/../components/forsaken/port"
for t in test_sound stress_sound; do
  gcc $flags -o "$OUT/$t" "$here/$t.c" -lm -lpthread
  (cd "$OUT" && "./$t")
done
