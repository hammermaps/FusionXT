#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""The maintenance station below cold_start: portal, stairwell, corridors and rooms. Used by make_scene.py.

Numbers of the areas as in the floor plan: 5 entrance, 6 stairwell, 7 maintenance corridor,
8 generator room, 9 supplies, 10 the way on to the next part.
"""
import math
import os

# with NO_PROPS the crates and cabinets of this file are left out, a prefab collection takes their place
OWN_PROPS = not os.environ.get("NO_PROPS")

PY = -1008			# middle of the entrance
FLOOR = -256
CEILING = -112
STAIR_X = (1920, 2112)
STEPS, RUN, RISE = 16, 32, 16
STAIR_TOP = PY - 96
STAIR_END = STAIR_TOP - STEPS * RUN


def stripes(s, a, b, high, lift, normal=(0, 0, 1)):
	"""Warning stripes between two points: on the ground, or upright with normal towards the viewer."""
	long = math.dist(a, b)
	along = tuple((q - p) / long for p, q in zip(a, b))
	across = s.cross(normal, along)
	at = lambda t, h, out: s.add(s.add(s.add(a, along, t), across, h), normal, out)
	s.detail(s.hull([at(t, h, o) for t in (0, long) for h in (0, high) for o in (0, lift)], "CS_YELLOW"))
	if "CS_YELLOW" in s.SWAP:		# the texture has its own stripes
		return
	for i in range(int((long - high) // 28) + 1):
		t = i * 28
		s.detail(s.rod(at(t + 6, 1, lift + 0.5), at(t + 6 + high - 4, high - 1, lift + 0.5), 9, "CS_CABLE", 0.5, 2), zhlt_noclip=1)


def wall_lamp(s, x, y, z, nx, ny, amount=45, color=None, texture="CS_LAMPWARM"):
	"""Lamp with a cage on a wall, n points into the room."""
	sx, sy = abs(ny), abs(nx)
	s.detail(s.box(x - 4 - 12 * sx, y - 4 - 12 * sy, z - 8, x + 4 + 12 * sx, y + 4 + 12 * sy, z + 8, texture, fit=True))
	s.detail(*[s.rod((x + nx * 6 + sx * q, y + ny * 6 + sy * q, z - 10), (x + nx * 6 + sx * q, y + ny * 6 + sy * q, z + 10), 2, "CS_RUST") for q in (-10, 0, 10)], zhlt_noclip=1)
	s.light(x + nx * 18, y + ny * 18, z, color or s.WARM, amount)


def pipe(s, points, width, texture="CS_RUST", clamps=False):
	s.detail(*[s.rod(a, b, width, texture, height=width) for a, b in zip(points, points[1:]) if math.dist(a, b) > 1], zhlt_noclip=1)
	if clamps:
		for a, b in zip(points, points[1:]):
			long = math.dist(a, b)
			along = tuple((q - p) / long for p, q in zip(a, b))
			for i in range(1, int(long // 144) + 1):
				mid = s.add(a, along, i * 144 - 70)
				s.detail(s.rod(s.add(mid, along, -5), s.add(mid, along, 5), width + 7, "CS_METAL"), zhlt_noclip=1)


def wheel(s, x, y, z, nx, ny, radius=22):
	"""Red valve wheel in front of a wall."""
	side = (-ny, nx, 0)
	at = lambda t: (x + side[0] * math.cos(t) * radius, y + side[1] * math.cos(t) * radius, z + math.sin(t) * radius)
	parts = [s.rod(at(i * math.tau / 10), at((i + 1) * math.tau / 10), 5, "CS_RED") for i in range(10)]
	parts += [s.rod((x, y, z), at(i * math.tau / 6), 3, "CS_RED") for i in range(6)]
	parts.append(s.rod((x - nx * 14, y - ny * 14, z), (x, y, z), 7, "CS_METAL"))
	s.detail(*parts, zhlt_noclip=1)


def crate(s, x, y, z, size, turn=0):
	if not OWN_PROPS:
		return
	s.detail(s.box(x - size / 2, y - size / 2, z, x + size / 2, y + size / 2, z + size, "CS_CRATE", fit=True, turn=turn))


def chest(s, x, y, z, turn=0):
	if not OWN_PROPS:
		return
	s.detail(s.box(x - 30, y - 18, z, x + 30, y + 18, z + 30, "CS_GREEN", fit=True, turn=turn), s.box(x - 32, y - 20, z + 30, x + 32, y + 20, z + 36, "CS_METAL", 0.5, turn=turn))


def locker(s, x0, y0, x1, y1, z, face, lamp=True):
	"""Grey cabinet, face is the direction of its front."""
	if not OWN_PROPS:
		return
	s.detail(s.box(x0, y0, z, x1, y1, z + 128, "CS_METAL", 0.5))
	cx, cy = (x0 + x1) / 2 + face[0] * (x1 - x0) / 2, (y0 + y1) / 2 + face[1] * (y1 - y0) / 2
	sx, sy = abs(face[1]), abs(face[0])
	wide = ((x1 - x0) if sx else (y1 - y0)) / 2 - 6
	front = lambda q, low, high, tex, out=2: s.box(cx + min(0, face[0] * out) - sx * q, cy + min(0, face[1] * out) - sy * q, z + low,
		cx + max(0, face[0] * out) + sx * q, cy + max(0, face[1] * out) + sy * q, z + high, tex, 0.5)
	s.detail(*[front(wide, h, h + 3, "CS_CABLE") for h in (14, 21, 28, 104, 111)])
	s.detail(s.box(cx - sx * 1.5 + min(0, face[0] * 3), cy - sy * 1.5 + min(0, face[1] * 3), z + 6, cx + sx * 1.5 + max(0, face[0] * 3), cy + sy * 1.5 + max(0, face[1] * 3), z + 122, "CS_CABLE", 0.5))
	if lamp:
		s.detail(front(9, 72, 86, "CS_LAMPWARM", 3))


def arch(s, x0, y0, x1, y1, z1, axis, size=40):
	"""Chamfers below the ceiling, along the two long sides of a passage."""
	if axis == "x":
		for y, q in ((y0, 1), (y1, -1)):
			s.detail(s.hull([(x, a, b) for x in (x0, x1) for a, b in ((y, z1), (y + q * size, z1), (y, z1 - size))], "CS_CONC"))
	else:
		for x, q in ((x0, 1), (x1, -1)):
			s.detail(s.hull([(a, y, b) for y in (y0, y1) for a, b in ((x, z1), (x + q * size, z1), (x, z1 - size))], "CS_CONC"))


def frame_x(s, x, y0, y1, z0, z1, thick=20, deep=28, chamfer=40):
	"""Octagonal concrete frame across a passage along x."""
	for y, q in ((y0, 1), (y1, -1)):
		s.detail(s.box(x, min(y, y + q * thick), z0, x + deep, max(y, y + q * thick), z1, "CS_CONC"))
		s.detail(s.hull([(a, b, c) for a in (x, x + deep) for b, c in ((y + q * thick, z1), (y + q * (thick + chamfer), z1), (y + q * thick, z1 - chamfer))], "CS_CONC"))
	s.detail(s.box(x, y0 + thick, z1 - 16, x + deep, y1 - thick, z1, "CS_CONC"))


def pressure_door(s, x0, x1, y, z0):
	"""Frame across a passage to the south at y, with the leaf swung open towards the viewer."""
	for x, q in ((x0, 1), (x1, -1)):
		s.detail(s.box(min(x, x + q * 18), y - 4, z0, max(x, x + q * 18), y + 18, z0 + 134, "CS_METAL", 0.5))
		s.detail(s.hull([(a, b, c) for b in (y - 4, y + 18) for a, c in ((x + q * 18, z0 + 134), (x + q * 40, z0 + 134), (x + q * 18, z0 + 112))], "CS_METAL", 0.5))
	s.detail(s.box(x0, y - 4, z0 + 134, x1, y + 18, z0 + 148, "CS_METAL", 0.5))
	stripes(s, (x0 + 18, y + 6, z0 + 0.2), (x1 - 18, y + 6, z0 + 0.2), 16, 1)
	# the leaf stands open at the side, swung into the landing
	def at(along, across, h):
		a = math.radians(96)
		return (x1 - 2 - math.cos(a) * along - math.sin(a) * across, y + 24 + math.sin(a) * along - math.cos(a) * across, z0 + h)
	s.detail(s.hull([at(t, o, h) for t in (0, 92) for o in (-14, 0) for h in (2, 130)], "CS_DOOR", fit=True))
	braces = [s.rod(at(8, 2, 12), at(84, 2, 118), 7, "CS_METAL"), s.rod(at(84, 2, 12), at(8, 2, 118), 7, "CS_METAL"), s.rod(at(38, 3, 65), at(54, 3, 65), 14, "CS_METAL")]
	braces += [s.rod(at(0, 2, h), at(92, 2, h), 8, "CS_METAL") for h in (8, 124)]
	braces += [s.rod(at(-6, -8, h - 9), at(-6, -8, h + 9), 10, "CS_RUST") for h in (30, 100)]
	s.detail(*braces, zhlt_noclip=1)


def portal(s):
	"""5: the bunker in the hill, its mouth towards the road."""
	front, back, top = 1652, 1760, 268
	for q in (-1, 1):
		y = lambda v: PY + q * v
		# front beside the door, then the wing with its sloped outer side
		s.detail(s.hull([(x, y(v), h) for x in (front + 14, back) for v, h in ((96, -16), (196, -16), (96, top - 40), (176, top - 40))], "CS_CONC"))
		s.detail(s.hull([(x, y(v), h) for x, lean in ((front - 44, 0), (back, 0)) for v, h in ((176, -16), (318, -16), (168, top - 30), (204, top - 30))] +
			[(front - 74, y(196), -16), (front - 74, y(290), -16)], "CS_CONC"))
		s.detail(s.hull([(x, y(v), h) for x, v, h in ((front - 30, 176, top - 30), (front - 30, 206, top - 30), (back, 176, top - 30), (back, 206, top - 30), (front + 10, 180, top + 6), (back, 180, top + 6))], "CS_CONC"))
		# retaining wall that runs out into the ground
		s.detail(s.hull([(x, y(v), h) for x, v, h in ((front - 20, 286, -40), (front - 20, 322, -40), (1340, 330, -40), (1340, 356, -40), (front - 20, 292, 178), (front - 20, 322, 178), (1340, 330, 26), (1340, 356, 26))], "CS_CONCWALL"))
		# warning stripes on the jambs
		stripes(s, (front - 3, PY + (98 if q > 0 else -132), 2), (front - 3, PY + (98 if q > 0 else -132), 102), 34, 3, (-1, 0, 0))
	# the stepped frame around the door
	for depth, half, high in ((front - 12, 130, 190), (front + 16, 112, 172), (front + 44, 96, 156)):
		for q in (-1, 1):
			s.detail(s.box(depth, min(PY + q * half, PY + q * (half - 16)), 0, depth + 30, max(PY + q * half, PY + q * (half - 16)), high - 16, "CS_CONC"))
			s.detail(s.hull([(x, PY + q * v, h) for x in (depth, depth + 30) for v, h in ((half - 16, high - 16), (half - 44, high - 16), (half - 16, high - 44))], "CS_CONC"))
		s.detail(s.box(depth, PY - half, high - 16, depth + 30, PY + half, high, "CS_CONC"))
	s.detail(s.box(front - 12, PY - 140, 190, back, PY + 140, top - 40, "CS_CONC"))
	# heavy lintel with broken corners
	s.detail(s.box(front - 36, PY - 186, top - 40, back, PY + 186, top + 4, "CS_CONC"))
	for y, z, seed in ((PY - 170, top - 12, 3), (PY + 150, top - 34, 5), (PY + 268, 70, 7), (PY - 252, 110, 9)):
		x = front - 36 if z > 200 else front - 62
		s.detail(s.hull([(x - 3, y + a, z + b) for a, b in ((-18, -6), (6, -20), (22, 4), (-4, 18))] + [(x + 12, y, z)], "CS_RUBBLE", 0.4), zhlt_noclip=1)
	# lamp over the door
	s.detail(s.box(front - 30, PY - 32, 196, front - 10, PY + 32, 222, "CS_METAL", 0.5, [((-1, 0, 0), "CS_LAMPWARM")], True))
	s.light(front - 60, PY, 204, s.WARM, 150)
	s.light(front - 20, PY, 150, s.WARM, 50)
	s.glow(front - 34, PY, 208, "255 200 120", 0.55)
	# pipes and switch boxes left of the door
	for n, dy in enumerate((150, 162, 174)):
		pipe(s, [(front + 8, PY + dy, top - 42), (front + 8, PY + dy, 116 - n * 30), (front + 8, PY + dy - 8, 100 - n * 30), (front + 8, PY + dy - 8, 40)], 7, "CS_METAL")
	s.detail(s.box(front - 2, PY + 134, 66, front + 14, PY + 176, 134, "CS_METAL", 0.5), s.box(front - 2, PY + 180, 52, front + 14, PY + 204, 96, "CS_METAL", 0.5))
	s.detail(s.hull([(front - 4, PY + 155 + a, 96 + b) for a, b in ((-9, -7), (9, -7), (0, 10))] + [(front - 2, PY + 155, 98)], "CS_YELLOW"), zhlt_noclip=1)
	# pipes over the door on the other side
	for n in range(3):
		pipe(s, [(front - 20 + n, PY - 30 - n * 14, 236 + n * 9), (front - 20 + n, PY - 150 - n * 9, 236 + n * 9), (front - 20 + n, PY - 156 - n * 9, 96)], 6, "CS_METAL")
	s.detail(s.box(front - 4, PY - 184, 70, front + 12, PY - 146, 118, "CS_RUST"))
	s.world.append(s.box(1636, PY - 96, -24, 1728, PY + 96, 0.0, "CS_FLOOR"))
	stripes(s, (1640, PY - 96, 0.2), (1640, PY + 96, 0.2), 20, 1)
	crate(s, 1612, PY - 196, 0, 62)
	chest(s, 1612, PY - 150, 0, 80)
	s.detail(s.box(1556, PY - 340, 0, 1600, PY - 216, 40, "CS_CONC", turn=-8), s.box(1566, PY - 334, 40, 1590, PY - 222, 70, "CS_CONC", turn=-8))


def vestibule(s):
	"""Passage from the portal to the head of the stairs."""
	s.room(1728, PY - 96, 0, 2112, PY + 96, 176, [("w", PY - 96, PY + 96, 0, 160), ("s", STAIR_X[0], STAIR_X[1], 0, 176)])
	for x in (1776, 1888, 2000):
		frame_x(s, x, PY - 96, PY + 96, 0, 176, 14, 24, 36)
	arch(s, 1728, PY - 96, 2112, PY + 96, 176, "x", 34)
	for x in (1840, 2040):
		s.ceiling_lamp(x, PY, 176, 75)
	wall_lamp(s, 2108, PY, 116, -1, 0, 35)
	crate(s, 2070, PY + 56, 0, 56)
	s.detail(s.box(2100, PY - 40, 36, 2112, PY + 40, 76, "CS_METAL", 0.5))


def stairwell(s):
	"""6: the stairs down to the pressure door."""
	x0, x1 = STAIR_X
	for i in range(STEPS):
		y = STAIR_TOP - (i + 1) * RUN
		s.world.append(s.box(x0, y, FLOOR - 16, x1, y + RUN, -(i + 1) * RISE, "CS_FLOOR", faces=[((0, 1, 0), "CS_CONC")]))
	s.world.append(s.box(x0 - 16, STAIR_END, FLOOR - 16, x0, STAIR_TOP, 192, "CS_CONCWALL"))
	s.world.append(s.box(x1, STAIR_END, FLOOR - 16, x1 + 16, STAIR_TOP, 192, "CS_CONCWALL"))
	s.world.append(s.hull([(x, y, z) for x in (x0 - 16, x1 + 16) for y, z in ((STAIR_TOP, 176), (STAIR_TOP, 192), (STAIR_END, FLOOR + 160), (STAIR_END, FLOOR + 192))], "CS_CONC"))
	# rails on both sides
	for x, q in ((x0 + 20, -1), (x1 - 20, 1)):
		parts = [s.rod((x, STAIR_TOP, 44), (x, STAIR_END, FLOOR + 44), 8, "CS_RUST")]
		parts += [s.rod((x, STAIR_TOP - i * 128, -i * 64), (x, STAIR_TOP - i * 128, -i * 64 + 44), 6, "CS_RUST") for i in range(5)]
		s.detail(*parts)
	# two thick pipes under the ceiling on the right, cables on the left
	for dx, dz in ((22, 20), (58, 22)):
		pipe(s, [(x0 + dx, STAIR_TOP, 176 - dz), (x0 + dx, STAIR_END, FLOOR + 160 - dz), (x0 + dx, STAIR_END - 128, FLOOR + 160 - dz)], 24, "CS_RUST", True)
	for dz in (0, 10, 20):
		pipe(s, [(x1 - 4, STAIR_TOP, 100 + dz), (x1 - 4, STAIR_END + 80, FLOOR + 140 + dz), (x1 - 4, STAIR_END + 80, FLOOR + 80)], 5, "CS_CABLE")
	s.detail(s.box(x1 - 12, STAIR_END + 56, FLOOR + 50, x1, STAIR_END + 100, FLOOR + 92, "CS_METAL", 0.5))
	s.ceiling_lamp((x0 + x1) / 2, STAIR_TOP - 250, 176 - 250 // 2, 70)
	# landing and the pressure door
	s.room(x0, STAIR_END - 128, FLOOR, x1, STAIR_END, FLOOR + 160, [("n", x0, x1, FLOOR, FLOOR + 160), ("s", 1952, 2080, FLOOR, FLOOR + 132)])
	wall_lamp(s, (x0 + x1) / 2, STAIR_END - 126, FLOOR + 146, 0, 1, 45)
	pressure_door(s, 1952, 2080, STAIR_END - 134, FLOOR)
	s.detail(s.box(2000, STAIR_END - 70, FLOOR, 2040, STAIR_END - 42, FLOOR + 1, "CS_GRATE", 0.5))


def corridor(s):
	"""The short way south and 7, the maintenance corridor."""
	south = STAIR_END - 144
	s.room(1952, -2112, FLOOR, 2080, south, FLOOR + 132, [("n", 1952, 2080, FLOOR, FLOOR + 132), ("s", 1952, 2080, FLOOR, FLOOR + 132)])
	arch(s, 1952, -2112, 2080, south, FLOOR + 132, "y", 28)
	s.ceiling_lamp(2016, (south - 2112) / 2, FLOOR + 132, 55, turn=True)

	s.room(1280, -2304, FLOOR, 2496, -2112, CEILING,
		[("n", 1952, 2080, FLOOR, FLOOR + 132), ("n", 1440, 1760, FLOOR + 56, FLOOR + 112), ("s", 1500, 1668, FLOOR, FLOOR + 128),
		("w", -2256, -2160, FLOOR, FLOOR + 112), ("e", -2264, -2152, FLOOR, FLOOR + 128)])
	# window with bars into the store
	for x in range(1456, 1761, 32):
		s.detail(s.rod((x, -2104, FLOOR + 56), (x, -2104, FLOOR + 112), 4, "CS_RUST"))
	s.detail(s.box(1432, -2120, FLOOR + 48, 1768, -2096, FLOOR + 56, "CS_CONC"))
	for x in (1308, 1420, 1790, 1912, 2110, 2300, 2460):
		for y, q in ((-2304, 1), (-2112, -1)):
			s.detail(s.box(x - 12, min(y, y + q * 14), FLOOR, x + 12, max(y, y + q * 14), CEILING - 34, "CS_CONC"),
				s.hull([(a, b, c) for a in (x - 12, x + 12) for b, c in ((y, CEILING - 34), (y + q * 14, CEILING - 34), (y, CEILING), (y + q * 46, CEILING))], "CS_CONC"))
	for x in (1360, 1600, 1860, 2200, 2420):
		s.ceiling_lamp(x, -2208, CEILING, 60)
	for z, w, q in ((CEILING - 14, 12, -2290), (CEILING - 30, 8, -2292)):
		pipe(s, [(1280, q, z), (2496, q, z)], w, "CS_RUST", True)
	pipe(s, [(1280, -2124, CEILING - 12), (1948, -2124, CEILING - 12)], 7, "CS_CABLE")
	pipe(s, [(2084, -2124, CEILING - 12), (2496, -2124, CEILING - 12)], 7, "CS_CABLE")
	# gratings along the walls
	for y in (-2300, -2138):
		s.detail(s.box(1290, y, FLOOR, 1490, y + 22, FLOOR + 1, "CS_GRATE", 0.5), s.box(1780, y, FLOOR, 2480, y + 22, FLOOR + 1, "CS_GRATE", 0.5))
		s.detail(*[s.box(x, y + 1, FLOOR, x + 4, y + 21, FLOOR + 2, "CS_METAL", 0.5) for x in range(1794, 2480, 24)], zhlt_noclip=1)
	crate(s, 1880, -2150, FLOOR, 44, 8)
	s.detail(s.box(2340, -2304, FLOOR + 40, 2400, -2292, FLOOR + 96, "CS_METAL", 0.5))
	wheel(s, 2180, -2286, FLOOR + 66, 0, 1, 15)

	# store behind the window: not to be entered, only seen
	s.room(1312, -2096, FLOOR, 1856, -1792, CEILING, [("s", 1440, 1760, FLOOR + 56, FLOOR + 112)])
	for x, y, size in ((1350, -1830, 64), (1420, -1826, 56), (1360, -1830, 40), (1540, -1822, 48), (1700, -1836, 72), (1790, -1830, 56), (1800, -1920, 64), (1340, -1950, 48)):
		crate(s, x, y, FLOOR + (64 if (x, size) == (1360, 40) else 0), size, x % 9 - 4)
	for y in (-1830, -1890):
		s.detail(s.box(1590, y - 26, FLOOR, 1650, y + 26, FLOOR + 74, "CS_GREEN", fit=True))
	s.light(1600, -1860, CEILING - 24, "255 190 130", 16)


def west_room(s):
	"""Small room at the end of the corridor, stairs up to a locked hatch."""
	s.room(1024, -2352, FLOOR, 1264, -2064, FLOOR + 176, [("e", -2256, -2160, FLOOR, FLOOR + 112)])
	for i in range(6):
		s.detail(s.box(1030 + i * 24, -2160, FLOOR, 1054 + i * 24, -2070, FLOOR + 96 - i * 16, "CS_FLOOR", faces=[((1, 0, 0), "CS_CONC")]))
	s.detail(s.box(1024, -2150, FLOOR + 96, 1032, -2076, FLOOR + 170, "CS_DOOR", fit=True))
	s.detail(s.rod((1030, -2164, FLOOR + 140), (1180, -2164, FLOOR + 40), 6, "CS_YELLOW"), *[s.rod((x, -2164, z - 44), (x, -2164, z), 5, "CS_YELLOW") for x, z in ((1030, FLOOR + 140), (1180, FLOOR + 40))])
	wall_lamp(s, 1028, -2260, FLOOR + 110, 1, 0, 30)
	crate(s, 1060, -2316, FLOOR, 56)
	chest(s, 1140, -2326, FLOOR)


def generator_room(s):
	"""8: the generator, seen from the arch in the corridor."""
	x0, x1, y0, y1, top = 1312, 1856, -2848, -2320, -32
	s.room(x0, y0, FLOOR, x1, y1, top, [("n", 1500, 1668, FLOOR, FLOOR + 128)])
	# the arch in the thick wall
	for x, q in ((1500, 1), (1668, -1)):
		s.detail(s.hull([(a, b, c) for b in (-2320, -2304) for a, c in ((x, FLOOR + 128), (x + q * 32, FLOOR + 128), (x, FLOOR + 96))], "CS_CONC"))
		s.detail(s.box(x - 14 if q > 0 else x, -2336, FLOOR, x if q > 0 else x + 14, -2304, FLOOR + 128, "CS_CONC"))
	stripes(s, (1500, -2326, FLOOR + 0.2), (1668, -2326, FLOOR + 0.2), 18, 1)

	cx, cy = 1584, -2660
	s.detail(s.box(cx - 184, cy - 76, FLOOR, cx + 184, cy + 76, FLOOR + 14, "CS_CONC"), s.box(cx - 160, cy - 62, FLOOR + 14, cx + 160, cy + 62, FLOOR + 30, "CS_CONC"))

	def drum(a, b, radius, texture, z=FLOOR + 86):
		s.detail(s.hull([(x, cy + math.cos(i * math.tau / 10 + 0.31) * radius, z + math.sin(i * math.tau / 10 + 0.31) * radius) for x in (a, b) for i in range(10)], texture))

	drum(cx - 74, cx + 74, 58, "CS_METAL")
	drum(cx - 86, cx - 74, 64, "CS_RUST")
	drum(cx + 30, cx + 58, 60, "CS_YELLOW")
	drum(cx + 74, cx + 86, 64, "CS_RUST")
	for i in range(3):
		drum(cx + 34 + i * 9, cx + 38 + i * 9, 61, "CS_CABLE")
	for q in (-1, 1):
		drum(cx + q * 86, cx + q * 122, 34, "CS_RUST")
		# end housings with vents
		a, b = sorted((cx + q * 122, cx + q * 178))
		s.detail(s.hull([(x, y, z) for x in (a, b) for y in (cy - 58, cy + 58) for z in (FLOOR + 30, FLOOR + 120)] + [(x, y, FLOOR + 140) for x in (a, b) for y in (cy - 40, cy + 40)], "CS_DISH"))
		s.detail(*[s.box(a + 10, cy + 57, FLOOR + 44 + k * 9, b - 10, cy + 61, FLOOR + 48 + k * 9, "CS_CABLE", 0.5) for k in range(4)])
		# braces in front of the drum
		s.detail(s.hull([(x, y, z) for x in (cx + q * 92 - 8, cx + q * 92 + 8) for y, z in ((cy + 60, FLOOR + 30), (cy + 82, FLOOR + 30), (cy + 58, FLOOR + 96), (cy + 66, FLOOR + 96))], "CS_RUST"))
	# exhaust housing on top and two bent ducts into the ceiling
	s.detail(s.box(cx - 50, cy - 40, FLOOR + 138, cx + 50, cy + 40, FLOOR + 162, "CS_METAL", 0.5), s.box(cx - 36, cy - 30, FLOOR + 162, cx + 36, cy + 30, FLOOR + 178, "CS_DISH"))
	s.detail(*[s.box(cx - 40, cy + 39, FLOOR + 143 + k * 6, cx + 40, cy + 43, FLOOR + 146 + k * 6, "CS_CABLE", 0.5) for k in range(3)])
	for dx in (-18, 26):
		pipe(s, [(cx + dx, cy, FLOOR + 176), (cx + dx, cy, FLOOR + 188), (cx + dx + 30, cy, FLOOR + 206), (cx + dx + 30, cy, top)], 32, "CS_DISH")
		s.detail(s.box(cx + dx - 20, cy - 20, FLOOR + 176, cx + dx + 20, cy + 20, FLOOR + 186, "CS_RUST"), zhlt_noclip=1)
	# gratings around it
	for a, b, c, d in ((cx - 220, cy + 84, cx + 210, cy + 112), (cx - 220, cy - 80, cx - 192, cy + 84)):
		s.detail(s.box(a, b, FLOOR, c, d, FLOOR + 1, "CS_GRATE", 0.5))
		s.detail(*[s.box(x, b + 2, FLOOR, x + 4, d - 2, FLOOR + 2, "CS_RUST") for x in range(int(a) + 8, int(c) - 4, 18)], zhlt_noclip=1)
	# steel trusses below the ceiling
	for y in (cy + 30, cy + 260):
		parts = [s.rod((x0, y, top - 8), (x1, y, top - 8), 12, "CS_RUST"), s.rod((x0, y, top - 44), (x1, y, top - 44), 10, "CS_RUST")]
		for i in range(12):
			a, b = x0 + i * (x1 - x0) / 12, x0 + (i + 1) * (x1 - x0) / 12
			parts += [s.rod((a, y, top - 44 if i % 2 else top - 8), (b, y, top - 8 if i % 2 else top - 44), 5, "CS_RUST"), s.rod((a, y, top - 44), (a, y, top - 8), 5, "CS_RUST")]
		s.detail(*parts, zhlt_noclip=1)
	# the hanging lamp
	s.detail(*[s.rod((cx + q * 36, -2490, top), (cx + q * 36, -2490, top - 50), 3, "CS_CABLE") for q in (-1, 1)])
	s.detail(s.box(cx - 56, -2510, top - 70, cx + 56, -2470, top - 50, "CS_METAL", 0.5, [((0, 0, -1), "CS_LAMPWARM"), ((0, 1, 0), "CS_LAMPWARM")], True))
	s.light(cx, -2490, top - 92, s.WARM, 90)
	s.glow(cx, -2490, top - 76, "255 190 110", 0.5)
	# pipes with red valves on the west wall
	for z, w, tex in ((top - 40, 18, "CS_RUST"), (top - 74, 14, "CS_GREEN"), (top - 112, 20, "CS_RUST")):
		pipe(s, [(x0 + 14 + w / 2, y1, z), (x0 + 14 + w / 2, y0, z)], w, tex, True)
	for y, z in ((-2420, top - 112), (-2570, top - 126)):
		wheel(s, x0 + 52, y, z, 1, 0, 24)
	for y in (-2500, -2720):
		s.detail(s.box(x0, y - 9, FLOOR + 40, x0 + 14, y + 9, top, "CS_CONC"))
	# one pipe along the back, cables that bend down on the east
	pipe(s, [(x0, y0 + 14, top - 62), (x1, y0 + 14, top - 62)], 16, "CS_RUST", True)
	for n in range(3):
		pipe(s, [(x1 - 6 - n * 7, y1, top - 20 - n * 9), (x1 - 6 - n * 7, -2660, top - 20 - n * 9), (x1 - 6 - n * 7, -2700, top - 90 - n * 9), (x1 - 6 - n * 7, y0, top - 90 - n * 9)], 5, "CS_CABLE")
	for x in (1330, 1394):
		locker(s, x, y0, x + 62, y0 + 30, FLOOR, (0, 1, 0))
	for y in (-2560, -2496, -2432):
		locker(s, x1 - 30, y, x1, y + 62, FLOOR, (-1, 0, 0), y != -2432)
	wall_lamp(s, 1770, y0 + 4, top - 100, 0, 1, 70)
	wall_lamp(s, 1450, y0 + 4, top - 100, 0, 1, 60)
	crate(s, 1356, -2372, FLOOR, 68)
	crate(s, 1360, -2440, FLOOR, 56, 4)
	crate(s, 1352, -2372, FLOOR + 68, 48, -6)
	chest(s, 1418, -2440, FLOOR, 90)
	chest(s, 1822, -2368, FLOOR, 90)


def junction(s):
	"""End of the corridor: the door to the east, the side way to the supplies."""
	s.room(2512, -2304, FLOOR, 2640, -2112, CEILING,
		[("w", -2264, -2152, FLOOR, FLOOR + 128), ("e", -2264, -2152, FLOOR, FLOOR + 128), ("n", 2528, 2624, FLOOR, FLOOR + 112)])
	# the door leaf, swung back into the junction
	s.detail(s.box(2516, -2150, FLOOR, 2592, -2140, FLOOR + 118, "CS_DOOR", fit=True, turn=-14))
	for y in (-2264, -2152):
		s.detail(s.box(2490, y - 10, FLOOR, 2518, y + 10, FLOOR + 132, "CS_METAL", 0.5))
	s.detail(s.box(2490, -2274, FLOOR + 128, 2518, -2142, FLOOR + 140, "CS_METAL", 0.5))
	stripes(s, (2482, -2264, FLOOR + 0.2), (2482, -2152, FLOOR + 0.2), 12, 1)
	s.ceiling_lamp(2576, -2208, CEILING, 45)

	# 9: supplies, optional
	s.room(2512, -2096, FLOOR, 2800, -1840, CEILING, [("s", 2528, 2624, FLOOR, FLOOR + 112)])
	for x in (2524, 2660, 2790):
		s.detail(*[s.rod((x, y, FLOOR), (x, y, FLOOR + 100), 5, "CS_RUST") for y in (-1844, -1876)])
	for z in (FLOOR + 34, FLOOR + 68, FLOOR + 100):
		s.detail(s.box(2520, -1878, z - 4, 2794, -1842, z, "CS_PLANKS"))
	for n, x in enumerate((2540, 2586, 2690, 2732, 2770)):
		z = FLOOR + (34, 68, 34, 100, 68)[n]
		s.detail(s.box(x - 14, -1874, z, x + 14, -1848, z + 22, ("CS_GREEN", "CS_CRATE", "CS_GREEN", "CS_CRATE", "CS_GREEN")[n], fit=True))
	s.point("item_battery", 2650, -1960, FLOOR + 8)
	s.point("item_healthkit", 2690, -1950, FLOOR + 8)
	s.detail(s.box(2730, -1990, FLOOR, 2800, -1940, FLOOR + 44, "CS_METAL", 0.5, [((-1, 0, 0), "CS_RADIO")], True))
	crate(s, 2760, -2060, FLOOR, 56)
	crate(s, 2704, -2066, FLOOR, 44, 10)
	# ladder to a hatch in the ceiling
	s.detail(*[s.rod((2792, y, FLOOR), (2792, y, CEILING), 4, "CS_YELLOW") for y in (-1924, -1896)], *[s.rod((2792, -1924, z), (2792, -1896, z), 3, "CS_YELLOW") for z in range(FLOOR + 16, CEILING, 18)], zhlt_noclip=1)
	s.ceiling_lamp(2650, -1968, CEILING, 40, s.WHITE, "CS_LAMPWHITE")


def continuation(s):
	"""10: the store hall with the way on to the next part."""
	x0, x1, y0, y1, top = 2656, 3040, -2448, -2128, -64
	s.room(x0, y0, FLOOR, x1, y1, top, [("w", -2264, -2152, FLOOR, FLOOR + 128)])
	arch(s, x0, y0, x1, y1, top, "x", 44)
	for x, y, size, z in ((2690, -2404, 56, 0), (2860, -2412, 44, 0), (2692, -2406, 40, 56), (2900, -2164, 64, 0), (2990, -2158, 52, 0), (2720, -2404, 72, 0), (2796, -2408, 64, 0),
			(2760, -2406, 48, 72), (2990, -2400, 64, 0), (2936, -2416, 40, 0), (2860, -2250, 52, 0)):
		crate(s, x, y, FLOOR + z, size, (x + size) % 11 - 5)
	for y in (-2150, -2190):
		pipe(s, [(x0, y, top - 16), (x1, y, top - 16)], 14, "CS_RUST", True)
	# two tanks
	for x in (2880, 2930):
		s.detail(s.hull([(x + math.cos(i * math.tau / 8) * 22, -2410 + math.sin(i * math.tau / 8) * 22, z) for i in range(8) for z in (FLOOR, FLOOR + 96)], "CS_RED"))
	# the closed gate to the next part
	s.detail(s.box(3030, -2280, FLOOR, 3040, -2136, FLOOR + 132, "CS_DOOR", fit=True))
	for y in (-2292, -2136):
		s.detail(s.box(3022, y, FLOOR, 3040, y + 12, FLOOR + 148, "CS_YELLOW"))
	s.detail(s.box(3022, -2280, FLOOR + 132, 3040, -2136, FLOOR + 148, "CS_YELLOW"))
	stripes(s, (3000, -2280, FLOOR + 0.2), (3000, -2136, FLOOR + 0.2), 16, 1)
	s.detail(s.box(3030, -2224, FLOOR + 154, 3040, -2192, FLOOR + 168, "CS_METAL", 0.5, [((-1, 0, 0), "CS_LAMPRED")], True))
	s.light(3004, -2208, FLOOR + 160, "255 40 24", 30)
	for x, y in ((2740, -2250), (2920, -2250)):
		s.ceiling_lamp(x, y, top, 70)


def dynamic(s, x, y, z, color, radius, brightness=1.0, style=0, shadow=True):
	"""Light computed every frame: it flickers or pulses and the people in it cast shadows."""
	s.point("env_dynlight", x, y, z, rendercolor=color, renderamt=radius, brightness=brightness, style=style, scale=0,
		spawnflags=0 if shadow else 2)


def beacon(s, x, y, z, name, color="255 40 20", radius=520, speed=130):
	"""Rotating warning light below a ceiling at z."""
	s.detail(s.box(x - 9, y - 9, z - 4, x + 9, y + 9, z, "CS_METAL", 0.5))
	s.entities.append(s.entity("func_rotating", [s.box(x - 5, y - 5, z - 15, x + 5, y + 5, z - 4, "CS_LAMPRED", fit=True),
		s.box(x - 4, y - 4, z - 14, x + 4, y + 4, z - 6, "ORIGIN")], targetname=name, speed=speed, spawnflags=1 | 64))
	s.point("env_dynlight", x, y, z - 18, parent=name, rendercolor=color, renderamt=radius, brightness=2.0, scale=80, angles="12 0 0")


def lights(s):
	"""The living light of the station."""
	dynamic(s, 1610, PY, 190, "255 190 110", 340, 0.8, 10)			# the loose lamp over the portal
	dynamic(s, 2016, PY - 350, -20, "255 200 130", 300, 1.0, 10, False)	# stairwell
	dynamic(s, 2016, -2208, CEILING - 30, "255 205 140", 340, 0.9, 10)	# flicker at the foot of the corridor
	dynamic(s, 1584, -2585, FLOOR + 86, "90 180 255", 330, 1.3, 5)		# the generator runs
	dynamic(s, 1430, -2208, CEILING - 24, "255 50 30", 280, 1.2, 2, False)	# alarm at the far end
	beacon(s, 1730, -2430, -32, "beacon_generator", "255 150 30", 460, 110)
	beacon(s, 2980, -2208, -64, "beacon_gate")


def build(s):
	lights(s)
	portal(s)
	vestibule(s)
	stairwell(s)
	corridor(s)
	west_room(s)
	generator_room(s)
	junction(s)
	continuation(s)
	for x, y, z in ((1720, PY, 16), (2016, PY, 16), (2016, -1200, -32), (2016, -1500, -184), (2016, -1700, FLOOR + 16), (2016, -2208, FLOOR + 16),
			(1584, -2208, FLOOR + 16), (1584, -2440, FLOOR + 16), (2400, -2208, FLOOR + 16), (2580, -2208, FLOOR + 16), (2860, -2208, FLOOR + 16)):
		s.point("info_node", x, y, z)
