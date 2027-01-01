---
sidebar_position: 26
---

# Keys of Monsters

All monsters have these keys in addition to the usual ones. [monstermaker](entities/monstermaker.md) passes them on, [trigger_configure_monster](entities/trigger_configure_monster.md) changes most of them later.

| Key | Meaning |
| --- | --- |
| `skill` | On which difficulties the monster appears, see below. |
| `TriggerAltCondition` | Second condition for `TriggerTarget`. Whichever is met first fires it. |
| `trigger_on_death` | Fired when the monster dies, in addition to `TriggerTarget`. |
| `invulnerable` | 1: hits are seen and the monster reacts, but they take no health. For fights which never end. |
| `classify` | Class for the relationships, the same as `m_iClass`. See [NPC Classes](npc_classes.md). |
| `is_player_ally` | 1 turns the side: enemies become allies of the player and the other way round. |
| `prisonerto` | Class that doesn't attack this monster and isn't attacked by it. |
| `ignoredby` | Class that doesn't attack this monster. The monster itself still attacks. |
| `bloodcolor` | -1 no blood, 1 red, 2 yellow, otherwise a color of the palette. |
| `gibmodel` | Model of the gibs. |
| `gib_policy` | 1 prefers gibs, 2 avoids them. |
| `field_of_view` | Cosine of half the angle: 0.5 sees 120 degrees, -1 everything. 0 is the usual value. |
| `soundmask` | Sounds the monster hears: 1 combat, 2 world, 4 player, 8 carcass, 16 meat, 32 danger, 64 garbage. -1 hears nothing, 1024 plus others removes these from the usual ones. |
| `minhullsize`, `maxhullsize` | Corners of the box, for example `-16 -16 0` and `16 16 72`. |
| `followage_policy` | Allies: 1 follows only by script and ignores use, 2 declines instead. |
| `followfailpolicy` | Allies that cannot keep up: 0 and 1 keep trying, 2 stops following, 3 runs to the path node nearest to the leader. |
| `active_alert` | After a fight and before it is idle again the monster goes to look where else it hears fighting: 1 never, 2 always, 0 as the cvar `npc_active_after_combat` says (off). |

| Spawnflag | Meaning |
| --- | --- |
| 65536 | The corpse isn't solid. |
| 524288 | The player can't push the monster away. |
| 1048576 | The monster also acts without a player nearby. This costs time, use it only where it is needed. |

## Difficulty

`skill` leaves an entity out on some difficulties, as in Spirit of Half-Life. It works for every entity
of a map, not only for monsters.

| `skill` | Appears on |
| --- | --- |
| 0 | all (default) |
| 1 | medium and hard |
| 2 | easy and hard |
| 4 | easy and medium |
| 6 | only easy |
| 5 | only medium |
| 3 | only hard |

On a [monstermaker](entities/monstermaker.md) the key decides whether the maker itself exists. It isn't passed on to
its monsters. The difficulty counts when the map starts.

These spawnflags leave an entity out of a game mode, for every entity of a map:

| Spawnflag | Left out of |
| --- | --- |
| `8388608` (*Not in Coop*) | a [cooperative game](cooperative_game.md) |
| `4194304` (*Not in Team Deathmatch*) | a team deathmatch |
| `2048` (*Not in Deathmatch*) | every deathmatch, team deathmatch included |

## Wandering

With `freeroam` a monster without a task walks from node to node of the map (`info_node`):

| Where | Values |
| --- | --- |
| `worldspawn` | 1: all monsters wander |
| monster, `monstermaker` | 0 as the map says, 1 never, 2 always |
| `trigger_configure_monster` | -1 back to the map, 0 no change, 1 never, 2 always |

Enemies, damage and dangerous sounds end a walk at once. A monster with a path (`target`) and one that follows the player do not wander. After a walk it rests until the player can see that part of the map.

It works for all monsters that walk or fly, those of Opposing Force included, and for soldiers that come down a rope. Flying monsters need air nodes (`info_node_air`). Turrets, `monster_barnacle`, `monster_tentacle`, `monster_bloater`, helicopters and other monsters without a walk of their own stay where they are.

## Behaviour of single monsters

**Vortigaunts** collect energy from what they zap: it heals them first and is then kept, up to their full health. With energy they walk to a badly hurt Vortigaunt and heal it. With the skill value `islave_revival` (on in hard) they also revive a dead one, once for each. The key `energy` gives a start value, a squad leader has a full store. `islave_zap_rate` is the speed of the zap. The coil attack, summoning and charging the suit of featureful are not there.

| Key | Monsters | Meaning |
| --- | --- | --- |
| `tolerance` | Barney, Otis, scientists, allied soldiers | How much fire from the player they take: 1 angry at once, 2 the usual, 3 and 4 more, 5 and 6 never |
| `alert_friends` | Barney, Otis, scientists, allied soldiers | Killed by the player, friends who see it turn hostile: 0 as usual, 1 always, 2 only if not fighting somebody else, 3 never |
| `alertable_by_friends` | the same | Turns hostile when a friend is killed: 0 unless the tolerance is 5 or more, 1 yes, 2 no |
| `voicepitch` | the same | Pitch of the voice, 100 is normal, 0 as usual |
| `suspicious` | the same | `1`: hostile to the player from the start |
| `size_for_grapple` | all | How the barnacle grapple treats it: -1 not at all, 1 small, 2 medium, 3 large, 4 fixed; 0 as usual |
| `bodystate` | `monster_barney`, `monster_otis` | Gun at start: -1 random, 0 holstered, 1 drawn |
| `standgroundrange` | `monster_human_grunt` | Shoots from its place until the enemy is this close |
| `tripmines` | `monster_human_grunt` | Tripmines it can lay with `ai_hybrid`, see [soldier AI](soldier_ai.md) |
| `satchels` | `monster_human_grunt` | Satchel charges it can lay with `ai_hybrid` |
| `laycrabs` | `info_bigmomma` | From this node on: 1 lay headcrabs, 2 don't, 3 toggle |

`info_bigmomma` with flag 4 makes Big Momma forget its enemies on arrival, `monster_bigmomma` with flag 1024 lays no headcrabs.
`func_tracktrain` with `touch_proxy_name` has a point of that name following it.

An ally that stands in the way of a follower, or of a monster on its way to a script, steps aside.
