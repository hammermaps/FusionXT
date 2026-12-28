#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Puts the test maps into one map with a hall and a corridor.

Every test map stays a sealed area of its own, moved to a free place. Beside the
corridor each has a niche with a portal which shows the area and leads there, and
a board which says what it tests and which entities it uses. A portal behind the
start of each area leads back. Maps whose settings count for the whole map
(weather, 3D sky, the big outdoor ones) are reached with a change of level.

The boards are pictures in testcenter.wad, written next to the map (needs Pillow).

usage: make.py [output.map]    (into <game>/maps, the WAD goes to <game>)
"""

import math
import re
import struct
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

MAPS = Path(__file__).resolve().parent.parent

AREAS = """coop_test decay_test dsp_test dyn_pxwm env_physbox figures_test gravity_artifact ik_test
jigglebone_test light_groups_test map2mdl/map2mdl_test mirror_test parallax_test parent_demo pbr_test
portal_test push_test rope_test round_test skyzone_demo sohl_demo""".split()

LEVELS = "cold_start tram_station foliage_test vegetation_gallery terrain_test weather_test env_sky env_sky_scale".split()

# one of them would count for the whole map, or they belong to the start of a map
DROPPED = {"light_environment", "env_sky", "info_player_start", "info_player_coop", "info_player_deathmatch"}

# what the boards say
ABOUT = {
    "coop_test": "Zwei Spieler: Startpunkte und Koop-Regeln.",
    "decay_test": "Entities aus Half-Life: Decay.",
    "dsp_test": "Raumklang: Hall-Zonen in einem langen Gang.",
    "dyn_pxwm": "Wasser, Lichter und 3D-Himmel im PXWM-Format.",
    "env_physbox": "Physik-Kisten (PhysX).",
    "figures_test": "Figuren aus Azure Sheep und Decay.",
    "gravity_artifact": "Schwerkraft-Artefakt.",
    "ik_test": "Füße auf Treppen (inverse Kinematik).",
    "jigglebone_test": "Wackelknochen an Modellen.",
    "light_groups_test": "Viele Lichter, in Gruppen gezeichnet.",
    "map2mdl_test": "Modelle, die aus Brushes erzeugt sind.",
    "mirror_test": "Spiegel.",
    "parallax_test": "Parallax-Mapping.",
    "parent_demo": "Entities an bewegten Eltern (parent).",
    "pbr_test": "PBR-Materialien.",
    "portal_test": "Portale und Monitore.",
    "push_test": "Schiebbare Kisten als PhysX-Körper, Wasser.",
    "rope_test": "Seile und Kabel.",
    "round_test": "Runde Formen und Patches.",
    "skyzone_demo": "Verschiedene Himmel je Bereich.",
    "sohl_demo": "Funktionen aus Spirit of Half-Life.",
    "cold_start": "Außenbereich, Anlage und Krater.",
    "tram_station": "Bahnstation mit Hängebahn.",
    "foliage_test": "Vegetation im großen Gelände.",
    "vegetation_gallery": "Alle Pflanzen nebeneinander.",
    "terrain_test": "Gelände aus dem Generator.",
    "weather_test": "Regen, Schnee, Nebel und Wolken.",
    "env_sky": "3D-Himmel.",
    "env_sky_scale": "3D-Himmel mit Maßstab und Nebel.",
    "outlands": "Die Spirit-Demos und cold_start als eine Welt, zu Fuß.",
}

# who comes through the portal steps out this much beside the start point of the map
BESIDE = {"rope_test": 96}	# the rope hangs right ahead of its start

CORRIDOR, NICHE, PITCH = 256, 112, 320		# half width, depth and distance of the niches
PORTAL_WIDTH, PORTAL_HEIGHT, PORTAL_CENTER = 96, 112, 56
PORTAL_RANGE = 440	# only the portals at hand are drawn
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


def floor_below(world, start):
    """The floor under a start point, which may stand a bit above it."""
    for drop in range(0, 129):
        if solid(world, (start[0], start[1], start[2] - drop)):
            return start[2] - drop + 1
    return start[2] - 36


def way_back(world, start, yaw):
    """Place of the portal which leads back and the direction into it, behind the start if there is room."""
    floor = floor_below(world, start)
    for distance in (96, 80, 64, 128):
        for turn in (180, 90, -90, 0):
            angle = math.radians(yaw + turn)
            forward = (round(math.cos(angle)), round(math.sin(angle)))
            side = (-forward[1], forward[0])
            test = [(start[0] + forward[0] * a + side[0] * b, start[1] + forward[1] * a + side[1] * b, floor + z)
                    for a in range(0, distance + 9, 8) for b in (-46, -24, 0, 24, 46) for z in (4, 36, 70, 110)]
            if not any(solid(world, point) for point in test):
                return (start[0] + forward[0] * distance, start[1] + forward[1] * distance, floor), (yaw + turn) % 360
    raise SystemExit("no room for the way back at %s" % vector(start))


def portal(foot, yaw, target):
    """A portal which stands at foot and is walked into in the direction yaw."""
    x, y, z = foot
    half, top = PORTAL_WIDTH // 2, z + PORTAL_HEIGHT
    # built for yaw 0, the entity turns around its origin brush
    slab = box((x - 1, y - half, z), (x + 1, y + half, top), "NULL")
    sx, sz = PORTAL_WIDTH / 128, PORTAL_HEIGHT / 128
    slab[0] = "( %s ) ( %s ) ( %s ) PORTAL [ 0 1 0 %s ] [ 0 0 -1 %s ] 0 %s %s" % (
        vector((x - 1, y - half, z)), vector((x - 1, y + half, z)), vector((x - 1, y - half, top)),
        number(-(y - half) / sx), number(top / sz), number(sx), number(sz))
    origin = around((x, y, z + PORTAL_CENTER), (1, 4, 4), "ORIGIN")
    return entity("func_portal", [slab, origin], target=target, angles="0 %s 0" % number(yaw),
                  range=PORTAL_RANGE, effect=1)


def portal_target(name, x, y, floor, yaw):
    """Where a portal leads: who walked into it arrives a bit behind this point."""
    return entity("info_portal_destination", targetname=name, angles="0 %s 0" % number(yaw),
                  origin=vector((x, y, floor + PORTAL_CENTER + 1)))


def board_picture(title, about, names):
    """The picture of a board, 512 x 512."""
    def font(size, bold=False):
        return ImageFont.truetype("/usr/share/fonts/truetype/dejavu/DejaVuSans%s.ttf" % ("-Bold" if bold else ""), size)

    image = Image.new("RGB", (512, 512), (22, 28, 36))
    draw = ImageDraw.Draw(image)
    draw.rectangle((4, 4, 507, 507), outline=(232, 140, 40), width=6)
    size = 46
    while draw.textlength(title, font=font(size, True)) > 468:
        size -= 2
    draw.text((24, 22), title, font=font(size, True), fill=(255, 170, 60))
    y, line = 90, ""
    for word in about.split() + [""]:
        if word and draw.textlength(line + word, font=font(26)) <= 464:
            line += word + " "
            continue
        draw.text((24, y), line, font=font(26), fill=(230, 232, 236))
        y, line = y + 34, word + " "
    y += 12
    draw.line((24, y, 488, y), fill=(90, 100, 116), width=2)
    y += 12
    rows = (500 - y) // 26
    if len(names) > rows * 2:
        names = names[:rows * 2 - 1] + ["und %d weitere" % (len(names) - rows * 2 + 1)]
    for i, text in enumerate(names):
        small = 20
        while draw.textlength(text, font=font(small)) > 228:
            small -= 1
        draw.text((24 + 236 * (i // rows), y + 26 * (i % rows)), text, font=font(small), fill=(150, 205, 255))
    return image


def write_wad(path, pictures):
    """WAD3 with the pictures (name -> image)."""
    lumps = []
    data = bytearray(b"WAD3") + struct.pack("<ii", len(pictures), 0)
    for name, image in pictures.items():
        master = image.quantize(255)
        width, height = image.size
        mips = [master] + [image.resize((width >> m, height >> m)).quantize(palette=master) for m in (1, 2, 3)]
        offsets, offset = [], 40
        for mip in mips:
            offsets.append(offset)
            offset += mip.width * mip.height
        lump = struct.pack("<16s6I", name.encode(), width, height, *offsets)
        lump += b"".join(mip.tobytes() for mip in mips)
        lump += struct.pack("<H", 256) + bytes(master.getpalette()[:768]).ljust(768, b"\0") + b"\0\0"
        lumps.append((len(data), len(lump), name))
        data += lump
    struct.pack_into("<i", data, 8, len(data))
    for offset, size, name in lumps:
        data += struct.pack("<iiibbbb16s", offset, size, size, 0x43, 0, 0, 0, name.encode())
    path.write_bytes(data)


def arena(y0, world, entities):
    """A fight which never ends behind the end of the corridor, watched through a window."""
    def wall(low, high, texture=WALL):
        world.append(box(low, high, texture))

    window, back, side, top = y0 + 192, y0 + 1248, 560, 384
    wall((-CORRIDOR - 16, y0, -16), (CORRIDOR + 16, window, 0), FLOOR)	# the gallery
    wall((-CORRIDOR - 16, y0, 192), (CORRIDOR + 16, window, 208))
    for x in (-1, 1):
        wall((min(x * CORRIDOR, x * (CORRIDOR + 16)), y0 + 16, 0), (max(x * CORRIDOR, x * (CORRIDOR + 16)), window, 192))
        wall((min(x * 96, x * side), window + 16, -16), (max(x * 96, x * side), back, 0), FLOOR)	# both sides of the trench
        wall((min(x * side, x * (side + 16)), window, -144), (max(x * side, x * (side + 16)), back, top))
        for place in (440, 650, 860):		# cover, between the fighters
            wall((x * 224 - 16, y0 + place - 40, 0), (x * 224 + 16, y0 + place + 40, 44), "DEV_064_OR_032X")
    wall((-side, window + 16, -144), (side, back, -128), "DEV_064_OR_000X")
    wall((-side, window, -144), (side, window + 16, 40))		# below the window
    wall((-side, window, 192), (side, window + 16, top))
    wall((-side, window, 40), (-CORRIDOR, window + 16, 192))
    wall((CORRIDOR, window, 40), (side, window + 16, 192))
    wall((-side - 16, back, -144), (side + 16, back + 16, top))
    wall((-side, window, top), (side, back, top + 16), "SKY")
    entities.append(entity("func_wall", [box((-CORRIDOR, window + 6, 40), (CORRIDOR, window + 10, 192), "DEV_064_GR_032X")],
                           rendermode="2", renderamt="0"))	# unseen: beams do not show through glass

    for place in (340, 540, 760, 960):
        entities.append(entity("monster_human_grunt_ally", origin=vector((-300, y0 + place, 4)), angles="0 0 0", invulnerable=1,
                               weapons=1))
    for place, kind in ((340, "monster_alien_grunt"), (540, "monster_alien_slave"), (760, "monster_alien_slave"), (960, "monster_alien_grunt")):
        entities.append(entity(kind, origin=vector((300, y0 + place, 4)), angles="0 180 0", invulnerable=1))

    # arcs of lightning over the trench, each strikes again and again
    for i, place in enumerate((420, 1100)):
        for end, x in (("a", -90), ("b", 90)):
            entities.append(entity("info_landmark", targetname="arc%d%s" % (i, end), origin=vector((x, y0 + place, 180))))
        entities.append(entity("env_beam", origin=vector((0, y0 + place, 180)), LightningStart="arc%da" % i, LightningEnd="arc%db" % i,
                               texture="sprites/laserbeam.spr", life="0.55", StrikeTime="%.1f" % (0.7 + 0.6 * i), BoltWidth="45",
                               NoiseAmplitude="40", renderamt="255", rendercolor="90 160 255", spawnflags=1))

    # explosions in the trench: two managers which start each other
    for i, place in enumerate((600, 900)):
        entities.append(entity("env_explosion", targetname="boom%d" % i, origin=vector((0, y0 + place, -96)), iMagnitude="70", spawnflags=3))
    entities.append(entity("trigger_auto", target="booms_a", delay="3"))
    for name, boom, then in (("booms_a", "boom0", "booms_b"), ("booms_b", "boom1", "booms_a")):
        entities.append(([["classname", "multi_manager"], ["targetname", name], [boom, "1"], [then, "4"]], []))

    fan = [box((-120, y0 + 720 - 12, top - 40), (120, y0 + 720 + 12, top - 32), "DEV_064_OR_032X"),
           box((-12, y0 + 720 - 120, top - 40), (12, y0 + 720 + 120, top - 32), "DEV_064_OR_032X"),
           around((0, y0 + 720, top - 36), (8, 8, 4), "ORIGIN")]
    entities.append(entity("func_rotating", fan, speed="140", spawnflags=1, rendercolor="0 0 0"))

    for place in (300, 720, 1140):
        for x in (-360, 360):
            entities.append(entity("light", origin=vector((x, y0 + place, 280)), _light="255 236 214 260"))
    entities.append(entity("light", origin=vector((0, y0 + 96, 160)), _light="255 244 230 160"))


def entity_names(entities):
    """The classes of a map without the usual ones, with their count."""
    usual = {"worldspawn", "info_player_start", "info_player_coop", "light", "light_spot", "light_environment"}
    counts = {}
    for keys, _ in entities:
        name = dict(keys).get("classname", "")
        if name not in usual:
            counts[name] = counts.get(name, 0) + 1
    return ["%s%s" % (name, " x%d" % count if count > 1 else "") for name, count in sorted(counts.items())]


def board(index, side, y, pictures, image):
    """A board on the wall of the corridor, side 1 is +x."""
    name = "tc_%02d" % index
    pictures[name] = image
    x, half, low, high = side * CORRIDOR, 72, 24, 168
    brush = box((min(x, x - 2 * side), y - half, low), (max(x, x - 2 * side), y + half, high), "NULL")
    face = x - 2 * side
    scale = (high - low) / 512
    corners = ((face, y - half, low), (face, y + half, low), (face, y - half, high))
    if side > 0:	# looking to +x, the right hand is -y
        brush[0] = "( %s ) ( %s ) ( %s ) %s [ 0 -1 0 %s ]" % (*(vector(c) for c in corners), name, number((y + half) / scale))
    else:
        brush[1] = "( %s ) ( %s ) ( %s ) %s [ 0 1 0 %s ]" % (vector(corners[0]), vector(corners[2]), vector(corners[1]),
                                                             name, number(-(y - half) / scale))
    brush[0 if side > 0 else 1] += " [ 0 0 -1 %s ] 0 %s %s" % (number(high / scale), number(scale), number(scale))
    return brush


def main():
    output = Path(sys.argv[1] if len(sys.argv) > 1 else "testcenter.map").resolve()
    wads = {"develops.wad", "zhlt.wad", "testcenter.wad"}
    pictures = {}

    # built by outlands/build.sh from data which is not ours: a niche only if it is there
    levels = LEVELS + (["outlands"] if (output.parent / "outlands.map").exists() else [])
    names = AREAS + levels
    count = (len(names) + 1) // 2
    length = count * PITCH
    outer = CORRIDOR + NICHE + 16
    hall = 640

    world = []
    def wall(low, high, texture=WALL):
        world.append(box(low, high, texture))

    wall((-outer, -hall - 16, -16), (outer, length, 0), FLOOR)
    wall((-outer, -hall - 16, 192), (outer, length, 208))
    wall((-outer, -hall - 16, 0), (outer, -hall, 192))
    for side in (-1, 1):		# the end of the corridor is open to the gallery of the arena
        wall((min(side * CORRIDOR, side * outer), length, 0), (max(side * CORRIDOR, side * outer), length + 16, 192))
    for side in (-1, 1):
        def across(x0, x1, y0, y1, z0, z1, texture=WALL, side=side):
            wall((min(side * x0, side * x1), y0, z0), (max(side * x0, side * x1), y1, z1), texture)

        across(outer - 16, outer, -hall, 0, 0, 192)		# the hall is as wide as the niches go
        across(CORRIDOR, outer, 0, 16, 0, 192)
        previous = 16
        for place in range(count):
            y = place * PITCH + 240
            across(CORRIDOR, CORRIDOR + 16, previous, y - 64, 0, 192)
            across(CORRIDOR, CORRIDOR + 16, y - 64, y + 64, 144, 192)	# above the niche
            across(CORRIDOR + 16, outer - 16, y - 80, y - 64, 0, 192)
            across(CORRIDOR + 16, outer - 16, y + 64, y + 80, 0, 192)
            across(outer - 16, outer, y - 80, y + 80, 0, 192)
            previous = y + 64
        across(CORRIDOR, CORRIDOR + 16, previous, length, 0, 192)

    entities = [entity("info_player_start", origin="0 -480 36", angles="0 90 0"),
                entity("light_environment", origin="0 -320 160", angles="0 40 0", pitch="-55", _light="255 235 200 200",
                       _diffuse_light="140 160 200 60"),
                entity("item_suit", origin="0 -360 16")]
    for y in range(-480, length, PITCH):
        for x in (-128, 128):
            entities.append(entity("light", origin="%d %d 168" % (x, y + 80), _light="255 244 230 220"))

    world.append(board(99, -1, -320, pictures, board_picture("Testzentrum",
        "Jede Nische im Gang führt durch ein Portal in eine Testkarte. Die Tafel daneben sagt, was sie prüft.",
        ["func_portal x%d" % (2 * len(AREAS)), "trigger_changelevel x%d" % len(levels)])))

    arena(length, world, entities)

    cells = [(col, row) for row in (-1, 0, 1, 2, -2, 3) for col in (-1, 1, -2, 2)]

    for index, name in enumerate(names):
        label = name.rsplit("/", 1)[-1]
        side = 1 if index % 2 == 0 else -1	# to the right and to the left of who comes in
        y = index // 2 * PITCH + 240
        out = 0 if side > 0 else 180		# the direction into the niche
        back_wall = side * (outer - 16)
        source = read_map((output.parent if name == "outlands" else MAPS) / (name + ".map"))
        change = index >= len(AREAS)

        world.append(board(index, side, y - PITCH // 2, pictures,
                           board_picture(label, ABOUT[label] + (" (Kartenwechsel)" if change else ""), entity_names(source))))
        entities.append(entity("light", origin=vector((side * (CORRIDOR + 56), y, 128)),
                               _light="255 150 60 90" if change else "90 140 255 90"))

        if change:
            wall((min(back_wall, back_wall - side * 2), y - 48, 0), (max(back_wall, back_wall - side * 2), y + 48, 112), "DEV_064_OR_032X")
            entities.append(entity("trigger_changelevel", [around((back_wall - side * 24, y, 56), (16, 48, 56))], map=name))
            continue

        # room behind it: who hits the wall in the same moment stands still and the portal does not take him
        entities.append(portal((back_wall - side * 28, y, 0), out, "goto_" + label))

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
                ahead = (round(math.cos(math.radians(yaw))), round(math.sin(math.radians(yaw))))
                beside = BESIDE.get(label, 0)
                entities.append(portal_target("goto_" + label, origin[0] + 18 * ahead[0] - beside * ahead[1],
                                              origin[1] + 18 * ahead[1] + beside * ahead[0],
                                              floor_below(walls, origin), yaw))
                foot, into = way_back(walls, origin, yaw)
                entities.append(portal(foot, into, "from_" + label))
                entities.append(portal_target("from_" + label, side * (CORRIDOR - 24), y, 0, (out + 180) % 360))
                entities.append(entity("light", origin=vector((foot[0], foot[1], foot[2] + 128)), _light="90 140 255 60"))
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
    write_wad(output.parent.parent / "testcenter.wad", pictures)
    print("%s: %d areas, %d map changes, %d entities" % (output, len(AREAS), len(levels), len(entities) + 1))


if __name__ == "__main__":
    main()
