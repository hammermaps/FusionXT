#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Three rooms to test followers: a shaft to crawl through and a barrier to jump over.

usage: make.py [output.map]

In the game: use the guards, then walk north: crouch through the shaft, jump the barrier.
"""

import sys
from pathlib import Path

HALF, HEIGHT, T = 320, 192, 16
FLOOR, WALL, MARK = "DEV_256_GR_032X", "DEV_064_GR_032X", "DEV_064_OR_032X"
SHAFT_Y, SHAFT_HALF, SHAFT_HEIGHT = -256, 32, 48
BARRIER_Y, BARRIER_HEIGHT = 240, 40
START, END = -768, 768


def vector(values):
    return " ".join("%d" % v for v in values)


def box(low, high, texture):
    x0, y0, z0 = low
    x1, y1, z1 = high
    faces = (((x0, y0, z0), (x0, y1, z0), (x0, y0, z1), "[ 0 1 0 0 ] [ 0 0 -1 0 ]"),
             ((x1, y0, z0), (x1, y0, z1), (x1, y1, z0), "[ 0 1 0 0 ] [ 0 0 -1 0 ]"),
             ((x0, y0, z0), (x0, y0, z1), (x1, y0, z0), "[ 1 0 0 0 ] [ 0 0 -1 0 ]"),
             ((x0, y1, z0), (x1, y1, z0), (x0, y1, z1), "[ 1 0 0 0 ] [ 0 0 -1 0 ]"),
             ((x0, y0, z0), (x1, y0, z0), (x0, y1, z0), "[ 1 0 0 0 ] [ 0 -1 0 0 ]"),
             ((x0, y0, z1), (x0, y1, z1), (x1, y0, z1), "[ 1 0 0 0 ] [ 0 -1 0 0 ]"))
    return "{\n%s\n}" % "\n".join("( %s ) ( %s ) ( %s ) %s %s 0 1 1" % (vector(a), vector(b), vector(c), texture, axes)
                                  for a, b, c, axes in faces)


def entity(classname, brushes=(), **keys):
    lines = ['"classname" "%s"' % classname] + ['"%s" "%s"' % item for item in keys.items()]
    return "{\n%s\n}" % "\n".join(lines + list(brushes))


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "follow_test.map")
    world = [box((-HALF, START, -T), (HALF, END, 0), FLOOR),
             box((-HALF, START, HEIGHT), (HALF, END, HEIGHT + T), WALL),
             box((-HALF - T, START, 0), (-HALF, END, HEIGHT), WALL),
             box((HALF, START, 0), (HALF + T, END, HEIGHT), WALL),
             box((-HALF, START - T, 0), (HALF, START, HEIGHT), WALL),
             box((-HALF, END, 0), (HALF, END + T, HEIGHT), WALL),
             # the wall with the shaft
             box((-HALF, SHAFT_Y, 0), (-SHAFT_HALF, SHAFT_Y + 64, HEIGHT), WALL),
             box((SHAFT_HALF, SHAFT_Y, 0), (HALF, SHAFT_Y + 64, HEIGHT), WALL),
             box((-SHAFT_HALF, SHAFT_Y, SHAFT_HEIGHT), (SHAFT_HALF, SHAFT_Y + 64, HEIGHT), MARK),
             box((-HALF, BARRIER_Y, 0), (HALF, BARRIER_Y + 16, BARRIER_HEIGHT), MARK)]

    entities = [entity("info_player_start", origin="0 -512 37", angles="0 90 0")]
    for y in (-576, -384, 0, 384, 640):
        entities.append(entity("light", origin=vector((0, y, HEIGHT - 32)), _light="255 244 230 420"))
    for y in (-640, -448, -96, 96, 384, 576):
        for x in (-192, 0, 192):
            entities.append(entity("info_node", origin=vector((x, y, 24))))

    worldspawn = entity("worldspawn", world, mapversion="220", _format="pxwm", ai_extensions="1", wad="develops.wad;zhlt.wad",
                        maxrange="4096")
    out.write_text("\n".join([worldspawn] + entities) + "\n", encoding="latin-1")


if __name__ == "__main__":
    main()
