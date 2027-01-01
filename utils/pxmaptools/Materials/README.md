# pxmaterials

Makes the textures of the renderer: DDS with all mip levels, colors in BC7, normal maps in BC5.

```sh
pxmaterials textures <folder with .tga> <output folder> [--strength 1]   # color and <name>_norm.dds
pxmaterials models <folder with .mdl> <output folder> [--strength 1]     # <model>/<texture>_norm.dds
```

The relief of a normal map is guessed from the brightness of the picture. Textures which begin with `{` are cut out
where they are blue, liquids get no normal map, chrome textures of models are skipped. `scripts/stage_hd.py` uses the
tool for the HD packs in `external/`.
