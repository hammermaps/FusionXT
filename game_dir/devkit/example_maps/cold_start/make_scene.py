#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Buildings, props, lights and people of the example map cold_start.

make_scene.py heights.csv out.map    (heights.csv comes from "pxterrain heights terrain.json")
"""
import itertools
import json
import os
import math
import random
import sys

import bunker
import pit

CELL, MIN, COUNT = 96, -3072, 64
heights = {}
rnd = random.Random(12)


def ground(x, y):
	inner = pit.height(x, y)
	if inner is not None:
		return inner
	gx, gy = (x - MIN) / CELL, (y - MIN) / CELL
	i, j = min(max(int(gx), 0), COUNT - 1), min(max(int(gy), 0), COUNT - 1)
	u, v = gx - i, gy - j
	a, b, c, d = (heights[i + p, j + q] for p, q in ((0, 0), (1, 0), (1, 1), (0, 1)))
	return a + (b - a) * u + (c - b) * v if u >= v else a + (d - a) * v + (c - d) * u


# vectors
def add(a, b, s=1.0): return tuple(p + q * s for p, q in zip(a, b))
def sub(a, b): return tuple(p - q for p, q in zip(a, b))
def dot(a, b): return sum(p * q for p, q in zip(a, b))
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def length(a): return math.sqrt(dot(a, a))
def unit(a): return tuple(p / length(a) for p in a)


def number(v):
	return f"{v:.3f}".rstrip("0").rstrip(".") if v % 1 else str(int(v))


def axes(n):
	"""Texture directions for a face, along the edges of the brush where it is upright."""
	if abs(n[2]) > 0.8:
		return (1, 0, 0), (0, -1, 0)
	s = unit(cross((0, 0, 1), n))
	return s, unit(cross(s, n))


def hull(points, texture, scale=1.0, faces=None, fit=False):
	"""Convex brush around the points. faces: [(direction, texture)], fit: one picture per face."""
	mid = tuple(sum(p[i] for p in points) / len(points) for i in range(3))
	planes, out = [], []
	for a, b, c in itertools.combinations(points, 3):
		n = cross(sub(a, b), sub(c, b))
		if length(n) < 0.05:
			continue
		n = unit(n)
		if dot(n, sub(mid, b)) > 0:
			n, a, c = tuple(-p for p in n), c, a
		d = dot(n, b)
		if any(dot(n, p) > d + 0.04 for p in points) or any(dot(n, q) > 0.9998 and abs(d - e) < 0.1 for q, e in planes):
			continue
		planes.append((n, d))
		tex = texture
		for direction, other in faces or ():
			if dot(n, direction) > 0.9:
				tex = other
		s, t = axes(n)
		on = [p for p in points if abs(dot(n, p) - d) < 0.05]
		us, vs = [dot(s, p) for p in on], [dot(t, p) for p in on]
		tex, other = SWAP.get(tex, (tex, None))
		if fit and tex != "NULL":
			size = SIZES.get(tex.lower(), 128)
			wide, high = size if isinstance(size, tuple) else (size, size)
			su, sv = (max(us) - min(us)) / wide, (max(vs) - min(vs)) / high
			ou, ov = -min(us) / su % wide, -min(vs) / sv % high
		else:
			su = sv = other or scale
			ou = ov = 0
		text = " ".join("( %s )" % " ".join(number(v) for v in p) for p in (a, b, c))
		ax = " ".join("[ %s ]" % " ".join(number(round(v, 5)) for v in (*w, o)) for w, o in ((s, ou), (t, ov)))
		out.append(f"{text} {tex.upper()} {ax} 0 {su:.4g} {sv:.4g}")
	return "{\n" + "\n".join(out) + "\n}\n"


SIZES = {"cs_radio": 256, "cs_lampwarm": 64, "cs_lampwhite": 64, "cs_lampred": 64}
# name -> (texture, scale or None to keep the one of the caller); CS_GRATE and CS_GATE have no textures of their own
PLAIN = {"CS_GRATE": ("CS_CABLE", None), "CS_GATE": ("CS_DOOR", None)}
SWAP = dict(PLAIN)


def original_textures(on):
	"""In the local variant (NO_PROPS) the station wears the textures listed in prefabs.json."""
	SWAP.clear()
	SWAP.update(PLAIN)
	if on and os.environ.get("NO_PROPS"):
		with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "prefabs.json")) as f:
			for name, (texture, scale, *size) in json.load(f)["textures"].items():
				SWAP[name] = (texture, scale)
				SIZES[texture.lower()] = tuple(size) or 128


def box(x0, y0, z0, x1, y1, z1, texture, scale=1.0, faces=None, fit=False, turn=0.0):
	cx, cy, c, s = (x0 + x1) / 2, (y0 + y1) / 2, math.cos(math.radians(turn)), math.sin(math.radians(turn))
	pts = []
	for x, y, z in itertools.product((x0, x1), (y0, y1), (z0, z1)):
		dx, dy = x - cx, y - cy
		pts.append((cx + dx * c - dy * s, cy + dx * s + dy * c, z) if turn else (x, y, z))
	return hull(pts, texture, scale, faces, fit)


def rod(a, b, width, texture, scale=0.5, height=None):
	"""Beam between two points."""
	d = unit(sub(b, a))
	side = unit(cross(d, (0, 0, 1))) if abs(d[2]) < 0.95 else (1, 0, 0)
	up = cross(side, d)
	w, h = width / 2, (height or width) / 2
	return hull([add(add(p, side, i * w), up, j * h) for p in (a, b) for i in (-1, 1) for j in (-1, 1)], texture, scale)


def cable(points, width=5):
	return "".join(rod(a, b, width, "CS_CABLE") for a, b in zip(points, points[1:]))


world, details, entities = [], [], []
MENU = False


def detail(*brushes, **keys):
	details.append(entity("func_detail", brushes, **keys))


def entity(name, brushes=(), **keys):
	text = "".join(f'"{k.rstrip("_") if k.endswith("__") else k}" "{v}"\n' for k, v in keys.items())
	return "{\n" + f'"classname" "{name}"\n' + text + "".join(brushes) + "}\n"


def point(name, x, y, z, **keys):
	entities.append(entity(name, origin=f"{x:.0f} {y:.0f} {z:.0f}", **keys))


def light(x, y, z, color, amount, **keys):
	point("light", x, y, z, _light=f"{color} {amount * BRIGHT:.0f}", **keys)


def spot(x, y, z, color, amount, yaw=0, pitch=-90, inner=35, outer=65):
	point("light_spot", x, y, z, _light=f"{color} {amount}", angles=f"0 {yaw} 0", pitch=pitch, _cone=inner, _cone2=outer)


def glow(x, y, z, color, scale, amount=110):
	point("env_glow", x, y, z, model="sprites/glow01.spr", rendermode=3, rendercolor=color, renderamt=amount, scale=scale)


BRIGHT = 12
WARM, WHITE = "255 206 146", "214 228 255"

# underground: rooms with their own walls, openings are (side, from, to, bottom, top)


def room(x0, y0, z0, x1, y1, z1, openings=(), wall="CS_CONCWALL", floor="CS_FLOOR", ceiling="CS_CONC", t=16):
	world.append(box(x0 - t, y0 - t, z0 - t, x1 + t, y1 + t, z0, floor, faces=[((0, 0, -1), "NULL")]))
	if ceiling:
		world.append(box(x0 - t, y0 - t, z1, x1 + t, y1 + t, z1 + t, ceiling, faces=[((0, 0, 1), "NULL")]))
	for side in "wesn":
		along = (y0, y1) if side in "we" else (x0 - t, x1 + t)
		out = {"w": (-1, 0, 0), "e": (1, 0, 0), "s": (0, -1, 0), "n": (0, 1, 0)}[side]
		pieces, at = [], along[0]
		for _, a, b, lo, hi in sorted(o for o in openings if o[0] == side):
			pieces += [(at, a, z0, z1), (a, b, z0, lo), (a, b, hi, z1)]
			at = b
		pieces.append((at, along[1], z0, z1))
		for a, b, lo, hi in pieces:
			if b <= a or hi <= lo:
				continue
			spans = {"w": (x0 - t, a, x0, b), "e": (x1, a, x1 + t, b), "s": (a, y0 - t, b, y0), "n": (a, y1, b, y1 + t)}[side]
			world.append(box(spans[0], spans[1], lo, spans[2], spans[3], hi, wall, faces=[(out, "NULL")]))


def ceiling_lamp(x, y, z, amount=70, color=WARM, texture="CS_LAMPWARM", turn=False):
	w, d = (12, 32) if turn else (32, 12)
	detail(box(x - w, y - d, z - 6, x + w, y + d, z, "CS_METAL", 0.5, [((0, 0, -1), texture)], True))
	light(x, y, z - 14, color, amount)


PY = bunker.PY  # middle of the entrance


def dish(cx, cy, cz, radius, yaw, pitch, seed, hole):
	"""Broken radar dish. hole is the turned range without panels, in parts of 24."""
	r = random.Random(seed)
	f, rings, sectors = radius * 0.62, 5, 24
	d = (math.cos(math.radians(yaw)) * math.cos(math.radians(pitch)), math.sin(math.radians(yaw)) * math.cos(math.radians(pitch)), math.sin(math.radians(pitch)))
	s = unit(cross((0, 0, 1), d))
	u = cross(d, s)

	def at(rr, a, back=0.0):
		t = a * math.tau / sectors
		p = add(add((cx, cy, cz), s, math.cos(t) * rr), u, math.sin(t) * rr)
		return add(p, d, rr * rr / (4 * f) - back)

	radii = [radius * (0.12 + 0.88 * i / rings) for i in range(rings + 1)]
	panels, frame = [], []
	for i, k in itertools.product(range(rings), range(sectors)):
		inside = (k - hole[0]) % sectors < hole[1]
		if inside and (i >= 2 or r.random() < 0.4) or not inside and i == rings - 1 and r.random() < 0.16:
			continue
		corners = [at(radii[i], k), at(radii[i + 1], k), at(radii[i + 1], k + 1), at(radii[i], k + 1)]
		n = unit(cross(sub(corners[1], corners[0]), sub(corners[3], corners[0])))
		panels.append(hull(corners + [add(c, n, 5) for c in corners], "CS_DISH", 1.0, fit=True))
	for k in range(0, sectors, 2):
		if (k - hole[0]) % sectors < hole[1] and r.random() < 0.25:
			continue
		for i in range(rings):
			if (k - hole[0]) % sectors < hole[1] and i == rings - 1 and r.random() < 0.4:
				break
			frame.append(rod(at(radii[i], k, 9), at(radii[i + 1], k, 9), 7, "CS_RUST"))
	for k in range(sectors):
		if r.random() < 0.85:
			frame.append(rod(at(radii[-1], k, 6), at(radii[-1], k + 1, 6), 7, "CS_RUST"))
		if r.random() < 0.9:
			frame.append(rod(at(radii[3], k, 9), at(radii[3], k + 1, 9), 6, "CS_RUST"))
	focus = add((cx, cy, cz), d, f * 0.95)
	for k in (3, 11, 19):
		frame.append(rod(at(radii[3], k), focus, 6, "CS_RUST"))
	frame.append(rod(add(focus, d, -14), add(focus, d, 14), 34, "CS_METAL"))
	hub = add((cx, cy, cz), d, -radius * 0.16)
	frame.append(rod(hub, (cx, cy, cz), radius * 0.3, "CS_METAL", 1))
	detail(*panels, zhlt_noclip=1)
	detail(*frame, zhlt_noclip=1)
	return hub


def dish_station(x, y, size, high, radius, yaw, pitch, seed, hole):
	z = ground(x, y)
	h = size / 2
	detail(box(x - h, y - h, z - 90, x + h, y + h, z + high, "CS_CONC"), box(x - h - 14, y - h - 14, z + high, x + h + 14, y + h + 14, z + high + 14, "CS_CONC"))
	top = z + high + 14
	detail(*[rod((x + a * (h + 6), y + b * (h + 6), top), (x + a * (h + 6), y + b * (h + 6), top + 38), 4, "CS_RUST") for a, b in ((-1, -1), (-1, 0), (-1, 1), (0, 1), (1, 1), (1, 0), (1, -1), (0, -1))],
		*[rod((x + a[0] * (h + 6), y + a[1] * (h + 6), top + q), (x + b[0] * (h + 6), y + b[1] * (h + 6), top + q), 4, "CS_RUST") for a, b in (((-1, -1), (-1, 1)), ((-1, 1), (1, 1)), ((1, 1), (1, -1)), ((1, -1), (-1, -1))) for q in (20, 38)])
	# tapered foot with a fork that holds the dish
	w = size * 0.27
	foot = top + radius * 0.42
	detail(hull([(x + a * w, y + b * w, top) for a in (-1, 1) for b in (-1, 1)] + [(x + a * w * 0.6, y + b * w * 0.6, foot) for a in (-1, 1) for b in (-1, 1)], "CS_CONC"))
	center = (x + math.cos(math.radians(yaw)) * radius * 0.16, y + math.sin(math.radians(yaw)) * radius * 0.16, foot + radius * 0.42)
	hub = dish(*center, radius, yaw, pitch, seed, hole)
	for a in (-1, 1):
		side = (-math.sin(math.radians(yaw)) * a * w * 0.5, math.cos(math.radians(yaw)) * a * w * 0.5)
		detail(rod((x + side[0], y + side[1], foot - 4), (hub[0] + side[0] * 0.8, hub[1] + side[1] * 0.8, hub[2]), 18, "CS_RUST"))
	# door and lamp towards the road
	detail(box(x - 26, y - h - 4, z - 4, x + 26, y - h, z + 96, "CS_DOOR", fit=True))
	detail(box(x - 20, y - h - 18, z + 116, x + 20, y - h, z + 126, "CS_METAL", 0.5, [((0, 0, -1), "CS_LAMPWARM"), ((0, -1, 0), "CS_LAMPWARM")], True))
	light(x, y - h - 28, z + 106, WARM, 130)
	glow(x, y - h - 24, z + 118, "255 200 120", 0.6)
	light(x - h - 30, y, z + 60, WARM, 60)


def tower(x, y):
	z = ground(x, y)
	detail(box(x - 52, y - 52, z - 60, x + 52, y + 52, z + 190, "CS_CONC"), box(x - 84, y - 84, z + 190, x + 84, y + 84, z + 200, "CS_CONC"))
	for a, b in itertools.product((-1, 1), repeat=2):
		detail(box(x + a * 50 - 6, y + b * 50 - 6, z + 200, x + a * 50 + 6, y + b * 50 + 6, z + 284, "CS_CONC"), rod((x + a * 80, y + b * 80, z + 200), (x + a * 80, y + b * 80, z + 236), 4, "CS_RUST"))
	for s in (-1, 1):
		detail(box(x - 50, y + s * 50 - 5, z + 200, x + 50, y + s * 50 + 5, z + 236, "CS_CONC"), box(x + s * 50 - 5, y - 45, z + 200, x + s * 50 + 5, y + 45, z + 236, "CS_CONC"),
			rod((x - 80, y + s * 80, z + 236), (x + 80, y + s * 80, z + 236), 4, "CS_RUST"), rod((x + s * 80, y - 80, z + 236), (x + s * 80, y + 80, z + 236), 4, "CS_RUST"))
	detail(hull([(x + a * 84, y + b * 84, z + 284) for a in (-1, 1) for b in (-1, 1)] + [(x + a * 84, y + b * 84, z + 290) for a in (-1, 1) for b in (-1, 1)] + [(x, y, z + 326)], "CS_RUST"))
	detail(box(x - 16, y - 16, z + 276, x + 16, y + 16, z + 284, "CS_METAL", 0.5, [((0, 0, -1), "CS_LAMPWARM")], True))
	light(x, y, z + 264, WARM, 110)
	light(x - 80, y, z + 90, WARM, 60)
	glow(x, y, z + 262, "255 200 120", 0.5)


def hedgehog(x, y, size=62):
	z = ground(x, y) + size * 0.52
	turn = rnd.uniform(0, math.pi)
	beams = []
	for i in range(3):
		a = turn + i * math.tau / 3
		d = (math.cos(a) * 0.77, math.sin(a) * 0.77, 0.64)
		c = (x + math.cos(a + 1.6) * 5, y + math.sin(a + 1.6) * 5, z)
		beams.append(rod(add(c, d, -size), add(c, d, size), 13, "CS_RUST"))
	detail(*beams)


def barrier(x, y, turn, size=76):
	z = ground(x, y) - 4
	c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
	def p(a, b, h): return (x + a * c - b * s, y + a * s + b * c, z + h)
	detail(hull([p(a * size, b * 19, h) for a in (-1, 1) for b in (-1, 1) for h in (0, 10)] + [p(a * size, b * 9, 34) for a in (-1, 1) for b in (-1, 1)], "CS_CONC"),
		hull([p(a * size, b * 9, 34) for a in (-1, 1) for b in (-1, 1)] + [p(a * size, b * 6, 58) for a in (-1, 1) for b in (-1, 1)], "CS_CONC"))


def wall_line(points, high, broken, seed):
	"""Concrete wall that follows the ground, with broken parts."""
	r = random.Random(seed)
	for a, b in zip(points, points[1:]):
		n = max(round(math.dist(a, b) / 150), 1)
		for i in range(n):
			p, q = ((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t) for t in (i / n, (i + 1) / n))
			if r.random() < broken * 0.4:
				continue
			d = unit((q[0] - p[0], q[1] - p[1], 0))
			side = (-d[1] * 7, d[0] * 7, 0)
			low = min(ground(*p), ground(*q)) - 40
			tops = [ground(*v) + high * (r.uniform(0.35, 1) if r.random() < broken else 1) for v in (p, q)]
			detail(hull([add((v[0], v[1], h), side, k) for v, t in ((p, tops[0]), (q, tops[1])) for h in (low, t) for k in (-1, 1)], "CS_CONCWALL"))
			detail(box(p[0] - 11, p[1] - 11, low, p[0] + 11, p[1] + 11, tops[0] + 10, "CS_CONC", turn=math.degrees(math.atan2(d[1], d[0]))))


def fence_line(points, high=110):
	brushes = []
	for a, b in zip(points, points[1:]):
		n = max(round(math.dist(a, b) / 128), 1)
		for i in range(n):
			p, q = ((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t) for t in (i / n, (i + 1) / n))
			d = unit((q[0] - p[0], q[1] - p[1], 0))
			side = (-d[1] * 0.5, d[0] * 0.5, 0)
			zp, zq = ground(*p), ground(*q)
			ends = [(0, 0, 1), (0, 0, -1), d, tuple(-v for v in d)]
			brushes.append(hull([add((v[0], v[1], h), side, k) for v, z in ((p, zp), (q, zq)) for h in (z - 6, z + high) for k in (-1, 1)], "{CS_FENCE", 1, [(e, "NULL") for e in ends]))
			detail(rod((*p, zp - 20), (*p, zp + high + 6), 6, "CS_RUST"), rod((*p, zp + high), (*q, zq + high), 4, "CS_RUST"))
	entities.append(entity("func_wall", brushes, rendermode=4, renderamt=255))


def ruin(x, y, w, d, high, seed):
	r = random.Random(seed)
	z = ground(x, y)
	for i in range(4):
		for j in range(2):
			x0, y0 = x + i * w / 4, y + j * d / 2
			detail(box(x0, y0, z - 80, x0 + w / 4, y0 + d / 2, z + high * r.uniform(0.35, 1), "CS_CONCWALL"))


def sandbags(x, y, turn, count, rows):
	c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
	for row in range(rows):
		brushes = []
		for i in range(count - row % 2):
			a = (i + (row % 2) / 2) * 38 + rnd.uniform(-2, 2)
			cx, cy, z = x + a * c, y + a * s, ground(x + a * c, y + a * s) + row * 13 - 2
			pts = []
			for u, v, h in ((19, 11, 3), (19, 11, 9), (14, 8, 14), (14, 8, 0)):
				pts += [(cx + p * u * c - q * v * s, cy + p * u * s + q * v * c, z + h) for p in (-1, 1) for q in (-1, 1)]
			brushes.append(hull(pts, "CS_SAND", 0.5))
		detail(*brushes)


def camp(x, y):
	z = 8
	# net on four posts, sagging in the middle
	corners = [(x - 110, y - 90, z + 128), (x + 110, y - 90, z + 118), (x + 110, y + 90, z + 112), (x - 110, y + 90, z + 122)]
	for p in corners:
		detail(rod((p[0], p[1], z - 10), p, 6, "CS_PLANKS"))
	n, net = 6, []
	def sag(i, j):
		u, v = i / n, j / n
		h = (corners[0][2] * (1 - u) + corners[1][2] * u) * (1 - v) + (corners[3][2] * (1 - u) + corners[2][2] * u) * v
		return (x - 122 + 244 * u, y - 102 + 204 * v, round(h - 26 * math.sin(u * math.pi) * math.sin(v * math.pi)))
	for i, j in itertools.product(range(n), repeat=2):
		a, b, c, d = sag(i, j), sag(i + 1, j), sag(i + 1, j + 1), sag(i, j + 1)
		for t in ((a, b, c), (a, c, d)):
			mid = [((t[k][0] + t[(k + 1) % 3][0]) / 2 - sum(p[0] for p in t) / 3, (t[k][1] + t[(k + 1) % 3][1]) / 2 - sum(p[1] for p in t) / 3) for k in range(3)]
			net.append(hull(list(t) + [add(p, (0, 0, 1)) for p in t], "{CS_NET", 1, [(unit((*m, 0)), "NULL") for m in mid]))
	entities.append(entity("func_illusionary", net, rendermode=4, renderamt=255))
	# table made of crates with radio and battery
	detail(box(x - 20, y + 10, z, x + 44, y + 50, z + 34, "CS_CRATE", fit=True))
	detail(box(x - 14, y + 20, z + 34, x + 16, y + 40, z + 48, "CS_METAL", 0.5, [((0, -1, 0), "CS_RADIO")], True))
	detail(box(x + 24, y + 22, z + 34, x + 40, y + 36, z + 46, "CS_METAL", 0.5), box(x + 27, y + 27, z + 46, x + 30, y + 30, z + 48, "CS_RED", 0.5), box(x + 34, y + 27, z + 46, x + 37, y + 30, z + 48, "CS_CABLE", 0.5))
	detail(cable([(x + 28.5, y + 28.5, z + 48), (x + 24, y + 32, z + 54), (x + 14, y + 36, z + 50), (x + 6, y + 38, z + 44)], 1.5))
	for a, b, s, t in ((-90, 40, 40, "CS_GREEN"), (-86, -10, 34, "CS_GREEN"), (-90, 42, 0, ""), (80, 58, 36, "CS_CRATE")):
		if s:
			detail(box(x + a - s / 2, y + b - s / 2, z - 2, x + a + s / 2, y + b + s / 2, z + s * 0.8, t, fit=True, turn=rnd.uniform(-12, 12)))
	sandbags(x - 90, y + 110, 0, 6, 4)
	sandbags(x + 136, y - 60, 90, 5, 3)
	# lamp under the net
	detail(rod((x + 60, y + 20, z + 96), (x + 60, y + 20, z + 120), 2, "CS_CABLE"), box(x + 55, y + 15, z + 82, x + 65, y + 25, z + 96, "CS_LAMPWARM", fit=True), box(x + 53, y + 13, z + 96, x + 67, y + 27, z + 99, "CS_METAL", 0.5))
	light(x + 60, y + 20, z + 74, WARM, 75)
	glow(x + 60, y + 20, z + 89, "255 200 120", 0.4)
	# antenna with guy wires
	ax, ay = x - 200, y + 60
	az = ground(ax, ay)
	antenna = [rod((ax, ay, az - 10), (ax, ay, az + 260), 6, "CS_RUST"), rod((ax - 46, ay - 24, az + 236), (ax + 46, ay + 24, az + 250), 3, "CS_METAL")]
	for i in range(-3, 4):
		antenna.append(rod((ax + i * 14 + 8, ay + i * 7 - 16, az + 243 + i * 2), (ax + i * 14 - 8, ay + i * 7 + 16, az + 243 + i * 2), 2, "CS_METAL"))
	for k in range(3):
		a = k * math.tau / 3 + 0.4
		ex, ey = ax + math.cos(a) * 110, ay + math.sin(a) * 110
		ez = ground(ex, ey)
		antenna += [rod((ex, ey, ez), (ax, ay, az + 170), 1.5, "CS_CABLE"), box(ex - 10, ey - 10, ez - 10, ex + 10, ey + 10, ez + 12, "CS_CONC")]
	detail(*antenna, zhlt_noclip=1)
	# generator, cables and work light
	gx, gy = x + 210, y + 30
	gz = ground(gx, gy)
	detail(box(gx - 26, gy - 16, gz + 4, gx + 26, gy + 16, gz + 34, "CS_METAL", 0.5))
	detail(*[rod((gx + a * 30, gy + b * 20, gz), (gx + a * 30, gy + b * 20, gz + 42), 3, "CS_RED") for a in (-1, 1) for b in (-1, 1)], *[rod((gx - 30, gy + b * 20, gz + q), (gx + 30, gy + b * 20, gz + q), 3, "CS_RED") for b in (-1, 1) for q in (4, 42)],
		*[rod((gx + a * 30, gy - 20, gz + 42), (gx + a * 30, gy + 20, gz + 42), 3, "CS_RED") for a in (-1, 1)])
	def lay(points): return cable([(px, py, ground(px, py) + 3) for px, py in points], 4)
	detail(lay([(x + 44, y + 40), (x + 90, y + 62), (x + 130, y + 90), (x + 170, y + 60), (gx - 24, gy)]), lay([(x - 10, y + 52), (x - 60, y + 80), (x - 130, y + 92), (ax + 8, ay)]), zhlt_noclip=1)
	wire = [(gx + 26, gy)] + [(gx + 26 + (1560 - gx) * t, gy + (PY - 130 - gy) * t + 34 * math.sin(t * 9)) for t in (i / 12 for i in range(1, 13))]
	detail(lay(wire), zhlt_noclip=1)
	work_light(x + 285, y + 120, 250)


def work_light(x, y, yaw, amount=160):
	z = ground(x, y)
	c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
	detail(*[rod((x + math.cos(a) * 22, y + math.sin(a) * 22, z), (x, y, z + 44), 3, "CS_YELLOW") for a in (0.3, 2.4, 4.5)], rod((x, y, z + 44), (x, y, z + 72), 3, "CS_YELLOW"), zhlt_noclip=1)
	detail(box(x - 5, y - 13, z + 72, x + 5, y + 13, z + 92, "CS_YELLOW", 0.5, [((c, s, 0), "CS_LAMPWARM")], True, yaw))
	light(x + c * 16, y + s * 16, z + 82, WARM, amount)
	glow(x + c * 9, y + s * 9, z + 82, "255 200 120", 0.5)


def surface():
	dish_station(-480, 575, 300, 170, 250, -60, 38, 3, (2, 9))
	dish_station(1030, 2100, 320, 120, 270, 215, 30, 5, (20, 10))
	tower(1857, 1410)
	wall_line([(2250, 1850), (2500, 1200), (2450, 500), (2300, 0)], 90, 0.3, 2)
	wall_line([(-2650, -1500), (-2650, -900), (-2300, -500)], 100, 0.5, 3)
	fence_line([(2150, -430), (2460, -330), (2840, -360)])
	fence_line([(-2700, -2350), (-2100, -2350), (-1500, -2150), (-900, -2060)])
	ruin(-700, 1500, 420, 260, 330, 4)
	ruin(-360, 2200, 300, 200, 420, 6)
	ruin(-2250, -700, 340, 220, 190, 8)
	for x, y in ((200, -600), (640, -640), (1040, -640), (-450, -260), (1460, -560), (1180, -700), (-1200, -900), (-60, -760)):
		hedgehog(x, y)
	for x, y, t in ((1000, -860, 12), (1180, -820, 4), (1360, -800, -4), (300, -1010, 24), (100, -1100, 20), (-900, -1300, 60), (-1600, -1450, 15), (820, -1310, 20)):
		barrier(x, y, t)
	# steel plate, half in the ground
	detail(hull([(-330, -1180, ground(-330, -1180) - 40), (-60, -1010, ground(-60, -1010) - 40), (-330, -1180, ground(-330, -1180) + 62), (-60, -1010, ground(-60, -1010) + 24), (-322, -1192, ground(-330, -1180) - 40),
		(-52, -1022, ground(-60, -1010) - 40), (-322, -1192, ground(-330, -1180) + 62), (-52, -1022, ground(-60, -1010) + 24)], "CS_RUST"))
	# concrete pipe, made round by the compiler
	z = ground(-420, -900)
	entities.append(entity("func_detail_round", [box(-500, -950, z - 34, -340, -850, z + 66, "CS_CONC")], _round="pipe", _round_wall=10))
	camp(560, -1560)
	# work at the bottom of the crater
	for x, y, yaw in ((690, 760, 20), (900, 900, 200)):
		work_light(x, y, yaw, 400)
	light(800, 820, ground(800, 820) + 260, "255 200 150", 2600)
	for x, y in ((660, 700), (940, 720), (900, 940), (680, 920)):
		light(x, y, ground(x, y) + 90, "255 214 178", 600)
	for x, y, color, amount in ((800, 860, "150 134 128", 22), (850, 800, "136 128 128", 18)):
		point("env_smoker", x, y, ground(x, y) + 20, model="sprites/steam1.spr", scale=3, scale_unit_type=1, scale_speed=0.5, dmg_take=0.35, dmg_save=0.6, speed=55, framerate=5, rendermode=5, rendercolor=color, renderamt=amount, spawnflags=1 | 4 | 16)
	for x, y in ((-2350, -1750), (-1350, -1450), (-300, 2100), (1500, 2300), (2380, 700)):
		z = ground(x, y)
		detail(rod((x, y, z - 10), (x, y, z + 130), 6, "CS_RUST"), box(x - 9, y - 9, z + 122, x + 9, y + 9, z + 132, "CS_METAL", 0.5, [((0, 0, -1), "CS_LAMPWARM")], True))
		light(x, y, z + 112, WARM, 120)
		glow(x, y, z + 118, "255 200 120", 0.4)


def people():
	x, y = -2300, -1930
	point("info_player_start", x, y, ground(x, y) + 40, angles="0 14 0")
	places = [("monster_barney", 180, 60), ("monster_scientist", 240, -40), ("monster_barney", 320, 20)]
	for i, (name, dx, dy) in enumerate(places):
		px, py = -260 + dx * 4.4, -1360 + dy + dx * 1.1
		point(name, px, py, ground(px, py) + 4, angles="0 14 0", targetname=f"worker{i}")
		tx, ty = 1760 + i * 60, PY + (i - 1) * 44
		point("scripted_sequence", tx, ty, 4, targetname="walk", m_iszEntity=f"worker{i}", m_fMoveTo=1, m_flRadius=4096, spawnflags=32, angles="0 0 0")
	if not MENU:
		point("trigger_auto", x, y, ground(x, y) + 60, target="walk", delay=3, spawnflags=1, triggerstate=2)
	else:
		# back again, for the next round of the menu background
		for i, (name, dx, dy) in enumerate(places):
			px, py = -260 + dx * 4.4, -1360 + dy + dx * 1.1
			point("scripted_sequence", px, py, ground(px, py) + 4, targetname="walk_back", m_iszEntity=f"worker{i}",
				m_fMoveTo=1, m_flRadius=4096, spawnflags=32, angles="0 180 0")
	point("monster_barney", 1520, PY - 170, 4, angles="0 165 0")
	for i in range(20):
		t = i / 19 * 3.999
		road = [(-2400, -1950), (-1300, -1650), (-200, -1400), (800, -1080), (1500, PY)]
		k = int(t)
		nx, ny = (road[k][j] + (road[k + 1][j] - road[k][j]) * (t - k) for j in (0, 1))
		point("info_node", nx, ny, ground(nx, ny) + 16)


DESERT = "desert_hd"	# "desert" is the low poly set with the same shapes


def desert():
	"""Red rock, dead wood and junk of models/desert_hd: landmarks by hand, the rest scattered."""
	rnd = random.Random(33)
	road = [(-2400, -1950), (-1300, -1650), (-200, -1400), (800, -1080), (1500, PY), (2450, PY)]
	walk = [(-260, -1360), (60, -1200), (1760, PY)]	# the workers go there
	taken = [(560, -1560, 420), (-480, 575, 420), (1030, 2100, 430), (1857, 1410, 230), (-700, 1500, 330), (-360, 2200, 260),
		(-2250, -700, 260), (800, 800, 1430), (2000, PY, 620), (-420, -900, 160), (-2300, -1930, 120)]

	def off_way(x, y, way):
		best = 1e9
		for (ax, ay), (bx, by) in zip(way, way[1:]):
			t = max(0.0, min(1.0, ((x - ax) * (bx - ax) + (y - ay) * (by - ay)) / ((bx - ax) ** 2 + (by - ay) ** 2)))
			best = min(best, math.hypot(x - ax - (bx - ax) * t, y - ay - (by - ay) * t))
		return best

	def put(name, x, y, yaw, scale=1.0, sink=2, solid=True):
		point("env_static", x, y, ground(x, y) - sink * scale, model=f"models/{DESERT}/{name}.mdl",
			angles=f"0 {yaw:.0f} 0", scale=f"{scale:.2f}", spawnflags=64 if solid else 0)

	# what the player sees from the start and along the road
	for name, x, y, yaw, scale in (
		("saguaro", -1980, -1700, 20, 1.0), ("saguaro", -1880, -1640, 140, 0.75), ("mushroom_rock", -1700, -2120, 0, 1.2),
		("twisted_tree", -2050, -2150, 40, 1.1), ("barbed_post", -2140, -1810, 18, 1.0), ("barbed_post", -2075, -1790, 18, 1.0),
		("barbed_post", -2012, -1771, 18, 1.0), ("rusty_sign", -1760, -1660, 205, 1.0), 
		("cow_skull", -1900, -1960, 70, 1.1),
		("fallen_log", -1400, -1900, 25, 1.0), ("broken_ledge", -1100, -2100, 100, 1.3), ("canister", -700, -1330, 200, 1.0),
		("broken_crate", 330, -1400, 15, 0.9), ("scrap_heap", 940, -1500, 60, 1.0), ("spire", -1500, -1300, 30, 1.5),
		("spire", -1420, -1240, 210, 1.0), ("jagged_rock", -900, -1900, 75, 1.4), ("split_trunk", -400, -2000, 0, 1.0),
		("big_block", 1350, -1900, 10, 1.3), ("weathered_rock", -2500, -1500, 130, 1.5), ("stump", -1250, -1400, 0, 0.9),
		("rock_cluster", 200, -2150, 250, 1.4), ("slabs", -650, -1750, 40, 1.0), ("boulder", -2350, -2150, 0, 1.6)):
		put(name, x, y, yaw, scale, solid=name != "cow_skull")

	# loose groups over the plain: a big piece and what has broken off it
	big = ("boulder", "rock_cluster", "slabs", "jagged_rock", "weathered_rock", "big_block", "spire", "mushroom_rock", "broken_ledge",
		"snag", "twisted_tree", "split_trunk", "saguaro")
	small = ("small_stones", "shale", "stump", "branch_pile", "barrel_cactus", "boulder")
	placed = []
	for attempt in range(600):
		x, y = rnd.uniform(-2850, 2850), rnd.uniform(-2850, 2850)
		if (off_way(x, y, road) < 230 or off_way(x, y, walk) < 200 or any(math.hypot(x - a, y - b) < r for a, b, r in taken)
				or any(math.hypot(x - a, y - b) < 330 for a, b in placed)):
			continue
		placed.append((x, y))
		put(rnd.choice(big), x, y, rnd.uniform(0, 360), rnd.uniform(0.7, 1.4), 4)
		for _ in range(rnd.randint(1, 3)):
			turn, far = rnd.uniform(0, math.tau), rnd.uniform(90, 150)
			put(rnd.choice(small), x + math.cos(turn) * far, y + math.sin(turn) * far, rnd.uniform(0, 360), rnd.uniform(0.6, 1.1), 3)
		if len(placed) == 55:
			break


def crater_rim():
	"""The little green which is left: tufts and bushes in the shelter of the crater rim."""
	rnd = random.Random(21)
	for patch in range(16):
		turn = rnd.uniform(0, math.tau)
		radius = rnd.uniform(1370, 1540)
		x, y = 800 + math.cos(turn) * radius, 800 + math.sin(turn) * radius
		for plant in range(rnd.randint(3, 7)):
			px, py = x + rnd.uniform(-70, 70), y + rnd.uniform(-70, 70)
			model = rnd.choice(("grass_tall", "grass_tall", "grass_tall", "fern", "bush"))
			scale = rnd.uniform(0.25, 0.45) if model == "bush" else rnd.uniform(0.5, 0.9)
			point("env_foliage", px, py, ground(px, py) - 3, model=f"models/foliage/{model}.mdl",
				scale=f"{scale:.2f}", angles=f"0 {rnd.uniform(0, 360):.0f} 0")


def cascade():
	"""A scripted flight while the experiment below ground goes wrong: the wave breaks out of the crater.

	Started by the name "cascade". The camera flies towards it and is caught by the wave.
	"""
	x, y = 800, 800
	point("env_energywave", x, y, ground(x, y) + 40, targetname="cascade_wave", radius=4200, speed=620, column=2200,
		core=420, dust=1,
		shake=5, blind=0, pressure=0)
	point("info_target", x, y, ground(x, y) + 420, targetname="cascade_view")
	# hidden HUD, player frozen and safe, flies to the first corner too, looks at the target from the start
	point("trigger_camera", -2500, -2250, 620, targetname="cascade_cam", target="cascade_view", moveto="cascade_path1",
		wait=12, spawnflags=4 | 8 | 256 | 16384 | 32768, turnspeed=60, acceleration=200, deceleration=200)
	for number, (cx, cy, cz, speed) in enumerate(((-1900, -1750, 700, 220), (-1150, -1300, 800, 260), (-500, -1000, 880, 200), (0, -850, 900, 120)), 1):
		point("path_corner", cx, cy, cz, targetname=f"cascade_path{number}", target=f"cascade_path{number + 1}" if number < 4 else "", speed=speed)
	point("multi_manager", -2500, -2250, 560, targetname="cascade", cascade_cam=0.01, cascade_wave=2.5)


# one round of the menu background in seconds
ROUND = 100


def flight():
	"""The camera of the menu: a wide circle around the crater, then down into the station and back to the start."""
	views = {"crater": (800, 800, ground(800, 800) + 320), "portal": (2100, PY, 60), "stairs": (2016, -1850, -215),
		"corridor": (1200, -2208, -190), "generator": (1584, -2680, -180), "store": (3040, -2208, -185)}
	for name, pos in views.items():
		point("info_target", *pos, targetname=f"view_{name}")
		point("trigger_changetarget", pos[0], pos[1], pos[2] + 24, targetname=f"look_{name}", target="menu_cam",
			m_iszNewTarget=f"view_{name}")

	# position, speed on the way there, what happens on arrival
	path = [(-1900, -1750, 700, 200, None), (-900, -1500, 640, 170, None), (100, -1250, 620, 170, None), (1300, -900, 760, 170, None),
		(2000, 100, 860, 170, None), (1700, 1700, 900, 170, None), (400, 2100, 880, 170, None), (-900, 1500, 840, 170, None),
		(-1700, 300, 780, 170, None), (-1500, -900, 620, 170, "look_portal"),
		# down to the bunker and in
		(150, -1350, 360, 170, None), (1100, -1070, 130, 120, None), (1500, PY, 80, 90, None), (1900, PY, 80, 80, "look_stairs"),
		(2016, -1070, 76, 70, None), (2016, -1620, -178, 80, "look_corridor"), (2016, -2150, -180, 75, None),
		(1900, -2208, -180, 60, None), (1680, -2208, -180, 55, None), (1584, -2270, -178, 45, "look_generator"),
		(1584, -2430, -164, 34, None), (1584, -2260, -178, 40, "look_store"), (1720, -2208, -180, 55, None),
		(2420, -2208, -180, 80, None), (2780, -2208, -172, 55, "menu_leave")]
	point("trigger_camera", *path[0][:3], targetname="menu_cam", target="view_crater", moveto="menu_path0", wait=-1,
		spawnflags=4 | 8 | 256 | 512 | 16384 | 32768, turnspeed=90, acceleration=80, deceleration=80, movement_continuation=1)
	for number, (cx, cy, cz, speed, message) in enumerate(path):
		keys = dict(targetname=f"menu_path{number}", speed=speed)
		if number + 1 < len(path):
			keys["target"] = f"menu_path{number + 1}"
		if message:
			keys["message"] = message
		point("path_corner", cx, cy, cz, **keys)

	# at the end of the store hall: black, the camera starts again where it began
	point("env_fade", 0, 0, 1080, targetname="menu_black", duration=1.5, holdtime=1.5, renderamt=255, rendercolor="0 0 0", spawnflags=0)
	point("env_fade", 0, 0, 1100, targetname="menu_bright", duration=2, holdtime=0.3, renderamt=255, rendercolor="0 0 0", spawnflags=1)
	point("multi_manager", 0, 0, 1120, targetname="menu_leave", **{"menu_black": 0, "menu_cam#off": 2, "look_crater": 2.1,
		"menu_cam#on": 2.2, "menu_bright": 2.6})


def menu():
	"""The live background of the main menu: an endless flight over the site while the weather changes and the
	experiment goes wrong once a round. Used instead of cascade()."""
	x, y = 800, 800
	point("env_energywave", x, y, ground(x, y) + 40, targetname="cascade_wave", radius=4200, speed=620, column=2200,
		core=420, dust=1, shake=0, blind=0, pressure=0)
	point("info_target", x, y, ground(x, y) + 320, targetname="menu_view")

	flight()

	point("env_rain", 0, 0, 900, m_iMode=0, m_flDistance=900)
	point("env_rainmodify", 0, 0, 920, targetname="menu_rain", m_iDripsPerSecond=900, m_flWindX=120, m_flRandX=60,
		m_flRandY=40, m_flTime=6)
	point("env_rainmodify", 0, 0, 940, targetname="menu_dry", m_iDripsPerSecond=0, m_flTime=8)
	point("env_clouds", 0, 0, 960, targetname="menu_fair", coverage=0.35, darkness=0.2, windspeed=1.5, spawnflags=1,
		fadetime=8)
	point("env_clouds", 0, 0, 980, targetname="menu_storm", coverage=0.9, darkness=0.75, windspeed=3, lightning=1,
		fadetime=8)
	point("env_thunderbolt", 1900, 1500, 300, targetname="menu_bolt", energy=1)

	# the camera once, then round after round
	point("trigger_auto", 0, 0, 1000, target="menu_start", delay=1, spawnflags=1, triggerstate=2)
	point("multi_manager", 0, 0, 1020, targetname="menu_start", menu_cam=0, menu_round=1)
	point("trigger_relay", 0, 0, 1040, targetname="menu_next", target="menu_round", delay=2, triggerstate=2)
	point("multi_manager", 0, 0, 1060, targetname="menu_round", **{
		"walk": 2, "menu_storm#on": 18, "menu_rain": 24, "menu_bolt": 34, "menu_bolt#1": 39, "menu_storm#off": 52,
		"menu_fair#on": 53, "menu_dry": 56, "walk_back": 60, "cascade_wave": 74, "menu_next": ROUND})


def main():
	global MENU
	MENU = len(sys.argv) > 3 and sys.argv[3] == "menu"
	for line in open(sys.argv[1]):
		x, y, z = (float(v) for v in line.split())
		heights[round((x - MIN) / CELL), round((y - MIN) / CELL)] = z
	original_textures(True)
	bunker.build(sys.modules[__name__])
	original_textures(False)
	surface()
	pit.build(sys.modules[__name__])
	people()
	if MENU:
		menu()
	else:
		cascade()
	crater_rim()
	desert()
	point("env_airdust", 0, 0, 600, density=0.6, windspeed=0, angles="0 35 0",
		motesize=1.2, rendercolor="215 125 75")
	# tumbleweeds cross the road at the start and roll over the plain
	for x, y, yaw, count in ((-1150, -1900, 112, 5), (250, -720, 165, 4)):
		point("env_tumbleweed", x, y, ground(x, y) + 120, angles=f"0 {yaw} 0", count=count, radius=300, range=1900, windspeed=150, gust=0.6)
	point("light_environment", 0, 0, 900, angles="0 238 0", pitch=-9, _light="255 122 62 260", _diffuse_light="134 112 146 480")
	keys = dict(wad="coldstart.wad;zhlt.wad;develops.wad", skyname="cs_dusk", message="Cold Start", maxrange=16384, fog="86 44 50 5", fog_start=1100, fog_height=260, sky_ground=100, sky_sun=0, mapversion=220, _format="pxwm")
	with open(sys.argv[2], "w", newline="\n") as f:
		f.write(entity("worldspawn", world, **keys) + "".join(details) + "".join(entities))


if __name__ == "__main__":
	main()
