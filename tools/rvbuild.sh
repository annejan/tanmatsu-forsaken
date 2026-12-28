#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
# The engine and host/ with the badge's compiler, for the simulator of the badge's processor in a tanmatsu-lba2
# checkout beside this one (tools/rvsim.c, tools/rvsys.c). ENGINE = the engine's source, OUT = a build folder.
set -u
here=$(cd "$(dirname "$0")/.." && pwd); sim=${SIM:-$here/../tanmatsu-lba2/tools}
: "${ENGINE:?}" "${OUT:?}"
T=$(ls -d "${IDF_TOOLS_PATH:-$HOME/.espressif}"/tools/riscv32-esp-elf/esp-15*/riscv32-esp-elf/bin | tail -1)/riscv32-esp-elf-
export CC="${T}gcc" ENGINE OUT
export CFLAGS="-march=rv32imafc_zicsr_zifencei -mabi=ilp32f -std=gnu11 -fcommon -fpermissive -w -g ${OPT:--O2} -ffunction-sections
 -fdata-sections -fno-strict-aliasing -fsingle-precision-constant ${DEFS:-} -include badge_compat.h -DRENDER_DISABLED -DBSP -DSOUND_SUPPORT -D_GNU_SOURCE -DNO_COUNT -DHOST_ASAN -I$here/host/stubinc
 -I$here/tools/rvinc -I$sim/rvinc -I$ENGINE -I$here/../tanmatsu-descent2/components/dxx/shim"
mkdir -p "$OUT"; rm -f "$OUT"/*.o
tr ' ' '\n' < "$here/host/sources.txt" | grep . | xargs -P2 -I{} sh -c 'nice -n 10 $CC $CFLAGS -c "$ENGINE/{}.c" -o "$OUT/{}.o" 2> "$OUT/{}.err" || echo "FAIL {}"'
for f in "$here"/host/*.c; do $CC $CFLAGS -c "$f" -o "$OUT/host_$(basename "$f" .c).o" 2> "$OUT/host.err" || { echo "FAIL $f"; head -5 "$OUT/host.err"; }; done
$CC -march=rv32imafc_zicsr_zifencei -mabi=ilp32f -O2 -w -c "$sim/rvsys.c" -o "$OUT/rvsys.o" || exit 1
LD=$CC march=rv32imafc_zicsr_zifencei
if [ -n "${D3:-}" ]; then # draw with the rasteriser of a tanmatsu-descent3 checkout (DEFS=-DD3RAS)
  LD=${T}g++ march=rv32imafc_zicsr_zifencei_zaamo_zalrsc_xesploop_xespv2p1
  for f in "$here/host/d3ras.cpp" "$D3/components/descent3/port/plugin/d3_raster.cpp"; do
    $LD -march=$march -mabi=ilp32f -std=gnu++17 -g -O3 -w -fsingle-precision-constant -fno-math-errno -fno-exceptions -fno-rtti -fno-threadsafe-statics \
      -ffunction-sections -DD3_PLAY -DD3_NOINIT= -I"$here/tools/d3inc" -I"$D3/components/descent3/port/plugin" -c "$f" -o "$OUT/$(basename "$f" .cpp).o" || exit 1
  done
fi
$LD -march=$march -mabi=ilp32f -nostartfiles -Wl,--gc-sections -Wl,-Ttext-segment=0x10000000 -Wl,-e,_start -Wl,-Map="$OUT/map" -Wl,--unresolved-symbols=ignore-all \
  -o "$OUT/forsaken" "$OUT"/*.o -lm 2> "$OUT/link.err"; "${T}size" "$OUT/forsaken"; "${T}nm" -u "$OUT/forsaken" | tr '\n' ' '

[ -z "${D3:-}" ] || "${T}objdump" -d "$OUT/forsaken" | grep "esp\." > "$OUT/pie.txt"
