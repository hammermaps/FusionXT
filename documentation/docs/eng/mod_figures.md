---
sidebar_position: 32
---

# Figures of Azure Sheep and Half-Life: Decay

The models and sounds are **not** part of FusionXT. `scripts/stage_extra_mods.sh` copies them from your own copy of the
mods into `mod/fusionxt`.

## People

| Class | Model | Notes |
| --- | --- | --- |
| `monster_gordon` | `freeman.mdl` | behaves like `monster_barney`, speaks the sentences `GO_` |
| `monster_hevbarn` | `hev_barney.mdl` | guard in a HEV suit |
| `monster_adrian` | `adrian.mdl` | also kicks at close range |
| `monster_worker` | `gus.mdl` | behaves like `monster_scientist` |

Each has a corpse: the class name with `_dead`.

![Barniel, Kate, the scientist in the wheelchair, Rosenberg and Otis](../../static/img/screens/characters.jpg)

*Barniel, Kate, the scientist in the wheelchair, Rosenberg and Otis. The models are data of the games and mods.*

## Aliens

| Class | Model | Notes |
| --- | --- | --- |
| `monster_zbarney` | `zbarney.mdl` | zombie guard. With `monster_zombie`, `monster_zombie_barney` and `monster_zombie_soldier` there are four zombies |
| `monster_alien_panther` | `panther.mdl` | large, claws and a charged beam, sound scripts `Panther.*` |
| `monster_exp_alien_slave` | `sslave.mdl` | stronger Vortigaunt with violet beams |

## monster_alien_priest (Decay)

An alien controller (same model, sounds and skill values) with white shots and a green head ball, which homes in on the
enemy and ends in a small warpball. It needs `sprites/flare6.spr` of Half-Life.

## monster_alienflyer (Decay)

Flies from `path_corner` to `path_corner`, starting at `target`, and burns what is within 320 units below it. Where the beam passes over the ground it leaves burn marks and
flames which go out after some seconds and hurt who stands in them (visual `AlienFlyer.GroundFire`). A corner with
spawnflag 8 or 16 makes it attack for 2.5 seconds, its `message` is fired on arrival. At the end of the path it stays
there; without a path it goes after its enemy. Spawnflag 64 hides it until it is triggered. On death it falls, explodes
and fires `death_target`. Small arms only hurt it at its weak spots.

Unlike in Decay it steers directly to its goal and does not use the flight model of the Apache.

## Test map

`devkit/example_maps/figures_test.map`: trigger `people`, `corpses`, `zombies`, `aliens`, `flyer` and `priest`.
