---
sidebar_position: 19
title: Soldier AI
---

# Soldier AI

An extended AI for `monster_human_grunt`, built on top of the schedules of the
game. It is off by default.

## Switching on

Everything is off by default. A map switches all extensions on with the key
`ai_extensions 1` of the `worldspawn`, or single ones with their own key. The
console variable of the same name comes first; `-1`, its default, leaves the
decision to the map.

| Key and cvar | Meaning |
| --- | --- |
| `ai_hybrid` 0/1 | how the soldiers fight: decisions, cover, squads, grenades, traps |
| `ai_moves` 0/1 | soldiers walk sideways and backwards with the enemy in view, see below |
| `ai_light` 0/1 | enemies see a player in the dark only from nearby, see below |
| `ai_aliens` 0/1 | vortigaunts and alien grunts fight differently, see below |
| `ai_flashlights` 0/1 | soldiers light a lamp in the dark, see below |
| `ai_follow_trail` 0/1 | followers walk the way of the player |
| `ai_follow_room` 0/1 | followers make room for the player |
| `ai_team_size` n | how many may follow the player, 0 = as usual, 5 with `ai_extensions` |
| `ai_team_fail` 0/1 | the mission fails if one of the team dies |
| `ai_team_revive` n | each medic gets a fallen teammate back up n times, 3 with `ai_extensions` |
| `ai_team_hud` | the team with its health at the top of the screen |
| `ai_team_orders` | the player gives the team orders |
| `ai_stamina` 0/1 | running and jumping tire the player, see below |
| `ai_story_hud` | health, armor, ammo and the player list in the look of the story panels, see below |
| `ai_wounds` | wounds of the player and of the soldiers show |
| `ai_team_medic` 0/1 | the medic never runs out and heals everybody fully |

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

A soldier with a comrade of any squad in the line of fire holds its fire and
looks for a free line. Flankers stay on the side of that line they are on.

What one member knows about the enemy, the whole squad knows. Searching soldiers
take places of their own around the presumed spot.

## Grenades

A soldier with hand grenades or a grenade launcher also uses them on an enemy it
no longer sees: between 1.5 and 6 seconds after the last contact it throws at the
presumed place (where the enemy was seen, plus where it was heading). Only one
per squad every 10 seconds, not closer than 256 units to itself or to friends,
not while retreating and only when the way of the grenade is clear.

With `ai_hybrid` every grenade throw of a soldier, also from the old combat
schedules, is announced: only one grenade per place at a time, none where a
friend of any squad stands, and nobody walks there before it has exploded.
Soldiers with `ai_hybrid` take only a quarter of the damage of grenades of their
own side.

## Traps

Soldiers lay traps only when the map (or a `monstermaker`) gives them some: the
keys `tripmines` and `satchels`. While taking cover or retreating, one in a door
or passage up to 256 units wide kneels down and fixes a tripmine across it. A
retreating one in the open leaves a satchel charge. Only the soldier who laid it
sets it off, while it sees the enemy near the charge itself and no friend is
within 320 units. If that soldier dies, the charge is gone after 5 seconds. The
own side knows the
tripmines and doesn't walk through their beams, also after loading. A soldier whose way leads through a
beam takes another way over the nodes.

## Allied soldiers

`ai_hybrid` also drives `monster_human_grunt_ally`, `monster_human_medic_ally`
and `monster_human_torch_ally`, in squads of up to five. None of them lays
traps. Medic and engineer are support: they never lead or flank, they don't
search and they take cover when they see the enemy. A soldier who follows the player does not
search or flank on his own and takes cover within 512 units of the player.

## Ducking

Soldiers also take cover which hides them only when ducked, and
duck while they wait in cover. Ducked, their eyes are lower too.

## Guards and scientists

With the new AI, guards (Barney, Otis, Kate, Barniel) protect the unarmed: they
take on whoever threatens a scientist, and while they don't follow the player
they stay near one. After a fight, scientists walk to whoever is hurt (players,
guards, soldiers) and heal them. Civilians and clean suit scientists carry no
needle.

## Team

The team are the allied soldiers of Opposing Force which have followed the
player, and every friendly human with the key `teammate` 1 (`teammate` 0 takes
one out).

With `ai_team_fail` the death of a teammate ends the mission: the screen fades
and the last save is loaded. A map with an entity named `game_teamdie` gets
that fired instead. Single player only.

With `ai_team_medic` the medic has unlimited medicine, heals itself, and after
a fight goes to the player and teammates until they are at full health.

