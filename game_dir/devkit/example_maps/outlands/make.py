#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Puts the demo maps of Spirit of Half-Life into one world which is walked through.

spiritdemo lies south of weathdemo, its court on top of the elevator opens into a
path to the canyon. gruntbattledemo is behind the service door beside the start
room of weathdemo. The data of Spirit and Half-Life is not ours: the map is made
on this computer from external/spirit-of-half-life and stays there.

usage: make.py [output.map]    (into <game>/maps)
"""

import importlib.util
import itertools
import re
import struct
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[3]


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


tc = load("testcenter", HERE.parent / "testcenter" / "make.py")
spirit = load("spirit_convert", ROOT / "scripts" / "spirit_convert.py")
SOURCES = ROOT / "external" / "spirit-of-half-life" / "Spirit" / "map sources"

# where each map is moved to
PLACES = {"spiritdemo": (0, -2048, -1276), "weathdemo": (0, 0, 0), "gruntbattledemo": (2560, -112, 8)}
LABELS = {"spiritdemo": "spirit", "weathdemo": "weath", "gruntbattledemo": "grunt"}

GROUND = 70		# the floor of the canyon and of the court
ROCK, SKY = "-0OUT_RK3", "SKY"


def corners(brush):
    """Corner points of a brush and for each face how many of them lie on it."""
    sides = []
    for normal, distance in tc.planes([brush])[0]:
        length = sum(n * n for n in normal) ** 0.5
        sides.append(([n / length for n in normal], distance / length))
    found, used = [], [0] * len(sides)
    for (a, p), (b, q), (c, r) in itertools.combinations(sides, 3):
        det = (a[0] * (b[1] * c[2] - b[2] * c[1]) - a[1] * (b[0] * c[2] - b[2] * c[0])
               + a[2] * (b[0] * c[1] - b[1] * c[0]))
        if abs(det) < 1e-6:
            continue
        point = [0.0] * 3
        for i in range(3):
            matrix = [list(a), list(b), list(c)]
            for row, value in zip(matrix, (p, q, r)):
                row[i] = value
            x, y, z = matrix
            point[i] = (x[0] * (y[1] * z[2] - y[2] * z[1]) - x[1] * (y[0] * z[2] - y[2] * z[0])
                        + x[2] * (y[0] * z[1] - y[1] * z[0])) / det
        if all(sum(n[i] * point[i] for i in range(3)) <= d + 0.05 for n, d in sides):
            if not any(max(abs(point[i] - o[i]) for i in range(3)) < 0.05 for o in found):
                found.append(point)
    for index, (normal, distance) in enumerate(sides):
        used[index] = sum(1 for o in found if abs(sum(normal[i] * o[i] for i in range(3)) - distance) < 0.05)
    return found, used


def cut(brush, axis, value, keep_above, texture):
    """The part of a brush on one side of a plane, None if nothing is left."""
    # the face of a box which lies on the plane and looks away from what stays
    low, high = [-8, -8, -8], [8, 8, 8]
    low[axis], high[axis] = (value, value + 16) if keep_above else (value - 16, value)
    face = tc.box(low, high, texture)[2 * axis if keep_above else 2 * axis + 1]
    result = brush + [face]
    found, used = corners(result)
    if len(found) < 4 or any(max(p[i] for p in found) - min(p[i] for p in found) < 0.5 for i in range(3)):
        return None
    return [line for line, count in zip(result, used) if count >= 3]


def carve(brushes, low, high):
    """Takes a box out of the brushes."""
    result = []
    for brush in brushes:
        if not all(tc.FACE.match(line) for line in brush):
            result.append(brush)	# a patch
            continue
        found, _ = corners(brush)
        if not found or any(min(p[i] for p in found) >= high[i] - 0.1 or max(p[i] for p in found) <= low[i] + 0.1
                            for i in range(3)):
            result.append(brush)
            continue
        texture = tc.FACE.match(brush[0]).group(4)
        rest = brush
        for axis in range(3):
            for value, outside_above in ((low[axis], False), (high[axis], True)):
                if rest is None:
                    break
                piece = cut(rest, axis, value, outside_above, texture)
                if piece:
                    result.append(piece)
                rest = cut(rest, axis, value, not outside_above, texture)
    return result


def inside(brush, low, high):
    """The part of a brush within a box, None if it has none."""
    texture = tc.FACE.match(brush[0]).group(4)
    for axis in range(3):
        for value, keep_above in ((low[axis], True), (high[axis], False)):
            brush = brush and cut(brush, axis, value, keep_above, texture)
    return brush


def embedded_wad(name, path):
    """weathdemo takes some textures from a WAD of Spirit which is not shipped; the BSP has them."""
    data = (SOURCES.parent / "maps" / (name + ".bsp")).read_bytes()
    lump, _ = struct.unpack_from("<ii", data, 4 + 8 * 2)
    count, = struct.unpack_from("<i", data, lump)
    body, directory = bytearray(), []
    for offset in struct.unpack_from("<%di" % count, data, lump + 4):
        if offset < 0:
            continue
        label, width, height, first = struct.unpack_from("<16sIII", data, lump + offset)
        if not first:
            continue	# it comes from a WAD we have
        size = (40 + width * height * 85 // 64 + 2 + 768 + 3) & ~3
        directory.append(struct.pack("<iiibbh16s", 12 + len(body), size, size, 0x43, 0, 0, label))
        body += data[lump + offset:lump + offset + size].ljust(size, b"\0")
    path.write_bytes(struct.pack("<4sii", b"WAD3", len(directory), 12 + len(body)) + body + b"".join(directory))


def area(name):
    """The entities of one map as ours, renamed and moved; the brushes of the world apart."""
    source = tc.read_map(SOURCES / (name + ".map"))
    shift, label = PLACES[name], LABELS[name]

    # the converter knows brush entities by their model
    pairs = []
    for index, (keys, brushes) in enumerate(source):
        pairs.append([tuple(pair) for pair in keys] + ([("model", "*%d" % index)] if brushes and index else []))
    entities = [(source[0][0], source[0][1])]
    for converted in spirit.convert(pairs[1:]):
        keys = [list(pair) for pair in converted]
        model = next((v for k, v in keys if k == "model" and v.startswith("*")), None)
        brushes = source[int(model[1:])][1] if model else []
        entities.append(([pair for pair in keys if pair != ["model", model]], brushes))

    tc.rename(entities, label + "_")
    world, result = [], []
    for keys, brushes in entities:
        values = dict(keys)
        moved = [[tc.move_line(line, shift) for line in brush] for brush in brushes]
        if values.get("origin"):
            for pair in keys:
                if pair[0] == "origin":
                    pair[1] = tc.vector([float(v) + s for v, s in zip(pair[1].split(), shift)])
        if values.get("classname") == "worldspawn":
            world += moved
        else:
            result.append((keys, moved))
    wads = {re.split(r"[/\\]", v)[-1].lower() for v in dict(source[0][0]).get("wad", "").split(";") if v}
    return world, result, wads


def main():
    output = Path(sys.argv[1] if len(sys.argv) > 1 else "outlands.map").resolve()
    world, entities, wads = [], [], {"zhlt.wad", "develops.wad"}
    parts = {}
    for name in PLACES:
        parts[name] = area(name)
        wads |= parts[name][2]
    embedded_wad("weathdemo", output.parent.parent / "spirit_extra.wad")
    wads = (wads - {"extra.wad"}) | {"spirit_extra.wad"}

    def wall(low, high, texture=ROCK):
        world.append(tc.box(low, high, texture))

    # the court opens to the west, a path goes from there north into the canyon
    court_y, top = -1920, GROUND + 192
    spirit_world = carve(parts["spiritdemo"][0], (-968, court_y - 64, GROUND), (-888, court_y + 64, GROUND + 128))
    weath_world = carve(parts["weathdemo"][0], (-1200, 60, GROUND), (-1008, 300, top))
    west, east, south, north = -1200, -1008, court_y - 96, 180
    wall((west - 32, south - 32, GROUND - 32), (-960, court_y + 96, GROUND))	# floor of the bend
    wall((west - 32, court_y + 96, GROUND - 32), (east + 32, north + 80, GROUND))
    wall((west - 32, south - 32, GROUND), (west, north + 56, top))
    wall((west, south - 32, GROUND), (-960, south, top))
    wall((east, court_y + 96, GROUND), (east + 32, north + 56, top))
    wall((east + 32, court_y + 96, GROUND), (-960, court_y + 128, top))
    wall((west - 32, south - 32, top), (-960, court_y + 96, top + 16), SKY)
    wall((west - 32, court_y + 96, top), (east + 32, north + 56, top + 16), SKY)

    # behind the service door a passage into the hall of the grunts
    grunt_world = carve(parts["gruntbattledemo"][0], (2288, 68, 82), (2308, 124, 178))
    weath_world = carve(weath_world, (2076, 64, 82), (2160, 128, 178))
    wall((2090, 48, 66), (2300, 144, 82), "DEV_064_GR_032X")
    wall((2090, 48, 82), (2300, 64, 178), "DEV_064_GR_032X")
    wall((2090, 128, 82), (2300, 144, 178), "DEV_064_GR_032X")
    wall((2090, 48, 178), (2300, 144, 194), "DEV_064_GR_032X")

    # the compilers take only "sky..." for sky: without it no light would fall into the canyon
    world += [[line.replace(" 3DSKY ", " SKY ") for line in brush] for brush in spirit_world + weath_world + grunt_world]

    # A gate shuts off the west end of the court. It was slid open: field and end post
    # are moved to the left as a whole, with their picture, into the wall at that end.
    gate_left, slide = court_y - 128, 80
    for keys, brushes in parts["spiritdemo"][1]:
        if dict(keys)["classname"] != "func_wall":
            continue
        moved = []
        for brush in brushes:
            found, _ = corners(brush)
            low = [min(p[i] for p in found) for i in range(3)]
            high = [max(p[i] for p in found) for i in range(3)]
            gate = low[0] >= -712 and high[0] <= -680 and high[1] > gate_left + 24
            if gate:
                brush = [tc.move_line(line, (0, -slide, 0)) for line in brush]
                brush = inside(brush, (-720, gate_left, GROUND - 8), (-672, court_y + 128, GROUND + 224))
            if brush:
                moved.append(brush)
        brushes[:] = moved

    start = None
    for name in PLACES:
        for keys, brushes in parts[name][1]:
            classname = dict(keys)["classname"]
            if classname == "info_player_start":
                if name == "spiritdemo" and start is None:
                    start = (keys, brushes)
                continue
            if classname in tc.DROPPED - {"light_environment"}:
                continue
            if classname == "light_environment":
                # the moon of the weather demo, stronger: our bake is darker than the one of its BSP
                moon = {"_light": "192 200 224 160", "_diffuse_light": "140 160 200 110", "pitch": "-60", "angles": "0 40 0"}
                keys = [pair for pair in keys if pair[0] not in moon] + [list(pair) for pair in moon.items()]
            entities.append((keys, brushes))
    entities.insert(0, start)
    for y in (court_y, -1200, -500):
        entities.append(tc.entity("light", origin=tc.vector((-1104, y, GROUND + 150)), _light="255 170 90 200"))
    for x, y in ((-700, court_y + 60), (-400, court_y - 60), (-100, court_y + 60), (150, court_y - 60)):
        # the court has no light of its own
        entities.append(tc.entity("light", origin=tc.vector((x, y, GROUND + 260)), _light="255 200 140 260"))
    entities.append(tc.entity("light", origin="2200 96 160", _light="255 235 200 100"))

    spawn = [["classname", "worldspawn"], ["mapversion", "220"], ["message", "Outlands"], ["skyname", "cs_dusk"],
             ["maxrange", "16384"], ["startsuit", "1"], ["_format", "pxwm"], ["wad", ";".join(sorted(wads))]]
    lines = []
    for keys, brushes in [(spawn, world)] + entities:
        lines.append("{")
        lines += ['"%s" "%s"' % tuple(pair) for pair in keys]
        for brush in brushes:
            lines += ["{"] + brush + ["}"]
        lines.append("}")
    output.write_text("\n".join(lines) + "\n", encoding="latin-1")
    print("%s: %d brushes, %d entities, %s" % (output, len(world), len(entities) + 1, " ".join(sorted(wads))))


if __name__ == "__main__":
    main()
