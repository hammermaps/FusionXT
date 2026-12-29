#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""A short mission with all story functions together, west to east.

start room with the team -> narrow corridor -> stairs up to a platform
-> wagon across a pit -> combat hall with cover, scrap and aliens

usage: make.py [output.map]

In the game the mission runs by walking through it. For tests:
entity_fire ambush spawns the aliens, entity_fire ride calls the team onto the wagon.
"""

import sys
from pathlib import Path

T = 16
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


def room(x0, x1, half, top, floor=0, texture=WALL):
    """floor, ceiling and side walls of a stretch along x"""
    return [box((x0, -half - T, floor - T), (x1, half + T, floor), FLOOR),
            box((x0, -half - T, top), (x1, half + T, top + T), texture),
            box((x0, -half - T, floor), (x1, -half, top), texture),
            box((x0, half, floor), (x1, half + T, top), texture)]


def doorway(x, half, wide, top, floor=0, height=None):
    """the wall between two stretches: closes what is beside the narrower one"""
    out = []
    if wide > half:
        out += [box((x, -wide - T, floor), (x + T, -half, top), WALL), box((x, half, floor), (x + T, wide + T, top), WALL)]
    if height is not None and height < top:
        out.append(box((x, -half, height), (x + T, half, top), WALL))
    return out


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "story_test.map")
    world = []
    # start room
    world += room(-1536, -768, 320, 224)
    world.append(box((-1552, -336, -T), (-1536, 336, 240), WALL))
    world += doorway(-768, 80, 320, 224, height=128)
    # narrow corridor
    world += room(-768, -256, 80, 128)
    world += doorway(-272, 80, 256, 384, height=128)
    # stairs: eight steps of 16 up to z 128, then the platform
    world += room(-256, 512, 256, 384)
    for step in range(8):
        world.append(box((-192 + step * 32, -256, 0), (-160 + step * 32, 256, 16 * (step + 1)), MARK))
    world.append(box((64, -256, 0), (256, 256, 128), FLOOR))
    # the pit the wagon crosses, 128 deep, and the far platform
    world.append(box((768, -256, 0), (960, 256, 128), FLOOR))
    world += room(512, 960, 256, 384)
    world.append(box((256, -256, -T), (768, 256, 0), MARK))
    # combat hall, down a ramp of steps again
    world += doorway(960, 256, 512, 384, height=None)
    world += room(960, 2512, 512, 384)
    for step in range(8):
        world.append(box((960 + step * 32, -256, 0), (992 + step * 32, 256, 128 - 16 * (step + 1) + 16), MARK))
    world.append(box((2512, -528, -T), (2528, 528, 400), WALL))
    # cover in the hall
    for x, y in ((1500, -200), (1500, 200), (1900, 0), (2100, -320), (2100, 320)):
        world.append(box((x - 48, y - 16, 0), (x + 48, y + 16, 64), MARK))

    entities = [entity("info_player_start", origin="-1400 0 37", angles="0 0 0")]
    for x, z in ((-1344, 192), (-960, 192), (-640, 112), (-384, 112), (-64, 352), (320, 352), (704, 352), (1152, 352),
                 (1664, 352), (2176, 352)):
        entities.append(entity("light", origin=vector((x, 0, z)), _light="255 244 230 %d" % (200 if z < 128 else 500)))
    for x in (1664, 2176):
        for y in (-320, 320):
            entities.append(entity("light", origin=vector((x, y, 352)), _light="255 244 230 400"))

    nodes = [(x, y, 24) for x in range(-1440, -831, 192) for y in (-192, 0, 192)]
    nodes += [(x, 0, 24) for x in (-704, -576, -448, -320, -224)]
    nodes += [(-224, y, 24) for y in (-128, 0, 128)] + [(x, 0, 160) for x in (-96, 0)]
    nodes += [(x, y, 152) for x in (112, 208) for y in (-128, 0, 128)]
    nodes += [(x, y, 152) for x in (816, 912) for y in (-128, 0, 128)]
    nodes += [(x, y, 24) for x in range(1312, 2465, 192) for y in (-384, -192, 0, 192, 384)]
    entities += [entity("info_node", origin=vector(node)) for node in nodes]

    # the team waits in the start room
    for classname, name, y, extra in (("monster_human_grunt_ally", "alpha", -128, {"weapons": "3"}),
                                      ("monster_human_medic_ally", "med", -48, {}),
                                      ("monster_human_torch_ally", "eng", 48, {"turrets": "1", "turrettime": "4"}),
                                      ("monster_human_grunt_ally", "bravo", 128, {"weapons": "9"})):
        entities.append(entity(classname, targetname=name, origin=vector((-1280, y, 4)), angles="0 0 0",
                               teammate="1", netname="squad", **extra))

    def trigger(x0, x1, half, z, target, **keys):
        brush = [box((x0, -half, z), (x1, half, z + 96), "AAATRIGGER")]
        entities.append(entity("trigger_once", brush, target=target, **keys))

    def objective(name, netname, message="", action=0, marker=""):
        keys = {"targetname": name, "netname": netname, "action": str(action)}
        if message:
            keys["message"] = message
        if marker:
            keys["marker"] = marker
        entities.append(entity("game_objective", **keys))

    def manager(name, **targets):
        entities.append(entity("multi_manager", targetname=name, **{key: str(value) for key, value in targets.items()}))

    def dialogue(name, netname, **keys):
        entities.append(entity("game_dialogue", targetname=name, netname=netname, **keys))

    # 1: briefing right at the start
    trigger(-1440, -1344, 320, 8, "intro")
    manager("intro", say_intro=1, obj_station=2)
    dialogue("say_intro", "intro")
    objective("obj_station", "station", "Cross to the loading hall", marker="mark_wagon")
    entities.append(entity("info_target", targetname="mark_wagon", origin="160 0 160"))
    # 2: in the corridor
    trigger(-672, -608, 80, 8, "say_tunnel")
    dialogue("say_tunnel", "tunnel")
    # 3: on the platform the wagon takes everyone across; flush with both platforms,
    # monsters do not step over a gap
    wagon = [box((256, -96, 112), (464, 96, 128), MARK), box((352, -8, 120), (368, 8, 136), "ORIGIN")]
    entities.append(entity("func_tracktrain", wagon, targetname="wagon", target="stop1", speed="100",
                           startspeed="0", wheels="128", height="4", sounds="0"))
    entities.append(entity("path_track", targetname="stop1", target="stop2", origin="360 0 124"))
    entities.append(entity("path_track", targetname="stop2", origin="664 0 124"))
    zone = [box((256, -96, 128), (464, 96, 224), "AAATRIGGER")]
    entities.append(entity("trigger_team_gather", zone, targetname="ride", target="wagon", timeout="30", spawnflags="16",
                           message="Waiting for the team"))
    trigger(216, 264, 256, 136, "ride")
    # 4: the hall
    trigger(1200, 1264, 512, 8, "ambush")
    manager("ambush", obj_station_done=0.5, say_contact=1, obj_clear=2, slaves=2.5, brute=6)
    objective("obj_station_done", "station", action=1)
    objective("obj_clear", "clear", "Clear the loading hall")
    dialogue("say_contact", "contact")
    entities.append(entity("item_scrap_pile", origin="1280 -200 4", parts="2"))
    for i, y in enumerate((-256, 0, 256)):
        entities.append(entity("monstermaker", targetname="slaves", origin=vector((2400, y, 4)), angles="0 180 0",
                               monstertype="monster_alien_slave", monstercount="1", delay="-1",
                               m_imaxlivechildren="1", netname="alien%d" % i, spawnflags="0"))
    entities.append(entity("monstermaker", targetname="brute", origin="2400 128 4", angles="0 180 0",
                           monstertype="monster_alien_grunt", monstercount="1", delay="-1", m_imaxlivechildren="1"))

    worldspawn = entity("worldspawn", world, mapversion="220", _format="pxwm", ai_extensions="1",
                        wad="develops.wad;zhlt.wad", maxrange="8192")
    out.write_text("\n".join([worldspawn] + entities) + "\n", encoding="latin-1")


if __name__ == "__main__":
    main()