With `ai_team_revive` a teammate who would die goes down instead. The medic
runs to him, kneels beside him for a few seconds and gets him back on his feet
with half his health. A model with `wounded` and `get_up` sequences (the
engineer) uses them, the other soldiers borrow `get_up` from
`models/hgrunt_torch.mdl`. He dies after all if he was blown apart, no medic of the
team is left who still may revive, or nobody reaches him within 45 seconds.
A grenade tears a fallen one apart as well. The medic himself never goes down. The number counts per map. If he finds no
way to the fallen one he walks the trail of the player (`ai_follow_trail`), and
badly hurt under fire he waits while there is time.

![The state of the team at the top of the screen and the objectives on the left (`story_test`)](../../static/img/screens/team_hud.jpg)

*The state of the team at the top of the screen and the objectives on the left (`story_test`).*

![The wheel with the orders for the team](../../static/img/screens/team_orders.jpg)

*The wheel with the orders for the team.*

## Followers

With `ai_follow_trail` 1 one which
is left behind (it gets no nearer, or the player is far and out of sight) walks
the way the player went: it ducks where the player ducked and jumps where the
player jumped or dropped down, so shafts and low obstacles don't stop it.
Models with `crouching_idle` or `crawling` use them; the others borrow the legs
of `crouch_idle` and `crawl` from `models/player.mdl` and keep their upper body.
Hitboxes don't follow the borrowed pose yet. The trail
holds about 12000 units; teleporting or flying breaks it.

With `ai_follow_room` 1 everyone who follows the player (guards, scientists, allied
soldiers) keeps out of the way: standing around, one which is closer than 80
units, crowds another one or blocks a door or passage walks to a place of its
own beside or behind the player.

**Trains and lifts.** While a follower and the player are on the same moving
brush (`func_tracktrain`, `func_train`, `func_plat`), it does not walk: a route
is made of places in the world, which stay behind. It rides along and follows
again when the ride is over or the player gets off. The trail of the player is
not recorded on the way. Part of `ai_follow_trail`. Test map:
`devkit/example_maps/train_test/build.sh`, game case `ai_ride`.

A map can call the team to a lift, train or scene with
[trigger_team_gather](entities/trigger_team_gather.md).

## Barnacles: a special case

A barnacle does not count as a monster for the others (no `FL_MONSTER`, as in
Half-Life), so no soldier or guard ever shoots at one by itself. Its victim dies
ten seconds after it has been pulled up, which for a teammate ends the mission.

While a barnacle holds a member of the player's team (`ai_team_size` or
`ai_team_fail` on) this is different:

- the barnacle counts as a monster, the other members take it as their enemy,
- they aim at its body at the ceiling, not at the tongue where the victim hangs,
- hits of the player and the team do not hurt the victim.

For other victims and without the team everything stays as before. For a scene
in which nothing may go wrong, `harmless 1` on `monster_barnacle` makes it hold
its prey and never kill it.

## Flashlights

With `ai_flashlights 1` (worldspawn key or console, part of `ai_extensions 1`)
`monster_human_grunt`, `monster_human_grunt_ally`, the medic and the engineer
of Opposing Force carry a lamp. They switch it on by themselves where it is
dark and off again in the light, with the click of the player's flashlight.
It is only for the eye: the monsters do not see better with it and are not
easier to see.

The client decides by the baked light at the soldier, so it also works for the
lights of a map, but not for dynamic ones. A dead soldier's lamp goes out.

| Console | Default | Meaning |
|---|---|---|
| `r_npc_flashlights` | 4 | At most so many lamps, the nearest ones; 0 = none |
| `r_npc_flashlight_dark` | 0.25 | Below this brightness the lamp goes on |
| `r_npc_flashlight_shadows` | 1 | The lamps cast shadows |

## Turrets of the engineer

The engineer of Opposing Force (`monster_human_torch_ally`) builds sentry
turrets from the parts of an `item_scrap_pile`: he fetches them, carries them
to the place, welds, and the gun stands on the side of the player. It is off
unless the engineer has the key `turrets`.

| Key of the engineer | Default | Meaning |
|---|---|---|
| `turrets` | 0 | How many he may build in all (a dismantled one does not count) |
| `turrettime` | 8 | Seconds of welding |
| `turretlife` | 180 | Seconds until a turret blows itself up, 0 = stays |
| `turretauto` | 1 | He sets one up on his own in a fight |

Only one turret of an engineer stands at a time. What is left of its time
shows as a bar over the gun and, with the team display, in a line under the
engineer's card. The line goes when the turret is destroyed.

A script asks for one by firing the pile: the nearest engineer who can builds
it ahead of the pile.

The player uses the [command wheel](#orders). With the engineer chosen (look
at him, or the mouse wheel or a number) it also offers **Build a turret**,
**Auto turret: on/off** and, while one stands, **Dismantle turret**, which
takes the parts back to set it up somewhere else.

