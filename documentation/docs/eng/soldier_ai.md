---
sidebar_position: 19
title: Soldier AI
---

# Soldier AI

An extended AI for `monster_human_grunt`, built on top of the schedules of the
game. It is off by default and switched with `ai_hybrid 1`.

## Decisions

Several times a second a soldier in a fight rates these actions and takes the
best; a running one gets a bonus and lasts a minimum time.

| Action | When |
| --- | --- |
| attack | the old combat schedules |
| search | no contact for 3 seconds, see below |
| cover | hit while hurt, magazine nearly empty in sight of the enemy, or badly hurt and out of sight |
| retreat | badly hurt (below 35 %) under fire, or the last one of its squad and hurt. Not while it holds its place (`standgroundrange`) |

## Squads

While attacking, the leader gives its squad roles every six seconds:

| Role | What it does |
| --- | --- |
| attack | the nearest healthy one, the old combat schedules |
| suppress | keeps firing from where it is |
| flank | up to two run to the side of the enemy, only when two others stay in front |
| reserve | the rest and the badly hurt do not charge after a hidden enemy |

What one member knows about the enemy, the whole squad knows. Searching soldiers
take places of their own around the presumed spot.

## Choosing cover

Without the new AI a soldier takes the first node which hides it. With it, up
to 16 nodes which block the sight of the enemy are rated: hidden from head to
body, short way, distance to the enemy (more important for a retreat), not taken
by another one and no grenade near.

## Memory and search

A soldier without contact for 3 seconds (its own or that of its squad) stops
knowing where the enemy is. It runs to the place where it presumes the enemy:
where it was last seen, continued for one second of its movement. There it looks
around. The shots and steps of a player give the squad a new place. After 20
seconds without contact it gives up and stays alert.

Without the new AI a soldier stays in combat until the enemy dies and may walk
towards an enemy it cannot see.

## Debugging

| Command | Effect |
| --- | --- |
| `ai_hybrid_debug 1` | prints every change of action, hearing, finding and giving up (slows the server down) |
| `entity_inspect <name>` | shows whether the AI is active and its action |
| `ai_stats [reset]` | server time of the monsters per step |

The map `ai_test` (`devkit/example_maps/ai_test/build.sh`) is an arena with
cover, nodes and 20 soldiers; `entity_fire second` adds 20 more.
