#!/usr/bin/env python3
"""Film an area of the private compositor and say where each colour is.

Usage: film-colours.py X Y WIDTH HEIGHT SECONDS HEX...

A line per picture: the milliseconds since the start, then for each colour the
left, top, right and bottom of what shows it, faded or not, or a dash.
"""
import os
import sys
import time

import dbus

x, y, width, height = (int(v) for v in sys.argv[1:5])
seconds = float(sys.argv[5])
colours = [tuple(int(c[i:i + 2], 16) for i in (0, 2, 4)) for c in sys.argv[6:]]
bus = dbus.SessionBus()
shot = dbus.Interface(bus.get_object('org.kde.KWin', '/org/kde/KWin/ScreenShot2'), 'org.kde.KWin.ScreenShot2')
STEP = 8


def shows(pixel, colour):
    # The strongest channel of the colour stands well clear of the others, and
    # those are no further apart than in the colour: an app's orange icon is
    # not a red window.
    main = colour.index(max(colour))
    one, two = (n for n in range(3) if n != main)
    if abs(pixel[one] - pixel[two]) > abs(colour[one] - colour[two]) + 40:
        return False
    return all(pixel[main] - pixel[other] > 40 for other in range(3) if other != main)


start = time.monotonic()
while time.monotonic() - start < seconds:
    read_end, write_end = os.pipe()
    meta = shot.CaptureArea(x, y, width, height, {'native-resolution': False}, dbus.types.UnixFd(write_end))
    os.close(write_end)
    at = round((time.monotonic() - start) * 1000)
    with os.fdopen(read_end, 'rb') as pipe:
        data = pipe.read()
    stride = int(meta['stride'])
    red, blue = (0, 2) if int(meta['format']) in (16, 17, 18) else (2, 0)
    boxes = [None] * len(colours)
    for row in range(0, int(meta['height']), STEP):
        for column in range(0, int(meta['width']), STEP):
            i = row * stride + column * 4
            pixel = data[i + red], data[i + 1], data[i + blue]
            for n, colour in enumerate(colours):
                if shows(pixel, colour):
                    b = boxes[n]
                    boxes[n] = (column, row, column, row) if b is None else (
                        min(b[0], column), min(b[1], row), max(b[2], column), max(b[3], row))
    print(at, *('-' if b is None else ','.join(map(str, b)) for b in boxes), flush=True)
