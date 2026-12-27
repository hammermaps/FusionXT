---
sidebar_position: 3
description: "PXWM, the map format of PrimeXT-GM for large worlds, and how to compile a map to it."
---

# PXWM maps

PXWM is a second map format next to BSP30. It is meant for large worlds: it has no BSP leaf visibility but cells with
their own visibility, baked light in pages, and data which is loaded while you play. BSP30 maps keep working and keep
their limits.

## Compile a map

Only `pxcsg` has to be told the format, the other tools see it from the files:

```sh
pxcsg -format pxwm mymap
pxbsp mymap
pxvis mymap
pxrad mymap        # give the full path, so that models are found
```

Instead of the option, `"_format" "pxwm"` in worldspawn does the same. The command line wins. Without either the result
is BSP30. Start it with `map mymap` like any other map.

## What differs from BSP30

| | BSP30 | PXWM |
|---|---|---|
| Light styles | 255, 32 switchable lights | 4096 |
| Visibility | leaves | cells |
| Curves (`patchDef2`) | as brushes | finer, solid |
| Lightmaps, textures, geometry | loaded with the map | streamed, with a budget each (`r_lightmap_budget`, `r_texture_budget`, `r_geometry_budget`) |
| Collision | hulls | PhysX meshes, cached |

Both formats are drawn by the same pipeline, so lights, shadows, materials and post effects look alike.

## Large worlds

A test world joined from 103 maps of a campaign has about 320 000 faces and 14 000 entities in one map of 180 MB.
Limits which such a world reaches first: sound channels for ambient sounds and the size of one network packet when very
many entities change at once.

Loading a saved game, joining maps and very large entity counts: see [engine limits](./engine_limits.md).
