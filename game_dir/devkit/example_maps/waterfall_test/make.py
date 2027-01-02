#!/usr/bin/env python3
# Copyright (C) 2027 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""A cliff over a pool with env_waterfall, for the case "waterfall" of tests/game_cases.json and to
look at the water by hand.

usage: make.py [output.map]

The wide fall in the middle drops into the pool, the narrow one on the left onto the ground, the one
on the right starts off and is switched with "entity_fire side".
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "video_test"))
from make import T, WALL, box, entity, vector  # noqa: E402

SKY, GROUND, WATER = "SKY", "DEV_064_GR_032X", "!dev_L_water2"
HALF, SKY_TOP, CLIFF, EDGE, DEPTH = 768, 768, 256, 200, 48


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "waterfall_test.map")
    # the ground around the pool in four parts, the pool reaches to the foot of the cliff
    world = [box((-HALF, -HALF, -DEPTH - T), (HALF, HALF, -DEPTH), GROUND),
             box((-HALF, -HALF, -DEPTH), (HALF, -192, 0), GROUND),
             box((-HALF, -192, -DEPTH), (-192, HALF, 0), GROUND),
             box((192, -192, -DEPTH), (HALF, HALF, 0), GROUND),
             box((-192, EDGE, -DEPTH), (192, HALF, 0), GROUND),
             box((-512, EDGE, 0), (512, HALF, CLIFF), WALL),
             box((-HALF, -HALF, SKY_TOP), (HALF, HALF, SKY_TOP + T), SKY)]
    for low, high in (((-HALF - T, -HALF - T), (-HALF, HALF + T)), ((HALF, -HALF - T), (HALF + T, HALF + T)),
                      ((-HALF, -HALF - T), (HALF, -HALF)), ((-HALF, HALF), (HALF, HALF + T))):
        world.append(box((*low, -DEPTH - T), (*high, SKY_TOP), SKY))

    entities = [
        entity("info_player_start", origin=vector((0, -440, 37)), angles="0 90 0"),
        entity("light_environment", origin="0 0 600", angles="0 60 0", pitch="-55", _light="255 245 225 200",
               _diffuse_light="170 190 220 140"),
        entity("func_water", [box((-192, -192, -DEPTH), (192, EDGE, -8), WATER)], skin="-3", WaveHeight="0.4"),
        entity("env_waterfall", targetname="main", origin=vector((0, EDGE, CLIFF)), angles="0 270 0", width="160",
               sound="ambience/waterfall1.wav",
               flowspeed="80"),
        entity("env_waterfall", targetname="narrow", origin=vector((-360, EDGE, CLIFF)), angles="0 270 0",
               width="40", flowspeed="40", mist="0.6"),
        entity("env_waterfall", targetname="side", origin=vector((360, EDGE, CLIFF)), angles="0 270 0", width="96",
               rendercolor="150 220 180", spawnflags="1"),
    ]

    head = entity("worldspawn", world, wad="develops.wad;zhlt.wad", mapversion="220", skyname="cs_dusk")
    out.write_text("\n".join([head] + entities) + "\n")


if __name__ == "__main__":
    main()
