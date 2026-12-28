#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The badge's own port (components/forsaken/port, tpk_raster with its vector instructions) with the badge's compiler, for
# the simulator of the badge's processor in a tanmatsu-lba2 checkout beside this one. One core takes all the work;
# tools/rvframe.py makes pictures a second from it.   ENGINE=work/engine OUT=<folder> tools/rvport.sh
set -u
here=$(cd "$(dirname "$0")/.." && pwd); sim=${SIM:-$here/../tanmatsu-lba2/tools}; port=$here/components/forsaken
kit=${KIT:-$here/port-kit}/components/tpk_raster
: "${ENGINE:?}" "${OUT:?}"
T=$(ls -d "${IDF_TOOLS_PATH:-$HOME/.espressif}"/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-
arch="-march=rv32imafc_zicsr_zifencei -mabi=ilp32f"
fast="-march=rv32imafc_zicsr_zifencei_zaamo_zalrsc_xesploop_xespv2p1 -mabi=ilp32f"
export CC="${T}gcc" ENGINE OUT
all="$arch -g -w -O2 -ffunction-sections -fdata-sections -fno-strict-aliasing -fsingle-precision-constant -funsigned-char -D_GNU_SOURCE -I$kit/include -I$port/port ${DEFS:-}"
export CFLAGS="$all -std=gnu11 -fcommon -fpermissive -include $port/shim/badge_compat.h -DFLOAT_MATH -DFORSAKEN_PORT -DRENDER_DISABLED -DBSP
 -DSOUND_SUPPORT -I$port/shim -I$ENGINE"
mkdir -p "$OUT"
tr ' ' '\n' < "$here/host/sources.txt" | grep . | xargs -P2 -I{} sh -c '[ "$OUT/{}.o" -nt "$ENGINE/{}.c" ] && [ "$OUT/{}.o" -nt "$ENGINE/render.h" ] && exit 0
  extra=; [ {} = main ] && extra=-Dmain=forsaken_main
  nice -n 10 $CC $CFLAGS $extra -c "$ENGINE/{}.c" -o "$OUT/{}.o" 2> "$OUT/{}.err" || echo "FAIL {}"'
for f in "$port"/port/{sdl12,parts,render,run}.c "$here/host/badge_libc.c"; do $CC $CFLAGS -c "$f" -o "$OUT/port_$(basename "$f" .c).o" || exit 1; done
for f in "$port/port/draw.c" "$here/host/port/host.c"; do $CC $all -std=gnu17 -c "$f" -o "$OUT/port_$(basename "$f" .c).o" || exit 1; done
for f in f_sound f_music f_vorbis f_pack; do $CC $all -std=gnu17 -c "$port/port/$f.c" -o "$OUT/port_$f.o" || exit 1; done
"${T}g++" $fast -std=gnu++17 -g -O3 -w -fsingle-precision-constant -fno-math-errno -fno-exceptions -fno-rtti -fno-threadsafe-statics -ffunction-sections \
  -I"$kit/include" -c "$kit/src/tpk_raster.cpp" -o "$OUT/tpk_raster.o" || exit 1
$CC $arch -O2 -w -c "$sim/rvsys.c" -o "$OUT/rvsys.o" || exit 1
"${T}g++" $fast -nostartfiles -Wl,--gc-sections -Wl,-Ttext-segment=0x10000000 -Wl,-e,_start -Wl,--unresolved-symbols=ignore-all \
  -Wl,--wrap=tpk_raster_draw,--wrap=draw_object,--wrap=draw_2d_object,--wrap=f_sound_there -o "$OUT/forsaken" "$OUT"/*.o -lm 2> "$OUT/link.err" || { tail -5 "$OUT/link.err"; exit 1; }
"${T}size" "$OUT/forsaken"; "${T}nm" -u "$OUT/forsaken" | tr '\n' ' '
"${T}objdump" -d "$OUT/forsaken" | grep "esp\." > "$OUT/pie.txt"
