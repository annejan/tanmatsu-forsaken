#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""Finds calls that need the flash chip from tasks with a stack in PSRAM, and code in PSRAM that IRAM code calls.

While the flash chip is read by a command, erased or written, the cache is off: flash and PSRAM do not answer. ESP-IDF
stops with an assert when the calling task has its stack in PSRAM. Code in PSRAM must not run in that time either.

    check-flash-calls.py <objdump of the compiler> application.elf [task function ...]

Calls and addresses of functions taken in the code count as "can call". Calls through tables of pointers in data are not
seen: this finds faults and does not prove that there are none. Ends with 1 when it finds something.
"""
import collections
import os
import re
import struct
import subprocess
import sys
import tempfile

SINK = re.compile(r"^(nvs_\w+|esp_partition_(read|write|erase|mmap|get_sha)\w*|esp_flash_(read|write|erase|get|set)\w*|"
                  r"esp_ota_\w+|spi_flash_mmap\w*|spi_flash_disable_interrupts_caches_and_other_cpu)$")
IRAM = (0x4FF00000, 0x4FFC0000)
PSRAM = (0x48000000, 0x4C000000)

HEAD = re.compile(r"^([0-9a-f]{8}) <(.+)>:$")
CALL = re.compile(r"\t(?:jal|j|call|tail|jalr|b\w+|c\.j\w*)\t.*?\b([0-9a-f]{8}) <([^>+]+)>")
TAKEN = re.compile(r"# ([0-9a-f]{8}) <([^>+]+)>")


def lines_of(objdump, path):
    """The program's code as text, with .f_code: fill_image.py marked it as empty, but left its bytes in the ELF file."""
    elf = bytearray(open(path, "rb").read())
    shoff, = struct.unpack_from("<I", elf, 32)
    shentsize, shnum, shstrndx = struct.unpack_from("<3H", elf, 46)
    names, = struct.unpack_from("<I", elf, shoff + shstrndx * shentsize + 16)
    for i in range(shnum):
        at = shoff + i * shentsize
        name = names + struct.unpack_from("<I", elf, at)[0]
        if elf[name:name + 8] == b".f_code\0":
            struct.pack_into("<I", elf, at + 4, 1)
    with tempfile.NamedTemporaryFile(suffix=".elf", dir=os.path.dirname(os.path.abspath(path))) as f:
        f.write(elf)
        f.flush()
        return subprocess.run([objdump, "-d", "--no-show-raw-insn", f.name], check=True, capture_output=True,
                              text=True).stdout.splitlines()


def read(lines):
    where, edges, here = {}, collections.defaultdict(dict), None
    for line in lines:
        m = HEAD.match(line)
        if m:
            here = m[2]
            where[here] = int(m[1], 16)
            continue
        if here is None:
            continue
        for m in (CALL.search(line), TAKEN.search(line)):
            if m and m[2] != here:
                edges[here].setdefault(m[2], int(m[1], 16))
    return where, edges


def paths(edges, start):
    """The shortest way from start to every sink; a way ends at its first sink."""
    before, todo, found = {start: None}, collections.deque([start]), []
    while todo:
        f = todo.popleft()
        if f != start and SINK.match(f):
            way = []
            while f is not None:
                way.append(f)
                f = before[f]
            found.append(way[::-1])
            continue
        for g in edges.get(f, ()):
            if g not in before:
                before[g] = f
                todo.append(g)
    return found, len(before)


def main():
    where, edges = read(lines_of(sys.argv[1], sys.argv[2]))
    bad = 0
    for task in sys.argv[3:] or ["game_main"]:
        if task not in where:
            sys.exit(f"no function {task} in this program")
        found, reached = paths(edges, task)
        print(f"{task}: {reached} functions reached, {len(found)} ways to the flash chip")
        for way in found:
            print("  " + " > ".join(way))
        bad += len(found)
    crossing = [(f, g) for f in edges if IRAM[0] <= where[f] < IRAM[1]
                for g, at in edges[f].items() if PSRAM[0] <= at < PSRAM[1]]
    print(f"IRAM code that uses code or static data in PSRAM: {len(crossing)}")
    for f, g in crossing:
        print(f"  {f} > {g}")
    sys.exit(1 if bad or crossing else 0)


main()
