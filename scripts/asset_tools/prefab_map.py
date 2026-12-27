#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Places objects of a Worldcraft prefab collection (.rmf 2.2) into a map (Valve 220 format).

prefab_map.py collection.rmf layout.json key map

layout.json: {"wads": ["halflife.wad"], key: [[object, x, y, z, yaw], ...]}. "object" is the number of a top level
object of the collection (--list shows them), x y z the middle of its floor, yaw turns it counter-clockwise.
Loose brushes become func_detail, brush entities keep their class and keys, point entities are left out.
The map is changed in place.
"""
import json
import math
import struct
import sys
from pathlib import Path


class Reader:
	def __init__(self, data):
		self.data, self.pos = data, 0

	def read(self, fmt):
		values = struct.unpack_from("<" + fmt, self.data, self.pos)
		self.pos += struct.calcsize("<" + fmt)
		return values

	def one(self, fmt="i"):
		return self.read(fmt)[0]

	def raw(self, length):
		self.pos += length
		return self.data[self.pos - length:self.pos].split(b"\0")[0].decode("latin1")

	def string(self):
		return self.raw(self.one("B"))


def face(r):
	texture = r.raw(256)
	r.read("f")
	u, v = r.read("4f"), r.read("4f")
	rotation, sx, sy = r.read("3f")
	r.raw(16)
	for _ in range(r.one()):
		r.read("3f")
	return texture, u, v, rotation, sx, sy, [r.read("3f") for _ in range(3)]


def entity_data(r):
	name = r.string()
	r.read("2i")
	keys = {}
	for _ in range(r.one()):
		key = r.string()
		keys[key] = r.string()
	r.raw(12)
	return name, keys


def read_object(r):
	kind = r.string()
	r.read("i3B")
	item = {"kind": kind, "children": [read_object(r) for _ in range(r.one())]}
	if kind == "CMapSolid":
		item["faces"] = [face(r) for _ in range(r.one())]
	elif kind == "CMapEntity":
		item["class"], item["keys"] = entity_data(r)
		r.raw(2 + 12 + 4)
	elif kind != "CMapGroup":
		raise SystemExit(f"unknown object {kind}")
	return item


def load(path):
	r = Reader(Path(path).read_bytes())
	r.one("f")
	if r.raw(3) != "RMF":
		raise SystemExit(f"{path}: not an RMF file")
	for _ in range(r.one()):
		r.raw(128 + 4 + 8)
	r.string()
	r.read("i3B")
	return [read_object(r) for _ in range(r.one())]


def parts(item, entity=None):
	"""(entity or None, solid) of an object and everything in it."""
	if item["kind"] == "CMapSolid":
		yield entity, item
	owner = item if item["kind"] == "CMapEntity" else entity
	for child in item["children"]:
		yield from parts(child, owner)


def number(value):
	return f"{round(value, 4):g}"


def place(item, x, y, z, yaw):
	found = list(parts(item))
	points = [p for _, solid in found for f in solid["faces"] for p in f[6]]
	centre = ((min(p[0] for p in points) + max(p[0] for p in points)) / 2,
		(min(p[1] for p in points) + max(p[1] for p in points)) / 2, min(p[2] for p in points))
	c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))

	def turn(v):
		return (v[0] * c - v[1] * s, v[0] * s + v[1] * c, v[2])

	def move(p):
		t = turn([a - b for a, b in zip(p, centre)])
		return (t[0] + x, t[1] + y, t[2] + z)

	def brush(solid):
		lines = []
		for texture, u, v, rotation, sx, sy, plane in solid["faces"]:
			axes = []
			for axis, scale in ((u, sx), (v, sy)):
				turned = turn(axis[:3])
				# the texture stays where it was on the object
				shift = axis[3] + (sum(a * b for a, b in zip(axis, centre)) - sum(a * b for a, b in zip(turned, (x, y, z)))) / (scale or 1)
				axes.append("[ " + " ".join(number(q) for q in (*turned, shift)) + " ]")
			corners = " ".join("( " + " ".join(number(q) for q in move(p)) + " )" for p in plane)
			lines.append(f"{corners} {texture} {axes[0]} {axes[1]} {number(rotation)} {number(sx)} {number(sy)}")
		return "{\n" + "\n".join(lines) + "\n}\n"

	owners = {}
	for owner, solid in found:
		owners.setdefault(id(owner), (owner, []))[1].append(brush(solid))
	names = {owner["keys"].get("targetname") for owner, _ in owners.values() if owner}
	text = ""
	for owner, brushes in owners.values():
		keys = dict(owner["keys"]) if owner else {}
		keys["classname"] = owner["class"] if owner else "func_detail"
		keys.pop("zhlt_lightflags", None)
		# the partner it fired stayed in the collection
		if keys.get("target") not in names:
			keys.pop("target", None)
		text += "{\n" + "".join(f'"{k}" "{v}"\n' for k, v in keys.items()) + "".join(brushes) + "}\n"
	return text


def main():
	if len(sys.argv) == 3 and sys.argv[2] == "--list":
		for index, item in enumerate(load(sys.argv[1])):
			points = [p for _, solid in parts(item) for f in solid["faces"] for p in f[6]]
			size = [round(max(p[i] for p in points) - min(p[i] for p in points)) for i in range(3)] if points else []
			textures = sorted({f[0] for _, solid in parts(item) for f in solid["faces"]})[:3]
			print(index, item.get("class", ""), size, textures)
		return
	if len(sys.argv) != 5:
		raise SystemExit(__doc__)
	objects = load(sys.argv[1])
	layout = json.loads(Path(sys.argv[2]).read_text())
	target = Path(sys.argv[4])
	text = target.read_text()
	start = text.index('"wad" "') + len('"wad" "')
	end = text.index('"', start)
	wads = text[start:end].split(";")
	text = text[:start] + ";".join(wads + [w for w in layout["wads"] if w not in wads]) + text[end:]
	placed = layout[sys.argv[3]]
	target.write_text(text + "".join(place(objects[i], x, y, z, yaw) for i, x, y, z, yaw in placed))
	print(f"{target.name}: {len(placed)} prefabs")


if __name__ == "__main__":
	main()
