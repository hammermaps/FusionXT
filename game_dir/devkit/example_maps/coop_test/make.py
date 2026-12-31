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


def room(next_map, world_keys=None, **exit_keys):
    world = [box((-448, -192, -T), (448, 192, 0), FLOOR), box((-448, -192, 192), (448, 192, 192 + T), WALL),
             box((-448 - T, -192 - T, -T), (-448, 192 + T, 192 + T), WALL), box((448, -192 - T, -T), (448 + T, 192 + T, 192 + T), WALL),
             box((-448, -192 - T, 0), (448, -192, 192), WALL), box((-448, 192, 0), (448, 192 + T, 192), WALL)]
    entities = [entity("info_player_start", origin=vector((-384, 0, 37)), angles="0 0 0"),
                entity("info_player_coop", origin=vector((-384, -64, 37)), angles="0 0 0"),
                entity("info_player_coop", origin=vector((-384, 64, 37)), angles="0 0 0"),
                entity("light", origin=vector((-200, 0, 160)), _light="255 244 230 250"),
                entity("light", origin=vector((200, 0, 160)), _light="255 244 230 250"),
                entity("info_landmark", origin="0 0 64", targetname="lm"),
                # for the case "coop_checkpoint"
                entity("coop_checkpoint", origin=vector((0, -120, 37)), targetname="cp", angles="0 90 0"),
                entity("coop_checkpoint", origin=vector((200, 120, 37)), targetname="cp_all", spawnflags="2", radius="96"),
                # for the case "coop_notes"
                entity("game_objective", origin="0 0 64", targetname="obj", netname="exit", message="Reach the exit together"),
                entity("game_objective", origin="0 16 64", targetname="obj_done", netname="exit", action="1"),
                entity("game_journal", origin="0 32 64", targetname="jour", netname="Exit", message="The exit is at the far end."),
                # for the case "coop_story": nobody but the logic triggers them
                entity("trigger_camera", origin="0 0 150", targetname="cam", angles="30 0 0", wait="3", spawnflags="4"),
                entity("trigger_playerfreeze", origin="0 16 150", targetname="freeze"),
                entity("player_weaponstrip", origin="0 32 150", targetname="strip"),
                # a dialogue fires its targets as itself, so no player is the activator
                entity("game_dialogue", origin="0 48 150", targetname="logic", netname="coop_logic", spawnflags="1"),
                entity("multi_manager", origin="0 64 150", targetname="all", cam="0", freeze="0", strip="0.5"),
                entity("game_dialogue", origin="0 48 64", targetname="talk", netname="coop_radio", spawnflags="1"),
                entity("trigger_changelevel", [box((384, -64, 0), (432, 64, 96), TRIGGER)], map=next_map, landmark="lm", **exit_keys)]
    # for the case "coop_follow"
    entities.append(entity("monster_barney", origin=vector((-200, 100, 1)), targetname="guard", angles="0 180 0"))
    head = entity("worldspawn", world, wad="develops.wad;zhlt.wad", mapversion="220", **(world_keys or {}))
    return "\n".join([head] + entities) + "\n"


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else ".")
    (out / "coop_test.map").write_text(room("coop_test2"))
    # back with new equipment
    (out / "coop_test2.map").write_text(room("coop_test", {"coop_follow_handover": "0"}, keep_inventory="0"))
    # what a player gets who brings nothing
    (out / "coop_test.cfg").write_text("weapon_357\nweapon_crowbar\nammo!357 30\nstarthealth 80\nstartarmor 40\ndeploy weapon_357\n")
    # spoken by "talk", heard by every player where they are
    (out / "coop_test_dialogues.json").write_text(
        '{"speakers": {"base": {"name": "Base", "radio": true}},\n'
        ' "dialogues": {"coop_radio": {"lines": [{"speaker": "base", "text": "Both of you, move to the exit."}]},\n'
        '  "coop_logic": {"lines": [{"speaker": "base", "text": "Watch this.", "target": "all"}]}}}\n')


if __name__ == "__main__":
    main()
