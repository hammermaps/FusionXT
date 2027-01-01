#!/usr/bin/env python3
"""Creates game_dir/models/tumbleweed.mdl: balls of dry twigs for env_tumbleweed.

Three different weeds, one per body, with a computed texture, so the model holds no
foreign material. Needs pxstudiomdl of a built devkit:

  make_tumbleweed_model.py [path to pxstudiomdl]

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
RADIUS = 22.0	# env_tumbleweed.cpp counts with the same
TEXTURE = 32
VARIANTS = 3


def write_texture(path):
	rng = random.Random(3)
	palette = b''.join(struct.pack('<BBBB', int(i * 0.30), int(i * 0.50), int(i * 1.0), 0) for i in range(256))	# blue, green, red
	stripes = [rng.randrange(18, 70) for _ in range(TEXTURE)]
	data = b''.join(bytes(max(0, min(255, stripes[x] + rng.randrange(-10, 11))) for x in range(TEXTURE)) for _ in range(TEXTURE))
	with open(path, 'wb') as out:
		out.write(struct.pack('<2sIHHI', b'BM', 54 + len(palette) + len(data), 0, 0, 54 + len(palette)))
		out.write(struct.pack('<IiiHHIIiiII', 40, TEXTURE, TEXTURE, 1, 8, 0, len(data), 2835, 2835, 256, 0))
		out.write(palette + data)


def add(a, b, s=1.0): return [a[k] + b[k] * s for k in range(3)]
def cross(a, b): return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]


def unit(a):
	length = math.sqrt(sum(v * v for v in a)) or 1.0
	return [v / length for v in a]


def direction(rng):
	return unit([rng.gauss(0, 1) for _ in range(3)])


def twig(rng, points, width):
	"""A tapered strip along the points, seen from both sides."""
	triangles = []
	for i in range(len(points) - 1):
		a, b = points[i], points[i + 1]
		side = unit(cross(add(b, a, -1), a))
		wa = width * (1 - 0.6 * i / (len(points) - 1))
		wb = width * (1 - 0.6 * (i + 1) / (len(points) - 1))
		corners = [add(a, side, -wa), add(a, side, wa), add(b, side, wb), add(b, side, -wb)]
		uv = [(0, 0), (0.25, 0), (0.25, 1), (0, 1)]
		shift = rng.random() * 0.75
		for order in ((0, 1, 2), (0, 2, 3), (0, 2, 1), (0, 3, 2)):
			# every side has its own normal: one which points away from the eye would glare
			first, second, third = (corners[k] for k in order)
			normal = unit(cross(add(second, first, -1), add(third, first, -1)))
			triangles.append([(corners[k], normal, (uv[k][0] + shift, uv[k][1])) for k in order])
	return triangles


def weed(seed):
	rng = random.Random(seed)
	triangles = []
	# bent twigs around the surface make the ball
	for _ in range(30):
		axis = direction(rng)
		u = unit(cross(axis, direction(rng)))
		v = cross(axis, u)
		reach = RADIUS * rng.uniform(0.72, 1.0)
		sweep = rng.uniform(1.6, 3.4)
		points = []
		for i in range(7):
			t = sweep * i / 6
			r = reach * rng.uniform(0.86, 1.1)
			points.append(add(add([c * r * math.cos(t) for c in u], v, r * math.sin(t)), axis, rng.uniform(-3, 3)))
		triangles += twig(rng, points, rng.uniform(0.55, 1.1))
	# thicker stems from the root to the outside
	for _ in range(14):
		end = direction(rng)
		points = [add([c * RADIUS * 0.12 for c in direction(rng)], [0, 0, 0])]
		for i in range(1, 4):
			points.append(add([c * RADIUS * 0.95 * i / 3 for c in end], direction(rng), 3.0))
		triangles += twig(rng, points, 1.1)
	return triangles


def write_smd(path, triangles):
	with open(path, 'w') as out:
		out.write('version 1\nnodes\n0 "root" -1\nend\nskeleton\ntime 0\n0 0 0 0 0 0 0\nend\ntriangles\n')
		for triangle in triangles:
			out.write('twig.bmp\n')
			for point, normal, uv in triangle:
				out.write('0 %f %f %f %f %f %f %f %f\n' % (*point, *normal, *uv))
		out.write('end\n')


def main():
	compiler = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'build', 'Debug', 'fusionxt', 'devkit', 'pxstudiomdl')
	if not os.path.exists(compiler):
		sys.exit('no pxstudiomdl at %s, build the devkit first' % compiler)

	with tempfile.TemporaryDirectory() as folder:
		write_texture(os.path.join(folder, 'twig.bmp'))
		for number in range(VARIANTS):
			write_smd(os.path.join(folder, 'weed%d.smd' % number), weed(200 + number))
		with open(os.path.join(folder, 'idle.smd'), 'w') as out:
			out.write('version 1\nnodes\n0 "root" -1\nend\nskeleton\ntime 0\n0 0 0 0 0 0 0\nend\n')
		with open(os.path.join(folder, 'weed.qc'), 'w') as out:
			out.write('$modelname "tumbleweed.mdl"\n$cd "."\n$cdtexture "."\n$scale 1.0\n$bodygroup "weed"\n{\n')
			out.write(''.join('\tstudio "weed%d"\n' % number for number in range(VARIANTS)))
			# unlit: thin twigs would glare at their edges, whatever their color is
			out.write('}\n$texrendermode "twig.bmp" "fullbright"\n$sequence "idle" "idle" fps 1\n')
		subprocess.run([os.path.abspath(compiler), 'weed.qc'], cwd=folder, check=True)
		target = os.path.join(ROOT, 'game_dir', 'models')
		os.makedirs(target, exist_ok=True)
		shutil.copy(os.path.join(folder, 'tumbleweed.mdl'), target)
		print('written', os.path.join(target, 'tumbleweed.mdl'))


if __name__ == '__main__':
	main()
