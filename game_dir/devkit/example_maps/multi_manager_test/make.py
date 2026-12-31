#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""A room with a multi_manager for each thing it can do, for the case "multi_manager" of
tests/game_cases.json. The targets are info_target: with "developer 2" the console names
every target and use type which is fired.

usage: make.py [output.map]
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "video_test"))
from make import FLOOR, T, WALL, box, entity, vector  # noqa: E402

LOOP, KILL_AFTER, START_ON, MULTITHREADED, INSTANT = 4, 8, 16, 1, 1024


def managers():
    """name, keys of the entity, targets as (key, value)"""
    # the order of the keys is not the order of the delays
    yield "t_order", {}, [("p_third", "1.0"), ("p_first", "0"), ("p_second", "0.5")]
    yield "t_use", {}, [("p_on", "0#on"), ("p_off", "0#off"), ("p_toggle", "0#toggle"),
                        ("p_forward", "0#forward"), ("p_reverse", "0#reverse"), ("p_default", "0")]
    # a sign before the name sets the use type, too
    yield "t_sign", {}, [("+p_plus", "0"), ("-p_minus", "0")]
    yield "t_kill", {}, [("p_victim", "0#kill")]
    yield "t_twice", {}, [("p_twice#1", "0"), ("p_twice#2", "0.3")]
    yield "t_delay", {"delay": 3}, [("p_delayed", "0")]
    # the copy which runs has to wait as long as the manager itself
    yield "t_threadwait", {"delay": 3, "spawnflags": MULTITHREADED}, [("p_threadwait", "0")]
    yield "t_thread", {"spawnflags": MULTITHREADED}, [("p_thread", "1")]
    yield "t_busy", {}, [("p_busy", "1")]
    yield "t_stop", {}, [("p_stopped", "2")]
    yield "t_offstart", {}, [("p_offstart", "0")]
    yield "t_master", {"master": "lock"}, [("p_locked", "0")]
    yield "t_loop", {"delay": "0.5", "spawnflags": LOOP}, [("p_loop", "0")]
    yield "t_once", {"spawnflags": KILL_AFTER}, [("p_once", "0")]
    yield "t_auto", {"spawnflags": START_ON}, [("p_auto", "12")]
    yield "t_instant", {"spawnflags": INSTANT}, [("p_instant", "0")]
    yield "t_noinstant", {}, [("p_noinstant", "0")]
    yield "t_set", {}, [("p_set_near", "30"), ("p_set_far", "60")]
    yield "t_saved", {}, [("p_saved", "8")]
    # one target more than the limit of 64
    yield "t_many", {}, [("p_fill#%d" % i, "0") for i in range(63)] + [("p_last", "0"), ("p_over", "0")]
    # a loop doesn't start copies: the next trigger has to stop it
    yield "t_loopthread", {"delay": "0.5", "spawnflags": LOOP | MULTITHREADED}, [("p_loopthread", "0")]
    # chains which would never end in one frame
    yield "t_self", {"spawnflags": INSTANT | MULTITHREADED}, [("p_self", "0"), ("t_self", "0")]
    yield "t_fork", {"spawnflags": INSTANT | MULTITHREADED}, [("p_fork", "0"), ("t_fork#1", "0"), ("t_fork#2", "0")]
    yield "t_ping", {"spawnflags": INSTANT | MULTITHREADED}, [("t_pong", "0")]
    yield "t_pong", {"spawnflags": INSTANT | MULTITHREADED}, [("p_pong", "0"), ("t_ping", "0")]
    yield "t_setself", {}, [("<t_setself", "0"), ("p_setself", "0")]
    yield "t_resetself", {"spawnflags": INSTANT}, [("p_resetself", "0"), (">t_resetself", "0")]
    # a long chain which does end has to run through
    for i in range(30):
        yield "t_chain%d" % i, {"spawnflags": INSTANT}, [("t_chain%d" % (i + 1) if i < 29 else "p_chainend", "0")]
    yield "t_empty", {}, []
    yield "t_baddelay", {}, [("p_first", "soon")]
    yield "t_typo", {}, [("p_missing", "0"), ("p_first", "0")]


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "multi_manager_test.map")
    world = [box((-256, -256, -T), (256, 256, 0), FLOOR), box((-256, -256, 256), (256, 256, 256 + T), WALL),
             box((-256 - T, -256 - T, -T), (-256, 256 + T, 256 + T), WALL), box((256, -256 - T, -T), (256 + T, 256 + T, 256 + T), WALL),
             box((-256, -256 - T, 0), (256, -256, 256), WALL), box((-256, 256, 0), (256, 256 + T, 256), WALL)]
    entities = [
        entity("info_player_start", origin=vector((-96, 0, 37)), angles="0 0 0"),
        entity("light", origin=vector((0, 0, 208)), _light="255 244 230 250"),
        entity("multisource", targetname="lock"),
        entity("trigger_relay", targetname="key", target="lock", triggerstate="1"),
    ]
    probes = []
    for name, keys, targets in managers():
        entities.append(entity("multi_manager", origin="0 0 64", targetname=name, **keys, **dict(targets)))
        for key, _ in targets:
            probe = key.split("#")[0].lstrip("+-<>")
            if probe.startswith("p_") and probe != "p_missing" and probe not in probes:
                probes.append(probe)
    entities += [entity("info_target", origin=vector((-200 + i % 16 * 24, -200 + i // 16 * 24, 16)), targetname=probe)
                 for i, probe in enumerate(probes)]
    head = entity("worldspawn", world, wad="develops.wad;zhlt.wad", mapversion="220")
    out.write_text("\n".join([head] + entities) + "\n")


if __name__ == "__main__":
    main()
