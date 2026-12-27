#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""The terraced pit of cold_start with everything on and around it. Used by make_scene.py.

The terrain has a deep hole here (terrain.json); the pit is a mesh of its own around one centre,
so the terraces stay sharp. Places are given as angle (degrees, 0 is east) and distance.
"""
import math
import random

CX, CY = 800, 800
OUTER, WALK_OUT, WALK_IN = 1340, 1110, 1000
SECTORS = 56
FLOOR = -600
# distance and height of the rows of the mesh, from the outside to the middle
PROFILE = ((1340, 60), (1110, 64), (1000, 64), (955, -36), (890, -46), (845, -146), (780, -156), (735, -256), (665, -266),
	(620, -366), (545, -376), (500, -470), (420, -480), (370, -578), (280, -590), (140, -598), (0, FLOOR))
PLATFORM = (-12, 28, 780, 990, -156)	# from angle, to angle, from, to, height
NOTCH = (83, 97, 620, 850, -266)	# the basin under the drain pipe
# the way down, as angle, distance, height
RAMPS = (((-62, 1010, 71), (-38, 935, -24), (-6, 880, -156)),
	((4, 812, -156), (-45, 705, -300)),
	((-45, 705, -300), (-10, 592, -400)),
	((-10, 592, -400), (-48, 470, -492)),
	((-48, 470, -492), (-14, 335, -590)))
WIDTH = 92


def polar(angle, d, z=0.0):
	a = math.radians(angle)
	return (CX + math.cos(a) * d, CY + math.sin(a) * d, z)


def profile(d):
	for (d0, z0), (d1, z1) in zip(PROFILE, PROFILE[1:]):
		if d >= d1:
			return z0 + (z1 - z0) * min(max((d0 - d) / (d0 - d1), 0), 1)
	return FLOOR


def inside(area, angle, d):
	a0, a1, d0, d1, _ = area
	return (angle - a0) % 360 <= a1 - a0 and d0 < d <= d1


def height(x, y):
	"""Ground inside the pit and around it, None further out."""
	d = math.hypot(x - CX, y - CY)
	if d >= OUTER:
		return None
	angle = math.degrees(math.atan2(y - CY, x - CX))
	if inside(PLATFORM, angle, d):
		return PLATFORM[4]
	if inside(NOTCH, angle, d):
		return NOTCH[4]
	if WALK_IN < d < WALK_OUT:
		return 72
	return profile(d)


def samples(points, step=85):
	"""Points of a way that is straight in angle and distance."""
	out = [polar(*points[0])]
	for (a0, d0, z0), (a1, d1, z1) in zip(points, points[1:]):
		long = math.hypot(math.radians(a1 - a0) * (d0 + d1) / 2, d1 - d0)
		n = max(round(long / step), 1)
		for i in range(1, n + 1):
			t = i / n
			out.append(polar(a0 + (a1 - a0) * t, d0 + (d1 - d0) * t, z0 + (z1 - z0) * t))
	return out


def mesh(s):
	"""Rock of the pit."""
	rnd = random.Random(5)
	phase = [(rnd.uniform(0, math.tau), rnd.uniform(0, math.tau), rnd.uniform(0, math.tau)) for _ in PROFILE]
	ways = [p for way in RAMPS for p in samples(way, 30)]

	def vertex(i, k):
		d, z = PROFILE[k]
		turn = i * math.tau / SECTORS
		p1, p2, p3 = phase[k]
		if 2 < k < len(PROFILE) - 1:
			d += 14 * math.sin(3 * turn + p1) + 9 * math.sin(7 * turn + p2) + rnd.uniform(-9, 9)
			z += 6 * math.sin(5 * turn + p3) + rnd.uniform(-7, 7)
		x, y, _ = polar(i * 360 / SECTORS, d)
		angle, row = i * 360 / SECTORS, PROFILE[k][0]
		if inside(PLATFORM, angle, row) or (PLATFORM[0] <= (angle + 180) % 360 - 180 <= PLATFORM[1] and row == 955):
			z = min(z, PLATFORM[4] - 6)
		if inside(NOTCH, angle, row):
			z = min(z, NOTCH[4])
		if row <= 985:	# cut the ways into the rock
			for wx, wy, wz in ways:
				if (x - wx) ** 2 + (y - wy) ** 2 < 95 ** 2:
					z = min(z, wz - 8)
		return (x, y, round(z))

	rows = [[vertex(i, k) for i in range(SECTORS)] for k in range(len(PROFILE))]
	brushes = []
	for k in range(len(PROFILE) - 1):
		outside = PROFILE[k][0] > WALK_IN
		ground = "CS_ROCK" if outside else "CS_LEDGE"
		for i in range(SECTORS):
			j = (i + 1) % SECTORS
			a, b, c, d = rows[k][i], rows[k][j], rows[k + 1][j], rows[k + 1][i]
			for tri in ((a, b, c), (a, c, d)):
				if PROFILE[k + 1][0] == 0 and tri == (a, c, d):
					continue
				pts = list(tri) + [(x, y, -720) for x, y, _ in tri]
				brushes.append(s.hull(pts, "CS_ROCKDARK", 1.5, [((0, 0, 1), ground), ((0, 0, -1), "NULL")]))
	for n in range(0, len(brushes), 160):
		s.detail(*brushes[n:n + 160])


def ring(s, d0, d1, z0, z1, texture, a0=0, a1=360, step=360 / SECTORS):
	brushes = []
	for n in range(max(round((a1 - a0) / step), 1)):
		a, b = a0 + n * (a1 - a0) / max(round((a1 - a0) / step), 1), a0 + (n + 1) * (a1 - a0) / max(round((a1 - a0) / step), 1)
		brushes.append(s.hull([polar(q, d, z) for q in (a, b) for d in (d0, d1) for z in (z0, z1)], texture))
	s.detail(*brushes)


def railing(s, points, zoff=44):
	rods = []
	for a, b in zip(points, points[1:]):
		rods.append(s.rod((a[0], a[1], a[2] - 4), (a[0], a[1], a[2] + zoff), 5, "CS_RUST"))
		for h in (zoff, zoff * 0.55):
			rods.append(s.rod((a[0], a[1], a[2] + h), (b[0], b[1], b[2] + h), 4, "CS_RUST"))
	b = points[-1]
	rods.append(s.rod((b[0], b[1], b[2] - 4), (b[0], b[1], b[2] + zoff), 5, "CS_RUST"))
	s.detail(*rods)


def lamp_box(s, x, y, z, amount):
	s.detail(s.box(x - 7, y - 7, z, x + 7, y + 7, z + 16, "CS_LAMPWARM", fit=True), s.box(x - 9, y - 9, z + 16, x + 9, y + 9, z + 20, "CS_METAL", 0.5))
	s.light(x, y, z + 34, s.WARM, amount)
	s.glow(x, y, z + 10, "255 200 120", 0.35)


def ways(s):
	"""Ramps of concrete with a rail towards the pit."""
	turns = [polar(*way[0]) for way in RAMPS] + [polar(*RAMPS[-1][-1])]
	for way in RAMPS:
		pts = samples(way)
		pieces, rail = [], []
		for n, (a, b) in enumerate(zip(pts, pts[1:])):
			along = s.unit((b[0] - a[0], b[1] - a[1], 0))
			side = (-along[1], along[0], 0)
			if side[0] * (CX - a[0]) + side[1] * (CY - a[1]) < 0:
				side = (-side[0], -side[1], 0)	# towards the middle
			low = min(profile(math.hypot(a[0] - CX, a[1] - CY)), a[2], b[2]) - 56
			corners = [s.add(p, side, q * WIDTH / 2) for p in (a, b) for q in (-1, 1)]
			pieces.append(s.hull(corners + [(c[0], c[1], low) for c in corners], "CS_CONCWALL", 1, [((0, 0, 1), "CS_FLOOR")]))
			edge = [s.add(p, side, WIDTH / 2 - 5) for p in (a, b)]
			if all(math.hypot(p[0] - t[0], p[1] - t[1]) > 90 for p in edge for t in turns):
				rail.append(edge)
			if n % 4 == 2:
				lamp_box(s, *s.add(a, side, WIDTH / 2 - 14), 55)
		s.detail(*pieces)
		for a, b in rail:
			railing(s, [a, b])
	# landings where the way turns
	for way in RAMPS[1:]:
		x, y, z = polar(*way[0])
		s.detail(s.hull([(x + math.cos(t * math.tau / 8) * 64, y + math.sin(t * math.tau / 8) * 64, q) for t in range(8) for q in (z - 70, z - 1)],
			"CS_CONCWALL", 1, [((0, 0, 1), "CS_FLOOR")]))


def platform(s):
	"""Ledge with the portal of a tunnel, and the guards in front of it."""
	a0, a1, d0, d1, z = PLATFORM
	ring(s, d0, d1, z - 130, z, "CS_CONC", a0, a1, 8)
	for first, last in ((a0, 0), (10, a1)):
		railing(s, [polar(first + (last - first) * i / 3, d0 + 8, z) for i in range(4)])
	angle = 13
	a = math.radians(angle)

	def at(d, t, h):
		return (CX + math.cos(a) * d - math.sin(a) * t, CY + math.sin(a) * d + math.cos(a) * t, z + h)

	for side in (-1, 1):
		s.detail(s.hull([at(d, side * t, h) for d in (930, 1000) for t, h in ((62, 0), (128, 0), (58, 152), (96, 152))], "CS_CONC"))
		# warning stripes
		s.detail(s.hull([at(d, side * t, h) for d in (925, 931) for t, h in ((70, 6), (110, 6), (70, 92), (103, 92))], "CS_YELLOW"))
		for h in (12, 38, 64):
			s.detail(s.rod(at(924, side * 70, h), at(924, side * 104, h + 24), 8, "CS_CABLE"))
	s.detail(s.hull([at(d, t, h) for d in (922, 1002) for t in (-108, 108) for h in (150, 186)], "CS_CONC"))
	s.detail(s.hull([at(d, t, h) for d in (978, 990) for t in (-64, 64) for h in (0, 120)], "CS_DOOR"))
	s.detail(s.hull([at(d, t, h) for d in (972, 1000) for t in (-66, 66) for h in (120, 152)], "CS_METAL"))
	s.detail(s.hull([at(d, t, h) for d in (940, 956) for t in (-22, 22) for h in (142, 150)], "CS_LAMPWARM"))
	s.light(*at(905, 0, 120), s.WARM, 120)
	s.glow(*at(938, 0, 146), "255 200 120", 0.6)
	# pipes down the rock beside the portal
	for t in (150, 168):
		s.detail(s.cable([at(990, t, 200), at(962, t, 20), at(900, t + 60, 2), at(806, t + 90, 2)], 11), zhlt_noclip=1)
	for n, t in enumerate((-55, 0, 58)):
		x, y, h = at(862 + n % 2 * 22, t, 4)
		s.point("monster_barney", x, y, h, angles=f"0 {angle} 0", targetname=f"guard{n}")


def rim(s):
	"""Walkway, fence, lamps, floodlights and what has broken off the edge."""
	ring(s, WALK_IN, WALK_OUT, 40, 72, "CS_FLOOR")
	# fence outside the walkway, open towards the camp and at the way down
	for first, last in ((-52, 55), (125, 186), (194, 252), (276, 294)):
		s.fence_line([polar(first + (last - first) * i / 8, WALK_OUT + 16)[:2] for i in range(9)], 90)
		for i in range(1, 8, 2):
			x, y, _ = polar(first + (last - first) * i / 8, WALK_OUT + 6)
			lamp_box(s, x, y, 92, 60)
	# wall with buttresses in the north
	ring(s, WALK_OUT + 6, WALK_OUT + 40, 20, 132, "CS_CONCWALL", 55, 125, 7)
	for angle in range(58, 126, 11):
		a = math.radians(angle)
		def at(d, t, h): return (CX + math.cos(a) * d - math.sin(a) * t, CY + math.sin(a) * d + math.cos(a) * t, h)
		s.detail(s.hull([at(d, t, h) for t in (-26, 26) for d, h in ((WALK_OUT - 34, 66), (WALK_OUT + 10, 66), (WALK_OUT - 8, 168), (WALK_OUT + 10, 196))], "CS_CONC"))
	for angle in (-112, -34, 40, 132, 162, 222):
		x, y, _ = polar(angle, WALK_OUT - 16)
		a = math.radians(angle)
		side = (-math.sin(a), math.cos(a))
		brushes = [s.rod((x, y, 60), (x, y, 330), 9, "CS_RUST"), s.rod((x - side[0] * 30, y - side[1] * 30, 326), (x + side[0] * 30, y + side[1] * 30, 326), 7, "CS_RUST")]
		for q in (-1, 1):
			lx, ly = x + side[0] * 24 * q - math.cos(a) * 8, y + side[1] * 24 * q - math.sin(a) * 8
			brushes.append(s.box(lx - 12, ly - 12, 328, lx + 12, ly + 12, 344, "CS_METAL", 0.5, [((0, 0, -1), "CS_LAMPWARM")], True, angle))
			s.glow(lx - math.cos(a) * 12, ly - math.sin(a) * 12, 332, "255 206 130", 0.3, 70)
		s.detail(*brushes)
		s.spot(x - math.cos(a) * 36, y - math.sin(a) * 36, 318, "255 208 150", 2600, yaw=(angle + 180) % 360, pitch=-48, inner=32, outer=60)
	# slabs of the old walkway which hang over the edge
	for angle, drop in ((52, 30), (66, 18), (112, 34), (128, 22), (148, 40), (238, 26)):
		a = math.radians(angle)
		def at(d, t, h): return (CX + math.cos(a) * d - math.sin(a) * t, CY + math.sin(a) * d + math.cos(a) * t, h)
		s.detail(s.hull([at(d, t, h) for t in (-52, 52) for d, h in ((1012, 56), (1012, 74), (928, 56 - drop), (938, 74 - drop))], "CS_CONC"))
		s.detail(*[s.rod(at(934, t, 62 - drop), at(906, t + 8, 28 - drop), 3, "CS_RUST") for t in (-34, -6, 30)], zhlt_noclip=1)


def water(s):
	"""Drain pipe with its fall, and water at the bottom."""
	z = NOTCH[4]
	x0, x1 = CX - 30, CX + 30
	s.entities.append(s.entity("func_detail_round", [s.box(x0, CY + 836, -104, x1, CY + 952, -44, "CS_CONC")], _round="pipe", _round_wall=9))
	s.detail(s.box(x0 + 9, CY + 900, -95, x1 - 9, CY + 912, -53, "CS_CABLE"))
	s.point("env_particle", CX, CY + 834, -84, message="particles/waterfall.aur", spawnflags=1)
	s.point("env_particle", CX, CY + 790, z + 8, message="particles/waterfall_mist.aur", spawnflags=1)
	# the sky hardly reaches down there: light so that the water can be seen
	s.light(CX, CY + 700, z + 90, "150 170 196", 260)
	s.light(CX, CY, FLOOR + 110, "150 170 196", 220)
	for area, level, pts in (("basin", z + 10, [polar(a, d) for a in (85, 95) for d in (660, 820)]),
			("bottom", FLOOR + 12, [polar(a, 150 + (a % 90) / 3) for a in range(0, 360, 45)])):
		s.entities.append(s.entity("func_water", [s.hull([(x, y, q) for x, y, _ in pts for q in (level - 14, level)], "!dev_L_water2")],
			targetname=f"pool_{area}", WaveHeight=0, skin=-3, rendermode=2, renderamt=190, rendercolor="84 108 116"))


def rubble(s):
	rnd = random.Random(8)
	kinds = ("small_stones", "shale", "boulder", "rock_cluster", "slabs", "small_stones")
	for n in range(90):
		if n < 36:
			angle, d = rnd.uniform(0, 360), rnd.uniform(150, 340)
		else:
			angle, d = rnd.uniform(0, 360), rnd.choice((920, 810, 700, 580, 460)) + rnd.uniform(-20, 20)
		if inside(PLATFORM, angle, d) or -75 < (angle + 180) % 360 - 180 < 15 and d < 1000:
			continue	# keep the ways free
		x, y, _ = polar(angle, d)
		s.point("env_static", x, y, height(x, y) - 6, model=f"models/{s.DESERT}/{rnd.choice(kinds)}.mdl",
			angles=f"0 {rnd.uniform(0, 360):.0f} 0", scale=f"{rnd.uniform(0.35, 0.8):.2f}", spawnflags=0)


def track(s):
	"""Narrow rails from the camp to the bunker, and the cables of the dish."""
	points = ((-1250, -1060), (-300, -900), (500, -790), (1450, -830))
	brushes = []
	for (ax, ay), (bx, by) in zip(points, points[1:]):
		long = math.dist((ax, ay), (bx, by))
		along = ((bx - ax) / long, (by - ay) / long)
		side = (-along[1], along[0])
		at = lambda t, q, up=0: (ax + along[0] * t + side[0] * q, ay + along[1] * t + side[1] * q, s.ground(ax + along[0] * t, ay + along[1] * t) + up)
		for i in range(int(long // 48)):
			brushes.append(s.rod(at(i * 48, -30, 3), at(i * 48, 30, 3), 12, "CS_PLANKS", 0.5, 7))
		for i in range(int(long // 96) + 1):
			t0, t1 = i * 96, min((i + 1) * 96, long)
			if t1 > t0:
				brushes += [s.rod(at(t0, q, 9), at(t1, q, 9), 4, "CS_METAL", 0.5, 6) for q in (-20, 20)]
	s.detail(*brushes, zhlt_noclip=1)
	route = ((-520, 420), (-590, 0), (-420, -480), (0, -690), (600, -700), (1200, -720), (1560, -880))
	dense = [(a[0] + (b[0] - a[0]) * i / 4, a[1] + (b[1] - a[1]) * i / 4) for a, b in zip(route, route[1:]) for i in range(4)] + [route[-1]]
	for off in (0, 22):
		s.detail(s.cable([(x + off, y + off, s.ground(x + off, y + off) + 8) for x, y in dense], 14), zhlt_noclip=1)
	s.detail(*[s.box(x - 6, y - 6, s.ground(x, y) - 4, x + 30, y + 30, s.ground(x, y) + 18, "CS_CONC", turn=35) for x, y in dense[2::4]])


def build(s):
	mesh(s)
	rim(s)
	platform(s)
	ways(s)
	water(s)
	rubble(s)
	track(s)
