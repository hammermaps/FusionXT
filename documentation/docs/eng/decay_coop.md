---
sidebar_position: 33
---

# Cooperative Play and Half-Life: Decay

## Cooperative rules

Start a server with `+maxplayers 2 +coop 1` (more players are possible). Then:

- monsters are there, unlike in deathmatch;
- players cannot hurt each other unless `mp_friendlyfire` is 1;
- players start at the `info_player_coop` entities, one after the other (without any at `info_player_start`, where
  they would stand in each other);
- the death of the first player fires `decay_player1_dead`, that of the second `decay_player2_dead`.

With one player only (`maxplayers 1`) the rules of single player stay.

## trigger_enddecay

The end of a mission, by touch or use. It holds all players, fades to black, shows `message` and after `holdtime` + 3
seconds (7 without) goes on: with `success` 1 to `nextmap` or, without one, to the end of the game, else the map starts
again. Spawnflag 1: by use only. Spawnflag 2: nothing happens after a success.

The grades and the mission menu of Decay are not there; the keys `wounds*`, `kills*` and `accuracy*` are ignored.

## weapon_vorti

The hands of a Vortigaunt (slot 1). The primary attack claws, the secondary one charges a beam which leaves the hands
when the button is released, the longer held the stronger. Both give health back for what they take from the living.
Skill values `plr_vorti_claw`, `plr_vorti_zap_base`, `plr_vorti_zap_factor`, `plr_vorti_zap_max`. Models and the
display list come from your copy of Decay (`scripts/stage_extra_mods.sh`). The player keeps the usual model.

## Test map

`devkit/example_maps/decay_coop_test.map`: two coop starts, the weapon and the mission ends `failed` and `won`.
