# trigger_hevcharge

A zone which charges or drains the armor of the suit while a player stands in it. Players without the suit are
not touched.

## Keys

| Key | Meaning |
| --- | --- |
| `amount` | armor per step, negative drains; a number or the name of an entity which gives one ([values](../map_values.md)) |
| `interval` | seconds between the steps, default 0.5 |
| `target` | fired with each step which changes the armor |
| `master` | while locked nothing happens |

The limit is that of the player (see [game_player_settings](game_player_settings.md)), not a fixed 100.

## Flags

| Flag | Meaning |
| --- | --- |
| 2 | start off; firing the entity turns it on and off |
| 4 | the suit does not say the new value |

The value is spoken once after the charging has ended, in single player only and only if the suit may talk
(`suit_sentences`). Sounds: `TriggerHEVCharge.Charge` and `TriggerHEVCharge.Drain` ([sound scripts](../sound_scripts.md)).
The state is ON while the zone works.

The key `frags` of Spirit of Half-Life is read as `amount`.
