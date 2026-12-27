#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""The tram station of the facility, a map of its own which serves as a picture behind the camera.

tram.py out.map

A wrecked car hangs over the track pit, the tunnel behind it glows red. The player only watches.
"""
import math
import random
import sys

import bunker
import make_scene as s

PIT_Y0, PIT_Y1 = -150, 170		# the track pit runs along x
DEEP, TOP = -192, 420
WEST, EAST = -760, 900
rnd = random.Random(31)


def pillar(x, y, w=44, z0=0, z1=TOP):
	c = w * 0.55
	s.detail(s.hull([(x + a, y + b, z) for a, b in ((-w, -c), (-c, -w), (c, -w), (w, -c), (w, c), (c, w), (-c, w), (-w, c)) for z in (z0, z1)], "CS_CONCWALL"))
	s.detail(s.box(x - w - 12, y - w - 12, z0, x + w + 12, y + w + 12, z0 + 20, "CS_CONC"), s.box(x - w - 16, y - w - 16, z1 - 40, x + w + 16, y + w + 16, z1, "CS_CONC"))


def shell():
	s.room(WEST, -720, DEEP, EAST, 720, TOP, [("e", -190, 210, DEEP, 270)], "CS_CONCWALL", "CS_FLOOR", "CS_CONC")
	s.room(EAST + 16, -190, DEEP, 1680, 210, 270, [("w", -190, 210, DEEP, 270)])
	# platforms on both sides of the pit, the west end is closed
	for y0, y1 in ((-720, PIT_Y0), (PIT_Y1, 720)):
		s.world.append(s.box(WEST, y0, DEEP, EAST, y1, 0, "CS_CONC", faces=[((0, 0, 1), "CS_FLOOR")]))
	s.world.append(s.box(WEST, PIT_Y0, DEEP, -560, PIT_Y1, 0, "CS_CONC", faces=[((0, 0, 1), "CS_FLOOR")]))
	bunker.stripes(s, (-560, PIT_Y0 - 40, 0.2), (EAST, PIT_Y0 - 40, 0.2), 40, 1)
	bunker.stripes(s, (-560, PIT_Y1, 0.2), (EAST, PIT_Y1, 0.2), 40, 1)
	bunker.stripes(s, (-560, PIT_Y0, 0.2), (-560, PIT_Y1, 0.2), 32, 1)


def tunnel():
	for x in (916, 1100, 1300, 1500):
		for y, q in ((-190, 1), (210, -1)):
			s.detail(s.box(x, min(y, y + q * 40), DEEP, x + 48, max(y, y + q * 40), 270, "CS_CONCWALL"),
				s.hull([(a, b, c) for a in (x, x + 48) for b, c in ((y + q * 40, 270), (y + q * 110, 270), (y + q * 40, 190))], "CS_CONC"))
		s.detail(s.box(x, -150, 238, x + 48, 170, 270, "CS_CONC"))
	s.detail(s.box(1664, -110, DEEP, 1680, 130, 180, "CS_DOOR", fit=True))
	for y in (-146, 166):
		s.detail(s.box(1096, y - 8, 70, 1116, y + 8, 100, "CS_LAMPRED", fit=True))
		s.light(1080, y + (26 if y < 0 else -26), 84, "255 30 20", 70)
		s.glow(1090, y, 85, "255 50 30", 0.5, 140)
	s.light(1500, 10, 60, "255 40 24", 90)
	# doorway from the hall into the tunnel, with slanted corners
	for y, q in ((-190, 1), (210, -1)):
		s.detail(s.hull([(x, a, b) for x in (EAST - 40, EAST) for a, b in ((y - q * 70, 290), (y + q * 110, 290), (y - q * 70, 150), (y + q * 6, 190))], "CS_CONC"))
		s.detail(s.box(EAST - 40, min(y, y - q * 70), 0, EAST, max(y, y - q * 70), 290, "CS_CONC"))
	s.detail(s.box(EAST - 40, -270, 270, EAST, 290, TOP, "CS_CONCWALL"))


def track():
	"""Rails in the pit, the middle part has broken and tilted."""
	brushes = []
	for x in range(-540, 1660, 64):
		if -60 < x < 560:
			continue
		brushes.append(s.box(x, -90, DEEP, x + 26, 110, DEEP + 14, "CS_PLANKS"))
	for y in (-54, 74):
		brushes += [s.rod((-560, y, DEEP + 22), (-60, y, DEEP + 22), 9, "CS_METAL", 0.5, 14), s.rod((580, y, DEEP + 22), (1660, y, DEEP + 22), 9, "CS_METAL", 0.5, 14)]
	s.detail(*brushes, zhlt_noclip=1)

	def slab(a, b, width, roll):
		"""Part of the deck with its two rails, from a to b, rolled sideways."""
		d = s.unit(s.sub(b, a))
		side = s.unit(s.cross((0, 0, 1), d))
		up = s.cross(d, side)
		r = math.radians(roll)
		side2 = tuple(p * math.cos(r) + q * math.sin(r) for p, q in zip(side, up))
		up2 = s.cross(d, side2)
		at = lambda p, q, h: s.add(s.add(p, side2, q), up2, h)
		s.detail(s.hull([at(p, q, h) for p in (a, b) for q in (-width, width) for h in (-18, 0)], "CS_METAL", 0.5))
		for q in (-width * 0.55, width * 0.55):
			s.detail(s.rod(at(a, q, 6), at(b, q, 6), 8, "CS_METAL", 0.5, 12), zhlt_noclip=1)
		for q in (-width + 9, width - 9):
			s.detail(s.rod(at(a, q, 1), at(b, q, 1), 16, "CS_YELLOW", 0.5, 3), zhlt_noclip=1)
			long = math.dist(a, b)
			for i in range(int(long // 34)):
				s.detail(s.rod(at(s.add(a, d, i * 34 + 6), q - 8, 3), at(s.add(a, d, i * 34 + 22), q + 8, 3), 8, "CS_CABLE", 0.5, 2), zhlt_noclip=1)

	slab((-260, 40, -4), (120, -40, DEEP + 40), 62, 16)
	slab((0, 70, 2), (330, 60, -34), 52, -8)
	slab((300, 40, -30), (620, 20, DEEP + 30), 58, 12)
	# broken concrete in the pit
	for x, y, size in ((-80, -60, 60), (140, 80, 74), (250, -80, 46), (330, 20, 90), (460, 70, 54), (520, -70, 70), (-200, 90, 40), (700, 40, 36)):
		pts = [(x + rnd.uniform(-1, 1) * size, y + rnd.uniform(-0.7, 0.7) * size, DEEP + rnd.uniform(-4, size * 0.9)) for _ in range(9)]
		s.detail(s.hull([(px, min(max(py, PIT_Y0 + 2), PIT_Y1 - 2), max(pz, DEEP)) for px, py, pz in pts], "CS_CONCWALL", 1))


def car():
	"""The wrecked car, tilted over the edge of the pit."""
	origin = (20, 190, 26)
	yaw, roll, pitch = math.radians(-7), math.radians(-5), math.radians(2)

	def place(x, y, z):
		y, z = y * math.cos(roll) - z * math.sin(roll), y * math.sin(roll) + z * math.cos(roll)
		x, z = x * math.cos(pitch) - z * math.sin(pitch), x * math.sin(pitch) + z * math.cos(pitch)
		x, y = x * math.cos(yaw) - y * math.sin(yaw), x * math.sin(yaw) + y * math.cos(yaw)
		return (origin[0] + x, origin[1] + y, origin[2] + z)

	def part(x0, y0, z0, x1, y1, z1, texture, scale=0.5, fit=False):
		s.detail(s.hull([place(x, y, z) for x in (x0, x1) for y in (y0, y1) for z in (z0, z1)], texture, scale, fit=fit))

	# floor and the skirt below it
	part(-200, -76, 0, 220, 76, 14, "CS_DISH")
	part(-188, -66, -22, 208, 66, 0, "CS_RUST")
	for y in (-70, 62):
		for x in (-150, 140):
			part(x, y, -40, x + 52, y + 8, -20, "CS_METAL")
	# lower walls, open ends with a low board
	for y0, y1 in ((-76, -68), (68, 76)):
		part(-200, y0, 14, 220, y1, 58, "CS_DISH")
		part(-200, y0 - (1 if y0 < 0 else -1), 26, 220, y1 - (1 if y0 < 0 else -1), 32, "CS_METAL")
		for x in (-200, -112, -24, 64, 152, 212):
			part(x, y0, 58, x + 8, y1, 146, "CS_DISH")
		part(-200, y0, 146, 220, y1, 160, "CS_DISH")
	for x0, x1 in ((-200, -192), (212, 220)):
		part(x0, -68, 14, x1, -26, 52, "CS_DISH")
		part(x0, 26, 14, x1, 68, 52, "CS_DISH")
		part(x0, -68, 146, x1, 68, 160, "CS_DISH")
		for y in (-60, 36):
			part(x0 - (2 if x0 < 0 else -2), y, 30, x1 - (2 if x0 < 0 else -2), y + 24, 44, "CS_LAMPRED", fit=True)
	# slanted roof
	s.detail(s.hull([place(x, y, z) for x in (-206, 226) for y, z in ((-78, 160), (-60, 176), (60, 176), (78, 160))], "CS_DISH", 0.5))
	for x in (-150, -50, 50, 150):
		part(x, -34, 154, x + 56, -18, 160, "CS_LAMPWHITE", fit=True)
		part(x, 30, 154, x + 56, 46, 160, "CS_LAMPWARM", fit=True)
		s.light(*place(x + 28, 0, 130), "255 240 200", 14)
	# seats
	for y0, y1, back in ((-68, -40, -68), (40, 68, 58)):
		part(-180, y0, 14, 195, y1, 40, "CS_BLUE")
		part(-180, back, 40, 195, back + 10, 74, "CS_BLUE")


def furniture():
	for x, y, w in ((-430, -560, 40), (260, 340, 46), (640, 300, 50), (640, -290, 46), (-200, 470, 44), (200, -430, 44), (-560, 330, 40), (860, -300, 30)):
		pillar(x, y, w)
	# galleries with rails
	for y0, y1, edge in ((-720, -470, -470), (480, 720, 480)):
		s.detail(s.box(WEST, y0, 200, EAST - 40, y1, 232, "CS_CONC", faces=[((0, 0, 1), "CS_FLOOR")]))
		s.detail(s.box(WEST, edge - 8, 176, EAST - 40, edge + 8, 200, "CS_CONCWALL"))
		rails = [s.rod((x, edge, 232), (x, edge, 290), 6, "CS_RUST") for x in range(WEST + 20, EAST - 40, 72)]
		rails += [s.rod((WEST, edge, z), (EAST - 40, edge, z), 5, "CS_RUST") for z in (262, 292)]
		s.detail(*rails)
		for x in (-420, 60, 500):
			s.detail(s.box(x, (y0 + y1) / 2 - 24, 184, x + 90, (y0 + y1) / 2 + 24, 200, "CS_LAMPWARM", fit=True))
			s.light(x + 45, (y0 + y1) / 2, 150, "255 170 90", 55)
	# doors and frames below the galleries
	for x in range(-600, 800, 260):
		for y in (-712, 712):
			s.detail(s.box(x, y - 8, 0, x + 150, y + 8, 140, "CS_DOOR", fit=True))
	# girders under the ceiling
	for x in (-380, 80, 520):
		s.detail(s.box(x, -720, TOP - 44, x + 44, 720, TOP, "CS_CONC"))
	# lamps on brackets
	for x, y in ((-300, 300), (380, -320), (-120, -360)):
		s.detail(s.rod((x, y, TOP - 40), (x, y, 300), 8, "CS_METAL"), s.box(x - 34, y - 24, 272, x + 34, y + 24, 300, "CS_METAL", 0.5, [((0, 0, -1), "CS_LAMPWHITE")], True))
		s.light(x, y, 250, "232 236 214", 75)
		s.glow(x, y, 270, "230 235 210", 0.5, 90)
	# cargo on the right side
	for x, y, size, tex in ((120, -350, 92, "CS_GREEN"), (220, -372, 76, "CS_GREEN"), (130, -346, 60, "CS_CRATE"), (480, -340, 80, "CS_CRATE"), (556, -352, 56, "CS_CRATE"),
			(-300, -420, 84, "CS_GREEN"), (420, 520, 90, "CS_GREEN"), (330, 530, 64, "CS_CRATE"), (-430, 560, 96, "CS_CRATE"), (-330, 576, 70, "CS_GREEN")):
		z = 92 if (x, size) == (130, 60) else 0
		s.detail(s.box(x - size / 2, y - size / 2, z, x + size / 2, y + size / 2, z + size, tex, fit=True, turn=(x % 7) - 3))
	for x, y, z in ((-500, 660, 90), (300, 690, 70), (-640, -600, 80)):
		s.light(x, y, z, "255 150 70", 120)
	# cables over the edge of the gallery
	for x in (-240, 340):
		s.detail(s.cable([(x, -470, 232), (x + 18, -430, 150), (x + 10, -420, 90), (x - 14, -410, 60)], 4), zhlt_noclip=1)


def fill():
	"""Soft light so that the shapes of the hall can be read."""
	for x, y, z, color, amount in ((-420, -260, 260, "200 190 176", 55), (60, -240, 300, "214 200 180", 60), (40, 420, 170, "255 200 140", 70),
			(480, 40, 330, "170 176 190", 60), (-60, 60, 150, "210 200 180", 40), (780, 60, 140, "255 110 80", 40)):
		s.light(x, y, z, color, amount)


def alive():
	"""Dynamic light: the red alarm in the tunnel, a failing lamp, beacons."""
	bunker.dynamic(s, 1150, 10, 150, "255 36 20", 620, 1.4, 2)
	bunker.dynamic(s, 380, -320, 250, "225 235 210", 420, 0.9, 10)
	bunker.dynamic(s, -40, 30, 150, "120 190 255", 260, 1.0, 6, False)		# sparks under the car
	bunker.beacon(s, 700, 250, 268, "beacon_north", "255 150 30", 700)
	bunker.beacon(s, -300, -300, 300, "beacon_south", "255 150 30", 700, 100)


def life():
	s.point("monster_barnacle", 420, -10, TOP - 2)
	s.point("monster_generic", 430, -230, 4, model="models/construction.mdl", angles="0 20 0", sequencename="idle")
	s.spot(456, -218, 52, "255 245 220", 420, yaw=22, pitch=-4, inner=10, outer=22)
	s.glow(452, -221, 50, "255 244 220", 0.2, 200)


def camera():
	s.point("info_player_start", -700, -660, 40, angles="0 45 0")
	s.point("info_target", 150, 40, 70, targetname="view")
	path = ((-540, -190, 62), (-500, -240, 104), (-390, -260, 82), (-450, -170, 46))
	s.point("trigger_camera", *path[0], targetname="cam", target="view", moveto="cam0", wait=-1,
		spawnflags=4 | 8 | 256 | 512 | 16384 | 32768, turnspeed=20, acceleration=10, deceleration=10)
	for n, (x, y, z) in enumerate(path):
		s.point("path_corner", x, y, z, targetname=f"cam{n}", target=f"cam{(n + 1) % len(path)}", speed=12)
	s.point("trigger_auto", -700, -660, 80, target="cam", delay=0.5, spawnflags=1, triggerstate=2)
	s.point("env_airdust", 0, 0, 200, density=0.35, windspeed=0, angles="0 0 0", motesize=1.0, rendercolor="170 150 130")


def main():
	# brushes of the shell are sized for this map, no terrain is involved
	s.BRIGHT = 30
	shell()
	tunnel()
	track()
	car()
	furniture()
	fill()
	alive()
	life()
	camera()
	keys = dict(wad="coldstart.wad;zhlt.wad;develops.wad", message="Sector C Tram", maxrange=8192, fog="30 18 16 4", mapversion=220, _format="pxwm")
	with open(sys.argv[1], "w", newline="\n") as f:
		f.write(s.entity("worldspawn", s.world, **keys) + "".join(s.details) + "".join(s.entities))


if __name__ == "__main__":
	main()
