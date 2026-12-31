---
sidebar_position: 5
---
# pxlandscape
A graphical editor for outdoor maps: choose a template, move mountains, lakes and roads with the mouse, look at the result in 3D and compile it, all without starting the game. It uses the landscapes of [pxterrain](pxterrain.md) and the vegetation of [pxfoliage](pxfoliage.md).

The tool needs the .NET 10 runtime. It is in `sdk/pxmaptools/` next to the game directory, `scripts/build_pxmaptools.sh` builds it from source.

```sh
pxlandscape                                  # start the editor
pxlandscape my.landscape.json                # open a saved landscape
pxlandscape --template island --seed 7 --compile
pxlandscape my.landscape.json --render preview.png
```

`--game <dir>` chooses the game directory if the tool does not find it itself.

![The window: top view, 3D preview and settings](../../../static/img/screens/tool_pxlandscape.jpg)

*The window: top view, 3D preview and settings.*

![A rendering of the template "lake valley"](../../../static/img/screens/tool_landscape_render.jpg)

*A rendering of the template "lake valley".*

## Templates
`meadow hills`, `mountains`, `winter peaks`, `forest`, `lake valley`, `island`, `canyon`, `desert mesas` and `volcano`. The seed changes where hills and mountains are; "other seed" tries a new one.

## Editing
The left view shows the map from above, the right one the landscape in 3D (left button turns, right button moves, the wheel zooms).

| Tool | Use |
|------|-----|
| `select` | Drag features, the points of lines and the start of the player. Wheel: size, shift + wheel: height. `Del` removes. |
| `start` | Click where the player starts; the wheel over the start turns the view. |
| `mountain`, `volcano`, `crater`, `mesa`, `flatten` | Click to place one. |
| `range`, `canyon`, `path` | Click the points; the right button or `Enter` ends the line, `Esc` drops it. |

The panel on the right holds the numbers of the selected feature and the list of all features, which are applied from top to bottom. Features for the whole map (noise, ridges, several peaks, border, terraces, smoothing, erosion, a gray picture as heights) are added below the list. Erosion fills hollows with what it takes from the slopes, so a lake belongs behind it.

Below that:
- **Map**: size (4096 to 16384 units; features are scaled with it), size of the cells, sky (day, dusk, overcast), haze and water. With water, "water plants" lets [water lilies or duckweed](../vegetation.md#water-plants) float on it.
- **Ground**: which texture is where, by slope and height, and the vegetation profile and density of each texture.
- **Loose rocks**: their number.

`Ctrl+Z` takes back a change, `Ctrl+S` saves.

## Export
"export .map" writes into `maps/` of the game directory:
- `<name>.map` with landscape, sky walls, water, sunlight, haze and the start of the player,
- `<name>_foliage.json` with the vegetation,
- `<name>.landscape.json` to edit it again.

Missing ground textures (`landscape.wad`, `textures/ls_*`) and the sky (`gfx/env/ls_*`) are painted by the tool. "export + compile" also runs the compilers of `sdk/` and creates a `.pxwm`; then start it with `map <name>`.

The export replaces the `.map` file. Buildings and entities which are added in an editor belong into a copy, or into a base map for `pxterrain build`, which takes the `terrain` part of the project.
