---
sidebar_position: 34
---

# Cooperative Game

A cooperative game is started with `maxplayers` above 1 and `coop 1`, for example `maxplayers 4; coop 1; map <map>`. The players fight on the same side against the monsters.

## Leaving a level

A [`trigger_changelevel`](entities/trigger_changelevel.md) waits until all players are at the exit. The screen shows how many are there already.

- A player is at the exit when they are at most `mp_coop_exit_radius` units from the trigger. Dead players and spectators do not count.
- If a player uses the trigger (a button, for example), the others have to come to the place where that happened.
- If a script, a relay or another entity which is not a player fires the trigger, the level changes at once.

| Cvar | Default | Meaning |
| --- | --- | --- |
| `mp_coop_exit_radius` | 256 | How close the players have to be. 0: the first player leaves the level for all. |
| `mp_coop_exit_timeout` | 0 | Seconds after the first arrival at which the level changes anyway. 0: never. |

![One of two players is at the exit, the other one is on the way](../../static/img/screens/coop_exit.jpg)

*One of two players is at the exit, the other one is on the way.*

## Equipment on the next level

| Cvar | Default | Meaning |
| --- | --- | --- |
| `mp_coop_carry` | 1 | 1: every player keeps what they have. 0: every player gets new equipment. |

The key `keep_inventory` (0 or 1) of a `trigger_changelevel` overrides the cvar for this exit.

**Keeping it** means health, armor, suit, long jump module, flashlight, weapons with their clips, ammunition, inventory items and the weapon in the hand, as in the single player game. A player who dies on the level gets the same equipment again. Players are recognized by their id and name.

**New equipment** is what a player also gets who joins later, or was dead when the level was left. The first of these applies:

1. `maps/<map>.cfg`, see [Map Config](map_config.md),
2. `coop_loadout.cfg` in the game folder, with the same format, for all maps without a file of their own,
3. the [`game_player_equip`](entities/game_player_equip.md) entities of the map,
4. a suit, the crowbar and the pistol.

For example:

```
weapon_crowbar
weapon_357
ammo!357 30
starthealth 80
startarmor 40
deploy weapon_357
```

## Story messages belong to the team

- **Objectives** (`game_objective`) and **journal entries** (`game_journal`) go to all players, whoever triggered them.
  A player who joins later gets the open objectives and the journal, and both are kept on the level which an exit
  leads to.
- **Radio lines** of a `game_dialogue` are heard by every player. A character in the room is heard, and their line is
  shown, only near them. A dialogue which waits for the end of a fight waits while anybody is fighting.
- What `env_message`, `game_sound` and `trigger_audio` play without a player as activator, for example after a chain
  of triggers, reaches all players.

## Cutscenes and other effects of the map

`trigger_camera`, `trigger_playerfreeze`, `hud_sprite`, `player_weaponstrip` and `player_template` act on the player who
triggers them. If no player is the activator, for example because a dialogue or a script triggers them, they act on
**all players**. A camera which all watch goes on if one of them dies; a player who joins during it does not see it.

A `trigger_team_gather` is complete when **one** of the players stands in its zone together with the team.

## Companions

A character which follows a player passes to the **nearest living player** when that one dies or leaves the game, and
goes on as before. If nobody is alive, it follows the first player who is back. Another player can take a companion
over by using it.

A map turns this off with the key `coop_follow_handover` of the worldspawn set to `0`: companions then stay with
their player, and stop following when that one dies.

## Checkpoints

A `coop_checkpoint` is a place the team reaches. It glows red until then and green after. From then on players who die,
and players who join, spawn there, next to each other if several do. The checkpoint reached last counts, and going back
to an earlier one does not change that. A new map starts without one.

A player activates it by walking into it or by using it; the logic of the map can also activate it by its name.

| Key | Meaning |
| --- | --- |
| `angles` | where the player looks after spawning |
| `message` | shown to all when it is reached, default "Checkpoint reached" |
| `target` | fired when it is reached |
| `radius` | how near all players have to be, with the flag *Whole team* |
| `model`, `scale` | another sprite or model |
| spawnflags | 1: only by the use key · 2: whole team has to be there · 4: invisible |

Place it like a player start: 36 units above the floor, with room around it.

## Death and survival

| Setting | Default | Effect |
| --- | --- | --- |
| `mp_coop_keep_on_death` | 0 | 1: a player comes back with the weapons, ammunition and items they had, at full health; nothing is dropped |
| `mp_coop_survival` | -1 | 1: survival, 0: off, -1: as the map says with the worldspawn key `coop_survival` |

In **survival** who dies stays dead and watches the team:

- **Until the next round** (default). A round ends when all players are dead or the team changes the level. If all are
  dead, the team goes on at the last checkpoint after five seconds, or the map starts again if there is none.
- **For a time**, with `mp_coop_survival_time` in seconds (-1: as the worldspawn key `coop_survival_time` says, 0: no
  time). The player comes back after it, as long as somebody is alive.

Reaching a new checkpoint brings the dead back too; `mp_coop_survival_checkpoint 0` turns that off, for death which
only a new round ends. A `trigger_respawn` of the map always brings them back. Reconnecting does not: who was dead
stays dead. A player who joins for the first time spawns alive.

A dead player looks over the shoulder of a living one and turns around them with the mouse; flying around is not
possible. The attack buttons switch to the next or previous player. A panel shows the name, health, armor, weapon and
ammunition of the watched one, and when the dead player returns.

![Watching a team mate](../../static/img/screens/coop_watch.jpg)

*A dead player watching a living one.*
