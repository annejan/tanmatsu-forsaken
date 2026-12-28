#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# tpk_raster against the rasteriser of tanmatsu-descent3 that it came from: the same pictures, and the price of each.
#   D3=<tanmatsu-descent3> KIT=<tanmatsu-port-kit> OUT=<folder> CORE=1 tools/raster/run.sh <random lists> frame*.cap
# The frames are Descent 3's own (D3_DRAW_CAPTURE=<every>), so they are not in this repository.
set -e
here=$(cd "$(dirname "$0")" && pwd); random=$1; shift
raster=$KIT/components/tpk_raster; old=$OUT/d3ref; mkdir -p "$old"
for f in d3_raster.cpp d3_raster.h d3_draw.h; do git -C "$D3" show "${REV:-4d2d9e6}:components/descent3/port/plugin/$f" > "$old/$f"; done
cp "$D3/upstream/lib/noinit.h" "$old/"
flags="-std=gnu++17 -w -fsingle-precision-constant -fno-math-errno"
bin=$(ls -d "$HOME"/.espressif/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-
gcc -w -O2 -fno-strict-aliasing -o "$OUT/rvsim" "$D3/tools/rv/rvsim.c" -lm
for mode in one eight; do  # depth ranges in a picture; eight is Descent 3's play build
    def=; [ $mode = one ] || def=-DD3_PLAY
    g++ -m32 -O2 -msse2 -mfpmath=sse -ffp-contract=off $flags $def -I "$old" -I "$raster/include" "$here/same.cpp" \
        "$old/d3_raster.cpp" "$raster/src/tpk_raster.cpp" -o "$OUT/same-$mode"
    echo "== $mode, the PC"; nice taskset -c "${CORE:-1}" "$OUT/same-$mode" "$random" "$@"
    "${bin}g++" -march=rv32imafc_zicsr_zifencei_zaamo_zalrsc_xesploop_xespv2p1 -mabi=ilp32f -O3 $flags -fno-exceptions -fno-rtti \
        -fno-threadsafe-statics -ffunction-sections -nostartfiles -Wl,-Ttext-segment=0x10000000 -Wl,--gc-sections -Wl,-e,_start \
        --specs=nosys.specs $def -I "$old" -I "$raster/include" "$here/price.cpp" "$old/d3_raster.cpp" "$raster/src/tpk_raster.cpp" \
        -o "$OUT/price-$mode.elf"
    "${bin}objdump" -d "$OUT/price-$mode.elf" | grep "esp\." > "$OUT/pie-$mode.txt"
    mkdir -p "$OUT/sim"
    for f; do (cd "$OUT/sim" && RVSIM_PIE="$OUT/pie-$mode.txt" nice taskset -c "${CORE:-1}" "$OUT/rvsim" "$OUT/price-$mode.elf" "$f"); done > "$OUT/price-$mode.txt"
    echo "== $mode, the simulator"; python3 - "$OUT/price-$mode.txt" <<'P'
import sys
sums, tests, after = {}, [], 0
for s in open(sys.argv[1]):
    w = s.split()
    if after: tests.append(int(w[0])); after -= 1
    if s.startswith('C ') and w[1] != 'skip':
        n, l1, inner, l2 = map(int, w[2:6])   # the prices that Descent 3 fitted to the badge
        sums.setdefault(w[1], []).append((1.31 * n + 7 * l1 + 187 * l2) / 360e3)
    if s.startswith('rows that differ'): after = 4
for k, v in sums.items(): print('%-9s %5.2f ms a picture, most %5.2f (%d pictures)' % (k, sum(v) / len(v), max(v), len(v)))
print('rows of the self test that differ: Descent 3 %d, kit %d; pixels that differ: %d' % tuple(sum(tests[i::4]) for i in range(3)))
P
done
