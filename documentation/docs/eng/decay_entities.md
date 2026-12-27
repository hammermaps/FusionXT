---
sidebar_position: 31
---

# Half-Life: Decay Entities

| Entity | What it does |
| --- | --- |
| `trigger_bit`, `trigger_bit_counter` | A switch sends its bit (`skin`, 1 to 8) to the counter, which flips it and fires when the bits are those of `triggermask` |
| `env_lensflare` | A glow, switched by use |
| `func_notepad` | Shows its `text` to the player who uses it |
| `item_slave_collar` | Zaps its model with two beams, every 5 seconds while on |
| `item_focusemitter` | Opens when used, fires a beam from `lasertarget` and fires `deploy_target`. Takes 600 damage, explosions count twice, then fires `death_target` |
| `info_emittertarget` | Turns the emitter towards itself and fires its target |

Names of the mod that are entities of the game: `effect_warpball` (`env_warpball`), `trigger_new_hurt` (`trigger_hurt`), `env_elight` (`env_dlight` on the entity `target`; it also lights the world), `env_spritetrain` is the one of Opposing Force the game had already.

The collar and the emitter need the models of the mod: `scripts/stage_extra_mods.sh` copies them from `external/decay`.

Differences to Decay: the note pad has no window of its own and the lens flare is a single glow. `env_mirroredlaser`, `env_lasermirror`, `func_lasermirror`, `func_frame` and `env_rtcamera` are not there; no map of the mod uses them.

## Mirrored laser

`env_mirroredlaser` sends a beam along its angles. An `env_lasermirror` it hits sends it on along the mirror's angles, a `func_lasermirror` brush (or any face with a `reflect*` texture) reflects it by its slope. The beam follows mirrors that move or turn, ends at the first other thing in its way and can do `damage` per second there.

A mirror fires `activated_target` when the beam arrives and `snoozed_target` when it leaves; using a mirror switches it off and on. A mirror with spawnflag 1 ends the beam, spawnflag 2 fires `activated_target` only once. With `globalstate` and `useglobalstatewhen` a global state has to permit `activated_target`.

Different from the mod: the beam is updated all the time instead of only when the laser is used, it does not continue behind walls, and targets are fired once per change.

Test map: `devkit/example_maps/decay_test.map`.
