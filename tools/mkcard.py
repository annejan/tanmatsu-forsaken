#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""The folder "forsaken" for the SD card, from your own copy of Forsaken Remastered:

    python3 tools/mkcard.py <the game's folder, or GOG's installer for Linux> [new folder, "card" when not given]

It looks for ForsakenEX.kpf and the music (*.ogg) there, runs mkdata.py, mkpack.py and mkmusic.py, and leaves
<new folder>/forsaken with data.fpk and music. It changes nothing in the game's folder. Needs Python 3 with Pillow and the
font DejaVu Sans Mono Bold; the music needs ffmpeg too, and without it the game has no music. The result is your game
data: do not publish it."""
import os, re, shutil, subprocess, sys, tempfile, zipfile

if len(sys.argv) not in (2, 3):
    sys.exit(__doc__)
game, out = sys.argv[1], os.path.join(sys.argv[2] if len(sys.argv) == 3 else "card", "forsaken")
here = os.path.dirname(os.path.abspath(__file__))
if os.path.exists(out):
    sys.exit(f"{out} is there already: take another folder, or remove it")
try:
    import PIL.ImageFont  # noqa: F401  mkdata.py needs it; say so before the long work
except ImportError:
    sys.exit("Pillow is not there: python3 -m pip install Pillow")


def step(tool, *args):
    if subprocess.run([sys.executable, "-I", os.path.join(here, tool), *args]).returncode:
        sys.exit(f"{tool} stopped, see above")


def is_music(name):
    return re.match(r"\d+_.*\.ogg$", name, re.I)


# About 700 MB for the time of the work, beside the result and not in the system's folder for temporary files
with tempfile.TemporaryDirectory(prefix="forsaken-", dir=os.getcwd()) as work:
    if os.path.isfile(game) and not game.lower().endswith(".kpf"):
        if not zipfile.is_zipfile(game):
            sys.exit(f"{game} is no folder and no installer for Linux: install the game, and give its folder")
        with zipfile.ZipFile(game) as z:
            for i in z.infolist():
                name = i.filename.rsplit("/", 1)[-1]
                if name.lower() == "forsakenex.kpf" or is_music(name):
                    with z.open(i) as f, open(os.path.join(work, name), "wb") as g:
                        shutil.copyfileobj(f, g)
        game = work
    kpf, music = game if os.path.isfile(game) else None, None
    for base, _, names in os.walk(game):
        for n in names:
            if n.lower() == "forsakenex.kpf":
                kpf = os.path.join(base, n)
            elif is_music(n):
                music = base
    if not kpf:
        sys.exit(f"No ForsakenEX.kpf in {game}")
    print(f"Unpacking {kpf}", flush=True)
    with zipfile.ZipFile(kpf) as z:
        z.extractall(os.path.join(work, "kpf"))
    step("mkdata.py", os.path.join(work, "kpf"), os.path.join(work, "game"))
    os.makedirs(out)
    step("mkpack.py", os.path.join(work, "game"), os.path.join(out, "data.fpk"))
    if not music:
        print("No music there: the game will have none")
    elif not shutil.which("ffmpeg"):
        print("ffmpeg is not there: the game will have no music")
    else:
        step("mkmusic.py", music, os.path.join(work, "kpf", "defs", "mapInfo.txt"), os.path.join(out, "music"))
print(f"Ready. Copy the folder {out} to the SD card, not into another folder.")
