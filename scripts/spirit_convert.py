#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes maps/<name>.ent: the entities of a demo map of Spirit of Half-Life,
with what Spirit does in another way expressed with our entities. The map itself
stays unchanged.

 - watcher             -> multi_watcher
 - env_rain (a volume) -> func_rainvolume, the lightning one -> env_thunderbolt
 - rain_settings       -> env_rain, rain_modify -> env_rainmodify
 - player_freeze       -> trigger_playerfreeze
 - env_fog which starts on and fades in -> turned on by a trigger_auto
 - multi_alias         -> left out, the tank controls take the first gun of the group
 - info_alias/info_group (elevator of spiritdemo): the elevator sets the destination
   and the doors of the called floor with trigger_changevalue instead of an alias
 - onoffmode           -> m_iObeyTriggerMode
 - movewith, immediatemode, "+name"/"-name" are understood by the game

usage: spirit_convert.py <map.bsp> <out.ent>
"""
import re
import struct
import sys

LUMP_ENTITIES = 0
FLOORS = range(1, 7)
SPOT = "872 -48 24"		# where the new logic entities are put


def read_map(path):
	with open(path, "rb") as f:
		data = f.read()
	if len(data) < 4 + 15 * 8 or struct.unpack_from("<i", data)[0] != 30:
		sys.exit(f"{path}: not a BSP30 map")

	def lump(index):
		offset, length = struct.unpack_from("<ii", data, 4 + 8 * index)
		if offset < 0 or length < 0 or offset + length > len(data):
			sys.exit(f"{path}: broken lump {index}")
		return data[offset:offset + length]

	text = lump(LUMP_ENTITIES).split(b"\0")[0].decode("latin-1")
	# pairs keep the order, which counts for multi_manager and others
	entities = [re.findall(r'"([^"]*)"\s+"([^"]*)"', block) for block in re.findall(r'\{((?:\s*"[^"]*"\s+"[^"]*")*)\s*\}', text)]
	return entities


def entity(classname, **keys):
	return [("classname", classname)] + [(k, str(v)) for k, v in keys.items()]


def watcher(ent):
	keys = dict(ent)
	flags = int(keys.get("spawnflags", "0"))
	states = [(16, "OFF"), (32, "TURN ON"), (64, "TURN OFF"), (128, "IN USE")]
	wanted = next((name for bit, name in states if flags & bit), "ON")
	logic = ["AND", "OR", "NAND", "NOR", "XOR", "NXOR"][int(keys.get("m_fLogic", "0"))]
	out = entity("multi_watcher", origin=keys.get("origin", SPOT), logic=logic, target=keys.get("target", ""),
		offtarget=keys.get("target", ""))
	out.append((keys["m_iszWatch"], wanted))
	if "targetname" in keys:
		out.append(("targetname", keys["targetname"]))
	return out


def fading_fog(ent, number):
	# Spirit fades a fog in which is on from the start; here a trigger turns it on
	keys = dict(ent)
	name = keys.get("targetname", f"fading_fog_{number}")
	fog = [(k, v) for k, v in ent if k not in ("targetname", "spawnflags")]
	fog += [("targetname", name), ("spawnflags", str(int(keys["spawnflags"]) & ~1))]
	start = entity("trigger_auto", origin=keys.get("origin", SPOT), target=name, delay=0.5, triggerstate=1, spawnflags=1)
	return [fog, start]


def lightning(ent):
	# a harmless one inside the brush, as in Spirit; the sound is its target
	keys = dict(ent)
	return entity("env_thunderbolt", model=keys["model"], targetname=keys["targetname"], target=keys.get("target", ""),
		rate=40, damage=0, firetime=0, spawnflags=3)


def elevator_logic():
	out = []
	for floor in FLOORS:
		out.append(entity("trigger_changevalue", targetname=f"set_dest_{floor}", origin=SPOT, target="goto",
			m_iszValueName="m_iszDestination", m_iszNewValue=f"floor{floor}_pos"))
		out.append(entity("trigger_changevalue", targetname=f"set_doors_{floor}", origin=SPOT, target="opendoors",
			m_iszValueName="target", m_iszNewValue=f"+floor{floor}_doors"))
	return out


def call_floor(ent):
	# close whatever is open, then say where to go
	floor = int(dict(ent)["targetname"].rsplit("_", 1)[1])
	out = entity("multi_manager", targetname=f"call_{floor}", origin=dict(ent).get("origin", SPOT))
	out += [(f"-floor{i}_doors", "0") for i in FLOORS]
	out += [(f"set_dest_{floor}", "0"), (f"set_doors_{floor}", "0")]
	return out


def convert(entities):
	out = []
	# the first member of each group stands for it
	groups = {}
	for ent in entities:
		keys = dict(ent)
		if keys.get("classname") == "multi_alias":
			members = [k for k, v in ent if k not in ("classname", "targetname", "origin", "angles", "m_iMode")]
			guns = [m for m in members if "body" in m] or members
			groups["*" + keys["targetname"]] = guns[-1] if guns else ""
	elevator = any(dict(ent).get("classname") == "info_group" for ent in entities)

	for ent in entities:
		keys = dict(ent)
		classname = keys.get("classname")

		if classname in ("info_alias", "info_group", "multi_alias"):
			continue
		renamed = {"rain_settings": "env_rain", "rain_modify": "env_rainmodify", "player_freeze": "trigger_playerfreeze"}
		if classname in renamed:
			out.append([(k, renamed[classname] if k == "classname" else v) for k, v in ent])
			continue
		if classname == "env_fog" and int(keys.get("spawnflags", "0")) & 1 and float(keys.get("fadein", "0")) > 0:
			out += fading_fog(ent, len(out))
		elif classname == "watcher":
			out.append(watcher(ent))
		elif classname == "env_rain" and keys.get("texture", "").endswith("lgtning.spr"):
			out.append(lightning(ent))
		elif classname == "env_rain":
			# its flag 1 means "starts off", which a rain with a name does anyway
			out.append(entity("func_rainvolume", model=keys["model"], targetname=keys["targetname"],
				rendercolor=keys.get("rendercolor", "0 0 0"), intensity=200, spawnflags=0))
		elif elevator and classname == "multi_manager" and re.fullmatch(r"call_[1-6]", keys.get("targetname", "")):
			out.append(call_floor(ent))
		elif elevator and classname == "scripted_trainsequence":
			out.append([(k, "floor1_pos" if k == "m_iszDestination" else v) for k, v in ent])
		else:
			replace = {"*installtest": "fluorolight", "+*callto.doors": "+floor1_doors", **groups}
			out.append([("m_iObeyTriggerMode" if k == "onoffmode" else k, replace.get(v, v)) for k, v in ent])

	return out + elevator_logic() if elevator else out


def main():
	if len(sys.argv) != 3:
		sys.exit(__doc__)
	entities = read_map(sys.argv[1])
	text = "".join("{\n" + "".join(f'"{k}" "{v}"\n' for k, v in ent) + "}\n" for ent in convert(entities))
	with open(sys.argv[2], "w", encoding="latin-1") as f:
		f.write(text)


if __name__ == "__main__":
	main()
