#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Puts the test maps into one map with a hub.

Every test map stays a sealed area of its own, moved to a free place. Pads in
the hub teleport there, a pad behind the start of each area leads back. Maps
whose settings count for the whole map (weather, 3D sky, the big outdoor ones)
are reached from the hub with a change of level.

usage: make.py [output.map]
"""

import math
import re
import sys
from pathlib import Path

MAPS = Path(__file__).resolve().parent.parent

AREAS = """coop_test decay_test dsp_test dyn_pxwm env_physbox figures_test gravity_artifact ik_test
jigglebone_test light_groups_test map2mdl/map2mdl_test mirror_test parallax_test parent_demo pbr_test
portal_test push_test rope_test round_test skyzone_demo sohl_demo""".split()

LEVELS = "cold_start tram_station foliage_test vegetation_gallery terrain_test weather_test env_sky env_sky_scale".split()

# one of them would count for the whole map, or they belong to the start of a map
DROPPED = {"light_environment", "env_sky", "info_player_start", "info_player_coop", "info_player_deathmatch"}

SPACING = 3072
FLOOR, WALL = "DEV_256_GR_032X", "DEV_064_GR_032X"

FACE = re.compile(r"^\s*\(([^)]*)\)\s*\(([^)]*)\)\s*\(([^)]*)\)\s*(\S+)\s*\[([^\]]*)\]\s*\[([^\]]*)\]\s*(.*)$")


def number(value):
    return "%d" % value if value == int(value) else "%.6f" % value


def vector(values):
    return " ".join(number(v) for v in values)


def read_map(path):
    """List of entities: keys as a list of pairs, brushes as lists of lines."""
    entities = []
    depth = 0
    for line in path.read_text(encoding="latin-1").splitlines():
        text = line.strip()
        if not text or text.startswith("//"):
            continue
        if text == "{":
            depth += 1
            if depth == 1:
                entities.append(([], []))
            elif depth == 2:
                entities[-1][1].append([])
            else:
                entities[-1][1][-1].append(text)
        elif text == "}":
            if depth > 2:
                entities[-1][1][-1].append(text)
            depth -= 1
        elif depth == 1:
            entities[-1][0].append(list(re.match(r'"([^"]*)"\s+"([^"]*)"', text).groups()))
        else:
            entities[-1][1][-1].append(text)
    return entities


def points(entities):
    for keys, brushes in entities:
        for brush in brushes:
            for line in brush:
                face = FACE.match(line)
                if face:
                    for group in face.group(1, 2, 3):
                        yield [float(v) for v in group.split()]


def move_line(line, shift):
    face = FACE.match(line)
    if face:
        moved = [[float(v) + s for v, s in zip(group.split(), shift)] for group in face.group(1, 2, 3)]
        rest = face.group(7).split()	# rotation, scale of both axes, more for some maps
        axes = []
        for i, group in enumerate(face.group(5, 6)):
            x, y, z, offset = (float(v) for v in group.split())
            scale = float(rest[1 + i]) or 1.0
            offset -= (x * shift[0] + y * shift[1] + z * shift[2]) / scale
            axes.append(vector((x, y, z, offset)))
        return " ".join("( %s )" % vector(p) for p in moved) + " %s [ %s ] [ %s ] %s" % (face.group(4), *axes, face.group(7))
    # control points of a patch: ( x y z u v ), the line of its size has three zeros at the end
    if line.startswith("(") and line.count("(") > 1:
        def point(match):
            x, y, z, u, v = (float(n) for n in match.group(1).split())
            return "( %s )" % vector((x + shift[0], y + shift[1], z + shift[2], u, v))
        return re.sub(r"\(\s*((?:-?[\d.]+\s+){4}-?[\d.]+)\s*\)", point, line)
    return line


def rename(entities, prefix):
    """Gives all names of a map a prefix, so two maps can't switch each other."""
    names = {value for keys, _ in entities for key, value in keys if key == "targetname" and value}

    def renamed(text):
        match = re.fullmatch(r"([+\-!<>]?)([^#.(]+)((?:[#.]-?\d+)?)(?:\((.*)\))?", text)
        if not match:
            return text
        sign, name, number_, locus = match.groups()
        if name in names:
            name = prefix + name
        elif locus is None:
            return text
        return sign + name + number_ + ("" if locus is None else "(%s)" % renamed(locus))

    for keys, _ in entities:
        classname = dict(keys).get("classname", "")
        for pair in keys:
            if pair[0] in ("classname", "origin", "angles", "model"):
                continue
            pair[1] = renamed(pair[1])
            if classname.startswith("multi_"):	# their keys are targets
                pair[0] = renamed(pair[0])


