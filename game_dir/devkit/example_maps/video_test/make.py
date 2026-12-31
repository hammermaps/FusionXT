#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""A room to try movies: a screen on the wall which plays media/screen_loop.mp4 without end,
and a radio call whose speaker has a movie (window at the top right).

usage: make.py [output.map]

In the game the call starts by itself; "entity_fire call" repeats it, "entity_fire screen"
turns the screen off and on. make.py --texture writes the 256x192 texture of the screen.
"""

import struct
import sys
from pathlib import Path

T = 16
FLOOR, WALL = "DEV_256_GR_032X", "DEV_064_GR_032X"
SCREEN = "movie_screen"


def vector(values):
    return " ".join("%d" % v for v in values)


def box(low, high, texture, offset=(0, 0)):
    x0, y0, z0 = low
    x1, y1, z1 = high
    faces = (((x0, y0, z0), (x0, y1, z0), (x0, y0, z1), "[ 0 -1 0 %d ] [ 0 0 -1 %d ]" % offset),
             ((x1, y0, z0), (x1, y0, z1), (x1, y1, z0), "[ 0 1 0 %d ] [ 0 0 -1 %d ]" % offset),
             ((x0, y0, z0), (x0, y0, z1), (x1, y0, z0), "[ 1 0 0 0 ] [ 0 0 -1 0 ]"),
             ((x0, y1, z0), (x1, y1, z0), (x0, y1, z1), "[ 1 0 0 0 ] [ 0 0 -1 0 ]"),
             ((x0, y0, z0), (x1, y0, z0), (x0, y1, z0), "[ 1 0 0 0 ] [ 0 -1 0 0 ]"),
             ((x0, y0, z1), (x0, y1, z1), (x1, y0, z1), "[ 1 0 0 0 ] [ 0 -1 0 0 ]"))
    return "{\n%s\n}" % "\n".join("( %s ) ( %s ) ( %s ) %s %s 0 1 1" % (vector(a), vector(b), vector(c), texture, axes)
                                  for a, b, c, axes in faces)


def entity(classname, brushes=(), **keys):
    lines = ['"classname" "%s"' % classname] + ['"%s" "%s"' % item for item in keys.items()]
    return "{\n%s\n}" % "\n".join(lines + list(brushes))


def texture(path):
    """a dark picture as TGA, shown while the screen is off"""
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, 256, 192, 24, 0x20)
    path.write_bytes(header + bytes((22, 16, 12)) * (256 * 192))


def main():
    if "--texture" in sys.argv:
        texture(Path(__file__).resolve().parents[3] / "textures" / (SCREEN + ".tga"))
        return
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "video_test.map")
    world = [box((-256, -256, -T), (256, 256, 0), FLOOR), box((-256, -256, 256), (256, 256, 256 + T), WALL),
             box((-256 - T, -256 - T, -T), (-256, 256 + T, 256 + T), WALL), box((256, -256 - T, -T), (256 + T, 256 + T, 256 + T), WALL),
             box((-256, -256 - T, 0), (256, -256, 256), WALL), box((-256, 256, 0), (256, 256 + T, 256), WALL)]
    entities = [
        entity("info_player_start", origin=vector((-96, 0, 37)), angles="0 0 0"),
        entity("light", origin=vector((-64, -128, 208)), _light="255 244 230 220"),
        entity("light", origin=vector((-64, 128, 208)), _light="255 244 230 220"),
        # the screen faces -x; its picture has to start at the upper left corner of that face
        entity("func_screenmovie", [box((248, -128, 32), (256, 128, 224), SCREEN, (128, 224))],
               targetname="screen", movie="screen_loop.mp4", spawnflags="7"),
        entity("game_dialogue", targetname="call", netname="call", spawnflags="1"),
        entity("trigger_auto", target="call", delay="3"),
    ]
    head = entity("worldspawn", world, wad="develops.wad;zhlt.wad", mapversion="220")
    out.write_text("\n".join([head] + entities) + "\n")


if __name__ == "__main__":
    main()
