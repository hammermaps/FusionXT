#!/usr/bin/env python3
"""Builds a small door with pxbrush from a generated picture and compiles it.

python3 tests/pxmaptools_brush_test.py --tool build/pxmaptools/pxbrush --compilers build/RelWithDebInfo/fusionxt/devkit --game mod/fusionxt
"""
import argparse, json, pathlib, re, struct, subprocess, tempfile, zlib


def png(path, width, height):
    rows = b"".join(b"\0" + b"".join(bytes((x % 256, y % 256, 90)) for x in range(width)) for y in range(height))
    chunk = lambda name, data: struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))


def part(name, rect, depth, moving, **more):
    return dict(name=name, rect=rect, depth=depth, moving=moving, **more)


parser = argparse.ArgumentParser()
parser.add_argument("--tool", required=True)
parser.add_argument("--compilers", help="with --game: also compile the test map")
parser.add_argument("--game")
args = parser.parse_args()
tool = str(pathlib.Path(args.tool).resolve())

with tempfile.TemporaryDirectory() as temp:
    folder = pathlib.Path(temp)
    png(folder / "door.png", 200, 300)
    recipe = dict(name="testdoor", image="door.png", front_view=[20, 10, 180, 290], height=128,
                  materials={"frame": [20, 10, 40, 60]},
                  parts=[part("left", [20, 10, 40, 290], [0, 16], False, side="frame"),
                         part("right", [160, 10, 180, 290], [0, 16], False, side="frame"),
                         part("leaf", [40, 10, 160, 290], [4, 10], True),
                         part("hinge", [152, 40, 160, 80], [1, 4], True, round="vertical"),
                         dict(name="arm", polygon=[[60, 20], [100, 24], [100, 30], [60, 26]], depth=[2, 4], moving=True)],
                  entity={"class": "func_door_rotating", "hinge": "right", "opens": "front"})
    (folder / "recipe.json").write_text(json.dumps(recipe))
    out = folder / "out"
    subprocess.run([tool, "build", str(folder / "recipe.json"), "--out", str(out)], check=True, capture_output=True)
    text = (out / "testdoor.map").read_text()
    assert "func_door_rotating" in text and "ORIGIN" in text and '"spawnflags" "272"' in text
    for file in ("testdoor.wad", "preview.png", "testdoor_test.map"):
        assert (out / file).stat().st_size > 0, file

    # in the Valve 220 format cross(a - b, c - b) of the three points points out of the brush
    for brush in re.findall(r"\{\n((?:\(.*\n)+)\}", text):
        if "ORIGIN" in brush:
            continue    # written by the shared library, with points far from the box
        faces = [[tuple(map(float, p.split())) for p in re.findall(r"\( ([^)]*) \)", line)] for line in brush.splitlines()]
        points = [p for face in faces for p in face]
        middle = [sum(c) / len(points) for c in zip(*points)]
        for a, b, c in faces:
            u, v = [a[i] - b[i] for i in range(3)], [c[i] - b[i] for i in range(3)]
            normal = (u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0])
            assert sum(normal[i] * (b[i] - middle[i]) for i in range(3)) > 0, "a face is turned inward"

    # what can't be built is refused with a reason
    recipe["parts"][2]["rect"] = [30, 10, 160, 290]
    recipe["parts"][2]["depth"] = [4, 10]
    (folder / "bad.json").write_text(json.dumps(recipe))
    result = subprocess.run([tool, "build", str(folder / "bad.json"), "--out", str(folder / "bad")], capture_output=True, text=True)
    assert result.returncode == 1 and "overlaps" in result.stderr, result.stderr

    if args.compilers and args.game:
        recipe["parts"][2]["rect"] = [40, 10, 160, 290]
        (folder / "recipe.json").write_text(json.dumps(recipe))
        subprocess.run([tool, "build", str(folder / "recipe.json"), "--out", str(out), "--game", args.game, "--compile"], check=True, capture_output=True)
        log = (pathlib.Path(args.game) / "maps/testdoor_test.compile.log").read_text(errors="replace")
        faces = int(re.findall(r"faces=(\d+)", log)[-1])
        assert faces > 20, f"only {faces} faces: the brushes of the object were lost"
print("pxbrush: ok")
