# pxmaptools
C# tools (.NET 10) for making FusionXT maps and game data. Each folder has its own `README.md`.

| Folder | Program | Purpose | Window |
| --- | --- | --- | --- |
| `Core/` | (library) | maps, WAD, PNG, terrain, sky, textures, compilers | |
| `Terrain/` | `pxterrain` | landscape, sky and textures from JSON | no |
| `Map2Mdl/` | `pxmap2mdl` | walkable model from brushes | no |
| `Foliage/` | `pxfoliage` | vegetation profiles with preview | yes |
| `Landscape/` | `pxlandscape` | outdoor maps with mouse | yes |
| `DataEditor/` | `pxdata` | the JSON game data | yes |
| `Launcher/` | `pxlauncher` | one window for the game, the editor and the tools | `--check` |
| `Brush/` | `pxbrush` | brush objects from a picture with a language model | no |
| `Voice/` | `pxvoice` | speech and conversations for NPCs from voice samples (own PyTorch runtime, LM Studio) | yes |

Build: `scripts/build_pxmaptools.sh` -> `build/pxmaptools/`, staged to `mod/sdk/pxmaptools/`. Warnings are errors. A new tool goes into the project list of that script.
