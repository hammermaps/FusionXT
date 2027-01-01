---
title: HD Textures and PBR Maps
description: "pxmaterials and pxpbr make DDS textures, normal maps and gloss maps for HD texture packs."
---

# HD Textures and PBR Maps

Two tools turn the color textures of a pack into the files of the renderer (see
[Working with Materials](../working_with_materials.md)): DDS with all mip levels, colors in BC7, normal maps in BC5.

| Tool | Makes | Needs |
| --- | --- | --- |
| `pxmaterials` | color textures, normal maps guessed from the brightness | nothing special |
| `pxpbr` | normal maps and gloss maps (smoothness, occlusion) computed by neural networks | best an NVIDIA card with 4 GB free memory |

```sh
scripts/build_pxmaptools.sh    # pxmaterials
scripts/build_pxpbr.sh         # pxpbr; downloads several GB of libraries and the PBRify models (CC0)

build/pxmaptools/pxmaterials textures <folder with .tga> <output>
build/pxpbr/pxpbr textures <folder with .tga> <output> [--smoothness 1] [--height] [--only-height] [--metal names.txt] [--coarse names.txt]
build/pxpbr/pxpbr models <folder with .mdl> <output>
```

The networks are those of [PBRify_Remix](https://github.com/Kim2091/PBRify_Remix); `pxpbr` runs them in C# with
TorchSharp. The maps are estimates: look at them in the game.

`scripts/stage_hd.py` installs HD packs which lie in `external/` with both tools; the results are kept in
`build/hd_textures`. In the game `fs_mount_hd 1` switches them on. The packs are works of others and are not part of
this project.

`--metal` takes a list of texture names which become metallic; painted, rusty and dark places of them stay as they are.
`stage_hd.py` fills the list from `sound/materials.txt` of Half-Life (metal, vent, grating) and from the names.

## Figures

From the Extended High Definition Pack `stage_hd.py` takes those figures which the other pack lacks or has with
frozen animations. Models which would lose sequences, script events, body parts or skins are not taken.

## Depth

World textures get height maps (`_hmap`) too, and the renderer shows them with parallax (`gl_parallax 2`, the default).
A material may set the depth with `reliefScale`; without a value `r_relief_default` (0.06) applies, 0 switches it off
for such textures.

Metal textures which lie on floors get a coarse, strong relief in their normal map (`--coarse`), so that plates and joints can be seen while walking; `scripts/stage_hd.py` finds them in the installed maps. Original maps show it in the baked light with `r_baked_relief 1` (the default).

## Own textures

Files in `external/custom_hd/textures/` (`<name>.dds`, `_norm`, `_gloss`, `_hmap`) replace the converted textures of the same name; `scripts/stage_hd.py` links them into the HD folders at the end. The folder is not part of the repository.