def box(low, high, texture):
    x0, y0, z0 = low
    x1, y1, z1 = high
    faces = (((x0, y0, z0), (x0, y1, z0), (x0, y0, z1), "[ 0 1 0 0 ] [ 0 0 -1 0 ]"),
             ((x1, y0, z0), (x1, y0, z1), (x1, y1, z0), "[ 0 1 0 0 ] [ 0 0 -1 0 ]"),
             ((x0, y0, z0), (x0, y0, z1), (x1, y0, z0), "[ 1 0 0 0 ] [ 0 0 -1 0 ]"),
             ((x0, y1, z0), (x1, y1, z0), (x0, y1, z1), "[ 1 0 0 0 ] [ 0 0 -1 0 ]"),
             ((x0, y0, z0), (x1, y0, z0), (x0, y1, z0), "[ 1 0 0 0 ] [ 0 -1 0 0 ]"),
             ((x0, y0, z1), (x0, y1, z1), (x1, y0, z1), "[ 1 0 0 0 ] [ 0 -1 0 0 ]"))
    return ["( %s ) ( %s ) ( %s ) %s %s 0 1 1" % (vector(a), vector(b), vector(c), texture, axes) for a, b, c, axes in faces]


def entity(classname, brushes=(), **keys):
    return ([["classname", classname]] + [[k, str(v)] for k, v in keys.items()], list(brushes))


def around(center, half, texture="AAATRIGGER"):
    return box([c - h for c, h in zip(center, half)], [c + h for c, h in zip(center, half)], texture)


def planes(brushes):
    """Outward planes of the brushes; patches have none."""
    result = []
    for brush in brushes:
        sides = []
        for line in brush:
            face = FACE.match(line)
            if face:
                a, b, c = ([float(v) for v in group.split()] for group in face.group(1, 2, 3))
                u = [a[i] - b[i] for i in range(3)]
                v = [c[i] - b[i] for i in range(3)]
                normal = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
                sides.append((normal, sum(normal[i] * a[i] for i in range(3))))
        if sides:
            result.append(sides)
    return result


def solid(world, point):
    return any(all(sum(n[i] * point[i] for i in range(3)) <= d for n, d in brush) for brush in world)


def way_back(world, start, yaw):
    """A free place for the pad which leads back, behind the start if there is room."""
    for distance in (96, 80, 64):
        for turn in (180, 90, -90, 0):
            angle = math.radians(yaw + turn)
            place = (start[0] + distance * round(math.cos(angle)), start[1] + distance * round(math.sin(angle)), start[2])
            way = [(start[0] + (place[0] - start[0]) * k / 24, start[1] + (place[1] - start[1]) * k / 24, start[2]) for k in range(25)]
            corners = [(place[0] + x, place[1] + y, place[2] + z) for x in (-24, 24) for y in (-24, 24) for z in (-30, 30)]
            if not any(solid(world, point) for point in way + corners):
                return place
    raise SystemExit("no room for the way back at %s" % vector(start))


