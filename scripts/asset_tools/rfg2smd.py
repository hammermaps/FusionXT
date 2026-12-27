#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Turns a group file of the Red Faction level editor (.rfg, version 200) into a studio model source.

rfg2smd.py group.rfg texture_dir out_dir --name name [--scale 40] [--skip-uid 75 ...]

Writes name.smd, name.qc and one 8 bit BMP per texture; pxstudiomdl builds the model from the qc.
The model looks along +x, y is to its left. Faces with an "invisible" texture are dropped, faces whose
texture is not in the directory get a plain metal. Needs Pillow.
"""
import argparse
import struct
from pathlib import Path

from PIL import Image

PLAIN = "plain.bmp"


class Reader:
	def __init__(self, data):
		self.data, self.pos = data, 0

	def read(self, fmt):
		values = struct.unpack_from("<" + fmt, self.data, self.pos)
		self.pos += struct.calcsize("<" + fmt)
		return values

	def one(self, fmt="I"):
		return self.read(fmt)[0]

	def string(self):
		length = self.one("H")
		text = self.data[self.pos:self.pos + length].decode("latin1")
		self.pos += length
		return text


def brushes(path):
	r = Reader(Path(path).read_bytes())
	if r.one() != 0xD43DD00D or r.one() != 200:
		raise SystemExit(f"{path}: not a Red Faction group of version 200")
	r.one()
	r.string()
	r.one("B")
	for _ in range(r.one()):
		uid = r.one()
		pos = r.read("3f")
		forward, right, up = r.read("3f"), r.read("3f"), r.read("3f")
		r.read("2I")
		r.string()
		textures = [r.string() for _ in range(r.one())]
		r.read("4I")
		verts = [r.read("3f") for _ in range(r.one())]
		faces = []
		for _ in range(r.one()):
			normal = r.read("4f")[:3]
			texture, surface = r.read("Ii")
			r.read("7I")
			corners = []
			for _ in range(r.one()):
				index, u, v = r.read("Iff")
				if surface != -1:
					r.read("2f")
				corners.append((index, u, v))
			faces.append((textures[texture], normal, corners))
		if r.one():
			raise SystemExit(f"{path}: surfaces are not supported")
		r.read("IiI")

		def turn(v, right=right, up=up, forward=forward):
			return tuple(v[0] * right[i] + v[1] * up[i] + v[2] * forward[i] for i in range(3))

		world = [tuple(a + b for a, b in zip(turn(v), pos)) for v in verts]
		yield uid, world, [(t, turn(n), c) for t, n, c in faces]


def main():
	parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
	parser.add_argument("group")
	parser.add_argument("textures")
	parser.add_argument("out")
	parser.add_argument("--name", required=True)
	parser.add_argument("--scale", type=float, default=40.0, help="units per meter")
	parser.add_argument("--skip-uid", type=int, nargs="*", default=[])
	args = parser.parse_args()
	out, source = Path(args.out), Path(args.textures)
	out.mkdir(parents=True, exist_ok=True)
	have = {p.name.lower(): p for p in source.iterdir()}

	# left handed, y up, meters -> right handed, z up, game units
	def convert(v):
		return (v[2], -v[0], v[1])

	used, triangles = {}, []
	for uid, verts, faces in brushes(args.group):
		if uid in args.skip_uid:
			continue
		for texture, normal, corners in faces:
			if "invisible" in texture.lower():
				continue
			found = have.get(texture.lower())
			name = Path(texture).stem.lower() + ".bmp" if found else PLAIN
			used[name] = found
			n = convert(normal)
			points = [(tuple(c * args.scale for c in convert(verts[i])), u, 1.0 - v) for i, u, v in corners]
			for k in range(1, len(points) - 1):
				tri = [points[0], points[k], points[k + 1]]
				a = [tri[1][0][i] - tri[0][0][i] for i in range(3)]
				b = [tri[2][0][i] - tri[0][0][i] for i in range(3)]
				cross = (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
				if sum(p * q for p, q in zip(cross, n)) < 0:
					tri[1], tri[2] = tri[2], tri[1]
				triangles.append((name, n, tri))

	for name, path in used.items():
		image = Image.open(path).convert("RGB") if path else Image.new("RGB", (64, 64), (74, 78, 80))
		image.quantize(256).save(out / name)

	with open(out / f"{args.name}.smd", "w") as f:
		f.write('version 1\nnodes\n0 "root" -1\nend\nskeleton\ntime 0\n0 0 0 0 0 0 0\nend\ntriangles\n')
		for name, n, tri in triangles:
			f.write(name + "\n")
			for p, u, v in tri:
				f.write("0 {:.4f} {:.4f} {:.4f} {:.4f} {:.4f} {:.4f} {:.5f} {:.5f}\n".format(*p, *n, u, v))
		f.write("end\n")
	(out / f"{args.name}.qc").write_text(
		f'$modelname "{args.name}.mdl"\n$cd "."\n$cdtexture "."\n$freecoords\n$origin 0 0 0 -90\n'
		f'$body "body" "{args.name}"\n$sequence "idle" "{args.name}" fps 1\n')
	print(f"{args.name}: {len(triangles)} triangles, {len(used)} textures")


if __name__ == "__main__":
	main()
