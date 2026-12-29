#!/usr/bin/env python3
"""The veins at the edges of the view of a hurt player (ai_wounds).

Writes game_dir/gfx/wounds/veins.tga: grey, white is a vein. The veins start at
the rim, wind towards the middle and fork on the way, like in a bloodshot eye.
"""
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

SIZE = 1024
SCALE = 3	# drawn larger, for smooth lines
OUTPUT = Path(__file__).resolve().parents[2] / 'game_dir' / 'gfx' / 'wounds' / 'veins.tga'


def vein(draw, rng, x, y, heading, width, length, depth):
	"""One vein with its branches, in pixels of the drawing."""
	step = 9.0 * SCALE
	turn = 0.0
	travelled = 0.0
	while travelled < length and width > 0.45 * SCALE:
		# a bend which changes slowly, and a pull towards the middle
		turn = turn * 0.72 + rng.uniform(-0.34, 0.34)
		middle = math.atan2(SIZE * SCALE / 2 - y, SIZE * SCALE / 2 - x)
		pull = math.atan2(math.sin(middle - heading), math.cos(middle - heading))
		heading += turn + pull * 0.07
		nx, ny = x + math.cos(heading) * step, y + math.sin(heading) * step
		shade = int(150 + 105 * min(width / (6.0 * SCALE), 1.0))
		draw.line((x, y, nx, ny), fill=shade, width=max(int(width), 1))
		r = width / 2.0
		draw.ellipse((nx - r, ny - r, nx + r, ny + r), fill=shade)
		x, y = nx, ny
		travelled += step
		width *= 0.958
		if depth < 3 and width > 0.9 * SCALE and rng.random() < 0.17:
			side = rng.choice((-1, 1)) * rng.uniform(0.5, 1.15)
			vein(draw, rng, x, y, heading + side, width * rng.uniform(0.45, 0.68),
				(length - travelled) * rng.uniform(0.45, 0.8), depth + 1)


def main():
	rng = random.Random(27)
	big = SIZE * SCALE
	image = Image.new('L', (big, big), 0)
	draw = ImageDraw.Draw(image)
	count = 60
	for i in range(count):
		# spread over the rim of the square, not in a regular row
		along = (i + rng.uniform(-0.4, 0.4)) / count * 4.0
		side, at = int(along) % 4, along % 1.0
		x, y = ((at, 0.0), (1.0, at), (1.0 - at, 1.0), (0.0, 1.0 - at))[side]
		x, y = x * big, y * big
		heading = math.atan2(big / 2 - y, big / 2 - x) + rng.uniform(-0.6, 0.6)
		strong = rng.random() < 0.3
		vein(draw, rng, x, y, heading,
			(rng.uniform(7.0, 10.0) if strong else rng.uniform(3.0, 5.5)) * SCALE,
			(rng.uniform(0.28, 0.4) if strong else rng.uniform(0.12, 0.27)) * big, 0)
	image = image.filter(ImageFilter.GaussianBlur(SCALE * 0.8)).resize((SIZE, SIZE), Image.LANCZOS)
	OUTPUT.parent.mkdir(parents=True, exist_ok=True)
	Image.merge('RGB', (image, image, image)).save(OUTPUT, compression='tga_rle')
	print(OUTPUT)


if __name__ == '__main__':
	main()
