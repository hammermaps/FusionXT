#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""A yard under an open sky with a button for every effect of the sky, for the case "sky_demo" of
tests/game_cases.json and to try the effects by hand.

usage: make.py [output.map]

Each button switches its effect on and off; the last one switches all off. In front of a button its
name is shown. The console command "sky <name>" shows ready looks, see scripts/sky_presets.json.
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "video_test"))
from make import FLOOR, T, WALL, box, entity, vector  # noqa: E402

SKY, BUTTON, TRIGGER = "SKY", "DEV_064_GR_032X", "DEV_064_GR_032X"
HALF, WALL_TOP, SKY_TOP = 1024, 96, 1024
ROW = -500	# buttons, seen from the start

# name, label, entities which the button switches
EFFECTS = [
    ("clouds", "Clouds", [("env_clouds", {"coverage": "0.55", "darkness": "0.45", "fadetime": "3"})]),
    ("overcast", "Overcast sky", [("env_clouds", {"coverage": "0.95", "darkness": "0.95", "overcast": "0.7", "fadetime": "3"})]),
    ("night", "Night: stars, milky way, moon", [
        ("env_skyzone", {"skyname": "fx_night", "backsky": "cs_dusk"}),
        ("env_nightsky", {"stars": "1", "milkyway": "1", "moon": "1", "moonheight": "28", "moonsize": "5",
                          "moonphase": "0.4", "meteors": "1", "angles": "0 90 0", "fadetime": "3"})]),
    ("meteors", "Shooting stars (press Night first)", [
        ("env_nightsky", {"stars": "0.8", "milkyway": "0.5", "moon": "0", "meteors": "60", "fireballs": "0.3", "fadetime": "1"})]),
    ("aurora", "Polar lights (press Night first)", [("env_aurora", {"strength": "1", "angles": "0 90 0", "fadetime": "3"})]),
    ("heat", "Heat lightning", [("env_skyweather", {"flashes": "20", "rumble": "0.6", "angles": "0 90 0", "fadetime": "2"})]),
    ("bolt", "A striking bolt", [("env_thunderbolt", {"energy": "1.6", "damage": "0", "firetime": "4", "origin": "0 500 16"})]),
    ("rainbow", "Rainbow", [("env_skyweather", {"rainbow": "1", "fadetime": "3"})]),
    ("sand", "Sandstorm", [("env_skyweather", {"sandstorm": "0.8", "visibility": "2500", "angles": "0 90 0", "fadetime": "8"})]),
]


def message(name, text):
    return entity("game_text", origin="0 0 64", targetname=name, message=text, x="-1", y="0.75", channel="2",
                  color="255 200 120", holdtime="3", fadein="0.2", fadeout="0.5")


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "sky_demo.map")
    world = [box((-HALF, -HALF, -T), (HALF, HALF, 0), FLOOR), box((-HALF, -HALF, SKY_TOP), (HALF, HALF, SKY_TOP + T), SKY)]
    for low, high in (((-HALF - T, -HALF - T), (-HALF, HALF + T)), ((HALF, -HALF - T), (HALF + T, HALF + T)),
                      ((-HALF, -HALF - T), (HALF, -HALF)), ((-HALF, HALF), (HALF, HALF + T))):
        world.append(box((*low, -T), (*high, WALL_TOP), WALL))
        world.append(box((*low, WALL_TOP), (*high, SKY_TOP), SKY))

    entities = [
        entity("info_player_start", origin=vector((0, ROW - 260, 37)), angles="0 90 0"),
        entity("info_player_coop", origin=vector((-96, ROW - 260, 37)), angles="0 90 0"),
        entity("info_player_coop", origin=vector((96, ROW - 260, 37)), angles="0 90 0"),
        # the sun which the rainbow stands against
        entity("light_environment", origin="0 0 800", angles="0 60 0", pitch="-50", _light="255 240 220 220",
               _diffuse_light="150 170 200 120"),
        entity("game_text", origin="0 32 64", targetname="hello", x="-1", y="0.3", channel="1", color="255 200 120",
               holdtime="8", fadein="0.5", fadeout="1",
               message="A button for every effect of the sky - console: sky storm, sky map"),
        entity("trigger_auto", target="hello", delay="2"),
    ]

    spacing = 128
    count = len(EFFECTS) + 1
    off = {}
    for i, (name, label, parts) in enumerate(EFFECTS + [("reset", "All effects off", [])]):
        x = int((i - (count - 1) / 2) * spacing)
        entities.append(entity("func_button", [box((x - 16, ROW, 16), (x + 16, ROW + 16, 56), BUTTON)],
                               target="b_" + name, angle="90", speed="40", wait="1"))
        entities.append(entity("trigger_multiple", [box((x - 40, ROW - 96, 0), (x + 40, ROW - 16, 72), TRIGGER)],
                               target="h_" + name, wait="3"))
        entities.append(message("h_" + name, label))
        fire = {}
        for classname, keys in parts:
            keys = dict({"origin": "0 0 64"}, **keys)
            entities.append(entity(classname, targetname="fx_" + name, **keys))
            fire["fx_" + name] = "0"
        if name == "reset":
            fire = {target: "0" for target in off}
        elif name != "bolt":
            off["off_" + name] = "fx_" + name
        entities.append(entity("multi_manager", origin="0 16 64", targetname="b_" + name, **fire))

    # a relay which switches off stays off when the effect is off already
    for relay, target in off.items():
        entities.append(entity("trigger_relay", origin="0 48 64", targetname=relay, target=target, triggerstate="0"))

    head = entity("worldspawn", world, wad="develops.wad;zhlt.wad", mapversion="220", skyname="cs_dusk")
    out.write_text("\n".join([head] + entities) + "\n")


if __name__ == "__main__":
    main()
