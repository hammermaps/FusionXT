#!/usr/bin/env python3
"""Creates game_dir/models/desert/*.mdl: plants, dead wood, rocks and props of a red rock desert.

Every shape and texture is computed here, so the models hold no foreign material.
Rocks, trunks and most props carry a collision shape (env_static, flag 64).
game_dir/scripts/desert.mat takes the gloss off them: a low sun would give silver edges.
Needs pxstudiomdl of a built devkit:

  make_desert_models.py [path to pxstudiomdl]

It writes two sets: models/desert (low poly, 128 pixel textures) and models/desert_hd
(finer shapes, smooth edges, shared 512 pixel textures with normal maps in
textures/desert). The collision shapes of both are coarse.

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
import zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIZE = 128
HD_SIZE = 512	# the shared pictures, the models hold a copy of half that size
# height of the bumps, how far the surface is pushed out of its place (units), per material
RELIEF = {'rock': (3.0, 2.2), 'sandstone': (2.6, 2.4), 'wood': (3.0, 0.9), 'straw': (1.2, 0), 'olive': (1.5, 0),
	'cactus': (3.5, 0.25), 'red': (1.0, 0.2), 'bone': (1.2, 0.3), 'rust': (1.6, 0.5)}

# name: darkest and brightest color (red, green, blue), size of a painted patch in pixels, grain along v
TEXTURES = {
	'rock': ((62, 24, 14), (184, 92, 52), 14, False),
	'sandstone': ((96, 46, 24), (206, 128, 72), 16, False),
	'wood': ((40, 20, 9), (150, 90, 48), 6, True),
	'straw': ((100, 58, 14), (214, 156, 60), 5, True),
	'olive': ((40, 44, 18), (132, 130, 62), 7, False),
	'cactus': ((28, 46, 18), (112, 132, 54), 12, True),
	'red': ((90, 16, 14), (196, 56, 40), 8, False),
	'bone': ((128, 106, 82), (232, 214, 182), 10, False),
	'rust': ((50, 22, 14), (168, 86, 46), 9, False),
}


def write_texture(path, name):
	dark, bright, patch, grain = TEXTURES[name]
	rng = random.Random(name)
	palette = b''.join(struct.pack('<BBBB', *[int(dark[k] + (bright[k] - dark[k]) * i / 255) for k in (2, 1, 0)], 0) for i in range(256))
	across, along = SIZE // patch, max(1, SIZE // (patch * (6 if grain else 1)))
	patches = [[rng.uniform(55, 200) for _ in range(across)] for _ in range(along)]
	rows = []
	for y in range(SIZE):
		row = bytearray()
		for x in range(SIZE):
			shift = patch // 2 if (y * along // SIZE) % 2 else 0	# patches in staggered rows, like brush strokes
			i, j = (x + shift) * across // SIZE % across, y * along // SIZE
			edge = 1.0 if (x + shift) % patch and y % (patch * (6 if grain else 1)) else 0.8
			row.append(max(0, min(255, int(patches[j][i] * edge + rng.uniform(-16, 16)))))
		rows.append(bytes(row))
	data = b''.join(rows)
	with open(path, 'wb') as out:
		out.write(struct.pack('<2sIHHI', b'BM', 54 + len(palette) + len(data), 0, 0, 54 + len(palette)))
		out.write(struct.pack('<IiiHHIIiiII', 40, SIZE, SIZE, 1, 8, 0, len(data), 2835, 2835, 256, 0))
		out.write(palette + data)


def lattice(rng, nx, ny):
	return [[rng.random() for _ in range(nx)] for _ in range(ny)]


def noise(grid, u, v):
	"""Tiling value noise, u and v are 0 - 1."""
	ny, nx = len(grid), len(grid[0])
	x, y = u * nx, v * ny
	i, j, fx, fy = int(x), int(y), x % 1, y % 1
	fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
	a, b = grid[j % ny], grid[(j + 1) % ny]
	return (a[i % nx] + (a[(i + 1) % nx] - a[i % nx]) * fx) * (1 - fy) + (b[i % nx] + (b[(i + 1) % nx] - b[i % nx]) * fx) * fy


def painted(name):
	"""Shade 0 - 255 and height 0 - 1 of every pixel of an HD texture."""
	_, _, patch, grain = TEXTURES[name]
	rng = random.Random(name + ' hd')
	stretch = 8 if grain else 1
	across, along = SIZE // patch, max(1, SIZE // (patch * (6 if grain else 1)))
	patches = lattice(rng, across, along)
	octaves = [(lattice(rng, n, max(2, n // stretch)), weight) for n, weight in ((8, 0.34), (24, 0.27), (64, 0.22), (192, 0.17))]
	warp = lattice(rng, 12, 12)
	cracks = lattice(rng, 6, max(2, 6 // stretch) if grain else 6)
	shades, heights = [], []
	for y in range(HD_SIZE):
		v = y / HD_SIZE
		for x in range(HD_SIZE):
			u = x / HD_SIZE
			bend = noise(warp, u, v) - 0.5
			rough = sum(noise(grid, u + bend * 0.05, v + bend * 0.03) * weight for grid, weight in octaves)
			stroke = patches[int((v + bend * 0.04) * along) % along][int((u + bend * 0.06) * across + (int(v * along) % 2) * 0.5) % across]
			crack = max(0.0, 1 - abs(noise(cracks, u + bend * 0.12, v - bend * 0.12) - 0.5) * 22)
			if name == 'cactus':
				rough = rough * 0.5 + 0.5 * abs(math.sin(u * math.pi * 14))	# ribs
				crack = 0
			elif name in ('straw', 'olive', 'red'):
				crack = 0
			height = max(0.0, min(1.0, 0.5 + (rough - 0.5) * 1.5 - crack * 0.45))
			heights.append(height)
			shades.append(max(0, min(255, int(128 + (stroke - 0.5) * 80 + (height - 0.5) * 190 + rng.uniform(-10, 10)))))
	return shades, heights


def write_png(path, rgb):
	"""rgb: HD_SIZE * HD_SIZE * 3 bytes"""
	def chunk(kind, data):
		return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
	rows = b''.join(b'\x00' + rgb[y * HD_SIZE * 3:(y + 1) * HD_SIZE * 3] for y in range(HD_SIZE))
	with open(path, 'wb') as out:
		out.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', HD_SIZE, HD_SIZE, 8, 2, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))


def write_hd_texture(folder, shared, name):
	"""Picture and normal map for the game, a small copy for the model itself."""
	dark, bright = TEXTURES[name][:2]
	shades, heights = painted(name)
	ramp = [bytes(int(dark[k] + (bright[k] - dark[k]) * i / 255) for k in range(3)) for i in range(256)]
	write_png(os.path.join(shared, name + '_hd.png'), b''.join(ramp[s] for s in shades))
	normals, strength = bytearray(), RELIEF[name][0]
	for y in range(HD_SIZE):
		for x in range(HD_SIZE):
			dx = heights[y * HD_SIZE + (x + 1) % HD_SIZE] - heights[y * HD_SIZE + x - 1 + (HD_SIZE if x == 0 else 0)]
			dy = heights[(y + 1) % HD_SIZE * HD_SIZE + x] - heights[(y - 1) % HD_SIZE * HD_SIZE + x]
			n = unit((-dx * strength, dy * strength, 1.0))
			normals += bytes(int(127.5 + 127.5 * c) for c in n)
	write_png(os.path.join(shared, name + '_hd_norm.png'), bytes(normals))
	half = HD_SIZE // 2
	palette = b''.join(ramp[i][::-1] + b'\x00' for i in range(256))
	data = b''.join(bytes(shades[y * 2 * HD_SIZE + x * 2] for x in range(half)) for y in reversed(range(half)))
	with open(os.path.join(folder, name + '_hd.bmp'), 'wb') as out:
		out.write(struct.pack('<2sIHHI', b'BM', 54 + len(palette) + len(data), 0, 0, 54 + len(palette)))
		out.write(struct.pack('<IiiHHIIiiII', 40, half, half, 1, 8, 0, len(data), 2835, 2835, 256, 0))
		out.write(palette + data)


def add(a, b, s=1.0): return [a[k] + b[k] * s for k in range(3)]
def sub(a, b): return [a[k] - b[k] for k in range(3)]
def cross(a, b): return [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
def dot(a, b): return sum(a[k] * b[k] for k in range(3))


def unit(a):
	length = math.sqrt(dot(a, a)) or 1.0
	return [v / length for v in a]


class Mesh:
	"""Flat shaded triangles with their texture, and the triangles which stop the player."""

	def __init__(self, seed, hd=False):
		self.rng = random.Random(seed)
		self.hd = hd
		self.shown, self.solid = [], []
		self.leaves = []	# thin things which are never pushed out of place

	def face(self, texture, points, mid=None, collide=False):
		"""Triangle fan, wound so that it looks away from mid."""
		points = list(points)
		normal = cross(sub(points[1], points[0]), sub(points[2], points[0]))
		if math.sqrt(dot(normal, normal)) < 1e-4:
			return
		if mid is not None and dot(normal, sub(points[0], mid)) < 0:
			points.reverse()
			normal = [-v for v in normal]
		normal = unit(normal)
		drop = max(range(3), key=lambda k: abs(normal[k]))
		u, v = [k for k in range(3) if k != drop]
		shift = (self.rng.random(), self.rng.random())
		for i in range(1, len(points) - 1):
			triangle = [(p, normal, (p[u] / 80 + shift[0], p[v] / 80 + shift[1])) for p in (points[0], points[i], points[i + 1])]
			self.shown.append((texture, triangle))
			if collide:
				self.solid.append((texture, triangle))

	def rock(self, center, radius, texture='rock', jitter=0.22, collide=True, floor=None, levels=1):
		"""Irregular boulder: a split octahedron, every corner pushed in or out."""
		corners = [[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]]
		faces = [(0, 2, 4), (2, 1, 4), (1, 3, 4), (3, 0, 4), (2, 0, 5), (1, 2, 5), (3, 1, 5), (0, 3, 5)]
		for _ in range(levels):
			middle, split = {}, []

			def between(a, b):
				key = (min(a, b), max(a, b))
				if key not in middle:
					middle[key] = len(corners)
					corners.append(unit(add(corners[a], corners[b])))
				return middle[key]

			for a, b, c in faces:
				ab, bc, ca = between(a, b), between(b, c), between(c, a)
				split += [(a, ab, ca), (ab, b, bc), (ca, bc, c), (ab, bc, ca)]
			faces = split
		points = []
		for corner in corners:
			push = self.rng.uniform(1 - jitter, 1 + jitter)
			point = [center[k] + corner[k] * radius[k] * push for k in range(3)]
			if floor is not None:
				point[2] = max(point[2], floor)
			points.append(point)
		for face in faces:
			self.face(texture, [points[i] for i in face], center, collide)

	def tube(self, path, radii, texture='wood', sides=5, collide=False, jitter=0.1, cap=True):
		"""Trunk, branch or cactus arm along the points."""
		if self.hd and max(radii) >= 4:	# thin twigs would only cost triangles
			sides *= 2
		rings, ahead = [], None
		for i, point in enumerate(path):
			ahead = unit(sub(path[min(i + 1, len(path) - 1)], path[max(i - 1, 0)]))
			side = unit(cross(ahead, [0, 0, 1] if abs(ahead[2]) < 0.9 else [1, 0, 0]))
			other = cross(ahead, side)
			ring = []
			for s in range(sides):
				a = math.tau * s / sides
				r = radii[i] * self.rng.uniform(1 - jitter, 1 + jitter)
				ring.append(add(add(point, side, math.cos(a) * r), other, math.sin(a) * r))
			rings.append(ring)
		for i in range(len(path) - 1):
			mid = [(path[i][k] + path[i + 1][k]) / 2 for k in range(3)]
			for s in range(sides):
				t = (s + 1) % sides
				self.face(texture, (rings[i][s], rings[i][t], rings[i + 1][t]), mid, collide)
				self.face(texture, (rings[i][s], rings[i + 1][t], rings[i + 1][s]), mid, collide)
		if cap:
			self.face(texture, rings[0], add(path[0], sub(path[1], path[0]), 0.5), collide)
			self.face(texture, rings[-1], add(path[-1], sub(path[-2], path[-1]), 0.5), collide)

	def box(self, center, size, yaw=0.0, roll=0.0, texture='wood', collide=True, jitter=0.0):
		c, s, cr, sr = math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), math.cos(math.radians(roll)), math.sin(math.radians(roll))
		corners = []
		for i in range(8):
			p = [(1 if i >> k & 1 else -1) * size[k] / 2 + self.rng.uniform(-jitter, jitter) for k in range(3)]
			p = [p[0], p[1] * cr - p[2] * sr, p[1] * sr + p[2] * cr]
			corners.append(add(center, [p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2]]))
		for face in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 4, 5, 1), (2, 3, 7, 6), (0, 2, 6, 4), (1, 5, 7, 3)):
			self.face(texture, [corners[i] for i in face], center, collide)

	def blade(self, base, tip, width, texture='straw'):
		"""Pointed leaf, seen from both sides."""
		side = unit(cross(sub(tip, base), [0, 0, 1] if abs(unit(sub(tip, base))[2]) < 0.99 else [1, 0, 0]))
		if not self.hd:
			corners = (add(base, side, -width), add(base, side, width), tip)
			self.face(texture, corners)
			self.face(texture, corners[::-1])
			return
		# three pieces which bend down towards the tip
		sag = math.dist(base, tip) * 0.12
		spine = [add(add(base, sub(tip, base), k / 3), [0, 0, 1], sag * math.sin(math.pi * k / 3)) for k in range(4)]
		start = len(self.shown)
		for k in range(3):
			a, b, wa, wb = spine[k], spine[k + 1], width * (1 - k / 3), width * (1 - (k + 1) / 3)
			for corners in ((add(a, side, -wa), add(a, side, wa), add(b, side, wb)), (add(a, side, -wa), add(b, side, wb), add(b, side, -wb))):
				self.face(texture, corners)
				self.face(texture, corners[::-1])
		self.leaves += self.shown[start:]
		del self.shown[start:]

	def refine(self):
		"""Splits long edges, pushes the surface by a noise of the place and smooths the soft edges."""
		low = [min(p[0][k] for _, tri in self.shown for p in tri) for k in range(3)] if self.shown else [0, 0, 0]
		high = [max(p[0][k] for _, tri in self.shown for p in tri) for k in range(3)] if self.shown else [1, 1, 1]
		longest = max(8.0, math.dist(low, high) / 11)
		grids = [[lattice(self.rng, 11, 13) for _ in range(3)] for _ in range(3)]

		def push(point, amount):
			# the same place always moves the same way, so no cracks open between the faces
			scale = longest * 2.2
			return [point[k] + amount * sum(noise(grids[k][axis], (point[(axis + 1) % 3] + point[axis] * 0.37) / scale / 11, (point[(axis + 2) % 3] - point[axis] * 0.61) / scale / 13) - 0.5 for axis in range(3)) for k in range(3)]

		done = []

		def split(texture, tri, depth=0):
			# wires, twigs and spikes stay as they are
			thin = depth == 0 and min(math.dist(tri[i][0], tri[(i + 1) % 3][0]) for i in range(3)) < 2.5
			long = [not thin and depth < 4 and math.dist(tri[i][0], tri[(i + 1) % 3][0]) > longest for i in range(3)]
			if not any(long):
				done.append((texture, tri))
				return
			middle = [([(a + b) / 2 for a, b in zip(tri[i][0], tri[(i + 1) % 3][0])], tri[i][1], tuple((a + b) / 2 for a, b in zip(tri[i][2], tri[(i + 1) % 3][2]))) if long[i] else None for i in range(3)]
			if all(long):
				parts = [(tri[0], middle[0], middle[2]), (middle[0], tri[1], middle[1]), (middle[2], middle[1], tri[2]), (middle[0], middle[1], middle[2])]
			else:
				i = next(i for i in range(3) if long[i] and not long[(i + 2) % 3])	# rotate: the first edge is split, the last is not
				a, b, c = tri[i], tri[(i + 1) % 3], tri[(i + 2) % 3]
				ab, bc = middle[i], middle[(i + 1) % 3]
				parts = [(a, ab, c), (ab, b, c)] if bc is None else [(ab, b, bc), (a, ab, bc), (a, bc, c)]
			for part in parts:
				split(texture, list(part), depth + 1)

		for texture, tri in self.shown:
			split(texture, tri)
		moved, around = [], {}
		for texture, tri in done:
			points = [push(p[0], RELIEF[texture][1]) for p in tri]
			normal = unit(cross(sub(points[1], points[0]), sub(points[2], points[0])))
			keys = [tuple(round(v, 2) for v in p) for p in points]
			for key in keys:
				around.setdefault(key, []).append(normal)
			moved.append((texture, tri, points, normal, keys))
		self.shown = []
		for texture, tri, points, normal, keys in moved:
			corners = []
			for i in range(3):
				# edges sharper than about 50 degrees stay sharp
				near = [n for n in around[keys[i]] if dot(n, normal) > 0.64]
				corners.append((points[i], unit([sum(n[k] for n in near) for k in range(3)]), tri[i][2]))
			self.shown.append((texture, corners))
		self.shown += self.leaves

	def pebbles(self, spread, count, size=(3, 7)):
		for _ in range(count):
			r = self.rng.uniform(*size)
			a, d = self.rng.uniform(0, math.tau), self.rng.uniform(0.3, 1) * spread
			self.rock((math.cos(a) * d, math.sin(a) * d, r * 0.3), (r, r, r * 0.6), collide=False, floor=-1, levels=0, jitter=0.35)

	def branches(self, start, ahead, length, radius, depth):
		"""Bent, forking dead branch."""
		rng = self.rng
		path, radii, point = [start], [radius], start
		for i in range(1, 3):
			ahead = unit(add(ahead, [rng.uniform(-0.4, 0.4), rng.uniform(-0.4, 0.4), rng.uniform(-0.2, 0.35)]))
			point = add(point, ahead, length / 2)
			path.append(point)
			radii.append(radius * (1 - 0.25 * i))
		self.tube(path, radii, sides=4 if radius < 4 else 5, cap=False)
		if depth:
			for fork in range(2):
				side = unit(add(ahead, [rng.uniform(-0.9, 0.9), rng.uniform(-0.9, 0.9), rng.uniform(-0.1, 0.8)]))
				self.branches(path[1 + fork], side, length * rng.uniform(0.5, 0.75), radii[1 + fork] * 0.75, depth - 1)


# plants

def grass(m, height, blades):
	for _ in range(blades):
		a, lean = m.rng.uniform(0, math.tau), m.rng.uniform(0.05, 0.7)
		base = (math.cos(a) * m.rng.uniform(0, height * 0.18), math.sin(a) * m.rng.uniform(0, height * 0.18), 0)
		h = height * m.rng.uniform(0.55, 1.0)
		m.blade(base, add(base, [math.cos(a) * h * lean, math.sin(a) * h * lean, h]), height * 0.045)


def scrub(m, height, twigs, leaves=True):
	for _ in range(twigs):
		a = m.rng.uniform(0, math.tau)
		start = (math.cos(a) * 3, math.sin(a) * 3, 0)
		ahead = unit([math.cos(a) * m.rng.uniform(0.2, 1), math.sin(a) * m.rng.uniform(0.2, 1), 1])
		path = [start, add(start, ahead, height * 0.45)]
		path.append(add(path[1], unit(add(ahead, [m.rng.uniform(-0.8, 0.8), m.rng.uniform(-0.8, 0.8), 0.1])), height * 0.4))
		m.tube(path, (height * 0.035, height * 0.022, height * 0.008), sides=4, cap=False)
		for _ in range(14 if leaves else 5):
			at = add(path[1 + m.rng.randrange(2)], [m.rng.uniform(-1, 1) * height * 0.18 for _ in range(3)])
			out = unit([m.rng.uniform(-1, 1), m.rng.uniform(-1, 1), m.rng.uniform(-0.3, 1)])
			if leaves:
				m.blade(at, add(at, out, height * 0.16), height * 0.05, 'olive')
			else:
				m.blade(at, add(at, out, height * 0.2), height * 0.018, 'wood')	# thorns


def pad(m, center, width, height, tilt):
	"""Flat disc of a prickly pear."""
	m.rock((0, 0, 0) if center is None else center, (width, width * 0.22, height), 'cactus', 0.06, False)
	for _ in range(8):
		a, b = m.rng.uniform(0, math.tau), m.rng.uniform(-0.9, 0.9)
		out = unit([math.cos(a), math.sin(a), b])
		at = [center[0] + out[0] * width * 0.85, center[1] + out[1] * width * 0.22, center[2] + out[2] * height * 0.85]
		m.blade(at, add(at, out, 3.5), 0.6, 'bone')


def prickly_pear(m):
	for center, width, height in (((0, 0, 13), 10, 14), ((-13, 2, 27), 9, 12), ((12, -2, 30), 10, 13), ((15, 0, 50), 7, 9)):
		pad(m, center, width, height, 0)
		if center[2] > 20:
			for dx in (-4, 4):
				m.rock((center[0] + dx, center[1], center[2] + height), (2.6, 2.6, 3.4), 'red', 0.15, False, levels=0)


def barrel(m):
	m.rock((0, 0, 12), (14, 14, 14), 'cactus', 0.03, True, floor=0)
	for s in range(12):
		a = math.tau * s / 12
		for z, r in ((6, 13), (13, 14), (20, 11)):
			at = (math.cos(a) * r, math.sin(a) * r, z)
			m.blade(at, add(at, [math.cos(a), math.sin(a), 0.3], 4), 0.6, 'bone')


def saguaro(m):
	m.tube([(0, 0, 0), (0, 0, 80), (1, 0, 150), (1, 0, 170), (1, 0, 178)], (13, 12, 11, 8, 2), 'cactus', 8, True, 0.04)
	for side, low, high, top in ((1, 62, 82, 140), (-1, 90, 106, 152)):
		m.tube([(0, 0, low), (side * 24, 0, low + 4), (side * 30, 0, high), (side * 30, 0, top - 6), (side * 30, 0, top)], (8, 8, 8, 6.5, 2), 'cactus', 7, True, 0.04)


def yucca(m):
	for _ in range(46):
		a, up = m.rng.uniform(0, math.tau), m.rng.uniform(0.1, 1.3)
		base = (0, 0, m.rng.uniform(3, 10))
		reach = m.rng.uniform(22, 36)
		m.blade(base, add(base, [math.cos(a) * math.cos(up) * reach, math.sin(a) * math.cos(up) * reach, math.sin(up) * reach]), 2.0, 'olive')
	m.tube([(0, 0, 6), (1, 1, 45), (0, 1, 80)], (2.2, 1.6, 1.0), 'wood', 4)
	for i in range(18):
		at = (m.rng.uniform(-6, 6), 1 + m.rng.uniform(-6, 6), 62 + i * 1.3)
		m.rock(at, (2.4, 2.4, 2.8), 'bone', 0.2, False, levels=0)


# dead wood

def snag(m):
	m.tube([(0, 0, -2), (3, 0, 40), (-1, 2, 72)], (7, 5, 3.5), collide=True)
	m.branches((-1, 2, 70), (0.6, 0.1, 1), 55, 3.5, 2)
	m.branches((3, 0, 42), (-0.9, 0.3, 0.7), 40, 2.5, 1)


def twisted(m):
	path = [(20, 0, -2), (-6, 0, 28), (-18, 4, 58), (2, 6, 84), (34, 4, 100)]
	m.tube(path, (13, 10, 8, 6, 3.5), collide=True)
	m.branches(path[4], (1, 0, 0.4), 46, 3.5, 2)
	m.branches(path[2], (-0.8, 0.4, 0.8), 42, 3.5, 2)


def split(m):
	m.tube([(0, 0, -2), (0, 0, 26)], (26, 17), sides=7, collide=True, jitter=0.25)
	m.tube([(-6, 0, 22), (-18, 2, 70), (-22, 2, 124)], (13, 10, 2), collide=True, jitter=0.3)
	m.tube([(8, 0, 22), (28, -2, 62), (48, -4, 96)], (11, 9, 2), collide=True, jitter=0.3)


def stump(m):
	m.tube([(0, 0, -2), (0, 0, 14), (1, 1, 36)], (30, 18, 16), sides=8, collide=True, jitter=0.2)
	for s in range(8):
		a = math.tau * s / 8
		m.blade((math.cos(a) * 12, math.sin(a) * 12, 34), (math.cos(a) * 10, math.sin(a) * 10, m.rng.uniform(46, 66)), 6, 'wood')
	for s in range(5):
		a = math.tau * s / 5 + 0.3
		m.tube([(math.cos(a) * 18, math.sin(a) * 18, 9), (math.cos(a) * 44, math.sin(a) * 44, -2)], (7, 2), sides=4)


def log(m):
	m.tube([(-100, 0, 18), (-20, 6, 17), (60, 0, 19), (100, -4, 22)], (19, 18, 16, 17), sides=7, collide=True, jitter=0.18)
	m.branches((-30, 4, 28), (0.1, 0.3, 1), 40, 5, 1)
	m.branches((-70, 0, 26), (-0.7, -0.5, 0.6), 34, 4, 0)


def branch_pile(m):
	for i in range(9):
		a = m.rng.uniform(0, math.tau)
		x, y = math.cos(a) * 55, math.sin(a) * 55
		m.tube([(x, y, m.rng.uniform(0, 6)), (x * 0.1, y * 0.1, m.rng.uniform(14, 30)), (-x * 0.8, -y * 0.8, m.rng.uniform(2, 16))], (4.5, 3.5, 2), sides=4, collide=i < 4)


# rocks

def scattered(m):
	m.pebbles(48, 14, (2, 6))


def small_stones(m):
	for x, y, r in ((0, 0, 17), (-34, 10, 11), (26, -16, 9), (30, 20, 13), (-12, -28, 6)):
		m.rock((x, y, r * 0.5), (r, r * 0.9, r * 0.75), floor=-2, levels=0, jitter=0.3)


def layers(m, stones, texture='rock'):
	"""stones: (x, y, z of the bottom, width, depth, height, yaw)"""
	for x, y, z, w, d, h, yaw in stones:
		m.box((x, y, z + h / 2), (w, d, h), yaw, 0, texture, True, min(h, w) * 0.16)


def shale(m):
	layers(m, ((-28, 6, -1, 52, 38, 8, 8), (20, -4, -2, 56, 44, 9, -12), (-6, 0, 6, 50, 36, 8, 24), (30, 22, -1, 30, 26, 7, 40), (16, -2, 13, 34, 30, 7, -30)))


def slabs(m):
	layers(m, ((0, 0, -3, 130, 90, 22, 4), (-6, 4, 18, 112, 80, 20, -8), (4, -2, 37, 92, 64, 18, 12), (50, -46, -3, 48, 34, 16, 35)))


def boulder(m):
	m.rock((0, 0, 34), (54, 46, 42), floor=-4, jitter=0.14)


def jagged(m):
	for x, y, h, w, roll in ((0, 0, 104, 30, -18), (30, 6, 70, 36, -30), (-34, -4, 48, 30, 14), (46, -16, 34, 42, -34)):
		m.box((x, y, h * 0.38), (w, w * 0.7, h), m.rng.uniform(-25, 25), roll * 0.6, 'rock', True, w * 0.2)
	m.pebbles(70, 8, (4, 9))


def cluster(m):
	for x, y, r in ((-28, 0, 34), (26, 8, 40), (4, -32, 20), (-60, -18, 15), (60, -20, 16), (44, 40, 12)):
		m.rock((x, y, r * 0.55), (r, r * 0.9, r * 0.9), floor=-3, levels=1 if r > 25 else 0, jitter=0.24)


def spire(m):
	m.rock((0, 0, 60), (24, 20, 96), floor=-4, jitter=0.2)
	m.rock((18, -6, 24), (18, 16, 44), floor=-4)
	m.pebbles(40, 7, (4, 8))


def mushroom(m):
	m.tube([(0, 0, -4), (0, 0, 14), (0, 0, 48), (0, 0, 84), (0, 0, 100)], (58, 34, 20, 27, 44), 'sandstone', 9, True, 0.16)
	m.rock((0, 0, 112), (70, 62, 20), 'sandstone', 0.12, floor=98)
	m.pebbles(80, 9, (4, 10))


def ledge(m):
	m.tube([(-22, 0, -4), (-22, 0, 24), (-22, 0, 52), (-22, 0, 70)], (58, 40, 42, 62), 'sandstone', 8, True, 0.18)
	layers(m, ((-18, 0, 66, 124, 96, 22, 6), (58, 18, -3, 62, 52, 34, -18), (76, -34, -3, 40, 36, 20, 22)), 'sandstone')
	m.pebbles(96, 10, (4, 9))


def block(m):
	m.box((0, 0, 40), (150, 92, 88), 6, 4, 'rock', True, 15)
	m.pebbles(95, 8, (5, 12))


def weathered(m):
	m.rock((0, 0, 30), (76, 52, 44), 'sandstone', 0.2, floor=-4, levels=2)
	m.pebbles(80, 6, (5, 11))


# props

def barbed_post(m):
	m.tube([(0, 0, -6), (0, 0, 66)], (6, 5), sides=4, collide=True)
	for z in (30, 52):
		m.tube([(0, 0, z - 3), (0, 0, z + 3)], (6.8, 6.8), 'rust', 5)
		path = [(0, 0, z), (30, 1, z - 4), (62, 0, z - 2)]
		m.tube(path, (0.8, 0.8, 0.8), 'rust', 3)
		for x in (16, 34, 52):
			for dz in (-4, 4):
				m.blade((x, 0, z - 3), (x + m.rng.uniform(-3, 3), m.rng.uniform(-2, 2), z - 3 + dz), 0.8, 'rust')


def sign(m):
	m.tube([(0, 0, -6), (2, 0, 62)], (4.5, 4), sides=4, collide=True)
	m.box((2, -5, 56), (58, 3, 34), 0, 0, 'rust', True, 1.2)
	for x in (-22, 26):
		for z in (43, 69):
			m.rock((x, -7.5, z), (2, 1.5, 2), 'rust', 0.1, False, levels=0)


def canister(m):
	m.tube([(-30, 0, 0), (-24, 0, 4), (16, 0, 24), (24, 0, 28), (28, 0, 30), (37, 0, 34)], (13, 17, 17, 9, 6, 6), 'rust', 9, True, 0.03)
	m.tube([(34, 0, 32), (40, 0, 36)], (9, 9), 'rust', 9)
	m.pebbles(38, 9, (4, 10))


def skull(m):
	m.rock((0, 6, 12), (13, 15, 10), 'bone', 0.1, False)
	m.tube([(0, -2, 12), (0, -18, 8), (0, -30, 4)], (10, 6, 3.5), 'bone', 6, False, 0.12)
	for side in (-1, 1):
		m.tube([(side * 9, 8, 17), (side * 25, 8, 17), (side * 34, 5, 24), (side * 34, 1, 34)], (4.5, 3.6, 2.4, 0.4), 'wood', 5)
		m.rock((side * 6.5, -7, 15), (3.4, 3, 3), 'wood', 0.1, False, levels=0)	# the empty eyes
	m.pebbles(30, 6, (3, 6))


def crate(m):
	"""Broken crate: four posts, boards on two sides, one board has come off."""
	for x in (-30, 30):
		for y in (-22, 22):
			m.box((x, y, 24), (6, 6, 48), 0, 0, 'wood', True, 0.6)
	for z in (9, 23, 37):
		m.box((0, -22, z), (60, 3, 11), 0, 0, 'wood', True, 0.8)
		m.box((-30, 0, z), (3, 44, 11), 0, 0, 'wood', True, 0.8)
	m.box((0, 22, 44), (66, 5, 5), 0, 0, 'wood', True, 0.5)
	m.box((30, 0, 44), (5, 50, 5), 0, 0, 'wood', True, 0.5)
	m.box((31, 4, 22), (3, 58, 9), 0, 38, 'wood', False, 0.8)
	m.box((46, -30, 3), (40, 10, 4), 25, 0, 'wood', False, 0.8)


def scrap(m):
	for i in range(11):	# corrugated sheet leaning on the heap
		m.box((-28 + i * 6, 6, 17 + (i % 2) * 2.5), (6.4, 46, 2), 0, 38, 'rust', False)
	m.box((0, 10, 8), (70, 30, 14), 0, 0, 'rust', True, 3)
	for x, y, r in ((20, -26, 13), (-24, -24, 8)):
		ring = [(x + math.cos(math.tau * i / 10) * r, y + math.sin(math.tau * i / 10) * r, 3) for i in range(11)]
		m.tube(ring, [3] * 11, 'rust', 4, False, 0.0, False)
	m.box((44, -10, 6), (24, 16, 5), 30, 12, 'bone', False, 2)
	m.pebbles(52, 8, (3, 8))


MODELS = {
	# plants
	'grass_big': lambda m: grass(m, 46, 46), 'grass_small': lambda m: grass(m, 26, 30),
	'scrub_low': lambda m: scrub(m, 34, 7), 'scrub_high': lambda m: scrub(m, 52, 9), 'thornbush': lambda m: scrub(m, 62, 8, False),
	'prickly_pear': prickly_pear, 'barrel_cactus': barrel, 'saguaro': saguaro, 'yucca': yucca,
	# dead wood
	'snag': snag, 'twisted_tree': twisted, 'split_trunk': split, 'stump': stump, 'fallen_log': log, 'branch_pile': branch_pile,
	# rocks
	'pebbles': scattered, 'small_stones': small_stones, 'shale': shale, 'slabs': slabs, 'boulder': boulder, 'jagged_rock': jagged,
	'rock_cluster': cluster, 'spire': spire, 'mushroom_rock': mushroom, 'broken_ledge': ledge, 'big_block': block, 'weathered_rock': weathered,
	# props
	'barbed_post': barbed_post, 'rusty_sign': sign, 'canister': canister, 'cow_skull': skull, 'broken_crate': crate, 'scrap_heap': scrap,
}


def write_smd(path, triangles, suffix):
	with open(path, 'w') as out:
		out.write('version 1\nnodes\n0 "root" -1\nend\nskeleton\ntime 0\n0 0 0 0 0 0 0\nend\ntriangles\n')
		for texture, triangle in triangles:
			out.write(texture + suffix + '.bmp\n')
			for point, normal, uv in triangle:
				out.write('0 %f %f %f %f %f %f %f %f\n' % (*point, *normal, *uv))
		out.write('end\n')


def build_set(compiler, hd, materials):
	folder_name = 'desert_hd' if hd else 'desert'
	target = os.path.join(ROOT, 'game_dir', 'models', folder_name)
	os.makedirs(target, exist_ok=True)
	suffix = '_hd' if hd else ''

	with tempfile.TemporaryDirectory() as folder:
		if hd:
			shared = os.path.join(ROOT, 'game_dir', 'textures', 'desert')
			os.makedirs(shared, exist_ok=True)
			for name in TEXTURES:
				write_hd_texture(folder, shared, name)
		else:
			for name in TEXTURES:
				write_texture(os.path.join(folder, name + '.bmp'), name)
		with open(os.path.join(folder, 'idle.smd'), 'w') as out:
			out.write('version 1\nnodes\n0 "root" -1\nend\nskeleton\ntime 0\n0 0 0 0 0 0 0\nend\n')
		for number, (name, build) in enumerate(MODELS.items()):
			mesh = Mesh(100 + number, hd)
			build(mesh)
			if hd:
				# the coarse shape stops the player, only the shown one gets finer
				mesh.refine()
			write_smd(os.path.join(folder, name + '.smd'), mesh.shown, suffix)
			qc = '$modelname "%s.mdl"\n$cd "."\n$cdtexture "."\n$scale 1.0\n$origin 0 0 0 -90\n$freecoords\n' % name
			if hd:
				# far away the low poly shape does, the game changes by the size on the screen
				far = Mesh(100 + number)
				build(far)
				write_smd(os.path.join(folder, name + '_far.smd'), far.shown, suffix)
				qc += '$bodygroup "studioLOD"\n{\nstudio "%s"\nstudio "%s"\nstudio "%s_far"\n}\n' % (name, name, name)
			else:
				qc += '$body "body" "%s"\n' % name
			if mesh.solid:
				write_smd(os.path.join(folder, name + '_shape.smd'), mesh.solid, suffix)
				qc += '$bodygroup "collision"\n{\nblank\nstudio "%s_shape"\n}\n' % name
			with open(os.path.join(folder, name + '.qc'), 'w') as out:
				out.write(qc + '$sequence "idle" "idle" fps 1\n')
			result = subprocess.run([os.path.abspath(compiler), name + '.qc'], cwd=folder, stdin=subprocess.DEVNULL, capture_output=True, text=True, errors='replace')
			built = os.path.join(folder, name + '.mdl')
			if result.returncode or not os.path.exists(built):
				sys.exit('%s: pxstudiomdl failed\n%s' % (name, result.stdout + result.stderr))
			shutil.copy(built, target)
			# the game finds the material of a model texture as model/texture
			for texture in sorted(set(texture for texture, _ in mesh.shown)):
				entry = '\t"gloss"\t"0.0"\n'
				if hd:
					entry += '\t"diffusemap"\t"textures/desert/%s_hd"\n\t"normalmap"\t"textures/desert/%s_hd_norm"\n' % (texture, texture)
				materials.append('"%s/%s%s"\n{\n%s}\n' % (name, texture, suffix, entry))
			print('%s %-16s %5d triangles%s' % (folder_name, name, len(mesh.shown), ', solid' if mesh.solid else ''))


def main():
	compiler = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, 'build', 'RelWithDebInfo', 'fusionxt', 'devkit', 'pxstudiomdl')
	if not os.path.exists(compiler):
		sys.exit('no pxstudiomdl at %s, build the devkit first' % compiler)
	materials = []
	build_set(compiler, False, materials)
	build_set(compiler, True, materials)
	with open(os.path.join(ROOT, 'game_dir', 'scripts', 'desert.mat'), 'w') as out:
		out.write('// written by scripts/make_desert_models.py\n\n' + '\n'.join(materials))


if __name__ == '__main__':
	main()
