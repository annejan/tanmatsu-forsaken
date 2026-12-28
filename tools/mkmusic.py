#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""The music of Forsaken Remastered for the badge: mkmusic.py <folder with its .ogg files> <mapInfo.txt> <new folder music>

mapInfo.txt is defs/mapInfo.txt in ForsakenEX.kpf: it says which mission plays which track. Each track becomes
trackNN.ogg at 22050 Hz, which halves the badge's work, without pictures and texts. Needs ffmpeg with libvorbis.
The result is the owner's game data: never commit or publish it."""
import os, re, subprocess, sys

source, maps, out = sys.argv[1:4]
os.makedirs(out, exist_ok=True)
levels = re.findall(r'filename\s+"([^"]+)"\s+musictrack\s+(\d+)', open(maps, encoding="latin-1").read())
if not levels:
    sys.exit(f"no musictrack in {maps}")
have = {}
for name in sorted(os.listdir(source)):
    m = re.match(r"(\d+)_.*\.ogg$", name, re.I)
    if m:
        have[int(m[1])] = os.path.join(source, name)
total = 0
for track in sorted({int(t) for _, t in levels}):
    if track not in have:
        print(f"track {track} is not there")
        continue
    to = os.path.join(out, f"track{track:02}.ogg")
    subprocess.run(["ffmpeg", "-v", "error", "-y", "-threads", "2", "-i", "file:" + have[track], "-vn", "-map_metadata", "-1", "-map", "0:a:0",
                    "-ar", "22050", "-ac", "2", "-c:a", "libvorbis", "-q:a", "3", "-f", "ogg", "file:" + to], check=True)
    total += os.path.getsize(to)
with open(os.path.join(out, "levels.txt"), "w", newline="\n") as f:
    f.writelines(f"{name.lower()} {track}\n" for name, track in levels if int(track) in have)
print(f"{out}: {len(levels)} missions and arenas, {total / 1e6:.1f} MB")
