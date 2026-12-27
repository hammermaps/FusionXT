# pxterrain
Makes landscapes, skies and textures from JSON; no window.

```sh
pxterrain build <terrain.json> <base.map> <out.map>
pxterrain heights <terrain.json> <out.csv>
pxterrain image <terrain.json> <out.png>
pxterrain sky <sky.json> <folder> <name>
pxterrain textures <textures.json> <folder> <out.wad> [<out.mat>]
```
Textures of `"kind": "image"` take `file`, `normalFile` and `greenUp` (finished pictures instead of painted ones).
Code: `Program.cs`, the work is in `../Core`. Test: `python3 tests/pxmaptools_terrain_test.py --tool build/pxmaptools/pxterrain`.
Docs: `documentation/docs/eng/tools/pxterrain.md`. Example: `cold_start/build.sh [all]`.
