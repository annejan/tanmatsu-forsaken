#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
"""Draws the app's icons: a hoverbike seen from behind, on two jets, in a round tunnel with light at its end. Drawn from
nothing: no picture of the game.

    tools/mkicon.py            # writes metadata/icon16.png, icon32.png, icon64.png
"""
import os

from PIL import Image, ImageDraw

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "metadata")
BIG = 512  # drawn large, then scaled down
BACK, WALL, LIGHT = (14, 10, 22), (74, 44, 92), (255, 176, 60)
BIKE, EDGE, JET, CORE = (28, 34, 48), (120, 220, 235), (70, 170, 255), (235, 250, 255)


def disc(d, x, y, r, **k):
    d.ellipse((x - r, y - r, x + r, y + r), **k)


def draw(size):
    im = Image.new("RGB", (BIG, BIG), BACK)
    d = ImageDraw.Draw(im)
    line = {16: 32, 32: 20, 64: 14}[size]
    for r in {16: (250,), 32: (250, 196), 64: (250, 206, 166)}[size]:  # fewer rings in the small icons
        disc(d, 256, 226, r, outline=WALL, width=line)
    disc(d, 256, 190, 112, fill=LIGHT)
    # The bike: rider, body and two arms with a jet at each end
    d.polygon([(256, 128), (318, 210), (340, 330), (172, 330), (194, 210)], fill=BIKE)
    d.polygon([(172, 262), (340, 262), (480, 330), (480, 384), (32, 384), (32, 330)], fill=BIKE)
    d.line([(32, 330), (172, 262), (194, 210), (256, 128), (318, 210), (340, 262), (480, 330)], fill=EDGE, width=line, joint="curve")
    for x in (96, 416):
        disc(d, x, 372, 78, fill=BIKE, outline=EDGE, width=line)
        disc(d, x, 372, 48, fill=JET)
        disc(d, x, 372, 22, fill=CORE)
    return im.resize((size, size), Image.BOX)


for size in (16, 32, 64):
    draw(size).save(os.path.join(OUT, "icon%d.png" % size), optimize=True)
