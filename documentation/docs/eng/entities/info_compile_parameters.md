<!-- generated from fusionxt.fgd by scripts/fgd_docs.py, do not edit: write a page by hand instead -->

# info_compile_parameters

Compile Options (a point entity).

## Keys

| Key | Type | Meaning | Default |
| --- | --- | --- | --- |
| `bounce` | integer | Number of radiosity bounces (pxrad, empty = 8) |  |
| `ambient` | string | Ambient world light, R G B 0.0 to 1.0 (pxrad) |  |
| `smooth` | integer | Smoothing threshold in degrees (pxrad, empty = 50) |  |
| `dscale` | string | Direct lighting scale (pxrad, empty = 1) |  |
| `chop` | integer | Chop size 16 - 128 (pxrad, empty = 128) |  |
| `texchop` | integer | Texture light chop size 32 - 128 (pxrad, empty = 32) |  |

## Spawnflags

| Flag | Meaning |
| --- | --- |
| 2 | No clip hulls (pxcsg) |
| 128 | No clip hulls (pxbsp) |
| 512 | Fast VIS (pxvis) |
