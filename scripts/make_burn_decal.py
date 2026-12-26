#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Draws the burnt spot of a bursting voltigore: game_dir/gfx/decals/burnhole.png."""

import math
import random
import struct
import zlib
from pathlib import Path

SIZE = 256


def noise(seed, cells):
	rng = random.Random(seed)
	grid = [[rng.random() for _ in range(cells + 1)] for _ in range(cells + 1)]

	def sample(u, v):
		x, y = u * cells, v * cells
		i, j = min(int(x), cells - 1), min(int(y), cells - 1)
		fx, fy = x - i, y - j
		top = grid[j][i] * (1 - fx) + grid[j][i + 1] * fx
		bottom = grid[j + 1][i] * (1 - fx) + grid[j + 1][i + 1] * fx
		return top * (1 - fy) + bottom * fy

	return sample


def step(edge0, edge1, x):
	t = max(0.0, min(1.0, (x - edge0) / (edge1 - edge0)))
	return t * t * (3 - 2 * t)


def main():
	coarse, fine, grain = noise(7, 9), noise(11, 28), noise(13, 90)
	rays = noise(17, 48)
	rows = []
	for y in range(SIZE):
		row = bytearray([0])
		for x in range(SIZE):
			u, v = (x + 0.5) / SIZE, (y + 0.5) / SIZE
			dx, dy = u * 2 - 1, v * 2 - 1
			radius = math.hypot(dx, dy)
			turn = math.atan2(dy, dx) / (2 * math.pi) + 0.5
			ragged = radius + (coarse(u, v) - 0.5) * 0.35 + (fine(u, v) - 0.5) * 0.15
			# soot which shoots out from the hole
			streak = step(0.52, 0.8, rays(turn, 0.3)) * (1 - step(0.45, 0.97, radius))
			hole = 1 - step(0.28, 0.5, ragged)
			soot = 1 - step(0.35, 0.85, ragged)
			alpha = max(hole, soot * 0.82, streak * 0.75) * (1 - step(0.9, 1.0, radius))
			shade = 8 + 34 * grain(u, v) * (1 - hole) + 10 * fine(u, v)
			# the rim has a violet tinge
			rim = max(0.0, 1 - abs(ragged - 0.45) / 0.12) * step(0.45, 0.75, fine(u, v))
			colour = (shade + 70 * rim, shade * 0.85, shade * 0.9 + 100 * rim)
			row += bytes(int(max(0, min(255, c))) for c in colour) + bytes([int(alpha * 250)])
		rows.append(bytes(row))

	def chunk(kind, data):
		return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))

	out = Path(__file__).resolve().parent.parent / 'game_dir/gfx/decals/burnhole.png'
	out.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', SIZE, SIZE, 8, 6, 0, 0, 0))
		+ chunk(b'IDAT', zlib.compress(b''.join(rows), 9)) + chunk(b'IEND', b''))


if __name__ == '__main__':
	main()
