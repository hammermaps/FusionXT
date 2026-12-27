---
sidebar_position: 30
---

# Azure Sheep Weapons

The weapons of the mod Azure Sheep. They need its models, sounds and display texts: with a copy of the mod in `external/asheep`, `scripts/stage_extra_mods.sh` (part of `stage_mod.sh`) copies them into the game folder. Without the view model a weapon is not there. The game does not ship these files.

| Weapon | What it is | Slot |
| --- | --- | --- |
| `weapon_beretta` | Pistol, 15 rounds, more damage (`plr_beretta_bullet`) | 2 |
| `weapon_9mmm41a` | Rifle with grenade launcher, 50 rounds (`plr_9mmM41A_bullet`, `plr_9mmM41A_grenade`) | 3 |
| `weapon_poolstick` | A pool cue to hit with (`plr_poolstick`) | 1 |
| `weapon_toad` | Toads, which are thrown like snarks (`monster_toad`: `toad_health`, `toad_dmg_bite`, `toad_dmg_pop`) | 5 |

All except the toads are [weapon templates](./weapon_templates.md), so `templates/weapons.json` can change them.

Weapons of the mod which do what a weapon of the game does are not taken over. Maps of the mod get the usual one:

| Name in the map | Weapon |
| --- | --- |
| `weapon_barney9mmhg` | `weapon_9mmhandgun` |
| `weapon_barney9mmar` | `weapon_9mmAR` |
| `weapon_barneyshotgun` | `weapon_shotgun` |
| `weapon_barneyhandgrenade` | `weapon_handgrenade` |
| `weapon_kmedkit` | `weapon_medkit` |

Difference to Azure Sheep: the pool cue has the blow of the crowbar, without its own animations for every swing.
