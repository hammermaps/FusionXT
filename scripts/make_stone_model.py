#!/usr/bin/env python3
"""Creates game_dir/models/blast_stones.mdl: small stones which explosions throw up.

Eight irregular stones of different size, one per body, with a computed texture, so the
model holds no foreign material. Needs pxstudiomdl of a built devkit:

  make_stone_model.py [path to pxstudiomdl]

Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
"""

import math
import os
import random
import shutil
import struct
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIZES = (3.0, 3.5, 4.0, 5.0, 6.0, 7.5, 9.0, 12.0)	# radius in units; the game draws them at half size
TEXTURE = 64


def write_texture(path):
	rng = random.Random(7)
	palette = b''.join(struct.pack('<BBBB', int(i * 0.52), int(i * 0.60), int(i * 0.68), 0) for i in range(256))	# blue, green, red
	coarse = [[rng.random() for _ in range(9)] for _ in range(9)]
	rows = []
	for y in range(TEXTURE):
		row = bytearray()
		for x in range(TEXTURE):
			u, v = x * 8 / TEXTURE, y * 8 / TEXTURE
			i, j, fu, fv = int(u), int(v), u % 1, v % 1
			spot = (coarse[j][i] * (1 - fu) + coarse[j][i + 1] * fu) * (1 - fv) + (coarse[j + 1][i] * (1 - fu) + coarse[j + 1][i + 1] * fu) * fv
			row.append(max(0, min(255, int(120 + 150 * (spot - 0.5) + rng.uniform(-35, 35)))))
		rows.append(bytes(row))
	data = b''.join(rows)
	with open(path, 'wb') as out:
		out.write(struct.pack('<2sIHHI', b'BM', 54 + len(palette) + len(data), 0, 0, 54 + len(palette)))
		out.write(struct.pack('<IiiHHIIiiII', 40, TEXTURE, TEXTURE, 1, 8, 0, len(data), 2835, 2835, 256, 0))
		out.write(palette + data)


def stone(radius, seed):
	"""An octahedron split once, every corner pushed in or out: flat faces, no two alike."""
	rng = random.Random(seed)
	squash = (rng.uniform(0.8, 1.3), rng.uniform(0.7, 1.1), rng.uniform(0.5, 0.85))
	corners = [(1, 0, 0), (-1, 0, 0), (0, 1, 0), (0, -1, 0), (0, 0, 1), (0, 0, -1)]
	faces = [(0, 2, 4), (2, 1, 4), (1, 3, 4), (3, 0, 4), (2, 0, 5), (1, 2, 5), (3, 1, 5), (0, 3, 5)]
	middle = {}

	def between(a, b):
		key = (min(a, b), max(a, b))
		if key not in middle:
			point = [(corners[a][k] + corners[b][k]) / 2 for k in range(3)]
			length = math.sqrt(sum(value * value for value in point))
			middle[key] = len(corners)
			corners.append(tuple(value / length for value in point))
		return middle[key]

	split = []
	for a, b, c in faces:
		ab, bc, ca = between(a, b), between(b, c), between(c, a)
		split += [(a, ab, ca), (ab, b, bc), (ca, bc, c), (ab, bc, ca)]

	points = []
	for corner in corners:
		out = radius * rng.uniform(0.6, 1.2)
		points.append([corner[k] * out * squash[k] for k in range(3)])
	return [[points[index] for index in face] for face in split]


def write_smd(path, triangles):
	with open(path, 'w') as out:
		out.write('version 1\nnodes\n0 "root" -1\nend\nskeleton\ntime 0\n0 0 0 0 0 0 0\nend\ntriangles\n')
		for a, b, c in triangles:
			u = [b[k] - a[k] for k in range(3)]
			v = [c[k] - a[k] for k in range(3)]
			normal = [u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0]]
			length = math.sqrt(sum(value * value for value in normal)) or 1.0
			normal = [value / length for value in normal]
			# the texture laid flat on the two axes the face is widest in
			drop = max(range(3), key=lambda k: abs(normal[k]))
			axes = [k for k in range(3) if k != drop]
			out.write('stone.bmp\n')
			for point in (a, b, c):
				out.write('0 %f %f %f %f %f %f %f %f\n' % (*point, *normal, point[axes[0]] / 24 + 0.5, point[axes[1]] / 24 + 0.5))
		out.write('end\n')


def main():
	compiler = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'build', 'RelWithDebInfo', 'fusionxt', 'devkit', 'pxstudiomdl')
	if not os.path.exists(compiler):
		sys.exit('no pxstudiomdl at %s, build the devkit first' % compiler)

	with tempfile.TemporaryDirectory() as folder:
		write_texture(os.path.join(folder, 'stone.bmp'))
		for number, radius in enumerate(SIZES):
			write_smd(os.path.join(folder, 'stone%d.smd' % number), stone(radius, 100 + number))
		with open(os.path.join(folder, 'idle.smd'), 'w') as out:
			out.write('version 1\nnodes\n0 "root" -1\nend\nskeleton\ntime 0\n0 0 0 0 0 0 0\nend\n')
		with open(os.path.join(folder, 'stones.qc'), 'w') as out:
			out.write('$modelname "blast_stones.mdl"\n$cd "."\n$cdtexture "."\n$scale 1.0\n$bodygroup "stone"\n{\n')
			out.write(''.join('\tstudio "stone%d"\n' % number for number in range(len(SIZES))))
			out.write('}\n$sequence "idle" "idle" fps 1\n')
		subprocess.run([os.path.abspath(compiler), 'stones.qc'], cwd=folder, check=True)
		target = os.path.join(ROOT, 'game_dir', 'models')
		os.makedirs(target, exist_ok=True)
		shutil.copy(os.path.join(folder, 'blast_stones.mdl'), target)
		print('written', os.path.join(target, 'blast_stones.mdl'))


if __name__ == '__main__':
	main()
