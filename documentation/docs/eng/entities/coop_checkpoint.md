<!-- generated from fusionxt.fgd by scripts/fgd_docs.py, do not edit: write a page by hand instead -->

# coop_checkpoint

Coop checkpoint: once reached, the players spawn here (a point entity).

## Keys

| Key | Type | Meaning | Default |
| --- | --- | --- | --- |
| `message` | string | Message (empty = Checkpoint reached) |  |
| `radius` | integer | How near all players have to be, with the flag 'Whole team' | 256 |
| `model` | studio | Sprite or model (empty = glow) |  |
| `scale` | string | Size of the sprite | 0.5 |

## Spawnflags

| Flag | Meaning |
| --- | --- |
| 1 | Only by the use key |
| 2 | Whole team has to be there |
| 4 | Invisible |

## Common keys

It also has the keys of [Targetname](common_keys.md#targetname), [Target](common_keys.md#target), [Angles](common_keys.md#angles).
