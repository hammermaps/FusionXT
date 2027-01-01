---
sidebar_label: pxfoliage
---

# pxfoliage: vegetation editor

`pxfoliage` shows the plants and [vegetation profiles](../vegetation.md) of a game folder, changes them and previews the result without starting the game. It is written in C# (.NET 10, Avalonia) and belongs to the tools in `utils/pxmaptools`. Build it with `scripts/build_pxmaptools.sh`; a staged game has it in `sdk/pxmaptools`.

```sh
sdk/pxmaptools/pxfoliage                      # finds the game folder next to it
pxfoliage --game path/to/fusionxt
```

![Profiles and plants on the left, the preview in the middle, the values of the profile on the right](../../../static/img/screens/tool_pxfoliage.jpg)

*Profiles and plants on the left, the preview in the middle, the values of the profile on the right.*

## Window

- **File**: `scripts/foliage.json`, a preset in `scripts/foliage/` or the file of a map in `maps/`. *New preset* starts one with a copy of the selected profile.
- **Profiles**: grey ones come from `scripts/foliage.json`; copy them into the file to change them. *New*, *Copy* and *Delete* work on the open file.
- **Plants**: every model in `models/foliage/` with a picture, its height and triangles. Click one to see it alone, *Add to profile* puts it into the selected profile.
- **Preview**: the profile on a square area. Left button turns, right button moves, the wheel zooms. *Area* sets the edge length, *Density* multiplies all plants like the `factor` of a texture, without changing the file.
- **Entries** on the right: density, sizes, groups and seed of each plant, included profiles, and which textures get which profile.

Changes are visible at once and written with *Save*. Comment lines at the top of a file stay, comments inside the data are lost. The game reads the files again with `r_foliage_reload`; a new preset file needs a restart of the map.

The tool edits the folder shown in the title. `scripts/stage_mod.sh` replaces the staged `mod/fusionxt`, so copy files which should stay to `game_dir/scripts`, or open `game_dir` with `--game`.

## Preview and game

The plants stand where the same profile would put them on a flat square: the tool uses the generator of the renderer. Lighting is simpler, there is no wind, shadow or weather, and only the most detailed level of a model is drawn.

## Pictures without a window

```sh
pxfoliage --render meadow.png --profile meadow
pxfoliage --render spring.png --file scripts/foliage/spring.json
pxfoliage --render oak.png --model oak
```
