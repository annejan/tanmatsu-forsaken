#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The badge's own port files (components/forsaken/port) on a PC, in 32 bits, with host/port/host.c for the app.
#   ENGINE=work/engine OUT=<folder> [ASAN=1] [KILLTEST=1] [NODECHECK=1] host/port/build.sh     (NODECHECK: the enemies' table of ways, new and old, in the log; KILLTEST: host/port/kill.c, the program is forsaken-kill)
set -u
root=$(cd "$(dirname "$0")/../.." && pwd); port=$root/components/forsaken; kit=${KIT:-$root/port-kit}/components/tpk_raster
: "${ENGINE:?}" "${OUT:?}"
S="${OPT:--O2}"; [ -n "${ASAN:-}" ] && S="-O1 -fsanitize=address,undefined -fno-sanitize=alignment,shift -fsanitize-recover=all -fno-omit-frame-pointer"
F="-m32 -msse2 -mfpmath=sse -g -w $S -fno-strict-aliasing -fsingle-precision-constant -funsigned-char -I$kit/include -I$port/port"
export CFLAGS="$F -std=gnu11 -fcommon -fpermissive -DFLOAT_MATH -DFORSAKEN_PORT -DRENDER_DISABLED -DBSP -DSOUND_SUPPORT -D_GNU_SOURCE
 -include badge_compat.h -Dglob=f_glob -Dglobfree=f_globfree -I$port/shim -I$ENGINE ${NODECHECK:+-DFORSAKEN_NODE_CHECK}"
count="-DCOUNT_HEAP"; wrap="-Wl,--wrap=malloc,--wrap=aligned_alloc,--wrap=calloc,--wrap=realloc,--wrap=free"; [ -n "${ASAN:-}" ] && count= wrap=
export OUT ENGINE; mkdir -p "$OUT"
stamp=$(find "$ENGINE" -maxdepth 1 -name '*.h' -newer "$OUT/forsaken" 2>/dev/null | head -1); [ -n "$stamp" ] && ALL=1; export ALL=${ALL:-}
tr ' ' '\n' < "$root/host/sources.txt" | grep . | xargs -P2 -I{} sh -c '[ -z "$ALL" ] && [ "$OUT/{}.o" -nt "$ENGINE/{}.c" ] && [ "$OUT/{}.o" -nt "$ENGINE/render.h" ] && exit 0
  extra=; [ {} = main ] && extra=-Dmain=forsaken_main
  nice -n 10 gcc $CFLAGS $extra -c "$ENGINE/{}.c" -o "$OUT/{}.o" 2> "$OUT/{}.err" || { echo "FAIL {}"; grep -m3 error "$OUT/{}.err"; exit 1; }' || exit 1
for f in sdl12 parts render run; do gcc $CFLAGS -c "$port/port/$f.c" -o "$OUT/port_$f.o" || exit 1; done
for f in "$port/port/draw.c" "$port/port/f_pack.c" "$port/port/f_sound.c" "$port/port/f_music.c" "$port/port/f_vorbis.c" "$port/port/libc.c" "$port/port/run_at.c" "$root/host/port/host.c"; do gcc $F $count -Wall -std=gnu17 -D_GNU_SOURCE -c "$f" -o "$OUT/port_$(basename "$f" .c).o" || exit 1; done
g++ $F -std=gnu++17 -fno-math-errno -c "$kit/src/tpk_raster.cpp" -o "$OUT/tpk_raster.o" || exit 1
g++ -m32 $S $wrap -o "$OUT/forsaken" "$OUT"/*.o -lm -lpthread
if [ -n "${KILLTEST:-}" ]; then
  gcc $CFLAGS -I"$port/port" -c "$root/host/port/kill.c" -o "$OUT/kill.obj" || exit 1
  g++ -m32 $S $wrap -Wl,--wrap=ProcessEnemies,--wrap=HasLevelEnded -o "$OUT/forsaken-kill" "$OUT"/*.o "$OUT/kill.obj" -lm -lpthread
fi
