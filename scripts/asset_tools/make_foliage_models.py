#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generates the example plants in models/foliage: trees, bushes, grass and flowers.

Everything is computed, no foreign assets are needed. The models show how plants
for env_foliage are built: the body part "studioLOD" holds the levels of detail,
the normals of the leaves point away from the middle of the crown.

  python3 scripts/asset_tools/make_foliage_models.py --tools build/Debug/fusionxt/devkit
"""
import argparse, math, random, shutil, subprocess, sys, tempfile
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[2]
MASK = (0, 0, 255)


def tone(color, shade):
    return tuple(max(0, min(250, int(c * shade))) for c in color)


def leaf(draw, x, y, turn, length, width, color, shape="oval"):
    """One leaf with a lighter half, its midrib and side veins."""
    cos, sin = math.cos(turn), math.sin(turn)

    def at(px, py):
        return (x + px * cos - py * sin, y + px * sin + py * cos)

    upper, lower, middle = [], [], []
    for i in range(13):
        t = i / 12
        px = (t * 2 - 1) * length
        w = width * math.sin(math.pi * t) ** (0.55 if shape == "round" else 0.8) * (1.15 - 0.35 * t)
        if shape == "lobed":
            w *= 0.78 + 0.22 * abs(math.sin(t * math.pi * 4.5))
        elif shape == "serrated" and i % 2:
            w *= 0.86
        bend = math.sin(math.pi * t) * width * 0.18
        upper.append(at(px, bend - w))
        lower.append(at(px, bend + w))
        middle.append(at(px, bend))
    draw.polygon(upper + lower[::-1], fill=tone(color, 0.86))
    draw.polygon(upper + middle[::-1], fill=tone(color, 1.08))
    draw.line(middle, fill=tone(color, 1.35), width=3)
    for i in (3, 5, 7, 9):
        draw.line([middle[i], upper[i + 2]], fill=tone(color, 1.22), width=2)
        draw.line([middle[i], lower[i + 2]], fill=tone(color, 1.05), width=2)


def leaves(path, seed, hue, blossom=None, shape="oval", count=430, length=(36, 62), width=(14, 23),
           blossoms=26, fruit=None):
    """A twig full of leaves, blue is transparent."""
    rnd = random.Random(seed)
    size, big = 512, 1024
    img = Image.new("RGB", (big, big), MASK)
    draw = ImageDraw.Draw(img)
    for n in range(14):     # the twigs show between the leaves
        a = n * 2.4 + rnd.uniform(-0.3, 0.3)
        end = (big / 2 + math.cos(a) * big * 0.38, big / 2 + math.sin(a) * big * 0.38)
        draw.line([(big / 2, big / 2), ((big / 2 + end[0]) / 2 + rnd.uniform(-60, 60), (big / 2 + end[1]) / 2 + rnd.uniform(-60, 60)), end],
                  fill=(84, 66, 46), width=9)
    for n in range(count):
        shade = 0.42 + 0.6 * n / count + rnd.uniform(-0.12, 0.12)    # the last ones are on top
        angle, dist = rnd.uniform(0, math.tau), math.sqrt(rnd.random()) * 0.42 * big
        x, y = big / 2 + math.cos(angle) * dist, big / 2 + math.sin(angle) * dist
        warm = rnd.uniform(-1, 1)
        color = (hue[0] * (1 + 0.14 * warm), hue[1], hue[2] * (1 - 0.14 * warm))
        leaf(draw, x, y, angle + rnd.uniform(-1.2, 1.2), rnd.uniform(*length), rnd.uniform(*width), tone(color, shade), shape)
    for n in range(blossoms if blossom else 0):
        angle, dist = rnd.uniform(0, math.tau), math.sqrt(rnd.random()) * 0.4 * big
        petals(draw, big / 2 + math.cos(angle) * dist, big / 2 + math.sin(angle) * dist, rnd.uniform(34, 46), blossom, (236, 200, 70), 5, rnd)
    for n in range(34 if fruit else 0):
        angle, dist = rnd.uniform(0, math.tau), math.sqrt(rnd.random()) * 0.38 * big
        x, y, r = big / 2 + math.cos(angle) * dist, big / 2 + math.sin(angle) * dist, rnd.uniform(15, 24)
        draw.ellipse((x - r, y - r, x + r, y + r), fill=tone(fruit, 0.75))
        draw.ellipse((x - r * 0.75, y - r * 0.85, x + r * 0.55, y + r * 0.45), fill=fruit)
        draw.ellipse((x - r * 0.5, y - r * 0.6, x - r * 0.1, y - r * 0.2), fill=tone(fruit, 1.6))
    save_masked(img, size, path)


def hanging(path, seed, hue):
    """Thin twigs which hang down, for willows. The stem is at the top."""
    rnd = random.Random(seed)
    big = 1024
    img = Image.new("RGB", (big, big), MASK)
    draw = ImageDraw.Draw(img)
    for strand in range(17):
        x, sway = (strand + 0.5) * big / 17 + rnd.uniform(-18, 18), rnd.uniform(-70, 70)
        reach = rnd.uniform(0.55, 0.98) * big
        points = [(x + sway * (t / 16) ** 2, reach * t / 16) for t in range(17)]
        draw.line(points, fill=(108, 100, 52), width=6)
        shade = rnd.uniform(0.6, 1.1)
        for i, (px, py) in enumerate(points[1:], 1):
            for side in (-1, 1):
                leaf(draw, px + side * 17, py + rnd.uniform(-20, 20), math.pi / 2 - side * 0.55, rnd.uniform(30, 44), 8, tone(hue, shade))
    save_masked(img, 512, path)


def twigs(path, seed, hue):
    """Bare branches, for dry bushes."""
    rnd = random.Random(seed)
    big = 1024
    img = Image.new("RGB", (big, big), MASK)
    draw = ImageDraw.Draw(img)

    def grow(x, y, angle, length, width):
        end = (x + math.cos(angle) * length, y + math.sin(angle) * length)
        draw.line([(x, y), end], fill=tone(hue, rnd.uniform(0.6, 1.1)), width=int(width))
        if width > 6:
            for i in range(3):
                grow(*end, angle + rnd.uniform(-1.0, 1.0), length * rnd.uniform(0.6, 0.8), width * 0.62)
    for n in range(9):
        grow(big / 2, big / 2, n / 9 * math.tau + rnd.uniform(-0.3, 0.3), 180, 22)
    save_masked(img, 512, path)


def petals(draw, x, y, radius, color, middle, count, rnd, flat=1.0):
    turn = rnd.uniform(0, math.tau)
    for i in range(count):
        a = turn + i / count * math.tau
        px, py, r = x + math.cos(a) * radius * 0.55, y + math.sin(a) * radius * 0.55 * flat, radius * 0.5
        shade = rnd.uniform(0.8, 1.0)
        draw.ellipse((px - r, py - r * flat, px + r, py + r * flat), fill=tuple(int(c * shade) for c in color))
    r = radius * 0.3
    draw.ellipse((x - r, y - r * flat, x + r, y + r * flat), fill=middle)


def needles(path, seed, hue):
    """Branch of a conifer, the stem is on the left."""
    rnd = random.Random(seed)
    big = 1024
    img = Image.new("RGB", (big, big), MASK)
    draw = ImageDraw.Draw(img)

    def brush(x, y, reach, side, shade):
        end = (min(big - 4, x + reach * 0.55), y + side * reach * rnd.uniform(0.75, 1.0))
        draw.line([(x, y), end], fill=tone((96, 74, 48), shade), width=6)
        for i in range(2, 15):
            px, py = x + (end[0] - x) * i / 15, y + (end[1] - y) * i / 15
            for turn in (-1, 1):
                color = tone(hue, shade * rnd.uniform(0.8, 1.25))
                draw.line([(px, py), (px + 34 + turn * 8, py + side * 8 + turn * 30)], fill=color, width=7)

    for x in range(10, 960, 46):
        reach = (1 - x / big) * 400 + 45
        for side in (-1, 1):
            brush(x + rnd.uniform(-12, 12), big / 2, reach, side, rnd.uniform(0.55, 1.05))
    for x in range(10, 990, 14):
        for side in (-1, 1):
            draw.line([(x, big / 2), (x + 46, big / 2 + side * rnd.uniform(24, 52))], fill=tone(hue, rnd.uniform(0.9, 1.3)), width=8)
    draw.line([(0, big / 2), (980, big / 2)], fill=(86, 64, 44), width=16)
    save_masked(img, 512, path)


def frond(path, seed, hue):
    """Leaf of a fern, the root is at the bottom."""
    rnd = random.Random(seed)
    big = 1024
    img = Image.new("RGB", (big, big), MASK)
    draw = ImageDraw.Draw(img)
    for i in range(30):
        y = 960 - i * 31
        reach = 440 * math.sin((i + 4) / 34 * math.pi) ** 0.8
        for side in (-1, 1):
            shade = rnd.uniform(0.7, 1.0)
            tip = (big / 2 + side * reach, y - reach * 0.35)
            draw.polygon([(big / 2, y - 17), (big / 2 + side * reach * 0.5, y - reach * 0.17 - 20), tip, (big / 2, y + 17)],
                         fill=tuple(int(c * shade) for c in hue))
    draw.line([(big / 2, 1020), (big / 2, 30)], fill=tuple(int(c * 0.6) for c in hue), width=12)
    save_masked(img, 128, path)


def blades(path, seed, hue, count=46, ears=None, head="spike", spread=120, lean_by=190, thick=(12, 22),
           heights=(0.45, 0.95), every=4):
    """Tuft of grass, with ears it is reed, wheat or pampas grass."""
    rnd = random.Random(seed)
    big = 1024
    img = Image.new("RGB", (big, big), MASK)
    draw = ImageDraw.Draw(img)
    for n in range(count):
        depth = n / count       # the ones in front are lighter
        x0 = big / 2 + rnd.gauss(0, spread)
        height, lean = rnd.uniform(*heights) * big, rnd.gauss(0, lean_by)
        width, shade = rnd.uniform(*thick), 0.6 + 0.45 * depth + rnd.uniform(-0.08, 0.08)
        dry = rnd.random() < 0.08
        color = (hue[0] * 1.35, hue[1] * 1.05, hue[2] * 0.8) if dry else hue
        line = []
        for i in range(13):
            t = i / 12
            line.append((x0 + lean * t * t, big - height * (t - 0.12 * t ** 4 * abs(lean) / 200), width * (1 - t ** 1.6 * 0.95)))
        for i in range(12):     # darker at the ground, bright at the tip
            (x, y, w), (u, v, z) = line[i], line[i + 1]
            part = shade * (0.62 + 0.55 * (i / 12))
            draw.polygon([(x - w, y), (u - z, v), (u, v), (x, y)], fill=tone(color, part * 0.88))
            draw.polygon([(x, y), (u, v), (u + z, v), (x + w, y)], fill=tone(color, part * 1.12))
        draw.line([(x, y) for x, y, _ in line[:-2]], fill=tone(color, shade * 1.35), width=2)
        if ears and n % every == 0:
            x, y = line[-1][0], line[-1][1]
            if head == "spike":
                draw.ellipse((x - 20, y - 20, x + 24, y + 130), fill=tone(ears, 0.85))
                draw.ellipse((x - 14, y - 14, x + 8, y + 110), fill=ears)
            elif head == "grain":
                for k in range(9):
                    for side in (-1, 1):
                        cx, cy = x + side * 13, y + k * 17
                        draw.ellipse((cx - 11, cy - 15, cx + 11, cy + 11), fill=tone(ears, 0.8 + 0.3 * rnd.random()))
                        draw.line([(cx, cy - 12), (cx + side * 26, cy - 80)], fill=tone(ears, 1.15), width=3)
            elif head == "plume":
                for k in range(150):
                    t = rnd.random()
                    cx, cy = x + rnd.gauss(0, 10 + 34 * math.sin(math.pi * t)), y - 50 + t * 230
                    draw.line([(cx, cy), (cx + rnd.uniform(-20, 20), cy + 26)], fill=tone(ears, rnd.uniform(0.82, 1.08)), width=5)
            else:   # loose seed head
                for k in range(22):
                    cx, cy = x + rnd.gauss(0, 30), y + rnd.uniform(0, 140)
                    draw.line([(x, y + 150), (cx, cy)], fill=tone(hue, 1.1), width=2)
                    draw.ellipse((cx - 6, cy - 10, cx + 6, cy + 10), fill=ears)
    save_masked(img, 256, path)


def clover(path, seed, hue, blossom):
    """Seen from above."""
    rnd = random.Random(seed)
    big = 1024
    img = Image.new("RGB", (big, big), MASK)
    draw = ImageDraw.Draw(img)
    for n in range(170):
        angle, dist = rnd.uniform(0, math.tau), math.sqrt(rnd.random()) * 0.44 * big
        x, y = big / 2 + math.cos(angle) * dist, big / 2 + math.sin(angle) * dist
        turn, r, color = rnd.uniform(0, math.tau), rnd.uniform(22, 34), tone(hue, 0.6 + 0.5 * n / 170)
        for i in range(3):
            a = turn + i / 3 * math.tau
            cx, cy = x + math.cos(a) * r, y + math.sin(a) * r
            draw.ellipse((cx - r * 0.85, cy - r * 0.85, cx + r * 0.85, cy + r * 0.85), fill=color)
            draw.line([(x, y), (cx, cy)], fill=tone(color, 1.45), width=4)
    for n in range(12):
        angle, dist = rnd.uniform(0, math.tau), math.sqrt(rnd.random()) * 0.35 * big
        x, y = big / 2 + math.cos(angle) * dist, big / 2 + math.sin(angle) * dist
        for k in range(30):
            cx, cy = x + rnd.gauss(0, 13), y + rnd.gauss(0, 13)
            draw.ellipse((cx - 9, cy - 9, cx + 9, cy + 9), fill=tone(blossom, rnd.uniform(0.8, 1.15)))
    save_masked(img, 256, path)


def flowers(path, seed, color, middle, count, head="round", stems=9, tops=(140, 520), size=84):
    rnd = random.Random(seed)
    big = 1024
    img = Image.new("RGB", (big, big), MASK)
    draw = ImageDraw.Draw(img)
    heads = []
    for n in range(stems):
        x0, x1, y1 = big / 2 + rnd.gauss(0, 90), big * (n + 0.5) / stems, rnd.uniform(*tops)
        bend = ((x0 + x1) / 2 + rnd.uniform(-40, 40), (big + y1) / 2)
        draw.line([(x0, big), bend, (x1, y1)], fill=(62, 100, 36), width=16)
        draw.line([(x0 + 5, big), (bend[0] + 5, bend[1]), (x1 + 4, y1)], fill=(112, 158, 62), width=5)
        for side in (-1, 1):
            y = rnd.uniform(640, 920)
            leaf(draw, x0 + side * 62, y - 26, math.atan2(-0.55, side), rnd.uniform(64, 90), 24, tone((92, 140, 52), rnd.uniform(0.75, 1.1)))
        heads.append((min(max(x1, 100), big - 100), y1, bend))
    for x, y, bend in sorted(heads, key=lambda h: h[1]):
        if head == "daisy" or head == "sun":
            r = size * (1.35 if head == "sun" else 1.0)
            turn = rnd.uniform(0, math.tau)
            for ring in (0, 1) if head == "sun" else (0,):
                for i in range(count):
                    a = turn + (i + ring * 0.5) / count * math.tau
                    leaf(draw, x + math.cos(a) * r * 0.55, y + math.sin(a) * r * 0.45, math.atan2(math.sin(a) * 0.8, math.cos(a)),
                         r * 0.52, r * 0.15, tone(color, 0.8 + 0.18 * ring + rnd.uniform(-0.04, 0.06)))
            c = r * (0.42 if head == "sun" else 0.24)
            draw.ellipse((x - c, y - c * 0.8, x + c, y + c * 0.8), fill=middle)
            for k in range(50 if head == "sun" else 14):
                px, py = x + rnd.uniform(-c, c) * 0.75, y + rnd.uniform(-c, c) * 0.55
                draw.ellipse((px - 4, py - 4, px + 4, py + 4), fill=tone(middle, rnd.uniform(0.6, 1.5)))
        elif head == "cup":     # poppy and tulip
            r = size
            for i, (dx, shade) in enumerate(((-0.45, 0.72), (0.45, 0.8), (0.0, 0.92), (-0.2, 1.02), (0.22, 1.08))):
                draw.ellipse((x + dx * r - r * 0.6, y - r * (0.75 + 0.05 * i), x + dx * r + r * 0.6, y + r * 0.45), fill=tone(color, shade))
            draw.ellipse((x - r * 0.26, y - r * 0.55, x + r * 0.26, y - r * 0.2), fill=middle)
        elif head == "spike":   # lavender and lupin
            for k in range(34):
                t = k / 34
                px, py, r = x + rnd.gauss(0, 20 * (0.35 + t)), y + t * size * 3.2, size * (0.13 + 0.14 * t)
                draw.ellipse((px - r, py - r, px + r, py + r), fill=tone(color, rnd.uniform(0.7, 1.2)))
                draw.ellipse((px - r * 0.4, py - r * 0.6, px + r * 0.2, py), fill=tone(color, 1.4))
        elif head == "bell":
            for k in range(4):
                px, py, r = x + (k % 2 * 2 - 1) * 26 + k * 4, y + k * size * 0.75, size * 0.42
                draw.line([(x, py - r), (px, py - r * 0.5)], fill=(74, 118, 44), width=8)
                draw.pieslice((px - r, py - r, px + r, py + r * 1.4), 180, 360, fill=tone(color, 0.9 + 0.08 * k))
                for q in (-1, 0, 1):
                    draw.polygon([(px + q * r * 0.66 - r * 0.33, py + r * 0.18), (px + q * r * 0.66 + r * 0.33, py + r * 0.18),
                                  (px + q * r * 0.8, py + r * 0.62)], fill=tone(color, 0.85))
        elif head == "puff":    # dandelion clock
            for k in range(130):
                a, d = rnd.uniform(0, math.tau), math.sqrt(rnd.random()) * size
                px, py = x + math.cos(a) * d, y + math.sin(a) * d
                draw.line([(x, y), (px, py)], fill=tone(color, 0.75), width=2)
                draw.ellipse((px - 5, py - 5, px + 5, py + 5), fill=color)
            draw.ellipse((x - 12, y - 12, x + 12, y + 12), fill=middle)
        elif head == "umbel":   # cow parsley
            for k in range(11):
                px, py = x + rnd.uniform(-1.2, 1.2) * size, y + rnd.uniform(-0.3, 0.3) * size
                draw.line([(x, y + size), (px, py)], fill=(96, 136, 60), width=5)
                for q in range(16):
                    qx, qy = px + rnd.gauss(0, 14), py + rnd.gauss(0, 8)
                    draw.ellipse((qx - 7, qy - 6, qx + 7, qy + 6), fill=tone(color, rnd.uniform(0.85, 1.1)))
        else:
            petals(draw, x, y, size, color, middle, count, rnd, 0.8)
    save_masked(img, 256, path)


def save_masked(img, size, path):
    """8 bit with the transparent color as the last one of the palette."""
    mask = Image.new("L", img.size)
    mask.putdata([0 if p == MASK else 255 for p in img.getdata()])
    mask = mask.resize((size, size), Image.BOX).point(lambda v: 255 if v > 110 else 0)
    # transparent texels get the average color, it shows at the borders of the leaves
    small = img.resize((size, size), Image.NEAREST)
    pixels = [p if p != MASK else None for p in small.getdata()]
    known = [p for p in pixels if p]
    average = tuple(sum(p[c] for p in known) // len(known) for c in range(3))
    small.putdata([p or average for p in pixels])
    out = small.quantize(255)
    data = [255 if not m else c for c, m in zip(out.getdata(), mask.getdata())]
    palette = (out.getpalette() + [0] * 768)[:765] + list(MASK)
    out = Image.new("P", (size, size))
    out.putdata(data)
    out.putpalette(palette)
    out.save(path)


def bark(path, seed, hue=(118, 92, 68), spots=0):
    rnd = random.Random(seed)
    img = Image.new("RGB", (64, 128))
    columns = [rnd.uniform(-1, 1) for _ in range(64)]
    for y in range(128):
        for x in range(64):
            ridge = columns[int(x + 2.5 * math.sin(y / 128 * math.tau * 2)) % 64]
            v = 0.62 + ridge * 0.22 + rnd.uniform(-0.09, 0.09)
            img.putpixel((x, y), tuple(int(c * v) for c in hue))
    draw = ImageDraw.Draw(img)
    for n in range(spots):
        x, y, w = rnd.randrange(64), rnd.randrange(128), rnd.randrange(5, 20)
        draw.ellipse((x - w, y - 1, x + w, y + rnd.randrange(1, 4)), fill=(38, 34, 32))
    img.quantize(256).save(path)


def unit(v):
    length = math.sqrt(sum(c * c for c in v)) or 1.0
    return tuple(c / length for c in v)


class Mesh:
    def __init__(self):
        self.triangles = []

    def quad(self, texture, corners, normals, uvs):
        for i in ((0, 1, 2), (0, 2, 3)):
            self.triangles.append((texture, [(corners[k], normals[k], uvs[k]) for k in i]))

    def stem(self, start, end, r0, r1, sides, height):
        axis = unit(tuple(b - a for a, b in zip(start, end)))
        side = unit((axis[1], -axis[0], 0.0)) if abs(axis[2]) < 0.99 else (1.0, 0.0, 0.0)
        other = (axis[1] * side[2] - axis[2] * side[1], axis[2] * side[0] - axis[0] * side[2], axis[0] * side[1] - axis[1] * side[0])
        ring = []
        for i in range(sides + 1):
            a = i / sides * math.tau
            ring.append(tuple(side[c] * math.cos(a) + other[c] * math.sin(a) for c in range(3)))
        for i in range(sides):
            n0, n1 = ring[i], ring[i + 1]
            low = [tuple(start[c] + n[c] * r0 for c in range(3)) for n in (n0, n1)]
            top = [tuple(end[c] + n[c] * r1 for c in range(3)) for n in (n0, n1)]
            u0, u1 = i / sides, (i + 1) / sides
            self.quad("bark.bmp", [low[0], low[1], top[1], top[0]], [n0, n1, n1, n0],
                      [(u0, 0.0), (u1, 0.0), (u1, height), (u0, height)])

    def card(self, center, middle, size, rnd):
        yaw, tilt = rnd.uniform(0, math.tau), rnd.uniform(-0.6, 0.6)
        right = (math.cos(yaw), math.sin(yaw), 0.0)
        up = (-math.sin(yaw) * math.sin(tilt), math.cos(yaw) * math.sin(tilt), math.cos(tilt))
        corners, uvs = [], [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)]
        for u, v in uvs:
            corners.append(tuple(center[c] + (right[c] * (u - 0.5) + up[c] * (v - 0.5)) * size for c in range(3)))
        normals = [unit(tuple(p[c] - middle[c] + (0.0, 0.0, size * 0.3)[c] for c in range(3))) for p in corners]
        self.quad("leaves.bmp", corners, normals, uvs)

    def save(self, path):
        with open(path, "w") as out:
            out.write('version 1\nnodes\n0 "root" -1\nend\nskeleton\ntime 0\n0 0 0 0 0 0 0\nend\ntriangles\n')
            for texture, verts in self.triangles:
                out.write(texture + "\n")
                for p, n, t in verts:
                    out.write("0 " + " ".join(f"{v:.4f}" for v in (*p, *n, *t)) + "\n")
            out.write("end\n")


def crown(mesh, middle, radius, height, count, size, seed):
    rnd = random.Random(seed)
    for i in range(count):
        # even spread over a ball, most of it near the surface
        z = 1 - 2 * (i + 0.5) / count
        a = i * 2.399963 + rnd.uniform(-0.3, 0.3)
        r = rnd.uniform(0.55, 0.85)
        ring = math.sqrt(1 - z * z)
        center = (middle[0] + math.cos(a) * ring * r * radius, middle[1] + math.sin(a) * ring * r * radius, middle[2] + z * r * height)
        mesh.card(center, middle, size * rnd.uniform(0.85, 1.15), rnd)


def clumps(mesh, middle, radius, height, count, size, cards, seed):
    """A crown of several balls, its outline is less even than one ball."""
    rnd = random.Random(seed)
    for i in range(count):
        a = i * 2.399963
        out = 0.0 if i == 0 else 0.62
        z = 0.55 if i == 0 else rnd.uniform(-0.5, 0.35)
        center = (middle[0] + math.cos(a) * out * radius, middle[1] + math.sin(a) * out * radius, middle[2] + z * height)
        crown(mesh, center, radius * 0.55, height * 0.55, cards, size, seed + i)


def cross(mesh, width, height, quads, texture="leaves.bmp"):
    """Upright quads through the middle, lit like the ground."""
    up = (0.0, 0.0, 1.0)
    for i in range(quads):
        a = i / quads * math.pi
        x, y = math.cos(a) * width / 2, math.sin(a) * width / 2
        mesh.quad(texture, [(-x, -y, -1), (x, y, -1), (x, y, height), (-x, -y, height)], [up] * 4, [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)])


def tree(lod, seed=11, middle=205.0, radius=105, height=95, trunk=10, branches=True):
    mesh = Mesh()
    sides, cards, size = ((8, 90, 0.74), (5, 36, 1.06), (3, 14, 1.57))[lod]
    top = middle + height * 0.45
    mesh.stem((0, 0, -12), (3, 2, top * 0.48), trunk, trunk * 0.7, sides, 2.0)
    mesh.stem((3, 2, top * 0.48), (0, 0, top), trunk * 0.7, 2, sides, 2.0)
    if lod < 2 and branches:
        rnd = random.Random(5)
        for i in range(7 if lod == 0 else 4):
            a, z = i * 2.4, middle - height * 0.9 + i * 14
            end = (math.cos(a) * radius * 0.6, math.sin(a) * radius * 0.6, z + rnd.uniform(35, 55))
            mesh.stem((2, 1, z), end, trunk * 0.32, 1.0, 4 if lod == 0 else 3, 1.0)
    crown(mesh, (0.0, 0.0, middle), radius, height, cards, size * radius, seed)
    return mesh


def birch(lod):
    return tree(lod, 17, 215.0, 72, 120, 6)


def autumn(lod):
    return tree(lod, 29, 190.0, 95, 85, 9)


def conifer(lod):
    mesh = Mesh()
    rnd = random.Random(31)
    sides, layers, count = ((7, 14, 8), (5, 10, 7), (3, 8, 5))[lod]
    mesh.stem((0, 0, -12), (0, 0, 300), 9, 1, sides, 3.0)
    for layer in range(layers):
        t = layer / (layers - 1)
        z, reach = 45 + t * 245, 100 * (1 - t) + 16
        for i in range(count):
            a = i / count * math.tau + layer * 1.1 + rnd.uniform(-0.15, 0.15)
            out, side = (math.cos(a), math.sin(a), 0.0), (-math.sin(a), math.cos(a), 0.0)
            half, drop = reach * (0.5 + 0.12 * lod), reach * 0.5
            normal = unit((out[0] * 0.7, out[1] * 0.7, 0.8))
            for bend in (-0.25, 0.25) if lod == 0 else (0.0,):
                corners = [tuple(out[c] * r + side[c] * w * half + (0, 0, z - drop * r / reach + w * bend * half)[c] for c in range(3))
                           for r, w in ((0, -1), (reach, -1), (reach, 1), (0, 1))]
                mesh.quad("leaves.bmp", corners, [normal] * 4, [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)])
    return mesh


def deadtree(lod):
    mesh = Mesh()
    rnd = random.Random(41)

    def grow(start, direction, length, radius, depth):
        end = tuple(start[c] + direction[c] * length for c in range(3))
        mesh.stem(start, end, radius, radius * 0.6, max(3, (7, 5, 3)[lod] - depth), length / 60)
        if depth < (3, 2, 1)[lod]:
            for i in range(3):
                spread = tuple(direction[c] + rnd.uniform(-0.8, 0.8) for c in range(3))
                grow(end, unit((spread[0], spread[1], abs(spread[2]) * 0.8)), length * rnd.uniform(0.55, 0.75), radius * 0.55, depth + 1)
    grow((0, 0, -12), unit((0.05, 0.02, 1)), 105, 9, 0)
    return mesh


def bush(lod, seed=23, radius=38, height=26):
    mesh = Mesh()
    cards, size = ((34, 1.1), (12, 1.63))[lod]
    crown(mesh, (0.0, 0.0, height), radius, height, cards, size * radius, seed)
    return mesh


def blossom_bush(lod):
    return bush(lod, 37, 32, 36)


def fern(lod):
    mesh = Mesh()
    count = (9, 5)[lod]
    for i in range(count):
        a = i / count * math.tau
        out, side = (math.cos(a), math.sin(a)), (-math.sin(a), math.cos(a))
        points, last = [(0, -1), (17, 21), (36, 17)], None
        if lod == 1:
            points = [(0, -1), (34, 23)]
        for n, (r, z) in enumerate(points):
            w = 12 if lod == 0 else 17
            row = [(out[0] * r + side[0] * k * w, out[1] * r + side[1] * k * w, z) for k in (-1, 1)]
            if last:
                v0, v1 = (n - 1) / (len(points) - 1), n / (len(points) - 1)
                normal = unit((out[0] * 0.3, out[1] * 0.3, 1.0))
                mesh.quad("leaves.bmp", [last[0], last[1], row[1], row[0]], [normal] * 4, [(0.0, v0), (1.0, v0), (1.0, v1), (0.0, v1)])
            last = row
    return mesh


def oak(lod):
    mesh = Mesh()
    sides, count, cards, size = ((9, 8, 24, 58), (5, 7, 11, 80), (3, 5, 5, 115))[lod]
    mesh.stem((0, 0, -12), (0, 0, 105), 20, 13, sides, 2.0)
    if lod < 2:
        for i in range(6):
            a = i * 2.399963
            mesh.stem((0, 0, 75 + i * 8), (math.cos(a) * 95, math.sin(a) * 95, 170 + i % 3 * 18), 8, 1.5, 4 if lod == 0 else 3, 1.5)
    clumps(mesh, (0.0, 0.0, 200.0), 150, 95, count, size, cards, 51)
    return mesh


def pine(lod):
    mesh = Mesh()
    sides, count, cards, size = ((7, 6, 16, 50), (5, 5, 9, 66), (3, 4, 4, 95))[lod]
    mesh.stem((0, 0, -12), (4, -2, 320), 11, 3, sides, 4.0)
    if lod == 0:
        for i in range(5):
            a, z = i * 2.4, 130 + i * 22
            mesh.stem((2, -1, z), (math.cos(a) * 45, math.sin(a) * 45, z + 14), 3, 0.5, 3, 1.0)
    clumps(mesh, (4.0, -2.0, 285.0), 95, 62, count, size, cards, 57)
    return mesh


def poplar(lod):
    mesh = Mesh()
    sides, cards, size = ((7, 90, 52), (5, 36, 76), (3, 15, 112))[lod]
    mesh.stem((0, 0, -12), (0, 0, 250), 9, 2, sides, 3.0)
    crown(mesh, (0.0, 0.0, 205.0), 48, 170, cards, size, 61)
    return mesh


def willow(lod):
    mesh = Mesh()
    rnd = random.Random(67)
    sides, strands, width, top = ((8, 34, 62, 26), (5, 20, 84, 14), (3, 11, 118, 8))[lod]
    mesh.stem((0, 0, -12), (6, 3, 100), 17, 11, sides, 2.0)
    mesh.stem((6, 3, 100), (0, 0, 185), 11, 3, sides, 2.0)
    crown(mesh, (0.0, 0.0, 190.0), 80, 42, top, 74, 67)
    for i in range(strands):
        a = i * 2.399963
        out, side = (math.cos(a), math.sin(a)), (-math.sin(a), math.cos(a))
        r, z = 45 + 75 * ((i * 0.618) % 1.0), rnd.uniform(175, 215)
        drop = rnd.uniform(95, 165)
        x, y = out[0] * r, out[1] * r
        low = [(x + out[0] * 14 + side[0] * k * width / 2, y + out[1] * 14 + side[1] * k * width / 2, z - drop) for k in (-1, 1)]
        high = [(x + side[0] * k * width / 2, y + side[1] * k * width / 2, z) for k in (1, -1)]
        normal = unit((out[0], out[1], 0.5))
        mesh.quad("leaves.bmp", low + high, [normal] * 4, [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)])
    return mesh


def cherry(lod):
    return tree(lod, 71, 165.0, 92, 70, 8)


def apple(lod):
    return tree(lod, 73, 140.0, 82, 62, 8)


def young_tree(lod):
    mesh = Mesh()
    sides, cards, size = ((6, 34, 40), (4, 16, 54), (3, 7, 76))[lod]
    mesh.stem((0, 0, -8), (1, 1, 95), 3.5, 1, sides, 2.0)
    crown(mesh, (0.0, 0.0, 100.0), 38, 48, cards, size, 79)
    return mesh


def bush_large(lod):
    mesh = Mesh()
    count, cards, size = ((5, 18, 36), (4, 7, 56))[lod]
    for i in range(5 if lod == 0 else 3):
        a = i * 2.4
        mesh.stem((0, 0, -6), (math.cos(a) * 30, math.sin(a) * 30, 62), 2.5, 0.8, 3, 1.0)
    clumps(mesh, (0.0, 0.0, 52.0), 62, 42, count, size, cards, 83)
    return mesh


def bush_small(lod):
    return bush(lod, 89, 24, 17)


def juniper(lod):
    mesh = Mesh()
    cards, size = ((40, 30), (14, 46))[lod]
    crown(mesh, (0.0, 0.0, 40.0), 24, 46, cards, size, 97)
    return mesh


def patch(width):
    """Flat on the ground, a little arched: clover and moss."""
    def build(lod):
        mesh = Mesh()
        up = (0.0, 0.0, 1.0)
        for turn, z in ((0.0, 3.5), (1.2, 2.0))[:2 - lod]:
            c, n = math.cos(turn) * width / 2, math.sin(turn) * width / 2
            mesh.quad("leaves.bmp", [(-c + n, -n - c, z), (c + n, n - c, z), (c - n, n + c, z), (-c - n, -n + c, z)],
                      [up] * 4, [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)])
        return mesh
    return build


def tuft(width, height):
    def build(lod):
        mesh = Mesh()
        cross(mesh, width, height, (3, 2)[lod])
        return mesh
    return build


def plants():
    """name, mesh, levels, texture of the leaves, texture of the bark or None"""
    white, yellow, pink = (238, 236, 226), (232, 196, 52), (232, 150, 182)

    def foliage(seed, hue, **kwargs):
        return lambda p: leaves(p, seed, hue, **kwargs)

    def wood(seed, *args):
        return lambda p: bark(p, seed, *args)

    def grass(seed, hue, **kwargs):
        return lambda p: blades(p, seed, hue, **kwargs)

    yield "tree", tree, 3, foliage(3, (96, 138, 52), shape="serrated"), wood(5)
    yield "birch", birch, 3, foliage(6, (134, 160, 62), shape="round", count=520, length=(26, 44), width=(16, 26)), wood(7, (226, 224, 214), 26)
    yield "autumn", autumn, 3, foliage(8, (206, 112, 34), shape="lobed", length=(42, 66), width=(24, 36), count=300), wood(9, (104, 84, 66))
    yield "conifer", conifer, 3, lambda p: needles(p, 10, (58, 98, 58)), wood(11, (112, 78, 56))
    yield "deadtree", deadtree, 3, None, wood(12, (142, 132, 120))
    yield "oak", oak, 3, foliage(31, (82, 122, 46), shape="lobed", length=(40, 62), width=(22, 32), count=360), wood(32, (100, 82, 62))
    yield "pine", pine, 3, lambda p: needles(p, 33, (74, 112, 70)), wood(34, (150, 96, 62))
    yield "poplar", poplar, 3, foliage(35, (112, 150, 54), shape="round", count=480, length=(28, 46), width=(17, 28)), wood(36, (128, 120, 100))
    yield "willow", willow, 3, lambda p: hanging(p, 37, (146, 170, 76)), wood(38, (108, 92, 70))
    yield "cherry", cherry, 3, foliage(39, (92, 128, 60), blossom=pink, blossoms=130, count=200), wood(40, (96, 64, 58), 14)
    yield "appletree", apple, 3, foliage(41, (90, 134, 48), shape="serrated", fruit=(198, 40, 28)), wood(42, (110, 90, 70))
    yield "tree_young", young_tree, 3, foliage(43, (126, 166, 62), shape="serrated", count=300), wood(44, (132, 116, 92))
    yield "bush", bush, 2, foliage(4, (112, 146, 62), shape="serrated"), None
    yield "bush_blossom", blossom_bush, 2, foliage(13, (84, 126, 56), blossom=(226, 126, 168)), None
    yield "bush_large", bush_large, 2, foliage(45, (94, 132, 50), shape="round", count=340, length=(34, 52), width=(24, 34)), wood(46, (112, 92, 70))
    yield "bush_berry", bush_small, 2, foliage(47, (64, 106, 44), count=520, length=(28, 42), width=(13, 20), fruit=(150, 24, 74)), None
    yield "bush_lilac", blossom_bush, 2, foliage(48, (88, 128, 58), blossom=(170, 134, 214), blossoms=70, shape="round"), None
    yield "bush_dry", bush_small, 2, lambda p: twigs(p, 49, (158, 130, 94)), None
    yield "juniper", juniper, 2, lambda p: needles(p, 50, (84, 116, 92)), None
    green = lambda p: pad_texture(p, 70, (62, 118, 52))
    yield "water_lily", lambda lod: lily(lod), 2, green, lambda p: petal_texture(p, (244, 242, 236), (238, 190, 40))
    yield "water_lily_pink", lambda lod: lily(lod, 8, 3), 2, green, lambda p: petal_texture(p, (232, 132, 176), (244, 206, 60))
    yield "water_leaves", lambda lod: lily(lod, 12, 5, 9.0, False), 2, lambda p: pad_texture(p, 71, (84, 132, 48)), None
    yield "duckweed", duckweed, 2, lambda p: duckweed_texture(p, 72, (112, 160, 46)), None
    yield "fern", fern, 2, lambda p: frond(p, 14, (92, 148, 58)), None
    yield "clover", patch(30), 2, lambda p: clover(p, 51, (80, 142, 50), (236, 232, 238)), None
    yield "grass_tall", tuft(34, 34), 2, grass(15, (120, 158, 64), count=62), None
    yield "grass_dry", tuft(30, 28), 2, grass(16, (188, 168, 98), count=48), None
    yield "grass_short", tuft(26, 15), 2, grass(52, (108, 164, 56), count=90, spread=190, lean_by=130, thick=(10, 17)), None
    yield "grass_blue", tuft(28, 26), 2, grass(53, (86, 150, 118), count=70, spread=90, lean_by=250, thick=(9, 15)), None
    yield "grass_seeds", tuft(32, 42), 2, grass(54, (126, 160, 70), count=56, ears=(204, 184, 122), head="loose", every=5), None
    yield "pampas", tuft(52, 76), 2, grass(55, (150, 164, 92), count=80, ears=(236, 228, 206), head="plume", every=9, lean_by=230, heights=(0.4, 0.88)), None
    yield "wheat", tuft(30, 40), 2, grass(56, (206, 174, 82), count=44, ears=(226, 186, 86), head="grain", every=2, spread=200, lean_by=70, thick=(8, 13), heights=(0.6, 0.86)), None
    yield "reed", tuft(38, 72), 2, grass(17, (128, 146, 74), count=34, ears=(110, 72, 40)), None
    meadow = (("red", (204, 38, 30), (40, 30, 30), 4, {}), ("yellow", yellow, (190, 130, 30), 6, {}),
              ("blue", (84, 104, 216), (230, 226, 200), 5, {}), ("white", white, yellow, 8, {}),
              ("violet", (150, 74, 186), yellow, 5, {}))
    special = (("poppy", (218, 40, 26), (34, 22, 30), 5, {"head": "cup", "size": 82, "stems": 7}, 18, 24),
               ("tulip", (230, 90, 150), (240, 210, 90), 5, {"head": "cup", "size": 66, "stems": 6, "tops": (180, 380)}, 14, 18),
               ("daisy", (244, 242, 236), (232, 188, 40), 14, {"head": "daisy", "size": 80}, 16, 14),
               ("cornflower", (70, 100, 224), (120, 60, 160), 12, {"head": "daisy", "size": 62, "stems": 11}, 16, 22),
               ("sunflower", (246, 196, 30), (86, 52, 28), 15, {"head": "sun", "size": 104, "stems": 3, "tops": (170, 300)}, 34, 56),
               ("lavender", (146, 106, 202), (90, 60, 140), 0, {"head": "spike", "size": 76, "stems": 13, "tops": (120, 420)}, 22, 26),
               ("lupin", (86, 92, 214), (60, 60, 140), 0, {"head": "spike", "size": 112, "stems": 6, "tops": (100, 320)}, 26, 38),
               ("bluebell", (112, 128, 232), (60, 60, 140), 0, {"head": "bell", "size": 92, "stems": 7, "tops": (160, 400)}, 16, 20),
               ("dandelion", (238, 238, 232), (150, 130, 80), 0, {"head": "puff", "size": 72, "stems": 7}, 16, 17),
               ("parsley", (242, 242, 228), (200, 200, 160), 0, {"head": "umbel", "size": 74, "stems": 6, "tops": (130, 330)}, 30, 40))
    for n, (name, color, middle, count, kwargs) in enumerate(meadow):
        yield f"flower_{name}", tuft(16, 15), 2, lambda p, a=(20 + n, color, middle, count), k=kwargs: flowers(p, *a, **k), None
    for n, (name, color, middle, count, kwargs, width, height) in enumerate(special):
        yield f"flower_{name}", tuft(width, height), 2, lambda p, a=(60 + n, color, middle, count), k=kwargs: flowers(p, *a, **k), None


def pad_texture(path, seed, hue, blossom=None):
    """A round leaf with its notch, seen from above; the blossom gets the right half."""
    rnd = random.Random(seed)
    img = Image.new("RGB", (512, 512), MASK)
    draw = ImageDraw.Draw(img)
    draw.pieslice((12, 12, 500, 500), 14, 346, fill=tone(hue, 0.82))
    draw.pieslice((34, 34, 478, 478), 16, 344, fill=tone(hue, 1.0))
    for n in range(11):
        a = math.radians(34 + n * 29 + rnd.uniform(-5, 5))
        draw.line((256, 256, 256 + math.cos(a) * 216, 256 + math.sin(a) * 216), fill=tone(hue, 1.25), width=5)
    for _ in range(260):
        x, y = rnd.uniform(60, 450), rnd.uniform(60, 450)
        if img.getpixel((int(x), int(y))) != MASK:
            r = rnd.uniform(2, 7)
            draw.ellipse((x - r, y - r, x + r, y + r), fill=tone(hue, rnd.uniform(0.75, 1.15)))
    save_masked(img, 256, path)


def petal_texture(path, color, middle):
    img = Image.new("RGB", (256, 256), MASK)
    draw = ImageDraw.Draw(img)
    for ring, count, length in ((0, 11, 122), (1, 8, 88), (2, 6, 54)):
        for n in range(count):
            a = n / count * math.tau + ring * 0.4
            side = 0.62 * math.tau / count
            tip = (128 + math.cos(a) * length, 128 + math.sin(a) * length)
            corners = [(128, 128),
                       (128 + math.cos(a - side) * length * 0.7, 128 + math.sin(a - side) * length * 0.7), tip,
                       (128 + math.cos(a + side) * length * 0.7, 128 + math.sin(a + side) * length * 0.7)]
            draw.polygon(corners, fill=tone(color, 0.8 + ring * 0.12), outline=tone(color, 0.62))
    draw.ellipse((108, 108, 148, 148), fill=middle)
    save_masked(img, 128, path)


def flat(mesh, x, y, z, radius, turn, texture="leaves.bmp"):
    """A leaf which lies on the water."""
    c, s = math.cos(turn) * radius, math.sin(turn) * radius
    corners = [(x - c + s, y - s - c, z), (x + c + s, y + s - c, z), (x + c - s, y + s + c, z), (x - c - s, y - s + c, z)]
    mesh.quad(texture, corners, [(0.0, 0.0, 1.0)] * 4, [(0.0, 0.0), (1.0, 0.0), (1.0, 1.0), (0.0, 1.0)])


def lily(lod, seed=5, pads=4, radius=13.0, flower=True):
    rnd = random.Random(seed)
    mesh = Mesh()
    for i in range(pads):
        a = i * 2.399963
        out = 0.0 if i == 0 else radius * rnd.uniform(1.6, 2.2)
        # a little above the water and each on its own height, else they flicker
        flat(mesh, math.cos(a) * out, math.sin(a) * out, 0.5 + i * 0.12, radius * (1.0 if i == 0 else rnd.uniform(0.6, 0.95)), rnd.uniform(0, math.tau))
    if flower:
        # an open cup of petals in the middle
        petals_of, height = (6, 3)[lod], 6.5
        for n in range(petals_of):
            a = n / petals_of * math.pi
            right = (math.cos(a) * 6.0, math.sin(a) * 6.0)
            corners = [(-right[0], -right[1], 1.0), (right[0], right[1], 1.0), (right[0] * 1.3, right[1] * 1.3, height), (-right[0] * 1.3, -right[1] * 1.3, height)]
            mesh.quad("bark.bmp", corners, [(0.0, 0.0, 1.0)] * 4, [(0.1, 0.5), (0.9, 0.5), (1.0, 0.0), (0.0, 0.0)])
        flat(mesh, 0.0, 0.0, 2.5, 7.5, 0.3, "bark.bmp")
    return mesh


def duckweed(lod, seed=9):
    """Many tiny leaves in one picture; it covers the water like a carpet."""
    rnd = random.Random(seed)
    mesh = Mesh()
    for i in range((5, 3)[lod]):
        a = i * 2.399963
        out = 0.0 if i == 0 else rnd.uniform(14, 30)
        flat(mesh, math.cos(a) * out, math.sin(a) * out, 0.3 + i * 0.08, rnd.uniform(11, 17) * (1.0, 1.25)[lod], rnd.uniform(0, math.tau))
    return mesh


def duckweed_texture(path, seed, hue):
    rnd = random.Random(seed)
    img = Image.new("RGB", (256, 256), MASK)
    draw = ImageDraw.Draw(img)
    for _ in range(150):
        a, out = rnd.uniform(0, math.tau), 112 * math.sqrt(rnd.random())
        x, y, r = 128 + math.cos(a) * out, 128 + math.sin(a) * out, rnd.uniform(6, 11)
        draw.ellipse((x - r, y - r * 0.8, x + r, y + r * 0.8), fill=tone(hue, rnd.uniform(0.75, 1.2)), outline=tone(hue, 0.6))
    save_masked(img, 128, path)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--tools", type=Path, required=True, help="folder with pxstudiomdl")
    parser.add_argument("--output", type=Path, default=ROOT / "game_dir/models/foliage")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    tool = args.tools.resolve() / ("pxstudiomdl.exe" if sys.platform == "win32" else "pxstudiomdl")

    for name, build, lods, leaf_texture, bark_texture in plants():
        with tempfile.TemporaryDirectory() as tmp:
            tmp = Path(tmp)
            if leaf_texture:
                leaf_texture(tmp / "leaves.bmp")
            if bark_texture:
                bark_texture(tmp / "bark.bmp")
            masked = '$texrendermode "leaves.bmp" "masked"' if leaf_texture else ""
            if name.startswith("water_lily"):
                masked += '\n$texrendermode "bark.bmp" "masked"'    # the petals
            counts = []
            for lod in range(lods):
                mesh = build(lod)
                mesh.save(tmp / f"lod{lod}.smd")
                counts.append(len(mesh.triangles))
            studios = "\n".join(f'studio "lod{lod}"' for lod in range(lods))
            (tmp / f"{name}.qc").write_text(f'''$modelname "{name}.mdl"
$cd "."
$cdtexture "."
$scale 1.0
{masked}
$bodygroup "studioLOD"
{{
{studios}
}}
$sequence "idle" "lod0" fps 1
''')
            run = subprocess.run([str(tool), f"{name}.qc"], cwd=tmp, capture_output=True, text=True)
            if not (tmp / f"{name}.mdl").exists():
                sys.exit(run.stdout + run.stderr)
            shutil.copy(tmp / f"{name}.mdl", args.output / f"{name}.mdl")
            print(f"{name}.mdl: {' / '.join(map(str, counts))} triangles")


if __name__ == "__main__":
    main()
