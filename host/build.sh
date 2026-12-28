#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# Build the engine for the PC with 32-bit pointers, a null SDL, no Lua, no
# network. ENGINE = a checkout of ForsakenX/forsaken, OUT = a build folder.
# ASAN=1: with address checks.
set -u
here=$(cd "$(dirname "$0")" && pwd)
: "${ENGINE:?}" "${OUT:?}"
S=""; W="-Wl,--wrap=malloc,--wrap=calloc,--wrap=realloc,--wrap=free"
[ -n "${ASAN:-}" ] && S="-fsanitize=address -fsanitize-recover=address -fno-omit-frame-pointer -DHOST_ASAN" W="-fsanitize=address"
CFLAGS="-m32 -std=gnu99 -fcommon -fpermissive -w -g ${OPT:--O2} $S -fno-strict-aliasing
 -DRENDER_DISABLED -DBSP -DSOUND_SUPPORT ${DEFS:-} -I$here/stubinc -I$ENGINE ${SDLINC:--I/usr/include/SDL}"
mkdir -p "$OUT"
export CFLAGS OUT ENGINE
tr ' ' '\n' < "$here/sources.txt" | grep . | xargs -P2 -I{} sh -c \
  '[ -z "${ALL:-}" ] && [ "$OUT/{}.o" -nt "$ENGINE/{}.c" ] && exit 0; nice -n 10 gcc $CFLAGS -c "$ENGINE/{}.c" -o "$OUT/{}.o" 2> "$OUT/{}.err" || { echo "FAIL {}"; exit 1; }' || exit 1
for f in "$here"/*.c; do gcc $CFLAGS -c "$f" -o "$OUT/host_$(basename "$f" .c).o" || exit 1; done
# D3=<checkout of tanmatsu-descent3>: draw with its rasteriser (needs DEFS=-DD3RAS as well)
LD=gcc
if [ -n "${D3:-}" ]; then
  LD=g++
  for f in "$here/d3ras.cpp" "$D3/components/descent3/port/plugin/d3_raster.cpp"; do
    g++ -m32 -std=gnu++17 -w -g -O2 -DD3_PLAY -DD3_NOINIT= -I"$here/../tools/d3inc" -I"$D3/components/descent3/port/plugin" -c "$f" -o "$OUT/$(basename "$f" .cpp).o" || exit 1
  done
fi
$LD -m32 ${OPT:--O2} $W -o "$OUT/forsaken" "$OUT"/*.o -lm 2> "$OUT/link.err" || { echo "link failed"; grep -o 'undefined reference to .*' "$OUT/link.err" | sort | uniq -c | sort -rn | head -40; grep -v undefined "$OUT/link.err" | grep "multiple\|error" | head; exit 1; }
