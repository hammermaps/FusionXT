---
sidebar_position: 29
title: All Monsters
description: "Every monster of FusionXT with a picture, where it comes from and what changed."
---

# All Monsters

80 kinds of monsters and people, in the running game. Corpses (`..._dead`), the versions which come down on a rope
(`..._repel`) and second names of the same class are not listed. The models are data of the games and mods and are **not**
part of this project.

## What changed for all monsters

- One game library holds the monsters of all sources below, they can meet in one map.
- [Keys of monsters](monster_keys.md): difficulty, side (`is_player_ally`, `classify`), invulnerability, senses, gibs, wandering.
- [Entity templates](entity_templates.md) change health, look, sounds and skill values of single monsters.
- Skill values of each monster are in [one list](skill_values.md).
- The [soldier AI](soldier_ai.md) adds squads, light and dark, sideways movement, lamps and a team which takes orders.

## Half-Life

The monsters of the original game. What applies to all of them is listed [above](#what-changed-for-all-monsters).

| Picture | Monster |
| --- | --- |
| ![monster_barney](../../static/img/monsters/barney.jpg) | [`monster_barney`](entities/monster_barney.md)<br/>Guard. Friendly. Follows the player; new: with `ai_follow_trail` along the way the player took ([soldier AI](soldier_ai.md)). |
| ![monster_scientist](../../static/img/monsters/scientist.jpg) | [`monster_scientist`](entities/monster_scientist.md)<br/>Scientist who heals. Friendly. Follows the player; new: with `ai_follow_trail` along the way the player took ([soldier AI](soldier_ai.md)). |
| ![monster_sitting_scientist](../../static/img/monsters/sitting_scientist.jpg) | [`monster_sitting_scientist`](entities/monster_sitting_scientist.md)<br/>Scientist on a chair. |
| ![monster_gman](../../static/img/monsters/gman.jpg) | [`monster_gman`](entities/monster_gman.md)<br/>The man with the briefcase. |
| ![monster_human_grunt](../../static/img/monsters/human_grunt.jpg) | [`monster_human_grunt`](entities/monster_human_grunt.md)<br/>Soldier. New with `ai_hybrid`: takes cover by decision, works as a squad, searches, lays traps ([soldier AI](soldier_ai.md)). |
| ![monster_human_assassin](../../static/img/monsters/human_assassin.jpg) | [`monster_human_assassin`](entities/monster_human_assassin.md)<br/>Fast assassin with a silenced pistol. |
| ![monster_zombie](../../static/img/monsters/zombie.jpg) | [`monster_zombie`](entities/monster_zombie.md)<br/>Claws at close range. |
| ![monster_headcrab](../../static/img/monsters/headcrab.jpg) | [`monster_headcrab`](entities/monster_headcrab.md)<br/>Leaps at its enemy. |
| ![monster_babycrab](../../static/img/monsters/babycrab.jpg) | [`monster_babycrab`](entities/monster_babycrab.md)<br/>Young headcrab. |
| ![monster_houndeye](../../static/img/monsters/houndeye.jpg) | [`monster_houndeye`](entities/monster_houndeye.md)<br/>Sonic attack. The wave now shakes view and hearing of the player. |
| ![monster_bullchicken](../../static/img/monsters/bullchicken.jpg) | [`monster_bullchicken`](entities/monster_bullchicken.md)<br/>Spits acid, bites and whips. |
| ![monster_barnacle](../../static/img/monsters/barnacle.jpg) | [`monster_barnacle`](entities/monster_barnacle.md)<br/>Hangs from the ceiling. New: `harmless 1` holds its prey without killing; a caught teammate is rescued by the team. |
| ![monster_alien_slave](../../static/img/monsters/alien_slave.jpg) | [`monster_alien_slave`](entities/monster_alien_slave.md)<br/>Vortigaunt. Shares the energy it takes with others; with `ai_aliens` it dodges and uses cover. |
| ![monster_alien_grunt](../../static/img/monsters/alien_grunt.jpg) | [`monster_alien_grunt`](entities/monster_alien_grunt.md)<br/>Alien soldier with a hornet gun. With `ai_aliens` it advances and its punch throws the player back. |
| ![monster_alien_controller](../../static/img/monsters/alien_controller.jpg) | [`monster_alien_controller`](entities/monster_alien_controller.md)<br/>Flying controller with energy balls. |
| ![monster_cockroach](../../static/img/monsters/cockroach.jpg) | [`monster_cockroach`](entities/monster_cockroach.md)<br/>Harmless. |
| ![monster_rat](../../static/img/monsters/rat.jpg) | [`monster_rat`](entities/monster_rat.md)<br/>Harmless. |
| ![monster_leech](../../static/img/monsters/leech.jpg) | [`monster_leech`](entities/monster_leech.md)<br/>Bites in water. |
| ![monster_ichthyosaur](../../static/img/monsters/ichthyosaur.jpg) | [`monster_ichthyosaur`](entities/monster_ichthyosaur.md)<br/>Large water predator. |
| ![monster_bloater](../../static/img/monsters/bloater.jpg) | [`monster_bloater`](entities/monster_bloater.md)<br/>Floating bag, unused by the original maps. |
| ![monster_snark](../../static/img/monsters/snark.jpg) | [`monster_snark`](entities/monster_snark.md)<br/>The small biter of the squeak grenade. |
| ![monster_turret](../../static/img/monsters/turret.jpg) | [`monster_turret`](entities/monster_turret.md)<br/>Large turret. |
| ![monster_miniturret](../../static/img/monsters/miniturret.jpg) | [`monster_miniturret`](entities/monster_miniturret.md)<br/>Small turret. |
| ![monster_sentry](../../static/img/monsters/sentry.jpg) | [`monster_sentry`](entities/monster_sentry.md)<br/>Tripod gun. The engineer of the team can build them. |
| ![monster_apache](../../static/img/monsters/apache.jpg) | [`monster_apache`](entities/monster_apache.md)<br/>Attack helicopter. |
| ![monster_osprey](../../static/img/monsters/osprey.jpg) | [`monster_osprey`](entities/monster_osprey.md)<br/>Transport which lets soldiers down on ropes. |
| ![monster_bigmomma](../../static/img/monsters/bigmomma.jpg) | [`monster_bigmomma`](entities/monster_bigmomma.md)<br/>Lays headcrabs. |
| ![monster_gargantua](../../static/img/monsters/gargantua.jpg) | [`monster_gargantua`](entities/monster_gargantua.md)<br/>Flames and a stomp; the stomp shakes the player. |
| ![monster_nihilanth](../../static/img/monsters/nihilanth.jpg) | [`monster_nihilanth`](entities/monster_nihilanth.md)<br/>The last enemy of Half-Life. |
| ![monster_tentacle](../../static/img/monsters/tentacle.jpg) | [`monster_tentacle`](entities/monster_tentacle.md)<br/>The three tentacles of the silo. |

## Opposing Force

The code is part of FusionXT, models and sounds come from your own copy of the game. Details: [Monsters of Opposing Force](opposing_force_monsters.md).

| Picture | Monster |
| --- | --- |
| ![monster_human_grunt_ally](../../static/img/monsters/human_grunt_ally.jpg) | [`monster_human_grunt_ally`](entities/monster_human_grunt_ally.md)<br/>Allied soldier. Fights with the squad AI of `ai_hybrid` on the side of the player, follows and takes orders ([soldier AI](soldier_ai.md)). |
| ![monster_human_medic_ally](../../static/img/monsters/human_medic_ally.jpg) | [`monster_human_medic_ally`](entities/monster_human_medic_ally.md)<br/>Medic who heals player and allies; with `ai_team_revive` also gets a fallen teammate up. |
| ![monster_human_torch_ally](../../static/img/monsters/human_torch_ally.jpg) | [`monster_human_torch_ally`](entities/monster_human_torch_ally.md)<br/>Engineer with a blow torch. New: builds sentry guns from scrap. |
| ![monster_otis](../../static/img/monsters/otis.jpg) | [`monster_otis`](entities/monster_otis.md)<br/>Guard with a Desert Eagle. |
| ![monster_recruit](../../static/img/monsters/recruit.jpg) | [`monster_recruit`](entities/monster_recruit.md)<br/>Recruit without weapon. |
| ![monster_drillsergeant](../../static/img/monsters/drillsergeant.jpg) | [`monster_drillsergeant`](entities/monster_drillsergeant.md)<br/>Drill sergeant. |
| ![monster_cleansuit_scientist](../../static/img/monsters/cleansuit_scientist.jpg) | [`monster_cleansuit_scientist`](entities/monster_cleansuit_scientist.md)<br/>Scientist in a clean suit, does not heal. |
| ![monster_sitting_cleansuit_scientist](../../static/img/monsters/sitting_cleansuit_scientist.jpg) | [`monster_sitting_cleansuit_scientist`](entities/monster_sitting_cleansuit_scientist.md)<br/>The same on a chair. |
| ![monster_male_assassin](../../static/img/monsters/male_assassin.jpg) | [`monster_male_assassin`](entities/monster_male_assassin.md)<br/>Silent Black Ops soldier. |
| ![monster_blkop_apache](../../static/img/monsters/blkop_apache.jpg) | [`monster_blkop_apache`](entities/monster_blkop_apache.md)<br/>Helicopter of the Black Ops. |
| ![monster_zombie_barney](../../static/img/monsters/zombie_barney.jpg) | [`monster_zombie_barney`](entities/monster_zombie_barney.md)<br/>Zombie guard. |
| ![monster_zombie_soldier](../../static/img/monsters/zombie_soldier.jpg) | [`monster_zombie_soldier`](entities/monster_zombie_soldier.md)<br/>Zombie soldier. |
| ![monster_gonome](../../static/img/monsters/gonome.jpg) | [`monster_gonome`](entities/monster_gonome.md)<br/>Throws its guts, claws and bites. |
| ![monster_pitdrone](../../static/img/monsters/pitdrone.jpg) | [`monster_pitdrone`](entities/monster_pitdrone.md)<br/>Shoots spikes, then reloads. |
| ![monster_shocktrooper](../../static/img/monsters/shocktrooper.jpg) | [`monster_shocktrooper`](entities/monster_shocktrooper.md)<br/>Soldier of Race X with a shock rifle and spores. |
| ![monster_shockroach](../../static/img/monsters/shockroach.jpg) | [`monster_shockroach`](entities/monster_shockroach.md)<br/>The living shock rifle. |
| ![monster_alien_voltigore](../../static/img/monsters/alien_voltigore.jpg) | [`monster_alien_voltigore`](entities/monster_alien_voltigore.md)<br/>Throws balls of lightning. |
| ![monster_alien_babyvoltigore](../../static/img/monsters/alien_babyvoltigore.jpg) | [`monster_alien_babyvoltigore`](entities/monster_alien_babyvoltigore.md)<br/>Young voltigore. |
| ![monster_penguin](../../static/img/monsters/penguin.jpg) | [`monster_penguin`](entities/monster_penguin.md)<br/>The penguin grenade. |
| ![monster_op4loader](../../static/img/monsters/op4loader.jpg) | [`monster_op4loader`](entities/monster_op4loader.md)<br/>Loader for scripted scenes. |
| ![monster_pitworm_up](../../static/img/monsters/pitworm_up.jpg) | [`monster_pitworm_up`](entities/monster_pitworm_up.md)<br/>Worm in its pit, only the eye can be hurt. |
| ![monster_geneworm](../../static/img/monsters/geneworm.jpg) | [`monster_geneworm`](entities/monster_geneworm.md)<br/>The last enemy of Opposing Force. |

## Half-Life Featureful SDK

Ported from [halflife-featureful](https://github.com/FreeSlave/halflife-featureful). Details: [More Monsters](more_monsters.md).

| Picture | Monster |
| --- | --- |
| ![monster_panthereye](../../static/img/monsters/panthereye.jpg) | [`monster_panthereye`](entities/monster_panthereye.md)<br/>Claws and leaps, hunts in squads. |
| ![monster_floater](../../static/img/monsters/floater.jpg) | [`monster_floater`](entities/monster_floater.md)<br/>Flies at its enemy and bursts. |
| ![monster_civilian](../../static/img/monsters/civilian.jpg) | [`monster_civilian`](entities/monster_civilian.md)<br/>Behaves like a scientist, cannot heal. |
| ![monster_robogrunt](../../static/img/monsters/robogrunt.jpg) | [`monster_robogrunt`](entities/monster_robogrunt.md)<br/>Armoured robot soldier which blows up when it dies. |
| ![monster_hwgrunt](../../static/img/monsters/hwgrunt.jpg) | [`monster_hwgrunt`](entities/monster_hwgrunt.md)<br/>Soldier with a minigun. |
| ![monster_babygarg](../../static/img/monsters/babygarg.jpg) | [`monster_babygarg`](entities/monster_babygarg.md)<br/>Young gargantua without armour. |
| ![monster_blkop_osprey](../../static/img/monsters/blkop_osprey.jpg) | [`monster_blkop_osprey`](entities/monster_blkop_osprey.md)<br/>Osprey of the Black Ops. |
| ![monster_stukabat](../../static/img/monsters/stukabat.jpg) | [`monster_stukabat`](entities/monster_stukabat.md)<br/>Flies, spits and hangs from ceilings. |
| *no picture* | [`monster_archer`](entities/monster_archer.md)<br/>Fish of Xen which throws lightning. |
| ![monster_flybee](../../static/img/monsters/flybee.jpg) | [`monster_flybee`](entities/monster_flybee.md)<br/>Flying attacker with balls of energy and lightning. |
| ![monster_alien_tor](../../static/img/monsters/alien_tor.jpg) | [`monster_alien_tor`](entities/monster_alien_tor.md)<br/>Warrior with a staff who calls alien grunts. |
| ![monster_kingpin](../../static/img/monsters/kingpin.jpg) | [`monster_kingpin`](entities/monster_kingpin.md)<br/>Leader with a shield, plasma balls and lightning. |
| ![monster_robocop](../../static/img/monsters/robocop.jpg) | [`monster_robocop`](entities/monster_robocop.md)<br/>Large walking machine, only heavy damage hurts it. |

## Azure Sheep, Decay and other mods

Models and sounds are data of these mods. Details: [Figures of Azure Sheep and Decay](mod_figures.md).

| Picture | Monster |
| --- | --- |
| ![monster_barniel](../../static/img/monsters/barniel.jpg) | [`monster_barniel`](entities/monster_barniel.md)<br/>Guard of Azure Sheep. |
| ![monster_kate](../../static/img/monsters/kate.jpg) | [`monster_kate`](entities/monster_kate.md)<br/>Companion of Azure Sheep. |
| ![monster_human_spforce](../../static/img/monsters/human_spforce.jpg) | [`monster_human_spforce`](entities/monster_human_spforce.md)<br/>Special forces of Azure Sheep. |
| ![monster_human_terror](../../static/img/monsters/human_terror.jpg) | [`monster_human_terror`](entities/monster_human_terror.md)<br/>Terrorist of Azure Sheep. |
| ![monster_rosenberg](../../static/img/monsters/rosenberg.jpg) | [`monster_rosenberg`](entities/monster_rosenberg.md)<br/>Dr. Rosenberg. |
| ![monster_wheelchair](../../static/img/monsters/wheelchair.jpg) | [`monster_wheelchair`](entities/monster_wheelchair.md)<br/>Dr. Keller in the wheelchair. |
| ![monster_alien_priest](../../static/img/monsters/alien_priest.jpg) | [`monster_alien_priest`](entities/monster_alien_priest.md)<br/>Decay: controller with homing shots. |
| ![monster_alienflyer](../../static/img/monsters/alienflyer.jpg) | [`monster_alienflyer`](entities/monster_alienflyer.md)<br/>Decay: flyer which burns the ground below. |
| ![monster_gordon](../../static/img/monsters/gordon.jpg) | [`monster_gordon`](entities/monster_gordon.md)<br/>Behaves like a guard. |
| ![monster_hevbarn](../../static/img/monsters/hevbarn.jpg) | [`monster_hevbarn`](entities/monster_hevbarn.md)<br/>Guard in a HEV suit. |
| ![monster_adrian](../../static/img/monsters/adrian.jpg) | [`monster_adrian`](entities/monster_adrian.md)<br/>Soldier who also kicks. |
| ![monster_worker](../../static/img/monsters/worker.jpg) | [`monster_worker`](entities/monster_worker.md)<br/>Behaves like a scientist. |
| ![monster_zbarney](../../static/img/monsters/zbarney.jpg) | [`monster_zbarney`](entities/monster_zbarney.md)<br/>The same as `monster_zombie_barney` with the model of Azure Sheep (own skill values `zbarney_*`, with the same numbers). |
| ![monster_alien_panther](../../static/img/monsters/alien_panther.jpg) | [`monster_alien_panther`](entities/monster_alien_panther.md)<br/>Large panther with a charged beam. |
| ![monster_exp_alien_slave](../../static/img/monsters/exp_alien_slave.jpg) | [`monster_exp_alien_slave`](entities/monster_exp_alien_slave.md)<br/>Stronger Vortigaunt with violet beams. |
