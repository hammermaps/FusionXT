<!-- generated from fusionxt.fgd by scripts/fgd_docs.py, do not edit: write a page by hand instead -->

# trigger_push

Trigger player push (a brush entity).

## Keys

| Key | Type | Meaning | Default |
| --- | --- | --- | --- |
| `m_iszPushSpeed` | string | Speed factor (value) |  |
| `m_iszPushVel` | string | Push velocity (value) |  |
| `target` | target_destination | Target to Fly |  |
| `master` | target_destination | Master |  |
| `speed` | integer | Speed of push | 40 |

## Spawnflags

| Flag | Meaning |
| --- | --- |
| 1 | Once Only |
| 2 | Start Off |
| 4 | Pushables |
| 8 | Check Angles |
| 16 | All Physics |

## Common keys

It also has the keys of [Targetname](common_keys.md#targetname), [Angles](common_keys.md#angles), [Parent](common_keys.md#parent).

The target of a jump pad has to lie above the trigger. A target below it cannot be reached by a jump, the player is not pushed and the console says so.
