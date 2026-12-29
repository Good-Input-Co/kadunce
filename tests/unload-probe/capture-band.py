#!/usr/bin/env python3
"""Photograph a band of the private compositor and print how much of it is one colour.

Usage: capture-band.py X Y WIDTH HEIGHT RRGGBB [SECONDS]
Prints the fraction of pixels within a small tolerance of the colour; given
seconds, the largest of the photographs taken in that time.
"""
import os
import sys
import time

import dbus

x, y, width, height = (int(v) for v in sys.argv[1:5])
target = tuple(int(sys.argv[5][i:i + 2], 16) for i in (0, 2, 4))
bus = dbus.SessionBus()
shot = dbus.Interface(bus.get_object('org.kde.KWin', '/org/kde/KWin/ScreenShot2'),
                      'org.kde.KWin.ScreenShot2')


def photograph():
    read_end, write_end = os.pipe()
    meta = shot.CaptureArea(x, y, width, height, {'native-resolution': False},
                            dbus.types.UnixFd(write_end))
    os.close(write_end)
    data = bytearray()
    with os.fdopen(read_end, 'rb') as pipe:
        while chunk := pipe.read(1 << 16):
            data += chunk
    return meta, data


def share(meta, data):
    w, h, stride = int(meta['width']), int(meta['height']), int(meta['stride'])
    # QImage's RGBX8888, RGBA8888 and its premultiplied kind, from KWin 6.8, keep red first; earlier KWin kept blue first.
    red, blue = (0, 2) if int(meta['format']) in (16, 17, 18) else (2, 0)
    matches = 0
    for row in range(h):
        base = row * stride
        for col in range(w):
            r, g, b = (data[base + col * 4 + i] for i in (red, 1, blue))
            if abs(r - target[0]) <= 6 and abs(g - target[1]) <= 6 and abs(b - target[2]) <= 6:
                matches += 1
    return matches / (w * h)


photographs = [photograph()]
until = time.monotonic() + (float(sys.argv[6]) if len(sys.argv) > 6 else 0.0)
while time.monotonic() < until:
    time.sleep(0.05)
    photographs.append(photograph())
print(f'{max(share(*each) for each in photographs):.3f}')
