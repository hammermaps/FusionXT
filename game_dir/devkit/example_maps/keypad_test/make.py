#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""A room with a locked door and the keypad which opens it, for the case "keypad" of tests/game_cases.json.

usage: make.py <folder of the maps>
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "video_test"))
from make import FLOOR, T, WALL, box, entity, vector  # noqa: E402

PANEL = "DEV_064_GR_032X"


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else ".")
    world = [box((-448, -192, -T), (448, 192, 0), FLOOR), box((-448, -192, 192), (448, 192, 192 + T), WALL),
             box((-448 - T, -192 - T, -T), (-448, 192 + T, 192 + T), WALL), box((448, -192 - T, -T), (448 + T, 192 + T, 192 + T), WALL),
             box((-448, -192 - T, 0), (448, -192, 192), WALL), box((-448, 192, 0), (448, 192 + T, 192), WALL),
             # the wall with the doorway
             box((96, -192, 0), (112, -48, 192), WALL), box((96, 48, 0), (112, 192, 192), WALL), box((96, -48, 128), (112, 48, 192), WALL)]
    entities = [entity("info_player_start", origin=vector((40, 76, 37)), angles="0 0 0"),
                entity("light", origin=vector((-160, 0, 160)), _light="255 244 230 220"),
                entity("light", origin=vector((280, 0, 160)), _light="255 244 230 220"),
                entity("func_door", [box((98, -48, 0), (110, 48, 128), WALL)], targetname="door", angles="-90 0 0", speed="100", wait="-1", lip="8"),
                entity("func_keypad", [box((92, 64, 48), (96, 88, 80), PANEL)], code="4711", targetname="pad", target="door", title="Laboratory", fail_target="alarm"),
                entity("func_note", [box((60, -96, 40), (76, -84, 56), PANEL)], note="lab_code", keypad="pad", targetname="paper"),
                entity("game_note", origin="0 16 64", targetname="orders", note="orders"),
                entity("game_dialogue", origin="0 0 64", targetname="alarm", netname="keypad_wrong", spawnflags="1")]
    head = entity("worldspawn", world, wad="develops.wad;zhlt.wad", mapversion="220", ai_story_hud="1")
    (out / "keypad_test.map").write_text("\n".join([head] + entities) + "\n")
    (out / "keypad_test_dialogues.json").write_text(
        '{"speakers": {"base": {"name": "Base", "radio": true}},\n'
        ' "dialogues": {"keypad_wrong": {"lines": [{"speaker": "base", "text": "Wrong code."}]}}}\n')
    (out / "keypad_test_notes.json").write_text(
        '{"notes": {\n'
        ' "lab_code": {"paper": "bloody", "title": "Laboratory", "text": "Whoever reads this: they are inside.\\n\\n'
        'I changed the code of the door to 4711. Do not let them out.\\n\\n- Dr. Weber"},\n'
        ' "orders": {"paper": "lined", "title": "Orders", "text": "1. Reach the laboratory.\\n2. Find the samples.\\n'
        '3. Leave nobody behind.\\n\\nThe guard at the gate knows where the keycard is."}}}\n')


if __name__ == "__main__":
    main()
