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

Names of the mod that are entities of the game: `effect_warpball` (`env_warpball`), `trigger_new_hurt` (`trigger_hurt`), `env_elight` (`env_dlight` on the entity `target`; it also lights the world), `env_spritetrain` (`env_modeltrain` with a glowing sprite).

The collar and the emitter need the models of the mod: `scripts/stage_extra_mods.sh` copies them from `external/decay`.

Differences to Decay: the note pad has no window of its own and the lens flare is a single glow. `env_mirroredlaser`, `env_lasermirror`, `func_lasermirror`, `func_frame` and `env_rtcamera` are not there; no map of the mod uses them.
