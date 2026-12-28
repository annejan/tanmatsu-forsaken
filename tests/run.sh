#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# The tests that need no game: OUT=<folder> tests/run.sh
set -eu
here=$(cd "$(dirname "$0")" && pwd); : "${OUT:?}"; mkdir -p "$OUT"
flags="-m32 -msse2 -mfpmath=sse -g -O1 -Wall -Wno-unused-function -Wno-unused-result -Wno-misleading-indentation -fsanitize=address,undefined
 -fno-sanitize-recover=all -std=gnu17 -D_GNU_SOURCE -I$here/../components/forsaken/port"
p=$OUT/pack; rm -rf "$p"; mkdir -p "$p/data/a" "$p/data/b" "$p/bad"
python3 - "$p" <<'E2'
import os, random, sys
random.seed(3)
for i in range(40):
    n = 0 if i == 7 else random.choice([1, 511, 512, 513, 4096, 9000, 16384, 16385, 70001])
    open(f"{sys.argv[1]}/data/{'a' if i % 3 else 'b'}/f{i}.mx", "wb").write(random.randbytes(n))
open(f"{sys.argv[1]}/bad/data.fpk", "wb").write(b"FPK1" + b"\xff" * 600)
E2
python3 "$here/../tools/mkpack.py" "$p" "$p/data.fpk"
gcc $flags -o "$OUT/test_pack" "$here/test_pack.c" -lpthread && (cd "$p" && ../test_pack)
for t in test_sound stress_sound; do
  gcc $flags -o "$OUT/$t" "$here/$t.c" -lm -lpthread
  (cd "$OUT" && "./$t")
done
