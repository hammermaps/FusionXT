# monster_alien_slave

Vortigaunt (a point entity), also `monster_vortigaunt`.

## Keys

| Key | Type | Meaning | Default |
| --- | --- | --- | --- |
| `netname` | string | Squad name | |
| `energy` | integer | Energy for healing and reviving others (a squad leader has it anyway) | 0 |
| `weapons` | choices | What it calls to its side: 2 snarks, 4 headcrabs | 0 |

## Spawnflags

| Flag | Meaning |
| --- | --- |
| 32 | SquadLeader |
| 64 | IgnorePlayer |

## What it can do

- Zapping a living enemy gives it health and energy. With energy it heals hurt Vortigaunts and, on hard, revives dead ones.
- With `weapons` 2 or 4 it calls a snark or a headcrab, one at a time: when it is badly hurt (after looking for cover) or cannot reach
  its enemy. What it calls belongs to its side.
- A friendly one (for example with a template of the class `Player Ally`) with energy charges the suit of a player who stands next to it
  and has less than a quarter of the armour.
- Its hands glow while it charges a zap or calls something.

## Settings

Console variables with the skill level 1 - 3 at the end, for example `sk_islave_coil_attack1`; templates can set them per monster.

| Skill value | Meaning | Default |
| --- | --- | --- |
| `islave_coil_attack` | ring of lightning against an enemy close by or to heal two friends at once; also played by a `scripted_action` with a special attack | 0, off |
| `islave_dmg_coil` | damage of the ring at its centre | 25 / 25 / 38 |
| `islave_arm_boost` | charged claws of a leader and of those with energy | 0, off |
| `islave_boosted_dmg_claw` | damage of a charged claw | 12 / 15 / 15 |
| `vortigaunt_armor_charge` | armour one charge gives, 0: never | 15 |
| `islave_revival` | revives dead Vortigaunts | 0 / 0 / 1 |

## Common keys

It also has the keys of [Monster](common_keys.md#monster), [Target](common_keys.md#target), [Targetname](common_keys.md#targetname), [Reflection](common_keys.md#reflection), [RenderFields](common_keys.md#renderfields), [RenderFxChoices](common_keys.md#renderfxchoices), [Angles](common_keys.md#angles), [Sequence](common_keys.md#sequence).