def pad(index, total):
    """Place of a pad at the walls of the hub and the direction into the room."""
    wall, place = divmod(index, (total + 3) // 4)
    along = -384 + place * (768 // max((total + 3) // 4 - 1, 1))
    return (((along, 480), (0, -1)), ((480, -along), (-1, 0)), ((-along, -480), (0, 1)), ((-480, along), (1, 0)))[wall]


def main():
    output = Path(sys.argv[1] if len(sys.argv) > 1 else "testcenter.map")
    wads = {"develops.wad", "zhlt.wad"}

    world = []
    for low, high in (((-528, -528, -16), (528, 528, 0)), ((-528, -528, 256), (528, 528, 272)),
                      ((-528, -528, 0), (-512, 528, 256)), ((512, -528, 0), (528, 528, 256)),
                      ((-512, -528, 0), (512, -512, 256)), ((-512, 512, 0), (512, 528, 256))):
        world.append(box(low, high, FLOOR if high[2] == 0 else WALL))

    entities = [entity("info_player_start", origin="0 0 40", angles="0 90 0"),
                entity("info_teleport_destination", targetname="hub", origin="0 0 0", angles="0 90 0"),
                entity("light_environment", origin="0 0 200", angles="0 40 0", pitch="-55", _light="255 235 200 200",
                       _diffuse_light="140 160 200 60"),
                entity("item_suit", origin="0 -96 16")]
    for x in (-320, 0, 320):
        for y in (-320, 0, 320):
            entities.append(entity("light", origin="%d %d 224" % (x, y), _light="255 244 230 450"))

    total = len(AREAS) + len(LEVELS)
    cells = [(col, row) for row in (-2, -1, 0, 1, 2) for col in (-2, -1, 0, 1, 2) if (col, row) != (0, 0)]

    for index, name in enumerate(AREAS + LEVELS):
        label = name.rsplit("/", 1)[-1]
        (x, y), (dx, dy) = pad(index, total)
        half = (32 if dy else 16, 16 if dy else 32, 40)

        world.append(box((x - half[0], y - half[1], 0), (x + half[0], y + half[1], 2), "DEV_064_OR_000X" if index >= len(AREAS) else "DEV_064_OR_032X"))
        near = (x + dx * 64, y + dy * 64, 40)
        entities.append(entity("light", origin=vector((x + dx * 32, y + dy * 32, 72)),
                               _light="255 150 60 90" if index >= len(AREAS) else "90 140 255 90"))
        entities.append(entity("game_text", targetname="name_" + label, message=label if index < len(AREAS) else label + " (map change)",
                               x="-1", y="0.7", holdtime="2", fadein="0.1", fadeout="0.3", channel="1", color="255 220 120"))
        entities.append(entity("trigger_multiple", [around(near, (half[0] + 16, half[1] + 16, 40))], target="name_" + label, wait="1"))

        if index >= len(AREAS):
            entities.append(entity("trigger_changelevel", [around((x, y, 40), half)], map=name))
            continue

        entities.append(entity("trigger_teleport", [around((x, y, 40), half)], target="goto_" + label))

        source = read_map(MAPS / (name + ".map"))
        for value in dict(source[0][0]).get("wad", "").split(";"):
            if value:
                wads.add(re.split(r"[/\\]", value)[-1])

        all_points = list(points(source))
        middle = [(min(p[i] for p in all_points) + max(p[i] for p in all_points)) / 2 for i in range(2)]
        col, row = cells[index]
        shift = (round((col * SPACING - middle[0]) / 16) * 16, round((row * SPACING - middle[1]) / 16) * 16, 0)
        rename(source, label + "_")
        walls = planes([[move_line(line, shift) for line in brush] for brush in source[0][1]])

        for keys, brushes in source:
            values = dict(keys)
            if values.get("origin"):
                origin = [float(v) + s for v, s in zip(values["origin"].split(), shift)]
                for pair in keys:
                    if pair[0] == "origin":
                        pair[1] = vector(origin)
            if values.get("classname") == "info_player_start":
                yaw = float(values.get("angles", "0 0 0").split()[1] if "angles" in values else values.get("angle", 0))
                feet = (origin[0], origin[1], origin[2] - 36)
                entities.append(entity("info_teleport_destination", targetname="goto_" + label, origin=vector(feet), angles="0 %s 0" % number(yaw)))
                back = way_back(walls, origin, yaw)
                entities.append(entity("trigger_teleport", [around(back, (24, 24, 36))], target="hub"))
                world.append(around((back[0], back[1], origin[2] - 35), (24, 24, 1), "DEV_064_OR_032X"))
                entities.append(entity("light", origin=vector((back[0], back[1], origin[2] + 40)), _light="90 140 255 60"))
                continue

            moved = [[move_line(line, shift) for line in brush] for brush in brushes]
            if values.get("classname") == "worldspawn":
                world.extend(moved)
            elif values.get("classname") not in DROPPED:
                entities.append((keys, moved))

    spawn = [["classname", "worldspawn"], ["mapversion", "220"], ["message", "Test center"], ["skyname", "cs_dusk"],
             ["maxrange", "16384"], ["_format", "pxwm"], ["wad", ";".join(sorted(wads))]]

    lines = []
    for keys, brushes in [(spawn, world)] + entities:
        lines.append("{")
        lines += ['"%s" "%s"' % tuple(pair) for pair in keys]
        for brush in brushes:
            lines += ["{"] + brush + ["}"]
        lines.append("}")
    output.write_text("\n".join(lines) + "\n", encoding="latin-1")
    print("%s: %d areas, %d map changes, %d entities" % (output, len(AREAS), len(LEVELS), len(entities) + 1))


if __name__ == "__main__":
    main()
