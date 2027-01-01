# pxpbr

Normal maps and gloss maps (smoothness and occlusion) from color textures, computed by neural networks on the graphics
card (CUDA, else the processor). The models are `PBRify_Remix` of Kim2091 (CC0): put `1x-PBRify_NormalV3.pth`,
`1x-PBRify_RoughnessV2.pth` and `1x-PBRify_Height.pth` of its release into a folder `pbrify` next to the program or
name one with `--weights`.

```sh
scripts/build_pxpbr.sh          # its own build: the libraries for the graphics card are several GB
build/pxpbr/pxpbr textures <folder with .tga> <output folder> [--smoothness 1] [--height] [--cpu]
build/pxpbr/pxpbr models <folder with .mdl> <output folder>
```

It needs about 1 GB of graphics memory. The files are the same ones `pxmaterials` writes (`_norm`, `_gloss`); that
tool guesses the relief from the brightness and needs no graphics card.

Optionen für Höhe und Metall: `--height` (Höhenkarten dazu), `--only-height` (nur Höhenkarten und die Gloss-Karten der
Metalle), `--metal <datei>` (Namen der Metalltexturen, einer je Zeile), `--metalness` (0,85), `--coarse <datei>` (diese Texturen bekommen ein grobes, starkes Relief in der Normalkarte; `scripts/stage_hd.py` nimmt dafür die Metalltexturen, die in den Karten als Boden liegen).
