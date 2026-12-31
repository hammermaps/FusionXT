---
sidebar_position: 21
---

# Map configuration

A file `maps/<map>.cfg` says what the player has when a map starts. It is read once, when the
player first appears in single player. Loading a save or a level change doesn't apply it again.
In a [cooperative game](cooperative_game.md) every player with new equipment gets it.

```
// lines which start with "/" are comments
startarmor 20
weapon_crowbar
weapon_9mmhandgun
ammo_9mmclip 2
ammo!9mm 150
ammo!hand_grenade 6
deploy weapon_crowbar
```

| Line | Meaning |
| --- | --- |
| `weapon_<name> [count]`, `ammo_<name> [count]` | Gives these entities. |
| `ammo!<type> <number>` | Ammunition by type. `hand_grenade`, `satchel_charge` and `trip_mine` stand for the types with a space in their name. |
| `inventory!<item> [count]` | An inventory item (`templates/inventory.json`). |
| `deploy <weapon>` | The weapon in the hands. |
| `player_template <name>` | A [player template](player_templates.md). |
| `starthealth`, `startarmor`, `maxhealth`, `maxarmor` | Numbers. |
| `nosuit` | The player gets no suit. Without this line a map with a configuration gives the suit. |
| `suitlogon short\|long\|no` | Voice of the suit, `no` by default. |
| `suitlight flashlight\|nvg\|no` | Kind of light: flashlight only, night vision, or none. |
| `item_longjump`, `item_antidote [count]`, `item_radiation [count]`, `item_adrenaline [count]` | Items of the suit. |

Lines which are only used by cooperative games (`sv_`, `mp_`, `npc_` and `nomedkit`) are skipped.

Unnamed [`game_player_settings`](entities/game_player_settings.md) of a map are applied at the same
moment. If the map has a configuration file, only their `target` is fired.
