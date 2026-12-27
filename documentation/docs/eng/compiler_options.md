---
sidebar_position: 5
description: "Options of the map compilers and worldspawn keys which PrimeXT-GM adds, and the small map tools."
---

# Compiler options

The compilers are `pxcsg`, `pxbsp`, `pxvis` and `pxrad`; `-help` lists all options of each. This page covers what
PrimeXT-GM adds.

## Format and packing

| Option | Tools | Meaning |
|---|---|---|
| `-format pxwm\|bsp30` | pxcsg, pxbsp, pxvis | Format of the result. Only pxcsg needs it, the others take it from the files. Wins over the worldspawn key `_format` |
| `-convert` | pxbsp | write a `.pxwm` from a finished `.bsp`, nothing is compiled |
| `-lz4`, `-nolz4` | pxcsg, pxbsp, pxvis, pxrad | pack the `.bsp` with LZ4 or not; without either the state of the loaded map is kept |

## HDR light (pxrad)

| Option | Meaning |
|---|---|
| `-hdr` | add linear RGB16F light maps, light probes and HDR vertex light; the normal light maps stay |
| `-nohdrprobes` | HDR light maps and vertex light without probes |
| `-hdrprobe-minstep`, `-hdrprobe-maxstep` | finest and coarsest spacing of the probes (32 and 128) |
| `-hdrprobe-rays` | rays per probe (256) |
| `-hdrprobe-budget` | most probes (32768) |
| `-hdrprobe-error` | wanted error, smaller gives more probes (0.15) |

`-hdr` cannot be combined with `-onlylights`, which keeps the HDR data of the map. A full bake without `-hdr` removes it.

## Keys in the map

| Key | On | Meaning |
|---|---|---|
| `_format` | worldspawn | `pxwm` or `bsp30` |
| `_round` | brush entities, `func_detail_round` | turn boxes into round solids, see [round shapes](./round_shapes.md) |
| `_patch_error` | patches | how finely curves are divided in a PXWM map |

## Examples

```sh
# a PXWM map with HDR light
pxcsg -format pxwm mymap && pxbsp mymap && pxvis mymap && pxrad -hdr /full/path/mymap

# a packed BSP30 map
pxcsg -lz4 mymap && pxbsp mymap && pxvis mymap && pxrad mymap
```

Call `pxrad` with the full path of the map, otherwise it finds no models. `-fast` loads no models at all. A map which
uses `SKY` needs `zhlt.wad` in its `wad` list, or the sky and its light stay black.

## Small map tools

| Tool | Meaning |
|---|---|
| [pxlz4](./tools/pxlz4.md) | pack finished maps with LZ4 (`-d` unpacks, `-t` only checks, `-o` writes another file) |
| `pxwmdump map.pxwm` | print what a PXWM file contains |
| `pxwmrun map.pxwm` | load a PXWM map without the game, to check it |

The tools with a window or their own description are listed under [Features](./features.md#tools).
