<!-- generated from fusionxt.fgd by scripts/fgd_docs.py, do not edit: write a page by hand instead -->

# game_objective

Mission objective in the HUD (a point entity).

## Keys

| Key | Type | Meaning | Default |
| --- | --- | --- | --- |
| `netname` | string | Name of the objective |  |
| `message` | string | Text or name of a text |  |
| `action` | choices | Action: 0 = Show, 1 = Done, 2 = Failed, 3 = Remove | 0 |
| `marker` | target_destination | Entity to point at |  |

## Spawnflags

| Flag | Meaning |
| --- | --- |
| 1 | Repeatable |
| 2 | No sound |

## Common keys

It also has the keys of [Targetname](common_keys.md#targetname).
