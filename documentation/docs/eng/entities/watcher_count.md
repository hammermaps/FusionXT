# watcher_count

Counts the entities with a name and fires when the number crosses a threshold, for example "all enemies are dead"
or "three crates are in place". It looks ten times a second, the first time half a second after the map has started.

## Keys

| Key | Meaning |
| --- | --- |
| `watch` | name of the entities to count |
| `count` | threshold, a number or the name of an entity which gives one ([values](../map_values.md)) |
| `compare` | when it is "on": `>=` (default), `>`, `=`, `!=`, `<`, `<=` |
| `target` | fired with "on" when the condition becomes true |
| `offtarget` | fired with "off" when it becomes false |
| `changetarget` | fired each time the number changes |
| `uptarget`, `downtarget` | fired when the number rises / falls |
| `master` | while locked nothing is counted or fired and the state stays as it was; on unlocking, what has changed fires |

## Flags

| Flag | Meaning |
| --- | --- |
| 1 | fire for the state which is found at the start; without it only later changes fire |
| 2 | count only the living: corpses and destroyed things are left out |
| 4 | start off; firing the entity turns it on and off. Turned on, it fires at once if the condition holds already |

Its state is ON while the condition is true, so `multi_watcher` and `env_state` can read it. As a value it gives the
number, for `calc_ratio` and others.

"All guards are dead": `watch guard`, `count 0`, `compare =`, flag 2.

## Maps of Spirit of Half-Life

The keys of Spirit are understood: `noise` (name), `impulse` (threshold), `m_iMode` (comparison), `netname` (on),
`message` (off), `noise1` / `noise2` (number rises / falls) and `target` (the state changes either way). Without
`m_iMode` such an entity compares with `=`, as in Spirit.
