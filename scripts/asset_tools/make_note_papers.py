#!/usr/bin/env python3
"""The papers of the note pages (game_note, func_note), own pictures.

Writes game_dir/gfx/notes/<name>.png: clean, lined, old, bloody, burnt, creased, crumpled.
"""
import math
import random
from pathlib import Path

from PIL import Image, ImageChops, ImageDraw, ImageFilter

WIDTH, HEIGHT = 512, 640
OUTPUT = Path(__file__).resolve().parents[2] / 'game_dir' / 'gfx' / 'notes'


def noise(rng, cell, low, high):
	"""Smooth grey noise, one random value per cell."""
	size = (WIDTH // cell + 2, HEIGHT // cell + 2)
	small = Image.new('L', size)
	small.putdata([rng.randint(low, high) for _ in range(size[0] * size[1])])
	return small.resize((size[0] * cell, size[1] * cell), Image.BICUBIC).crop((0, 0, WIDTH, HEIGHT))


def sheet(rng, colour, grain, stains=0, ragged=2.0):
	"""The paper with its grain, brown stains and an uneven rim."""
	paper = Image.new('RGB', (WIDTH, HEIGHT), colour)
	for cell, strength in ((64, grain), (12, grain), (2, grain // 2 + 2)):
		shade = noise(rng, cell, 255 - strength, 255)
		paper = ImageChops.multiply(paper, Image.merge('RGB', (shade, shade, shade)))
	for _ in range(stains):
		x, y, r = rng.randrange(WIDTH), rng.randrange(HEIGHT), rng.randint(20, 90)
		mask = Image.new('L', (WIDTH, HEIGHT), 0)
		draw = ImageDraw.Draw(mask)
		draw.ellipse((x - r, y - r, x + r, y + r), fill=rng.randint(25, 70))
		draw.ellipse((x - r, y - r, x + r, y + r), outline=rng.randint(70, 110), width=3)
		mask = mask.filter(ImageFilter.GaussianBlur(4))
		paper.paste((140, 105, 60), (0, 0), mask)

	alpha = Image.new('L', (WIDTH, HEIGHT), 0)
	draw = ImageDraw.Draw(alpha)
	outline = []
	for side in range(4):
		for i in range(40):
			t = i / 40.0
			x, y = ((t * WIDTH, 0), (WIDTH, t * HEIGHT), ((1 - t) * WIDTH, HEIGHT), (0, (1 - t) * HEIGHT))[side]
			inset = rng.uniform(1.0, ragged * 2.0 + 1.0)
			outline.append((min(max(x, inset), WIDTH - inset), min(max(y, inset), HEIGHT - inset)))
	draw.polygon(outline, fill=255)
	return paper, alpha.filter(ImageFilter.GaussianBlur(0.7))


def blood(rng, paper):
	"""Splashes, drops which ran down and a smear of fingers."""
	mask = Image.new('L', (WIDTH, HEIGHT), 0)
	draw = ImageDraw.Draw(mask)
	for cx, cy, size in ((440, 80, 62), (60, 560, 80), (470, 420, 26)):
		for _ in range(150):
			angle, far = rng.uniform(0, math.tau), abs(rng.gauss(0, size * 0.8))
			r = max(1.0, rng.uniform(0.05, 0.32) * size * math.exp(-far / size))
			x, y = cx + math.cos(angle) * far, cy + math.sin(angle) * far
			draw.ellipse((x - r, y - r, x + r, y + r), fill=rng.randint(190, 240))
		for _ in range(3):
			x, y = cx + rng.uniform(-size, size) * 0.5, cy + rng.uniform(0, size * 0.4)
			end = y + rng.uniform(size, size * 2.2)
			draw.line((x, y, x + rng.uniform(-4, 4), end), fill=215, width=rng.randint(3, 6))
			draw.ellipse((x - 5, end - 5, x + 5, end + 6), fill=225)
	for i in range(4):
		x, y = 300 + i * 26, 575 - i * 7
		for step in range(60):
			fade = int(180 * (1 - step / 60.0))
			draw.ellipse((x + step * 2.2 - 9, y - step * 0.8 - 8, x + step * 2.2 + 9, y - step * 0.8 + 8), fill=fade)
	mask = mask.filter(ImageFilter.GaussianBlur(1.2))
	mask = ImageChops.multiply(mask, noise(rng, 6, 190, 255))
	paper.paste((105, 8, 6), (0, 0), mask)
	return paper


def shade(paper, light):
	"""light: 128 leaves the paper as it is, darker and brighter shade it."""
	grey = Image.merge('RGB', (light, light, light))
	darker = ImageChops.subtract(Image.new('RGB', paper.size, (128, 128, 128)), grey)
	brighter = ImageChops.subtract(grey, Image.new('RGB', paper.size, (128, 128, 128)))
	return ImageChops.add(ImageChops.subtract(paper, darker), brighter)


def facets(rng, cell, depth):
	"""Flat triangles with corners of random height, lit from the upper left; 128 is a flat sheet."""
	columns, rows = WIDTH // cell + 3, HEIGHT // cell + 3
	corner = [[((column - 1 + rng.uniform(-0.45, 0.45)) * cell, (row - 1 + rng.uniform(-0.45, 0.45)) * cell,
		rng.uniform(-depth, depth)) for column in range(columns)] for row in range(rows)]
	light = Image.new('L', (WIDTH, HEIGHT), 128)
	draw = ImageDraw.Draw(light)
	for row in range(rows - 1):
		for column in range(columns - 1):
			a, b = corner[row][column], corner[row][column + 1]
			c, d = corner[row + 1][column + 1], corner[row + 1][column]
			for points in (((a, b, c), (a, c, d)) if rng.random() < 0.5 else ((a, b, d), (b, c, d))):
				p, q, r = points
				ux, uy, uz = q[0] - p[0], q[1] - p[1], q[2] - p[2]
				vx, vy, vz = r[0] - p[0], r[1] - p[1], r[2] - p[2]
				nx, ny, nz = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
				if nz < 0:
					nx, ny, nz = -nx, -ny, -nz
				length = math.sqrt(nx * nx + ny * ny + nz * nz) or 1.0
				slope = (nx * 0.55 + ny * 0.75) / length
				draw.polygon([(v[0], v[1]) for v in points], fill=int(min(max(128 + slope * 62, 80), 156)))
	return light


def crumple(rng, paper):
	"""Was balled up and flattened again: large folds and fine ones over them."""
	large = facets(rng, 118, 34)
	fine = facets(rng, 46, 9)
	light = Image.blend(large, fine, 0.4).filter(ImageFilter.GaussianBlur(0.7))
	return shade(paper, light)


def crease(rng, paper):
	"""Folded twice and carried in a pocket: a ridge with light on one side and shadow on the other."""
	light = Image.new('L', (WIDTH, HEIGHT), 128)

	def fold(start, end, strength, width):
		ridge = Image.new('L', (WIDTH, HEIGHT), 0)
		ImageDraw.Draw(ridge).line((start, end), fill=255, width=width)
		ridge = ridge.filter(ImageFilter.GaussianBlur(width * 0.55))
		dx, dy = end[0] - start[0], end[1] - start[1]
		length = math.hypot(dx, dy) or 1.0
		nx, ny = -dy / length * width * 0.6, dx / length * width * 0.6
		for sign, side in ((1, strength), (-1, -strength)):
			moved = ImageChops.offset(ridge, int(nx * sign), int(ny * sign))
			amount = moved.point(lambda v: int(v * abs(side) / 255))
			nonlocal light
			light = ImageChops.add(light, amount) if side > 0 else ImageChops.subtract(light, amount)

	fold((0, HEIGHT // 2 + 14), (WIDTH, HEIGHT // 2 - 9), 46, 10)
	fold((WIDTH // 2 - 8, 0), (WIDTH // 2 + 12, HEIGHT), 38, 9)
	for _ in range(26):
		x, y, angle = rng.uniform(30, WIDTH - 30), rng.uniform(30, HEIGHT - 30), rng.uniform(0, math.pi)
		length = rng.uniform(30, 110)
		fold((x, y), (x + math.cos(angle) * length, y + math.sin(angle) * length), rng.randint(14, 30), rng.randint(3, 6))
	return shade(paper, light)


def burn(rng, paper, alpha):
	"""A corner is gone, its rim black and brown."""
	cx, cy = WIDTH, HEIGHT
	hole = Image.new('L', (WIDTH, HEIGHT), 0)
	draw = ImageDraw.Draw(hole)
	points = [(cx, cy)]
	for i in range(31):
		angle = math.pi + i / 30.0 * math.pi / 2
		radius = 130 + rng.uniform(-22, 22)
		points.append((cx + math.cos(angle) * radius, cy + math.sin(angle) * radius))
	draw.polygon(points, fill=255)
	char = hole.filter(ImageFilter.MaxFilter(31)).filter(ImageFilter.GaussianBlur(9))
	paper.paste((70, 40, 15), (0, 0), char)
	paper.paste((18, 10, 6), (0, 0), hole.filter(ImageFilter.MaxFilter(13)).filter(ImageFilter.GaussianBlur(3)))
	return paper, ImageChops.subtract(alpha, hole)


def main():
	OUTPUT.mkdir(parents=True, exist_ok=True)
	for name in ('clean', 'lined', 'old', 'bloody', 'burnt', 'creased', 'crumpled'):
		rng = random.Random('note-' + name)
		if name == 'clean':
			paper, alpha = sheet(rng, (236, 233, 224), 10)
		elif name == 'lined':
			paper, alpha = sheet(rng, (238, 236, 228), 10)
			draw = ImageDraw.Draw(paper)
			for y in range(96, HEIGHT - 30, 28):
				draw.line((18, y, WIDTH - 18, y), fill=(160, 184, 205), width=1)
			draw.line((52, 20, 52, HEIGHT - 20), fill=(200, 120, 115), width=2)
		elif name == 'old':
			paper, alpha = sheet(rng, (214, 190, 142), 34, stains=9, ragged=6.0)
		elif name == 'bloody':
			paper, alpha = sheet(rng, (222, 212, 188), 20, stains=3, ragged=4.0)
			paper = blood(rng, paper)
		elif name == 'creased':
			paper, alpha = sheet(rng, (230, 224, 208), 14, stains=1, ragged=3.0)
			paper = crease(rng, paper)
		elif name == 'crumpled':
			paper, alpha = sheet(rng, (232, 228, 216), 12, ragged=11.0)
			paper = crumple(rng, paper)
		else:
			paper, alpha = sheet(rng, (218, 198, 156), 28, stains=4, ragged=5.0)
			paper, alpha = burn(rng, paper, alpha)
		paper.putalpha(alpha)
		path = OUTPUT / (name + '.png')
		paper.save(path, optimize=True)
		print(path)


if __name__ == '__main__':
	main()
