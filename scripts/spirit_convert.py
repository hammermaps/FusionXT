#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Writes maps/spiritdemo.ent: the entities of the demo map of Spirit of Half-Life,
with what Spirit does in another way expressed with our entities. The map itself
stays unchanged.

 - watcher             -> multi_watcher
 - env_rain (a volume) -> func_rainvolume, the lightning one -> env_beam
 - info_alias/info_group: the elevator sets the destination and the doors of the
   called floor with trigger_changevalue instead of renaming an alias
 - onoffmode           -> m_iObeyTriggerMode
 - movewith, immediatemode, "+name"/"-name" are understood by the game

usage: spirit_convert.py <spiritdemo.bsp> <out.ent>
"""
import re
import struct
import sys

LUMP_ENTITIES = 0
LUMP_MODELS = 14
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
	models = lump(LUMP_MODELS)
	boxes = [struct.unpack_from("<6f", models, 64 * i) for i in range(len(models) // 64)]
	return entities, boxes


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
	return out


def lightning(ent, box):
	mins, maxs = box[:3], box[3:]
	out = [entity("env_beam", targetname=dict(ent)["targetname"], origin=SPOT, LightningStart="storm_top", LightningEnd="storm_ground",
		texture="sprites/lgtning.spr", BoltWidth=50, NoiseAmplitude=20, life=0.1, StrikeTime=0.4, damage=0,
		renderamt=255, rendercolor=dict(ent).get("rendercolor", "180 255 96"), spawnflags=0)]
	for fx, fy in ((0.2, 0.2), (0.8, 0.3), (0.3, 0.8), (0.7, 0.7), (0.5, 0.5)):
		x = int(mins[0] + (maxs[0] - mins[0]) * fx)
		y = int(mins[1] + (maxs[1] - mins[1]) * fy)
		out.append(entity("info_target", targetname="storm_top", origin=f"{x} {y} {int(maxs[2]) - 8}"))
		out.append(entity("info_target", targetname="storm_ground", origin=f"{x} {y} {int(mins[2]) + 8}"))
	return out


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


def convert(entities, boxes):
	out = []
	for ent in entities:
		keys = dict(ent)
		classname = keys.get("classname")

		if classname in ("info_alias", "info_group"):
			continue
		if classname == "watcher":
			out.append(watcher(ent))
		elif classname == "env_rain" and keys.get("texture", "").endswith("lgtning.spr"):
			out += lightning(ent, boxes[int(keys["model"][1:])])
		elif classname == "env_rain":
			# its flag 1 means "starts off", which a rain with a name does anyway
			out.append(entity("func_rainvolume", model=keys["model"], targetname=keys["targetname"],
				rendercolor=keys.get("rendercolor", "0 0 0"), intensity=200, spawnflags=0))
		elif classname == "multi_manager" and re.fullmatch(r"call_[1-6]", keys.get("targetname", "")):
			out.append(call_floor(ent))
		elif classname == "scripted_trainsequence":
			out.append([(k, "floor1_pos" if k == "m_iszDestination" else v) for k, v in ent])
		else:
			replace = {"*installtest": "fluorolight", "+*callto.doors": "+floor1_doors"}
			out.append([("m_iObeyTriggerMode" if k == "onoffmode" else k, replace.get(v, v)) for k, v in ent])

	return out + elevator_logic()


def main():
	if len(sys.argv) != 3:
		sys.exit(__doc__)
	entities, boxes = read_map(sys.argv[1])
	text = "".join("{\n" + "".join(f'"{k}" "{v}"\n' for k, v in ent) + "}\n" for ent in convert(entities, boxes))
	with open(sys.argv[2], "w", encoding="latin-1") as f:
		f.write(text)


if __name__ == "__main__":
	main()
