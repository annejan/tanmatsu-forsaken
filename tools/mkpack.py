#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""The folder data/ of the game (tools/mkdata.py made it) as one file for the card: mkpack.py <game folder> <data.fpk> [levels...]

With names of levels only those are taken, and the rest of data/ whole. The format is in components/forsaken/port/f_pack.c.
The result is the owner's game data: never commit or publish it."""
import os, struct, sys

folder, out, only = sys.argv[1], sys.argv[2], {s.lower() for s in sys.argv[3:]}
SKIP = (".ksnd",)  # texts about sounds that the engine does not read


def name_hash(s):
    h = 2166136261
    for c in s.lower().encode("latin-1"):
        h = (h ^ c) * 16777619 & 0xffffffff
    return h


files = {}
for top, _, names in os.walk(os.path.join(folder, "data"), followlinks=True):
    for n in names:
        path = os.path.join(top, n)
        name = os.path.relpath(path, folder).replace(os.sep, "/")
        part = name.lower().split("/")
        if n.lower().endswith(SKIP) or (only and part[1] == "levels" and len(part) > 3 and part[2] not in only):
            continue
        h = name_hash(name)
        if h in files:
            sys.exit(f"{name} and {files[h]} have the same hash: change the hash here and in f_pack.c")
        files[h] = path
# The places follow the names, so that the files of one level lie together
head = 12 + 12 * len(files)
at, place = (head + 511) // 512 * 512, {}
for h, path in sorted(files.items(), key=lambda x: x[1].lower()):
    size = os.path.getsize(path)
    place[h] = (at, size)
    at += (size + 511) // 512 * 512
with open(out, "wb") as f:
    f.write(b"FPK1" + struct.pack("<II", len(files), head))
    for h in sorted(files):
        f.write(struct.pack("<III", h, *place[h]))
    for h, path in sorted(files.items(), key=lambda x: x[1].lower()):
        f.write(b"\0" * (place[h][0] - f.tell()))
        with open(path, "rb") as g:
            f.write(g.read())
    f.write(b"\0" * (at - f.tell()))
print(f"{out}: {len(files)} files, {at / 1e6:.1f} MB")
