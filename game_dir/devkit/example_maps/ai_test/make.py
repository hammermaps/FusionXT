#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Arena to test and measure the soldier AI: cover, nodes, 20 grunts and 20 more on demand.

usage: make.py [output.map]

In the game: the grunts fight the player ("god" first). "entity_fire second" adds 20 more.
"""

import sys
from pathlib import Path

HALF, HEIGHT, T = 1536, 320, 16
FLOOR, WALL, COVER = "DEV_256_GR_032X", "DEV_064_GR_032X", "DEV_064_OR_032X"
GRUNTS = 20
# walls and crates as cover: center x, y, half width x, y, height
COVERS = [(x, y, 64, 16, 80) if (x + y) % 768 else (x, y, 32, 32, 48)
          for x in range(-1152, 1153, 384) for y in range(-768, 769, 384)]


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


def covered(x, y, margin):
    return any(abs(x - cx) < hx + margin and abs(y - cy) < hy + margin for cx, cy, hx, hy, _ in COVERS)


def soldier_places(count, y):
    places = [(x, y + dy) for dy in (0, 128, 256) for x in range(-1344, 1345, 192) if not covered(x, y + dy, 40)]
    return places[:count]


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "ai_test.map")
    world = [box((-HALF, -HALF, -T), (HALF, HALF, 0), FLOOR),
             box((-HALF, -HALF, HEIGHT), (HALF, HALF, HEIGHT + T), WALL),
             box((-HALF - T, -HALF, 0), (-HALF, HALF, HEIGHT), WALL),
             box((HALF, -HALF, 0), (HALF + T, HALF, HEIGHT), WALL),
             box((-HALF, -HALF - T, 0), (HALF, -HALF, HEIGHT), WALL),
             box((-HALF, HALF, 0), (HALF, HALF + T, HEIGHT), WALL)]
    # a long wall with two gaps, so the player can get out of sight
    world += [box((x0, 960, 0), (x1, 976, 160), WALL) for x0, x1 in ((-HALF, -640), (-512, 512), (640, HALF))]
    world += [box((x - hx, y - hy, 0), (x + hx, y + hy, h), COVER) for x, y, hx, hy, h in COVERS]

    entities = [entity("info_player_start", origin="0 1280 37", angles="0 270 0")]
    for x in range(-1280, 1281, 640):
        for y in range(-1152, 1153, 576):
            entities.append(entity("light", origin=vector((x, y, HEIGHT - 32)), _light="255 244 230 520"))
    for x in range(-1344, 1345, 192):
        for y in range(-1344, 1345, 192):
            if not covered(x, y, 24) and not 928 <= y <= 1008:
                entities.append(entity("info_node", origin=vector((x, y, 24))))
    # squads of four, the first one is flagged as leader and recruits the others of its name
    for i, (x, y) in enumerate(soldier_places(GRUNTS, -1344)):
        keys = dict(origin=vector((x, y, 4)), angles="0 90 0", netname="alpha%d" % (i // 4), weapons="3")
        if i % 4 == 0:
            keys["spawnflags"] = "32"
        entities.append(entity("monster_human_grunt", **keys))
    for x, y in soldier_places(GRUNTS, -1056):
        entities.append(entity("monstermaker", origin=vector((x, y, 4)), angles="0 90 0", targetname="second",
                               monstertype="monster_human_grunt", monstercount="1", m_imaxlivechildren="1", netname="bravo",
                               delay="0", weapons="3"))

    worldspawn = entity("worldspawn", world, mapversion="220", _format="pxwm", wad="develops.wad;zhlt.wad",
                        maxrange="8192")
    out.write_text("\n".join([worldspawn] + entities) + "\n", encoding="latin-1")


if __name__ == "__main__":
    main()
