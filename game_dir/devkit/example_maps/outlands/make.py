#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Puts the demo maps of Spirit of Half-Life into one world which is walked through.

spiritdemo lies south of weathdemo, its court on top of the elevator opens into a
path to the canyon. gruntbattledemo is behind the service door beside the start
room of weathdemo. cold_start lies north of the canyon: the closed gate of its store hall below
the facility is open and a long passage leads from there to the start room of
weathdemo. Its sun and sky count for the whole world.

The data of Spirit and Half-Life is not ours: the map is made
on this computer from external/spirit-of-half-life and stays there.

usage: make.py [output.map]    (into <game>/maps)
"""

import importlib.util
import itertools
import math
import random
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
ROCK, DIRT = "-0OUT_RK3", "OUT_DIRT1"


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


def hull(points, texture):
    """A convex brush around points."""
    faces, seen = [], set()
    for a, b, c in itertools.combinations(points, 3):
        u, v = [a[i] - b[i] for i in range(3)], [c[i] - b[i] for i in range(3)]
        n = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
        length = math.sqrt(sum(x * x for x in n))
        if length < 1e-3:
            continue
        n = [x / length for x in n]
        sides = [sum(n[i] * (q[i] - b[i]) for i in range(3)) for q in points]
        if max(sides) > 0.01 and min(sides) < -0.01:
            continue	# the points lie on both sides: not a face
        if max(sides) > 0.01:
            n, a, c = [-x for x in n], c, a	# the normal looks outwards
        key = tuple(round(x, 3) for x in n) + (round(sum(n[i] * b[i] for i in range(3)), 1),)
        if key in seen:
            continue
        seen.add(key)
        axes = "[ 1 0 0 0 ] [ 0 0 -1 0 ]" if abs(n[1]) >= max(abs(n[0]), abs(n[2])) else \
            "[ 0 1 0 0 ] [ 0 0 -1 0 ]" if abs(n[0]) >= abs(n[2]) else "[ 1 0 0 0 ] [ 0 -1 0 0 ]"
        faces.append("( %s ) ( %s ) ( %s ) %s %s 0 1 1" % (tc.vector(a), tc.vector(b), tc.vector(c), texture, axes))
    return faces


def cave_path(court_y):
    """Middle line of the tunnel from the gate of the court to the canyon: places and directions."""
    path = [((-936.0, court_y), (-1.0, 0.0))]
    bend = 144.0
    for step in range(5):	# a quarter circle from west to north
        a = math.radians(step * 22.5)
        path.append(((-960 - bend * math.sin(a), court_y + bend * (1 - math.cos(a))), (-math.cos(a), math.sin(a))))
    y0, y1 = court_y + bend, 224.0
    count = int((y1 - y0) // 72)
    for i in range(1, count + 1):
        f = i / count
        sway = 36 * math.sin(f * math.pi * 4) * math.sin(f * math.pi)	# none at both ends
        path.append(((-1104 + sway, y0 + (y1 - y0) * f), (0.0, 1.0)))
    return path


def cave(path, texture):
    """Rough round walls and a roof along the path; the floor stays flat. Detail brushes: what seals is around."""
    random_ = random.Random(27)
    rings = []
    for (x, y), (dx, dy) in path:
        inner, outer = [], []
        for k in range(9):
            a = math.radians(k * 22.5)
            c, s = math.cos(a), math.sin(a)
            rough = 1 + random_.uniform(-0.17, 0.17) if k not in (0, 8) else 1 + random_.uniform(-0.06, 0.06)
            wide = math.copysign(abs(c) ** 0.7, c) * 88 if k != 4 else 0.0
            high = max(s, 0.0) ** 0.7 * 146
            for ring, factor, extra in ((inner, rough, 0), (outer, 1, 60)):
                side = wide * factor + (extra * c if extra else 0)
                up = high * factor + (extra * s if extra else 0) - 8
                ring.append((round(x - dy * side, 1), round(y + dx * side, 1), round(GROUND + up, 1)))
        rings.append((inner, outer))
    brushes = []
    for (a, A), (b, B) in zip(rings, rings[1:]):
        for k in range(8):
            for tri in ((0, 1, 2), (1, 3, 2)):
                corner = [a[k], a[k + 1], b[k], b[k + 1]]
                behind = [A[k], A[k + 1], B[k], B[k + 1]]
                brushes.append(hull([corner[i] for i in tri] + [behind[i] for i in tri], texture))
    return brushes


def adit(path, entities):
    """The tunnel is an old adit: timber frames with lanterns, rubble and a few things left on the floor."""
    random_ = random.Random(31)
    straight = [p for p, direction in path if direction == (0.0, 1.0)]
    timber = []
    for number, i in enumerate(range(3, len(straight) - 2, 5)):
        x, y = straight[i]
        for side in (-1, 1):
            timber.append(tc.box((x + side * 70 - 5, y - 5, GROUND - 4), (x + side * 70 + 5, y + 5, GROUND + 116), "CS_PLANKS"))
        timber.append(tc.box((x - 82, y - 7, GROUND + 116), (x + 82, y + 7, GROUND + 128), "CS_PLANKS"))
        side = 1 if number % 2 else -1
        lamp = x + side * 58
        timber.append(tc.box((min(lamp, x + side * 65), y - 2, GROUND + 100), (max(lamp, x + side * 65), y + 2, GROUND + 104), "CS_RUST"))
        timber.append(tc.box((lamp - 5, y - 5, GROUND + 86), (lamp + 5, y + 5, GROUND + 100), "CS_LAMPWARM"))
        entities.append(tc.entity("env_glow", origin=tc.vector((lamp - side * 7, y, GROUND + 93)), model="sprites/glow01.spr",
                                  rendermode=3, rendercolor="255 190 110", renderamt=120, scale="0.4"))
        entities.append(tc.entity("light", origin=tc.vector((lamp - side * 18, y, GROUND + 92)), _light="255 176 100 140"))
    for i, side in ((5, 1), (16, -1)):		# crates against the wall
        x, y = straight[i]
        for low, size, shift in ((0, 30, 0), (0, 24, 32), (30, 22, 6)):
            edge = x + side * 72
            timber.append(tc.box((min(edge, edge - side * size), y + shift - size // 2, GROUND + low),
                                 (max(edge, edge - side * size), y + shift + size // 2, GROUND + low + size), "CS_CRATE"))
    entities.append(tc.entity("func_detail", timber))

    def model(name, place, across, scale, flags=0):
        entities.append(tc.entity("env_static", origin=tc.vector((round(place[0] + across), round(place[1]), GROUND)),
                                  model="models/desert_hd/%s.mdl" % name, angles="0 %d 0" % random_.randrange(360),
                                  scale="%.2f" % scale, spawnflags=flags))

    stones = (("small_stones", 0.38), ("pebbles", 0.45), ("shale", 0.33), ("rock_cluster", 0.3))
    for place in straight[1:-1]:
        for side in (-1, 1):
            if random_.random() < 0.6:
                name, scale = random_.choice(stones)
                model(name, (place[0], place[1] + random_.uniform(-30, 30)), side * random_.uniform(56, 76),
                      scale * random_.uniform(0.7, 1.2))
    model("broken_crate", straight[11], 50, 0.5, 64)
    model("canister", straight[21], -52, 0.6, 64)
    model("cow_skull", straight[24], 58, 0.55)


def shortcuts(world, entities, start):
    """A pair of portals over each long way: from the first room to the canyon and back, and from the
    start room of weathdemo to the store hall of cold_start and back."""
    walls = tc.planes(world)

    def floor(x, y, height):
        return tc.floor_below(walls, (x, y, height))

    def destination(name, x, y, height, yaw):
        entities.append(tc.portal_target(name, x, y, floor(x, y, height), yaw))

    def stand(x, y, height, yaw, target):
        foot = (x, y, floor(x, y, height))
        entities.append(tc.portal(foot, yaw, target))
        entities.append(tc.entity("light", origin=tc.vector((x, y, foot[2] + 128)), _light="90 140 255 60"))

    values = dict(start[0])
    origin = [float(v) for v in values["origin"].split()]
    yaw = float(values["angles"].split()[1] if "angles" in values else values.get("angle", 0))
    foot, into = tc.way_back(walls, origin, yaw)
    entities.append(tc.portal(foot, into, "to_canyon"))
    destination("to_start", origin[0], origin[1], origin[2], (into + 180) % 360)	# not back into it
    destination("to_canyon", -1104, 380, GROUND + 40, 90)
    stand(-930, 330, GROUND + 40, 270, "to_start")

    height = GATE[0][2] + COLD[2] + 40
    stand(1850, 1024, height, 90, "to_cold")
    destination("to_cold", 1980, 3200, height, 180)
    stand(1900, 3320, height, 90, "to_weath")	# a crate stands left of it
    destination("to_weath", 1950, 950, height, 180)


def border(axis, at, left, right, floor, high, thick=10, depth=10):
    """A frame in yellow and black where a way ends and another part begins. axis is the one walked
    along (0: x, 1: y), at the place of the frame on it, left and right its sides."""
    def part(across0, across1, z0, z1):
        low, top = [at - depth / 2, across0, z0], [at + depth / 2, across1, z1]
        if axis == 1:
            low[0], low[1], top[0], top[1] = low[1], low[0], top[1], top[0]
        return [line.replace(" 0 1 1", " 0 0.5 0.5") for line in tc.box(low, top, "STRIPES2")]

    return [part(left, left + thick, floor, floor + high), part(right - thick, right, floor, floor + high),
            part(left, right, floor + high - thick, floor + high), part(left, right, floor - 8, floor + 1)]


def boulder(random_, center, size, texture):
    """A rock: the hull of points around a middle, each at its own distance."""
    points = []
    for up in (-0.75, 0.0, 0.75):
        for k in range(5):
            a = math.radians(k * 72 + up * 40 + random_.uniform(-20, 20))
            flat = math.sqrt(1 - up * up)
            reach = random_.uniform(0.7, 1.2)
            points.append(tuple(round(center[i] + size[i] * reach * v, 1)
                                for i, v in enumerate((math.cos(a) * flat, math.sin(a) * flat, up))))
    return hull(points, texture)


def cave_mouth(place, out, texture, seed):
    """Rocks around an opening in a wall, so it looks like the mouth of a cave; out points away from the wall."""
    random_ = random.Random(seed)
    x, y = place
    side = (-out[1], out[0])
    rocks = []

    def rock(across, up, forward, size):
        center = (x + side[0] * across + out[0] * forward, y + side[1] * across + out[1] * forward, GROUND + up)
        rocks.append(boulder(random_, center, (size, size, size * random_.uniform(0.7, 1.0)), texture))

    for k in range(13):		# the frame, two rows deep
        a = math.radians(k * 15)
        c, s = math.cos(a), math.sin(a)
        across = math.copysign(abs(c) ** 0.7, c) * 118
        up = max(s, 0.0) ** 0.7 * 172
        rock(across, up, random_.uniform(-6, 14), random_.uniform(30, 42))
        if k % 2:
            rock(across * 1.25, up * 1.18, random_.uniform(-16, 2), random_.uniform(40, 58))
    for across in (-150, 148):	# fallen rocks at the foot
        rock(across, 10, 34, 34)
        rock(across * 0.82, 0, 56, 15)
    return rocks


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


# cold_start: where it is moved to, and its gate "to the next part" in the store hall
COLD = (-900, 5500, 404)
GATE = ((3024, -2280, -256), (3200, -2136, -124))


def cold_start(output):
    """The site of cold_start, the gate of its store hall open. The staged map has the objects of the prefab
    collection, if stage_local_maps.sh made it."""
    staged = output.parent / "cold_start.map"
    source = tc.read_map(staged if staged.exists() and staged.stat().st_size else HERE.parent / "cold_start.map")
    tc.rename(source, "cold_")
    settings = dict(source[0][0])
    world, entities = [], []
    for keys, brushes in source:
        values = dict(keys)
        classname = values.get("classname")
        # no camera ride when the world starts, and the start is in the Spirit demo
        if classname in ("info_player_start", "trigger_camera", "trigger_auto"):
            continue
        brushes = carve(brushes, *GATE)
        moved = [[tc.move_line(line, COLD) for line in brush] for brush in brushes]
        if values.get("origin"):
            for pair in keys:
                if pair[0] == "origin":
                    pair[1] = tc.vector([float(v) + s for v, s in zip(pair[1].split(), COLD)])
        if classname == "env_airdust":
            keys.append(["targetname", "cold_dust"])	# off until the way to cold_start switches it on
        if classname == "worldspawn":
            world += moved
        else:
            entities.append((keys, moved))
    return world, entities, settings


def passage(world, entities, weath_world):
    """From the start room of weathdemo to the store hall of cold_start."""
    floor, high = GATE[0][2] + COLD[2], GATE[1][2] + COLD[2]
    gate = GATE[0][0] + 16 + COLD[0]
    south, north = GATE[0][1] + COLD[1], GATE[1][1] + COLD[1]
    weath_world[:] = carve(weath_world, (1990, 908, floor), (2160, 1036, high - 4))

    def wall(low, top, texture="CS_CONCWALL"):
        world.append(tc.box(low, top, texture))

    for x0, y0, x1, y1 in ((2044, 884, 2460, 1060), (2284, 1060, 2460, south - 16), (gate, south - 16, 2460, north + 16)):
        wall((x0, y0, floor - 16), (x1, y1, floor), "CS_FLOOR")
        wall((x0, y0, high), (x1, y1, high + 16), "CS_CONC")
    for x0, y0, x1, y1 in ((2044, 884, 2460, 900), (2044, 1044, 2300, 1060), (2444, 900, 2460, north + 16),
                           (2284, 1060, 2300, south), (gate, south - 16, 2300, south), (gate, north, 2444, north + 16)):
        wall((x0, y0, floor), (x1, y1, high))
    for x, y in [(2180, 972)] + [(2372, y) for y in range(972, south, 320)] + [(2372, south + 72), (2220, south + 72)]:
        wall((x - 24, y - 24, high - 6), (x + 24, y + 24, high), "CS_LAMPWARM")
        entities.append(tc.entity("light", origin=tc.vector((x, y, high - 24)), _light="255 214 170 110"))
    # the dust of cold_start only on its side of the passage: on by the hall, off by the start room
    middle = (floor + high) / 2
    for name, state, place in (("dust_on", 1, (2372, south - 320, middle)), ("dust_off", 0, (2372, 1200, middle))):
        entities.append(tc.entity("trigger_relay", targetname=name, target="cold_dust", triggerstate=state,
                                  origin=tc.vector(place)))
        entities.append(tc.entity("trigger_multiple", [tc.around(place, (72, 8, (high - floor) // 2))],
                                  target=name, wait="1"))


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

    # the court opens to the west, a small cave leads from there north into the canyon
    court_y = -1920
    mouth = ((-1194, 60, GROUND), (-1014, 300, GROUND + 148))
    spirit_world = carve(parts["spiritdemo"][0], (-968, court_y - 90, GROUND), (-888, court_y + 90, GROUND + 148))
    weath_world = carve(parts["weathdemo"][0], *mouth)
    west, east, top, end = -1330, -880, GROUND + 224, 192
    wall((west, court_y - 176, GROUND - 32), (-960, -1696, GROUND), DIRT)
    wall((west, -1696, GROUND - 32), (east, end, GROUND), DIRT)
    wall((-1194, end, GROUND - 32), (-1014, 228, GROUND), DIRT)
    wall((west - 16, court_y - 192, GROUND - 32), (west, end, top))
    wall((west, court_y - 192, GROUND), (-944, court_y - 176, top))
    wall((east, -1712, GROUND - 32), (east + 16, end, top))
    wall((-960, -1712, GROUND - 32), (east, -1696, top))
    wall((west - 16, court_y - 192, top), (-944, -1696, top + 16))
    wall((west - 16, -1696, top), (east + 16, end, top + 16))
    world += carve([tc.box((-960, court_y - 176, GROUND - 32), (-944, -1696, top), ROCK)],
                   (-968, court_y - 90, GROUND), (-888, court_y + 90, GROUND + 148))
    world += carve([tc.box((west, end - 24, GROUND - 32), (east, end, top), ROCK)], *mouth)
    entities.append(tc.entity("func_detail", cave_mouth((-896, court_y), (1, 0), ROCK, 5)
                              + cave_mouth((-1104, 208), (0, 1), ROCK, 11)))
    path = cave_path(court_y)
    entities.append(tc.entity("func_detail", cave(path, ROCK)))
    adit(path, entities)
    (x, y), _ = path[3]		# in the bend
    entities.append(tc.entity("light", origin=tc.vector((x, y, GROUND + 100)), _light="255 180 120 150"))

    # behind the service door a passage into the hall of the grunts
    grunt_world = carve(parts["gruntbattledemo"][0], (2288, 68, 82), (2308, 124, 178))
    weath_world = carve(weath_world, (2076, 64, 82), (2160, 128, 178))
    wall((2090, 48, 66), (2300, 144, 82), "DEV_064_GR_032X")
    wall((2090, 48, 82), (2300, 64, 178), "DEV_064_GR_032X")
    wall((2090, 128, 82), (2300, 144, 178), "DEV_064_GR_032X")
    wall((2090, 48, 178), (2300, 144, 194), "DEV_064_GR_032X")

    # the compilers take only "sky..." for sky: without it no light would fall into the canyon
    cold_world, cold_entities, cold = cold_start(output)
    passage(world, entities, weath_world)
    world += [[line.replace(" 3DSKY ", " SKY ") for line in brush] for brush in spirit_world + weath_world + grunt_world]
    world += cold_world
    wads = sorted(wads | {re.split(r"[/\\]", v)[-1] for v in cold["wad"].split(";") if v})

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
            if classname in tc.DROPPED:
                continue
            # one sun for the world, the one of cold_start; the rain of the weather demo only over its canyon
            if classname in ("light_environment", "env_rain", "env_rainmodify"):
                continue
            entities.append((keys, brushes))
    entities.insert(0, start)
    entities += cold_entities
    canyon = tc.box((-1800, 232, GROUND - 4), (1280, 2100, 600), "AAATRIGGER")
    entities.append(tc.entity("func_rainvolume", [canyon], intensity=200))
    for x, y in ((-700, court_y + 60), (-400, court_y - 60), (-100, court_y + 60), (150, court_y - 60)):
        # the court has no light of its own
        entities.append(tc.entity("light", origin=tc.vector((x, y, GROUND + 260)), _light="255 200 140 260"))
    entities.append(tc.entity("light", origin="2200 96 160", _light="255 235 200 100"))

    # both ends of every connection
    hall, high = GATE[0][2] + COLD[2], GATE[1][2] + COLD[2]
    frames = (border(0, -950, court_y - 82, court_y + 82, GROUND, 140, 14, 12)		# the cave
              + border(1, 188, -1186, -1022, GROUND, 140, 14, 12)
              + border(0, 2093, 64, 128, 82, 96, 6, 8) + border(0, 2293, 64, 128, 82, 96, 6, 8)	# to the grunts
              + border(0, 2054, 900, 1044, hall, high - hall)				# to cold_start
              + border(0, GATE[0][0] + 26 + COLD[0], GATE[0][1] + COLD[1], GATE[1][1] + COLD[1], hall, high - hall))
    entities.append(tc.entity("func_detail", frames))
    shortcuts(world, entities, start)

    spawn = [["classname", "worldspawn"], ["mapversion", "220"], ["message", "Outlands"], ["skyname", "cs_dusk"],
             ["maxrange", "16384"], ["startsuit", "1"], ["_format", "pxwm"], ["wad", ";".join(wads)],
             ["fog", cold["fog"]], ["fog_start", cold["fog_start"]], ["sky_sun", cold["sky_sun"]],
             ["fog_height", tc.number(float(cold["fog_height"]) + COLD[2])],
             ["sky_ground", tc.number(float(cold["sky_ground"]) + COLD[2])]]
    lines = []
    for keys, brushes in [(spawn, world)] + entities:
        lines.append("{")
        lines += ['"%s" "%s"' % tuple(pair) for pair in keys]
        for brush in brushes:
            lines += ["{"] + brush + ["}"]
        lines.append("}")
    output.write_text("\n".join(lines) + "\n", encoding="latin-1")
    print("%s: %d brushes, %d entities, %s" % (output, len(world), len(entities) + 1, " ".join(wads)))


if __name__ == "__main__":
    main()
