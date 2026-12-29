---
sidebar_position: 19
title: Soldier AI
---

# Soldier AI

An extended AI for `monster_human_grunt`, built on top of the schedules of the
game. It is off by default and switched with `ai_hybrid 1`.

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
| `ai_hybrid_debug 1` | prints searching, hearing, finding and giving up |
| `entity_inspect <name>` | shows whether the AI is active and its action |
| `ai_stats [reset]` | server time of the monsters per step |

The map `ai_test` (`devkit/example_maps/ai_test/build.sh`) is an arena with
cover, nodes and 20 soldiers; `entity_fire second` adds 20 more.
