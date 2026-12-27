# player_weaponstrip

An entity that removes the player's suit and/or weapons.

## Properties

- **`Name`** - Entity name

## Spawnflags

- **`Suit too`** - Removes the suit
- **`Cycler too`** - Removes **weapon_cycler**, if the player has one

:::info Note
All other weapons are removed regardless of the settings for removing the cycler and suit.
:::

## Taking only some weapons

With one of these keys only the named weapons are touched:

| Key | Meaning |
| --- | --- |
| `weapons` | list of class names to take, e.g. `weapon_crowbar weapon_m249` |
| `weapon_...` | one weapon: `0` keep, `1` take, `2` take its ammunition only (clip and reserve) |

Any weapon works, including those of Opposing Force and of `templates/weapons.json`. Reserve ammunition stays with
the player when a weapon is taken. The flag "Suit too" still takes the suit, "Cycler too" has no effect here
(name `weapon_cycler` instead). At most 32 entries.
