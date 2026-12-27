#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Draws the icon and the menu backgrounds of PrimeXT: game.ico, game.tga, splash.bmp and conback.bmp.

The emblem is a map brush seen from a corner with an X and the prime mark, the background a red desert at dusk
which stays quiet on the left, where the menu stands. Needs Pillow.

    python3 scripts/asset_tools/make_menu_art.py [game_dir]
"""
import math
import os
import random
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

WIDTH, HEIGHT, SCALE = 1920, 1080, 2
FONTS = ("/usr/share/fonts/truetype/roboto/unhinted/RobotoCondensed-Bold.ttf",
         "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf")
ORANGE, LIGHT = (255, 138, 36), (255, 214, 150)


def font(size):
    for path in FONTS:
        if os.path.exists(path):
            return ImageFont.truetype(path, size)
    return ImageFont.load_default()


def gradient(width, height, stops):
    """vertical gradient through (position 0..1, colour) stops"""
    column = Image.new("RGB", (1, height))
    for y in range(height):
        t = y / (height - 1)
        (p0, c0), (p1, c1) = next((a, b) for a, b in zip(stops, stops[1:]) if t <= b[0])
        k = (t - p0) / (p1 - p0) if p1 > p0 else 0
        column.putpixel((0, y), tuple(int(a + (b - a) * k) for a, b in zip(c0, c1)))
    return column.resize((width, height), Image.NEAREST)


def field(size, value, step=8):
    """a smooth grey image of value(x, y) in 0..1, computed coarsely and enlarged"""
    w, h = size[0] // step + 1, size[1] // step + 1
    small = Image.new("L", (w, h))
    small.putdata([int(255 * min(max(value(x * step, y * step), 0), 1)) for y in range(h) for x in range(w)])
    return small.resize(size, Image.BILINEAR)


def glow(image, center, radius, color, strength):
    """screen a soft round light over the image"""
    a = field(image.size, lambda x, y: math.exp(-((x - center[0]) ** 2 + (y - center[1]) ** 2) / radius ** 2 * 2.5) * strength)
    light = Image.composite(Image.new("RGB", image.size, color), Image.new("RGB", image.size), a)
    return ImageChops.screen(image, light)


def noise(rng, x, knots, cell):
    i = int(x // cell)
    k = x / cell - i
    return knots[i] * (1 - k) + knots[i + 1] * k


def ridge(rng, width, base, height, mesas):
    """skyline of one chain of mesas: flat tops, steep sides, a little rubble"""
    line = [float(base)] * width
    for _ in range(mesas):
        center, half = rng.uniform(0, width), rng.uniform(0.03, 0.11) * width
        top = base - rng.uniform(0.35, 1.0) * height
        side = half * rng.uniform(0.18, 0.45)
        for x in range(max(0, int(center - half - side)), min(width, int(center + half + side) + 1)):
            rise = min(max((half + side - abs(x - center)) / side, 0), 1)
            if rise < 1:  # steps in the walls
                rise = (math.floor(rise * 3) + min(rise * 3 % 1 * 2.5, 1)) / 3
            line[x] = min(line[x], base - (base - top) * rise)
    layers = [([rng.uniform(-1, 1) for _ in range(width // cell + 3)], cell, amount * SCALE)
              for cell, amount in ((97, 9), (31, 4), (9, 2))]
    for x in range(width):
        rough = sum(noise(rng, x, knots, cell) * amount for knots, cell, amount in layers)
        line[x] += rough * min(max((base - line[x]) / (height * 0.3) + 0.3, 0), 1)
    return line


def emblem(size, plate=True):
    """the cube with X and prime, drawn large and scaled down"""
    n = size * 4
    image = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    c, r = n / 2, n * 0.47
    points = [(c + r * math.cos(math.radians(a)), c + r * math.sin(math.radians(a))) for a in range(-90, 270, 60)]
    top, upper_right, lower_right, bottom, lower_left, upper_left = points
    center = (c, c)
    if plate:
        # three faces of the brush, lit from above
        draw.polygon([top, upper_right, center, upper_left], fill=(74, 82, 98, 255))
        draw.polygon([upper_left, center, bottom, lower_left], fill=(40, 45, 58, 255))
        draw.polygon([center, upper_right, lower_right, bottom], fill=(27, 31, 42, 255))
    edge = max(2, int(n * (0.022 if size >= 48 else 0.04)))
    draw.line(points + [top], fill=ORANGE + (255,), width=edge, joint="curve")
    if size >= 48:
        for p in (top, lower_left, lower_right):
            draw.line([center, p], fill=(255, 138, 36, 90), width=edge // 2)

    # the X, a little left of the middle to leave room for the prime mark
    cx, cy, half_w, half_h, bar = c - n * 0.045, c + n * 0.035, n * 0.19, n * 0.235, n * 0.105
    for sign, color in ((1, ORANGE), (-1, LIGHT)):
        draw.polygon([(cx - sign * half_w - bar / 2, cy - half_h), (cx - sign * half_w + bar / 2, cy - half_h),
                      (cx + sign * half_w + bar / 2, cy + half_h), (cx + sign * half_w - bar / 2, cy + half_h)],
                     fill=color + (255,))
    px, py = c + n * 0.235, c - n * 0.21
    draw.polygon([(px - n * 0.012, py - n * 0.02), (px + n * 0.075, py - n * 0.02), (px + n * 0.012, py + n * 0.15),
                  (px - n * 0.035, py + n * 0.15)], fill=LIGHT + (255,))
    return image.resize((size, size), Image.LANCZOS)


def background():
    w, h = WIDTH * SCALE, HEIGHT * SCALE
    rng = random.Random(7)
    horizon = int(h * 0.64)
    sky = gradient(w, h, [(0.0, (9, 12, 30)), (0.25, (30, 30, 66)), (0.44, (96, 52, 84)), (0.55, (188, 82, 66)),
                          (0.64, (244, 150, 82)), (1.0, (244, 150, 82))])
    sun = (int(w * 0.70), int(h * 0.555))
    sky = glow(sky, sun, w * 0.30, (255, 150, 70), 0.75)

    draw = ImageDraw.Draw(sky, "RGBA")
    for _ in range(520):
        x, y = rng.uniform(0, w), rng.uniform(0, h * 0.34)
        a = int(rng.uniform(40, 200) * (1 - y / (h * 0.36)))
        r = rng.choice((1, 1, 1, 2)) * SCALE * 0.6
        draw.ellipse((x - r, y - r, x + r, y + r), fill=(225, 230, 255, max(a, 0)))
    r = h * 0.052
    draw.ellipse((sun[0] - r, sun[1] - r, sun[0] + r, sun[1] + r), fill=(255, 232, 190, 255))

    # thin clouds which the sun lights from below
    clouds = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    cloud = ImageDraw.Draw(clouds)
    for _ in range(46):
        x, y = rng.uniform(-0.1, 1.0) * w, rng.uniform(0.20, 0.52) * h
        length, thick = rng.uniform(0.05, 0.22) * w, rng.uniform(2, 7) * SCALE
        warm = y / h
        color = (int(110 + 260 * (warm - 0.2)), int(55 + 120 * (warm - 0.2)), 96, int(rng.uniform(60, 150)))
        cloud.ellipse((x, y, x + length, y + thick), fill=tuple(min(v, 255) for v in color))
    sky = Image.alpha_composite(sky.convert("RGBA"), clouds.filter(ImageFilter.GaussianBlur(3 * SCALE))).convert("RGB")

    # three chains of mesas, darker and sharper the nearer they are
    layers = ((horizon - 6 * SCALE, 0.13, 11, (150, 72, 74), (176, 92, 76)),
              (horizon + 14 * SCALE, 0.17, 7, (92, 40, 52), (122, 56, 52)),
              (horizon + 54 * SCALE, 0.23, 5, (46, 20, 30), (66, 28, 30)))
    for base, height, mesas, top_color, bottom_color in layers:
        line = ridge(rng, w, base, h * height, mesas)
        # the left stays low, the menu lies over it
        line = [base - (base - y) * min(max((x / w - 0.18) / 0.3, 0.3), 1.0) for x, y in enumerate(line)]
        mask = Image.new("L", (w, h), 0)
        ImageDraw.Draw(mask).polygon([(0, h)] + [(x, line[x]) for x in range(0, w, 2)] + [(w, line[-1]), (w, h)],
                                     fill=255)
        rock = gradient(w, h, [(0.0, top_color), (0.45, top_color), (0.75, bottom_color), (1.0, bottom_color)])
        sky.paste(rock, (0, 0), mask)

    # the ground with the grid of the editor, running to the sun
    ground_top = horizon + 62 * SCALE
    ground = gradient(w, h - ground_top, [(0.0, (70, 30, 30)), (0.3, (34, 15, 22)), (1.0, (10, 7, 14))])
    grid = Image.new("RGBA", ground.size, (0, 0, 0, 0))
    lines = ImageDraw.Draw(grid)
    gh = h - ground_top
    for i in range(1, 22):
        y = gh * (i / 21.0) ** 2.1
        lines.line([(0, y), (w, y)], fill=(255, 138, 50, int(18 + 90 * (i / 21.0))), width=max(1, int(SCALE * (0.5 + i / 14))))
    for i in range(-30, 31):
        lines.line([(sun[0] + i * w * 0.004, 0), (sun[0] + i * w * 0.085, gh)], fill=(255, 138, 50, 62), width=SCALE)
    ground = Image.alpha_composite(ground.convert("RGBA"), grid).convert("RGB")
    edge = Image.new("L", ground.size, 255)
    ImageDraw.Draw(edge).rectangle((0, 0, w, 16 * SCALE), fill=0)
    sky.paste(ground, (0, ground_top), edge.filter(ImageFilter.GaussianBlur(10 * SCALE)))
    sky = glow(sky, (sun[0], ground_top), w * 0.16, (255, 120, 50), 0.35)

    # emblem and name
    size = 250 * SCALE
    mark = emblem(size)
    at = (sun[0] - size // 2, int(h * 0.175))
    halo = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    halo.paste((255, 130, 40, 150), at, mark.getchannel("A"))
    sky = Image.alpha_composite(sky.convert("RGBA"), halo.filter(ImageFilter.GaussianBlur(26 * SCALE)))
    sky.alpha_composite(mark, at)

    text = ImageDraw.Draw(sky)
    name_font, sub_font = font(104 * SCALE), font(30 * SCALE)
    name_width = text.textlength("PrimeXT", font=name_font)
    x, y = sun[0] - name_width / 2, h * 0.175 + size + 8 * SCALE
    text.text((x + 3 * SCALE, y + 4 * SCALE), "PrimeXT", font=name_font, fill=(20, 8, 16, 190))
    text.text((x, y), "PrimeXT", font=name_font, fill=(255, 238, 214, 255))
    sub = "1 . 0   B E T A"
    text.text((sun[0] - text.textlength(sub, font=sub_font) / 2, y + 118 * SCALE), sub, font=sub_font, fill=(255, 214, 160, 255))

    # darker towards the left and the corners, a little grain against banding
    image = sky.convert("RGB").resize((WIDTH, HEIGHT), Image.LANCZOS)

    def shade(x, y):
        left = 1 - 0.45 * min(max(1 - x / (WIDTH * 0.45), 0), 1)
        away = math.hypot((x - WIDTH * 0.55) / WIDTH, (y - HEIGHT * 0.5) / HEIGHT) * 1.6 - 0.45
        return left * (1 - 0.35 * min(max(away, 0), 1))

    image = ImageChops.multiply(image, field(image.size, shade).convert("RGB"))
    grain = Image.frombytes("L", image.size, bytes(rng.choices((126, 127, 128, 129, 130), k=WIDTH * HEIGHT)))
    return ImageChops.add(image, grain.convert("RGB"), offset=-128)


def main():
    game_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "..", "game_dir")
    shell = os.path.join(game_dir, "gfx", "shell")

    splash = background()
    splash.save(os.path.join(shell, "splash.bmp"))
    # behind the console text: the same view, dimmed
    splash.point(lambda v: int(v * 0.38)).save(os.path.join(shell, "conback.bmp"))

    sizes = (16, 24, 32, 48, 64, 96, 128, 192, 256)
    icons = [emblem(s) for s in sizes]
    icons[-1].save(os.path.join(game_dir, "game.ico"), sizes=[(s, s) for s in sizes], append_images=icons[:-1])
    # the window icon outside of Windows
    icons[-1].save(os.path.join(game_dir, "game.tga"))


if __name__ == "__main__":
    main()
