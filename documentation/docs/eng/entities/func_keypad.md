<!-- generated from fusionxt.fgd by scripts/fgd_docs.py, do not edit: write a page by hand instead -->

# func_keypad

Keypad: the player types a code, the right one fires the target (a brush entity).

## Keys

| Key | Type | Meaning | Default |
| --- | --- | --- | --- |
| `code` | string | Code, 1 to 8 digits | 1234 |
| `title` | string | Title over the display |  |
| `fail_target` | target_destination | Fired after a wrong code |  |
| `master` | target_destination | Master (the keypad works only while it is on) |  |

## Spawnflags

| Flag | Meaning |
| --- | --- |
| 1 | Stays open: use fires the target without the code |
| 2 | Once: does nothing after the right code |

## Common keys

It also has the keys of [Targetname](common_keys.md#targetname), [Target](common_keys.md#target), [Parent](common_keys.md#parent), [Reflection](common_keys.md#reflection), [RenderFields](common_keys.md#renderfields), [RenderFxChoices](common_keys.md#renderfxchoices), [ZHLT](common_keys.md#zhlt), [Round](common_keys.md#round).
