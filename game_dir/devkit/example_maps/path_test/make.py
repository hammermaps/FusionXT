#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""A hall without info_node to test the path finding of monsters: a pocket and a zigzag of low walls.

usage: make.py [output.map]

The walls are low, so that everybody sees each other and only the way is hard to find.
"""

import sys
from pathlib import Path

HALF, HEIGHT, T = 768, 192, 16
FLOOR, WALL, MARK = "DEV_256_GR_032X", "DEV_064_GR_032X", "DEV_064_OR_032X"
LOW = 40	# higher than a step, lower than the eyes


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
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "path_test.map")
    world = [box((-HALF, -HALF, -T), (HALF, HALF, 0), FLOOR),
             box((-HALF, -HALF, HEIGHT), (HALF, HALF, HEIGHT + T), WALL),
             box((-HALF - T, -HALF, 0), (-HALF, HALF, HEIGHT), WALL),
             box((HALF, -HALF, 0), (HALF + T, HALF, HEIGHT), WALL),
             box((-HALF, -HALF - T, 0), (HALF, -HALF, HEIGHT), WALL),
             box((-HALF, HALF, 0), (HALF, HALF + T, HEIGHT), WALL),
             # a pocket, open away from the start
             box((-640, 0, 0), (-256, 32, LOW), MARK),
             box((-640, 32, 0), (-608, 320, LOW), MARK),
             box((-288, 32, 0), (-256, 320, LOW), MARK),
             # a zigzag: the gaps are at alternating ends
             box((0, 256, 0), (HALF - 128, 288, LOW), MARK),
             box((128, 0, 0), (HALF, 32, LOW), MARK),
             box((0, 32, 0), (32, 256, LOW), MARK)]

    entities = [entity("info_player_start", origin="0 -512 37", angles="0 90 0")]
    for x in (-512, 0, 512):
        for y in (-512, 0, 512):
            entities.append(entity("light", origin=vector((x, y, HEIGHT - 32)), _light="255 244 230 500"))

    worldspawn = entity("worldspawn", world, mapversion="220", _format="pxwm", wad="develops.wad;zhlt.wad", maxrange="4096")
    out.write_text("\n".join([worldspawn] + entities) + "\n", encoding="latin-1")


if __name__ == "__main__":
    main()
