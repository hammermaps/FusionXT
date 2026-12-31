#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Two rooms which lead into each other, for the case "coop_changelevel" of tests/game_cases.json:
the players meet at the exit, and take their equipment with them or not.

usage: make.py <folder of the maps>
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "video_test"))
from make import FLOOR, T, WALL, box, entity, vector  # noqa: E402

TRIGGER = "DEV_064_GR_032X"


def room(next_map, **exit_keys):
    world = [box((-448, -192, -T), (448, 192, 0), FLOOR), box((-448, -192, 192), (448, 192, 192 + T), WALL),
             box((-448 - T, -192 - T, -T), (-448, 192 + T, 192 + T), WALL), box((448, -192 - T, -T), (448 + T, 192 + T, 192 + T), WALL),
             box((-448, -192 - T, 0), (448, -192, 192), WALL), box((-448, 192, 0), (448, 192 + T, 192), WALL)]
    entities = [entity("info_player_start", origin=vector((-384, 0, 37)), angles="0 0 0"),
                entity("info_player_coop", origin=vector((-384, -64, 37)), angles="0 0 0"),
                entity("info_player_coop", origin=vector((-384, 64, 37)), angles="0 0 0"),
                entity("light", origin=vector((-200, 0, 160)), _light="255 244 230 250"),
                entity("light", origin=vector((200, 0, 160)), _light="255 244 230 250"),
                entity("info_landmark", origin="0 0 64", targetname="lm"),
                entity("trigger_changelevel", [box((384, -64, 0), (432, 64, 96), TRIGGER)], map=next_map, landmark="lm", **exit_keys)]
    head = entity("worldspawn", world, wad="develops.wad;zhlt.wad", mapversion="220")
    return "\n".join([head] + entities) + "\n"


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else ".")
    (out / "coop_test.map").write_text(room("coop_test2"))
    # back with new equipment
    (out / "coop_test2.map").write_text(room("coop_test", keep_inventory="0"))
    # what a player gets who brings nothing
    (out / "coop_test.cfg").write_text("weapon_357\nweapon_crowbar\nammo!357 30\nstarthealth 80\nstartarmor 40\ndeploy weapon_357\n")


if __name__ == "__main__":
    main()
