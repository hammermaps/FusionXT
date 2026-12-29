#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""A hall with a flat wagon on a track, to test who rides along.

usage: make.py [output.map]

In the game: entity_fire train   starts the wagon, again stops it.
             entity_fire gather  calls the team onto it and then starts it.
             entity_fire liftgather  the same for the lift beside the track.
"""

import sys
from pathlib import Path

HALF_X, HALF_Y, HEIGHT, T = 1536, 320, 256, 16
FLOOR, WALL, MARK = "DEV_256_GR_032X", "DEV_064_GR_032X", "DEV_064_OR_032X"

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
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "train_test.map")
    world = [box((-HALF_X, -HALF_Y, -T), (HALF_X, HALF_Y, 0), FLOOR),
             box((-HALF_X, -HALF_Y, HEIGHT), (HALF_X, HALF_Y, HEIGHT + T), WALL),
             box((-HALF_X - T, -HALF_Y, 0), (-HALF_X, HALF_Y, HEIGHT), WALL),
             box((HALF_X, -HALF_Y, 0), (HALF_X + T, HALF_Y, HEIGHT), WALL),
             box((-HALF_X, -HALF_Y - T, 0), (HALF_X, -HALF_Y, HEIGHT), WALL),
             box((-HALF_X, HALF_Y, 0), (HALF_X, HALF_Y + T, HEIGHT), WALL)]

    entities = [entity("info_player_start", origin="-1100 -200 37", angles="0 0 0")]
    for x in range(-1280, 1281, 512):
        entities.append(entity("light", origin=vector((x, 0, HEIGHT - 32)), _light="255 244 230 500"))
    for x in range(-1280, 1281, 256):
        entities.append(entity("info_node", origin=vector((x, -200, 24))))

    # the wagon: a floor of 384 by 192, built around the origin brush at its start
    wagon = [box((-1192, -96, 8), (-808, 96, 16), MARK), box((-1008, -8, 8), (-992, 8, 24), "ORIGIN")]
    entities.append(entity("func_tracktrain", wagon, targetname="train", target="stop1", speed="120",
                           startspeed="0", wheels="256", height="4", sounds="0"))
    # calls the team onto the wagon and starts it when all are there
    zone = [box((-1192, -96, 16), (-808, 96, 112), "AAATRIGGER")]
    entities.append(entity("trigger_team_gather", zone, targetname="gather", target="train", timeout="20",
                           spawnflags="16", message="Waiting for the team"))
    # a lift beside the track, up and down again with entity_fire lift
    plate = [box((1100, 112, 0), (1292, 304, 16), MARK)]
    entities.append(entity("func_train", plate, targetname="lift", target="low", speed="60", sounds="0"))
    for name, after, z in (("low", "high", 8), ("high", "low", 136)):
        entities.append(entity("path_corner", targetname=name, target=after, origin=vector((1196, 208, z)), spawnflags="1"))
    zone = [box((1100, 112, 16), (1292, 304, 112), "AAATRIGGER")]
    entities.append(entity("trigger_team_gather", zone, targetname="liftgather", target="lift", timeout="20", spawnflags="16"))
    stops = (-1000, -600, 0, 600, 1000)
    for i, x in enumerate(stops):
        keys = {"targetname": "stop%d" % (i + 1), "origin": vector((x, 0, 12))}
        if i + 1 < len(stops):
            keys["target"] = "stop%d" % (i + 2)
        entities.append(entity("path_track", **keys))

    worldspawn = entity("worldspawn", world, mapversion="220", _format="pxwm", ai_extensions="1", wad="develops.wad;zhlt.wad",
                        maxrange="4096")
    out.write_text("\n".join([worldspawn] + entities) + "\n", encoding="latin-1")


if __name__ == "__main__":
    main()
