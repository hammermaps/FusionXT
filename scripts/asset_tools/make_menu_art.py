#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Draws the icon and the menu backgrounds of FusionXT: game.ico, game.tga, splash.bmp and conback.bmp.

The emblem are four blades which melt into an X inside a ring of six parts, the name has its own letters, the background a red desert at dusk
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


def hexagon(c, r, turn=-90):
    return [(c + r * math.cos(math.radians(turn + i * 60)), c + r * math.sin(math.radians(turn + i * 60))) for i in range(6)]


def lerp(a, b, t):
    return tuple(a[i] + (b[i] - a[i]) * t for i in range(len(a)))


def emblem(size, plate=True):
    """Fusion: four blades of different colour meet in a glowing core and make an X. The ring around them has six
    parts, one for each of the games and kits which come together. Drawn large and scaled down."""
    n = size * 4
    image = Image.new("RGBA", (n, n), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    c = n / 2
    small = size < 48
    if plate:
        draw.polygon(hexagon(c, n * 0.47), fill=(16, 18, 28, 255))
        if not small:
            draw.polygon(hexagon(c, n * 0.37), fill=(27, 31, 45, 255))

    # the ring, six parts from gold to red with a gap at every corner
    outer, inner = hexagon(c, n * 0.49), hexagon(c, n * (0.40 if small else 0.43))
    shades = ((255, 196, 84), (255, 150, 44), (240, 96, 36), (214, 64, 48), (240, 96, 36), (255, 150, 44))
    gap = 0.0 if small else 0.055
    for i, color in enumerate(shades):
        j = (i + 1) % 6
        draw.polygon([lerp(outer[i], outer[j], gap), lerp(outer[i], outer[j], 1 - gap),
                      lerp(inner[i], inner[j], 1 - gap), lerp(inner[i], inner[j], gap)], fill=color + (255,))

    # blades: wide and cut off outside, running to a point beyond the middle
    reach, width = n * (0.27 if small else 0.285), n * (0.085 if small else 0.074)
    blades = ((-1, -1, (255, 190, 72), (255, 236, 190)), (1, -1, (255, 108, 32), (255, 214, 160)),
              (1, 1, (222, 62, 46), (255, 184, 140)), (-1, 1, (96, 190, 232), (214, 242, 255)))
    for dx, dy, dark, bright in blades:
        ux, uy = dx / math.sqrt(2), dy / math.sqrt(2)

        def at(along, across):
            return (c + ux * along - uy * across, c + uy * along + ux * across)

        tip, far = at(-n * 0.012, 0), at(reach, 0)
        draw.polygon([at(reach * 1.04, width), at(reach * 0.20, width * 0.62), tip, far], fill=dark + (255,))
        draw.polygon([at(reach * 1.04, -width), at(reach * 0.20, -width * 0.62), tip, far], fill=bright + (255,))

    # the core where they melt together
    if not small:
        core = Image.new("RGBA", (n, n), (0, 0, 0, 0))
        r = n * 0.075
        ImageDraw.Draw(core).ellipse((c - r, c - r, c + r, c + r), fill=(255, 246, 220, 235))
        image.alpha_composite(core.filter(ImageFilter.GaussianBlur(n * 0.028)))
        draw = ImageDraw.Draw(image)
    a, b = n * (0.085 if small else 0.105), n * 0.022
    draw.polygon([(c, c - a), (c + b, c - b), (c + a, c), (c + b, c + b), (c, c + a), (c - b, c + b),
                  (c - a, c), (c - b, c - b)], fill=(255, 255, 248, 255))
    return image.resize((size, size), Image.LANCZOS)


# Own letters, so that no font is needed: polygons in a box 100 high with strokes of 22 and cut corners.
S = 22
LETTERS = {
    "F": (66, [[(0, 14), (14, 0), (66, 0), (56, S), (S, S), (S, 40), (54, 40), (45, 61), (S, 61), (S, 100), (0, 100)]]),
    "U": (72, [[(0, 0), (S, 0), (S, 72), (28, 78), (44, 78), (50, 72), (50, 0), (72, 0), (72, 80), (52, 100), (20, 100),
                (0, 80)]]),
    "S": (70, [[(16, 0), (70, 0), (62, S), (S + 2, S), (S, S + 4), (S, 36), (S + 4, 40), (54, 40), (70, 56), (70, 84),
                (54, 100), (0, 100), (8, 78), (46, 78), (48, 75), (48, 65), (44, 61), (16, 61), (0, 45), (0, 16)]]),
    "I": (S, [[(0, 0), (S, 0), (S, 100), (0, 100)]]),
    "O": (76, [[(20, 0), (56, 0), (76, 20), (76, 80), (56, 100), (20, 100), (0, 80), (0, 20)],
               [(28, S), (S, 28), (S, 72), (28, 78), (48, 78), (54, 72), (54, 28), (48, S)]]),
    "N": (74, [[(0, 0), (24, 0), (52, 58), (52, 0), (74, 0), (74, 100), (50, 100), (S, 42), (S, 100), (0, 100)]]),
    "X": (84, [[(0, 0), (27, 0), (42, 31), (57, 0), (84, 0), (56, 50), (84, 100), (57, 100), (42, 69), (27, 100),
                (0, 100), (28, 50)]]),
    "T": (72, [[(0, 0), (72, 0), (72, 14), (62, S), (47, S), (47, 100), (25, 100), (25, S), (0, S)]]),
}
SPACE, SLANT = 11, 0.17


def wordmark(height):
    """FusionXT in the own letters, slanted: the name light, XT in the colours of the ring"""
    k = height * 4 / 100
    name = "FUSIONXT"
    total = sum(LETTERS[ch][0] for ch in name) + SPACE * (len(name) - 1) + 8 + SLANT * 100
    w, h = int(total * k) + 8, int(100 * k) + 8
    masks = [Image.new("L", (w, h), 0), Image.new("L", (w, h), 0)]
    x = 0
    for index, ch in enumerate(name):
        part = 1 if index >= 6 else 0
        if index == 6:
            x += 8
        advance, polygons = LETTERS[ch]
        draw = ImageDraw.Draw(masks[part])
        for number, polygon in enumerate(polygons):
            draw.polygon([(4 + (x + px + SLANT * (100 - py)) * k, 4 + py * k) for px, py in polygon],
                         fill=0 if number else 255)
        x += advance + SPACE
    image = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    for mask, stops in zip(masks, ([(0.0, (255, 255, 255)), (0.55, (255, 236, 208)), (1.0, (222, 190, 170))],
                                   [(0.0, (255, 214, 96)), (0.5, (255, 130, 36)), (1.0, (214, 62, 44))])):
        image.paste(gradient(w, h, stops).convert("RGBA"), (0, 0), mask)
    # a thin cut through all letters, the seam of the fusion
    alpha = image.getchannel("A")
    ImageDraw.Draw(alpha).rectangle((0, int(4 + 69 * k), w, int(4 + 72.5 * k)), fill=0)
    image.putalpha(alpha)
    return image.resize((w // 4, h // 4), Image.LANCZOS)


def shadowed(image, offset):
    """the image with a soft dark shadow below"""
    pad = offset * 4
    result = Image.new("RGBA", (image.width + pad * 2, image.height + pad * 2), (0, 0, 0, 0))
    dark = Image.new("RGBA", image.size, (10, 4, 10, 255))
    dark.putalpha(image.getchannel("A").point(lambda v: int(v * 0.75)))
    result.alpha_composite(dark, (pad + offset // 2, pad + offset))
    result = result.filter(ImageFilter.GaussianBlur(offset * 0.7))
    result.alpha_composite(image, (pad, pad))
    return result


def subtitle(image, center, y, size):
    """version below the name, between two rules"""
    draw = ImageDraw.Draw(image)
    text = "1 . 0   B E T A"
    face = font(size)
    half = draw.textlength(text, font=face) / 2
    draw.text((center - half, y), text, font=face, fill=(255, 214, 160, 255))
    middle, gap, rule = y + size * 0.62, size * 0.7, size * 2.6
    for sign in (-1, 1):
        x = center + sign * (half + gap)
        draw.line([(x, middle), (x + sign * rule, middle)], fill=(255, 138, 36, 190), width=max(1, size // 14))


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

    name = shadowed(wordmark(100 * SCALE), 4 * SCALE)
    y = int(h * 0.175) + size - 6 * SCALE
    sky.alpha_composite(name, (sun[0] - name.width // 2, y))
    subtitle(sky, sun[0], y + 138 * SCALE, 30 * SCALE)

    # darker towards the left and the corners, a little grain against banding
    image = sky.convert("RGB").resize((WIDTH, HEIGHT), Image.LANCZOS)

    def shade(x, y):
        left = 1 - 0.45 * min(max(1 - x / (WIDTH * 0.45), 0), 1)
        away = math.hypot((x - WIDTH * 0.55) / WIDTH, (y - HEIGHT * 0.5) / HEIGHT) * 1.6 - 0.45
        return left * (1 - 0.35 * min(max(away, 0), 1))

    image = ImageChops.multiply(image, field(image.size, shade).convert("RGB"))
    grain = Image.frombytes("L", image.size, bytes(rng.choices((126, 127, 128, 129, 130), k=WIDTH * HEIGHT)))
    return ImageChops.add(image, grain.convert("RGB"), offset=-128)


def logo():
    """emblem and name on a dark box, for the menu over a live background map"""
    size = 512
    image = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    draw = ImageDraw.Draw(image)
    draw.rounded_rectangle((16, 16, size - 16, size - 16), radius=28, fill=(8, 8, 14, 165), outline=(255, 138, 36, 120), width=2)
    mark = emblem(240)
    image.alpha_composite(mark, ((size - 240) // 2, 44))
    name = shadowed(wordmark(80), 3)
    if name.width > size - 40:
        name = name.resize((size - 40, name.height * (size - 40) // name.width), Image.LANCZOS)
    image.alpha_composite(name, ((size - name.width) // 2, 296))
    subtitle(image, size / 2, 420, 30)
    return image


def panel():
    """box with the same frame as the logo, behind the menu items"""
    image = Image.new("RGBA", (340, 400), (0, 0, 0, 0))
    ImageDraw.Draw(image).rounded_rectangle((1, 1, 338, 398), radius=18, fill=(8, 8, 14, 165), outline=(255, 138, 36, 120), width=2)
    return image


def banner():
    """emblem, name and the parts of the project side by side, for the README and the documentation"""
    w, h = 1280, 320
    image = gradient(w, h, [(0.0, (14, 14, 28)), (0.7, (52, 26, 38)), (1.0, (96, 44, 36))]).convert("RGBA")
    rng = random.Random(11)
    draw = ImageDraw.Draw(image, "RGBA")
    for _ in range(140):
        x, y = rng.uniform(0, w), rng.uniform(0, h * 0.6)
        draw.point((x, y), fill=(225, 230, 255, int(rng.uniform(60, 190))))
    for i in range(1, 8):
        y = h - 34 + 34 * (i / 7.0) ** 2
        draw.line([(0, y), (w, y)], fill=(255, 138, 50, 16 + i * 9))
    for i in range(-16, 17):
        draw.line([(w / 2 + i * 34, h - 34), (w / 2 + i * 150, h)], fill=(255, 138, 50, 55))
    image.alpha_composite(emblem(240), (70, 36))
    name = shadowed(wordmark(120), 4)
    left = 350
    if name.width > w - left - 30:
        name = name.resize((w - left - 30, name.height * (w - left - 30) // name.width), Image.LANCZOS)
    image.alpha_composite(name, (left, 46))
    draw = ImageDraw.Draw(image)
    face = font(27)
    for line, text in enumerate(("Games and kits of the Half-Life engine family in one place",
                                 "PrimeXT  \u00b7  featureful  \u00b7  Opposing Force  \u00b7  Spirit  \u00b7  Azure Sheep  \u00b7  Decay")):
        x = left + (w - left - 30) / 2 - draw.textlength(text, font=face) / 2
        draw.text((x, 208 + line * 40), text, font=face, fill=(255, 238, 214, 255) if line == 0 else (255, 176, 96, 255))
    return image.convert("RGB")


def main():
    game_dir = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(__file__), "..", "..", "game_dir")
    shell = os.path.join(game_dir, "gfx", "shell")

    splash = background()
    splash.save(os.path.join(shell, "splash.bmp"))
    logo().save(os.path.join(shell, "menu_logo.tga"))
    panel().save(os.path.join(shell, "menu_panel.tga"))
    documentation = os.path.join(game_dir, "..", "documentation", "static", "img")
    if os.path.isdir(documentation):
        banner().save(os.path.join(documentation, "fusionxt_banner.png"))
    # behind the console text: the same view, dimmed
    splash.point(lambda v: int(v * 0.38)).save(os.path.join(shell, "conback.bmp"))

    sizes = (16, 24, 32, 48, 64, 96, 128, 192, 256)
    icons = [emblem(s) for s in sizes]
    icons[-1].save(os.path.join(game_dir, "game.ico"), sizes=[(s, s) for s in sizes], append_images=icons[:-1])
    # the window icon outside of Windows
    icons[-1].save(os.path.join(game_dir, "game.tga"))


if __name__ == "__main__":
    main()