`item_scrap_pile` has `parts` (turrets it is good for, default 1) and an own
`model`. It needs `models/sentry.mdl` of Half-Life.

## Aliens

With `ai_aliens 1` (worldspawn key or console, part of `ai_extensions 1`)
vortigaunts and alien grunts fight differently. A wounded vortigaunt flees as
before.

- A vortigaunt gets out of the way after every shot, charges behind cover and
  steps out again. Of several at the same enemy the nearest stays in the open
  and pushes on to draw the fire.
- An alien grunt keeps advancing, sends its hornets to where the enemy was last
  seen and goes for the fists when close. Its punch throws the player back and
  blurs the sight for a moment (`r_blast_feel` sets how much).

`ai_hybrid_debug 1` tells what they decide.

## Light and dark

With `ai_light 1` enemies of the player see a player who stands in the dark only
from nearby (320 units in full darkness, the usual distance in a lit place). An
enemy which is already on to the player looks half as far again. The flashlight
and the flash of a shot give the player away. Teammates are not affected.

## Sideways and backwards

With `ai_moves 1` soldiers and guards who have their enemy in view keep facing
it on short ways: the legs walk sideways or backwards, the upper body aims.
Long ways are run as usual. No new animations are needed.
While they walk like that, soldiers fire short bursts and guards single shots
if the way to the enemy is free and no friend is in it. A guard (with
`ai_hybrid`) who is hit behind low cover ducks for a moment and does not shoot
meanwhile.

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

### Team in the HUD

With `ai_team_hud` (or `ai_extensions`) the team members are shown at the top of
the screen with name and health, a fallen
one with the time that is left, the medic with a dot for each revive.
The name is the role, or the key `teamname` of the monster; names and `DOWN` can
be translated in `messages.<language>.json`. `cl_teamhud 0` hides it.

### Story HUD

![The story HUD with team, objectives, heart monitor and stamina](../../static/img/screens/story_hud.jpg)

With `ai_story_hud` (or `ai_extensions`) health and armor stand in one box at the
bottom left, the ammo of the weapon in one at the bottom right, and the player
list (`+showscores` in multiplayer) uses the same boxes. Health of 25 or less and
an empty weapon are red. Under the health runs a heart monitor: it beats faster
with low health and while running, and shows a flat red line after death. It applies to every player. Without the switch the HUD
is the usual one. The words can be translated in `messages.<language>.json`.

### Stamina

With `ai_stamina` (or `ai_extensions`) running and jumping cost breath; a bar at
the bottom in the middle shows it. About 17 seconds of running empty it. An
exhausted player only walks until 30 percent have come back, which starts after a
second of rest and is faster while standing.

### Orders

With `ai_team_orders` the middle mouse button (or a key bound to `+teamorder`)
opens a wheel while it is held: follow me, go there, wait here, take cover
there. The mouse chooses the order. While the wheel or the ghost is open the
mouse wheel or the keys 1 to 6 choose a member of the team, 0 all (also as
commands `teamorder_next` and `teamorder_member <n>`). The orders with a place show a ghost where the player
looks; left confirms, right cancels. An order is for the whole team, or for the
teammate the player looked at when opening the wheel. It holds until another
one is given or the teammate is used; after a fight the soldier returns to the
spot.

The ghost looks like the chosen soldier (for the whole team like the first
one). `team_orders.json` (optional) sets the entries, a sound and, with
`ghost_model`, a fixed model for the ghost:

```json
{
	"orders": [ { "order": "follow", "label": "Follow me" }, { "order": "move", "label": "Go there" } ],
	"sound": "buttons/blip1.wav"
}
```

With `cl_teamorder_slowmo` set to a factor like 0.3, time runs that slowly
while the wheel or the ghost is open (single player only, 0 = off, the
default).

The orders for turrets have the names `turret`, `auto_turret` and
`remove_turret`.

A teammate who has arrived at the spot is shown as waiting. An order is a goal
the teammate goes after by itself; fighting, healing and reviving come first.

### Wounds

With `ai_wounds` red edges with veins, like in a bloodshot eye, close in on the screen of the player below 60 health,
pulse below 25 and flash on a hit. `cl_woundfx` (0 to 1) sets their strength.
Human soldiers below 35 percent of their health move more slowly and, in a
fight, go for cover every few seconds.

## Path finding

Monsters walk straight, around one corner or along the nodes of the map, as in Half-Life. Where all of that fails, they search
over the ground: out of pockets, around walls and through door openings, also on maps without `info_node`. The search runs for
ground monsters only, not more than once a second for each of them, and `ai_pathfind 0` turns it off.
`game_dir/devkit/example_maps/path_test` shows it.
