# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""Milliseconds a picture from the simulator's turn files: python3 rvsum.py <x.t> ...

Price (tanmatsu-descent3, fitted on the badge): 1.31 cycles an instruction, 7 a miss of the first cache, 187 a line of
PSRAM, at 360 MHz. LBA2's fit has 300 a line: LINE=300. Two cores: the drawing 1.46 times as long beside the game, the
game 1.14 times (measured in Descent 3)."""
import os, sys
LINE = float(os.environ.get("LINE", 187))
def ms(n, l1, l2, c1, c2): return (1.31 * n + 7 * (l1 + c1) + LINE * (l2 + c2)) / 360e3
def pick(a, p): return sorted(a)[min(len(a) - 1, int(p * len(a)))]
every = []
for path in sys.argv[1:]:
    rows = []
    for line in open(path):
        head, draw = line.split("|")[:2]
        whole, d = ms(*map(int, head.split()[-5:])), ms(*map(int, draw.split()))
        rows.append((whole, d, whole - d))
    rows = rows[10:]  # the first ones load
    if len(rows) < 20: print(path, "too short"); continue
    every += rows
    print(os.path.basename(path), len(rows), " ".join(f"{pick([r[k] for r in rows], p):6.1f}" for k in range(3) for p in (.5, .9, .99)))
def out(name, a): print(f"{name:52}", *(f"{pick(a, p):6.1f}" for p in (.5, .9)), " pictures a second", *(f"{1000 / pick(a, p):5.1f}" for p in (.5, .9)))
print(len(every), "pictures; ms median, p90")
out("one core", [r[0] for r in every])
out("game beside drawing, one core each", [max(1.46 * d, 1.14 * g) for _, d, g in every])
out("game, then both cores draw (x1.46, 10% lost)", [g + 1.46 * d / 2 * 1.1 for _, d, g in every])
