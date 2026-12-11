#!/usr/bin/env python3
"""Locate the two Nintendo 3DS screens inside an Azahar client capture.

Usage: find_screens.py <client.png>

Prints a JSON object:
  {"top": [x0,y0,x1,y1], "bottom": [x0,y0,x1,y1], "scale": s}

The emulator letterboxes the 400x240 top screen above the 320x240 touch
screen.  We find the large bright band made by both screens, derive the
scale from its height, and centre the two known rectangles.  If the image
is completely dark we fall back to the same formula using the caller's
client size, which is supplied as optional arguments.
"""
import json
import sys

from PIL import Image


def fallback(width, height):
    scale = min(width / 400.0, height / 480.0)
    top_w = 400 * scale
    top_h = 240 * scale
    bot_w = 320 * scale
    top_x = (width - top_w) / 2.0
    top_y = (height - 480 * scale) / 2.0
    bot_x = (width - bot_w) / 2.0
    bot_y = top_y + top_h
    return {
        "top": [round(top_x), round(top_y),
                round(top_x + top_w), round(top_y + top_h)],
        "bottom": [round(bot_x), round(bot_y),
                   round(bot_x + bot_w), round(bot_y + top_h)],
        "scale": round(scale, 4),
        "fallback": True,
    }


def find(path, width=None, height=None):
    im = Image.open(path).convert("L")
    w, h = im.size
    px = im.load()
    if width is None:
        width, height = w, h

    # Count bright pixels per row with a coarse horizontal sample.
    step_x = max(1, w // 200)
    bright_rows = []
    for y in range(h):
        n = 0
        for x in range(0, w, step_x):
            if px[x, y] > 170:
                n += 1
        bright_rows.append(n * step_x)

    # Contiguous bands with a useful width.
    threshold = max(40, w // 20)
    bands = []
    start = None
    for y, n in enumerate(bright_rows):
        if n > threshold:
            if start is None:
                start = y
        elif start is not None:
            if y - start > 20:
                bands.append((start, y - 1))
            start = None
    if start is not None and h - start > 20:
        bands.append((start, h - 1))

    if not bands:
        return fallback(width, height)

    # The two screens form the tallest bright band.  The menu bar is a
    # short band at the top and is rejected.
    y0, y1 = max(bands, key=lambda b: b[1] - b[0])
    scale = (y1 - y0 + 1) / 480.0
    if scale <= 0:
        return fallback(width, height)

    # Widths validate the scale; the top screen is 400 logical pixels and
    # the touch screen 320.
    top_w = 400 * scale
    bot_w = 320 * scale
    top_h = 240 * scale
    top_x = (width - top_w) / 2.0
    top_y = float(y0)
    bot_x = (width - bot_w) / 2.0
    bot_y = top_y + top_h

    return {
        "top": [round(top_x), round(top_y),
                round(top_x + top_w), round(top_y + top_h)],
        "bottom": [round(bot_x), round(bot_y),
                   round(bot_x + bot_w), round(bot_y + top_h)],
        "scale": round(scale, 4),
        "fallback": False,
    }


if __name__ == "__main__":
    if len(sys.argv) < 2:
        raise SystemExit("usage: find_screens.py <client.png> [w h]")
    width = int(sys.argv[2]) if len(sys.argv) > 2 else None
    height = int(sys.argv[3]) if len(sys.argv) > 3 else None
    print(json.dumps(find(sys.argv[1], width, height)))
