---
sidebar_position: 30
---

# Azure Sheep Weapons

The weapons of the mod Azure Sheep. They need its models, sounds and display texts: with a copy of the mod in `external/asheep`, `scripts/stage_extra_mods.sh` (part of `stage_mod.sh`) copies them into the game folder. Without the view model a weapon is not there. The game does not ship these files.

| Weapon | What it is | Slot |
| --- | --- | --- |
| `weapon_barney9mmhg` | The 9mm pistol in the hands of a guard | 2 |
| `weapon_beretta` | Pistol, 15 rounds, more damage (`plr_beretta_bullet`) | 2 |
| `weapon_barney9mmar` | The MP5 in the hands of a guard | 3 |
| `weapon_barneyshotgun` | The shotgun in the hands of a guard | 3 |
| `weapon_9mmm41a` | Rifle with grenade launcher, 50 rounds (`plr_9mmM41A_bullet`, `plr_9mmM41A_grenade`) | 3 |
| `weapon_barneyhandgrenade` | The hand grenade in the hands of a guard | 5 |
| `weapon_poolstick` | A pool cue to hit with (`plr_poolstick`) | 1 |
| `weapon_kmedkit` | Up to 3 treatments of `plr_kmedkit` health. The second attack tells how an ally is doing | 1 |
| `weapon_toad` | Toads, which are thrown like snarks (`monster_toad`: `toad_health`, `toad_dmg_bite`, `toad_dmg_pop`) | 5 |

The four weapons of the guard count as the usual ones: who has the shotgun gets only shells from `weapon_barneyshotgun`, and the other way round.

All except the medkit and the toads are [weapon templates](./weapon_templates.md), so `templates/weapons.json` can change them.

Differences to Azure Sheep: the medkit shows the health of the patient as text, it does not speak it. The pool cue has the blow of the crowbar, without its own animations for every swing.
