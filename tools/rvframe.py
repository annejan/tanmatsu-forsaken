#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""Pictures a second of the finished port, from the simulator's turn files: rvframe.py <x.t> ...

Three parts of each picture: the game, the triangles (both on core 0 only) and the bands (both cores share them). Prices
as in rvsum.py. Core 1 draws the picture before while core 0 makes the next one; then both take the bands that are left.
Sharing the memory makes the bands 1.46 times and core 0's own part 1.14 times as long (measured in Descent 3)."""
import os, sys
LINE = float(os.environ.get("LINE", 187))
def ms(n, l1, l2, c1, c2): return (1.31 * n + 7 * (l1 + c1) + LINE * (l2 + c2)) / 360e3
def pick(a, p): return sorted(a)[min(len(a) - 1, int(p * len(a)))]
print(f"{'':10} pictures      game   triangles       bands  a picture     a second   (each: middle, slowest tenth)")
for path in sys.argv[1:]:
    rows = []
    for line in open(path):
        head, bands, tri = line.split("|")
        whole, b, t = ms(*map(int, head.split()[-5:])), ms(*map(int, bands.split())), ms(*map(int, tri.split()))
        rows.append((whole - b - t, t, b))
    rows = rows[12:]  # the load, and the first pictures of a texture
    if len(rows) < 20: print(path, "too short"); continue
    whole = []
    for (_, _, before), (g, t, _) in zip(rows, rows[1:]):
        own, bands = 1.14 * (g + t), 1.46 * before
        whole.append(own + max(0, bands - own) / 2 * 1.05)
    cols = [[r[k] for r in rows] for k in range(3)] + [whole]
    print(f"{os.path.basename(path):10} {len(rows):8}", *(f"{pick(c, .5):6.1f}{pick(c, .9):5.1f}" for c in cols), f"  {1000 / pick(whole, .5):5.1f}{1000 / pick(whole, .9):5.1f}")
