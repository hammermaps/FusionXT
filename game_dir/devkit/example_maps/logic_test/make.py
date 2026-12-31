#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""A room with the logic entities of maps, for the cases "logic_flow", "logic_state" and
"logic_values" of tests/game_cases.json. The targets are info_target: with "developer 2" the
console names every target and use type which is fired.

usage: make.py [output.map]
"""

import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "video_test"))
from make import FLOOR, T, WALL, box, entity, vector  # noqa: E402

TRIGGER = "DEV_064_GR_032X"


def E(classname, name, **keys):
    return classname, dict(targetname=name, **keys) if name else keys


def logic():
    # --- flow ---
    yield E("trigger_relay", "r_default", target="p_r_default")
    yield E("trigger_relay", "r_off", target="p_r_off", triggerstate="0")
    yield E("trigger_relay", "r_toggle", target="p_r_toggle", triggerstate="2")
    yield E("trigger_relay", "r_set", target="p_r_set", triggerstate="3", value="7")
    yield E("trigger_relay", "r_once", target="p_r_once", spawnflags="1")
    yield E("trigger_relay", "r_delay", target="p_r_delay", delay="3")
    yield E("trigger_relay", "r_kill", killtarget="p_victim", target="p_r_kill")
    yield E("trigger_relay", "r_locked", target="p_r_locked", master="gate_off", m_iszAltTarget="p_r_alt")
    yield E("env_state", "gate_off")
    yield E("trigger_auto", "auto_once", target="p_auto", spawnflags="1", delay="12")
    yield E("trigger_counter", "count3", target="p_count", count="3", spawnflags="1")
    yield E("trigger_relay", "changed", target="p_old")
    yield E("trigger_changetarget", "change", target="changed", m_iszNewTarget="p_new")
    yield E("trigger_command", "command", netname="echo COMMAND_RAN")
    yield E("multi_trigger", "mt", target1="p_mt_b", delay1="0.3", target2="p_mt_a", delay2="0#off")
    yield E("multi_sequence", "ms", target1="p_ms_a", delay1="0.2", target2="p_ms_b", delay2="0.2")
    yield E("multi_switcher", "switch", mode="0", p_sw_a="1", p_sw_b="2")
    yield E("trigger_random", "random", spawnflags="16", target1="p_rnd_a", target2="p_rnd_b", trigger_on_exhaust="p_rnd_end")
    yield E("trigger_timer", "timer", target="p_tick", min_delay="0.5", trigger_number="3", trigger_on_limit="p_tick_end")

    # --- state ---
    yield E("multisource", "lock", target="p_lock_on", offtarget="p_lock_off")
    yield E("trigger_relay", "key_a", target="lock", triggerstate="2")
    yield E("trigger_relay", "key_b", target="lock", triggerstate="2")
    yield E("trigger_relay", "behind", target="p_behind", master="lock")
    yield E("trigger_relay", "behind_not", target="p_behind_not", master="~lock")
    yield E("env_global", "g_on", globalstate="logic_flag", triggermode="1")
    yield E("env_global", "g_toggle", globalstate="logic_flag", triggermode="3")
    yield E("env_global", "g_number", globalstate="logic_number", triggermode="4", initialvalue="5")
    yield E("multisource", "need_global", globalstate="logic_flag")
    yield E("trigger_relay", "global_key", target="need_global", triggerstate="2")
    yield E("trigger_relay", "behind_global", target="p_global", master="need_global")
    yield E("env_state", "state", turnontime="1", turnofftime="1", target="p_state", fire_when_on="p_state_on",
            fire_when_off="p_state_off")
    yield E("env_local", "local", target="p_local")
    for mode in ("AND", "OR", "XOR", "NOR", "NAND", "XNOR"):
        low = mode.lower()
        yield E("env_state", "in1_" + low)
        yield E("env_state", "in2_" + low)
        yield E("multi_watcher", "w_" + low, logic=mode, target="p_w_%s_on" % low, offtarget="p_w_%s_off" % low,
                **{"in1_" + low: "on", "in2_" + low: "on"})
    yield E("env_state", "calc_a", spawnflags="1")
    yield E("env_state", "calc_b")
    yield E("calc_state", "both", left_operand="calc_a", right_operand="calc_b", operation="0",
            fire_when_true="p_both_yes", fire_when_false="p_both_no", target="p_both")

    # --- values ---
    yield E("game_counter", "points", target="p_points", health="3", spawnflags="2")
    yield E("game_counter_set", "points_set", target="points", frags="2")
    yield E("trigger_compare", "compare", initial_value="points", compare_value="2", testtype="0",
            pass_target="p_cmp_pass", fail_target="p_cmp_fail", trigger_on_less="p_cmp_less", trigger_on_greater="p_cmp_more")
    yield E("env_counter", "led", maxframe="3", target="p_carry", origin="0 100 64")
    yield E("game_counter", "number", frags="10", health="1000")
    yield E("trigger_changevalue", "add", target="number", m_iszValueName="frags", m_iszNewValue="5", m_iszValueType="1",
            message="p_changed")
    yield E("calc_ratio", "double", target="number", netname="1", message="2")
    yield E("calc_eval_number", "sum", left_operand="number", right_operand="4", operation="0", store_result="points",
            target="p_sum")
    yield E("calc_vecfromnums", "vec", x_value="1", y_value="number", z_value="3")
    yield E("calc_numfromvec", "vec_y", target="vec", impulse="1")
    yield E("info_target", "place", origin="64 32 16")
    yield E("calc_position", "where", netname="place")
    yield E("calc_velocity_path", "way", netname="place", origin="64 32 116")
    yield E("calc_velocity_polar", "polar", netname="way", factor="2", spawnflags="1")
    yield E("calc_velocity_path", "flat", netname="place", origin="164 32 16")
    yield E("calc_velocity_polar", "polar_flat", netname="flat", factor="2", spawnflags="1")
    yield E("calc_subvelocity", "sub", netname="place", factor="number")
    yield E("info_target", "item", origin="0 0 16")
    yield E("info_target", "item", origin="0 16 16")
    yield E("trigger_entity_iterator", "each", name_filter="item", target="visit", trigger_after_run="p_each_done",
            triggerstate="1")
    yield E("trigger_relay", "visit", target="p_visited", spawnflags="64")

    # --- what was broken ---
    yield E("trigger_relay", "behind_locus", target="p_behind_locus", master="gate_off(place)")
    yield E("multisource", "lock40", target="p_lock40")
    for i in range(40):
        yield E("trigger_relay", "in40_last" if i == 39 else "in40", target="lock40", triggerstate="2")
    yield E("multisource", "lock70", target="p_lock70")
    for i in range(70):
        yield E("trigger_relay", "in70", target="lock70", triggerstate="2")
    yield E("multisource", "no_inputs")
    yield E("multisource", "bad_target", target="missing_on", offtarget="missing_off")
    yield E("trigger_relay", "bad_input", target="bad_target", triggerstate="2")
    yield E("trigger_relay", "self", target="self")
    yield E("trigger_relay", "ping", target="pong")
    yield E("trigger_relay", "pong", target="ping")
    # "set" from a multisource which switches off has no activator
    yield E("multisource", "team_source", offtarget="<team", target="p_team_on")
    yield E("trigger_relay", "team_input", target="team_source", triggerstate="2")
    yield E("game_team_master", "team")


def main():
    out = Path(sys.argv[1] if len(sys.argv) > 1 else "logic_test.map")
    world = [box((-256, -256, -T), (256, 256, 0), FLOOR), box((-256, -256, 256), (256, 256, 256 + T), WALL),
             box((-256 - T, -256 - T, -T), (-256, 256 + T, 256 + T), WALL), box((256, -256 - T, -T), (256 + T, 256 + T, 256 + T), WALL),
             box((-256, -256 - T, 0), (256, -256, 256), WALL), box((-256, 256, 0), (256, 256 + T, 256), WALL)]
    entities = [entity("info_player_start", origin=vector((-96, 0, 37)), angles="0 0 0"),
                entity("light", origin=vector((0, 0, 208)), _light="255 244 230 250"),
                # places for the player to walk into
                entity("trigger_once", [box((96, -224, 0), (160, -160, 96), TRIGGER)], target="p_touch_once"),
                entity("trigger_multiple", [box((96, -32, 0), (160, 32, 96), TRIGGER)], target="p_touch_multi", wait="1"),
                entity("trigger_inout", [box((96, 160, 0), (160, 224, 96), TRIGGER)], target="p_enter", m_iszAltTarget="p_leave"),
                # a jump pad whose target lies below it
                entity("trigger_push", [box((96, 64, 0), (160, 128, 96), TRIGGER)], target="push_low"),
                entity("info_target", origin="128 96 4", targetname="push_low"),
                # a pane of glass for trigger_onsight
                entity("func_breakable", [box((-128, -48, 0), (-124, 48, 96), WALL)], rendermode="2", renderamt="100", material="0", health="1000")]
    probes = []
    for classname, keys in logic():
        keys.setdefault("origin", "0 0 64")
        entities.append(entity(classname, **keys))
        for value in keys.values():
            if value.startswith("p_") and value not in probes:
                probes.append(value)
    for i in range(1, 5):
        probes.append("p_w%d" % i)
    probes += ["p_touch_once", "p_touch_multi", "p_enter", "p_leave", "p_r_alt", "p_victim", "p_mt_a", "p_mt_b", "p_ms_a", "p_ms_b", "p_sw_a", "p_sw_b"]
    entities += [entity("info_target", origin=vector((-200 + i % 16 * 24, -200 + i // 16 * 24, 200)), targetname=probe)
                 for i, probe in enumerate(dict.fromkeys(probes))]
    head = entity("worldspawn", world, wad="develops.wad;zhlt.wad", mapversion="220")
    out.write_text("\n".join([head] + entities) + "\n")


if __name__ == "__main__":
    main()
