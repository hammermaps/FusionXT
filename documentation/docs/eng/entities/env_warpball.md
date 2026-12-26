# env_warpball

Entity for displaying the Xen teleportation effect. It consists of a sprite and two dozen beams, and simulates a teleporter from which hostile NPCs emerge.

## Properties

- **`Name`** - Entity name
- **`Target`** - Name of the entity activated when switched on
- **`Parent`** - Name of the entity to attach to
- **`Beam Radius`** - Radius of the beams, in units
- **`Warp target`** - Name of the object where the effect should appear; defaults to the entity itself
- **`Damage delay`** - Delay before damage is dealt

## Look and sound

Without these keys the usual green effect plays.

| Key | Meaning |
|---|---|
| `model`, `rendercolor`, `renderamt`, `scale`, `framerate` | the sprite of the flash |
| `model2`, `rendercolor2`, `renderamt2`, `scale2`, `framerate2` | a second sprite; what is left out is taken from the first one |
| `beamcolor`, `beamcount` | color and highest number of the beams |
| `amplitude`, `frequency`, `duration` | screen shake (6, 160, 1) |
| `noise1`, `noise2` | own sounds; with `noise1` alone only that one plays |
| `volume`, `soundradius` | volume and range of the sounds |
| `aisound`, `aisound_duration` | what monsters hear: 1 combat, 32 danger |

## Spawnflags

- **`Remove on fire`** - Remove after activation
- **`Kill Center`** - Destroy the teleported object
- **`No screen shake`** (4)
- **`Dynamic light`** (8) - a light in the color of the sprite
- **`No sounds`** (16)

:::info Note
Teleport damage is an invisible sphere with a radius of 300 units that deals 300 HP of damage to all entities except the teleported one.
:::
