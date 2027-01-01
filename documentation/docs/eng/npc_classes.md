---
sidebar_position: 8
---

# NPC Classes and Behavior

This system was originally introduced in Spirit of Half-Life. Its purpose was to allow the behavior of any monster to be configured flexibly, regardless of its explicit class. This lets you have both friendly and hostile Barneys, friendly and enemy soldiers, and so on. Monster behavior is configured with the `Behave as` parameter, which is available on all entities with the `monster_` prefix.

## Example

The key in the map is `m_iClass`, "Behave as" in the editor. A Barney which fights on the side of the human military:

```
{
"classname" "monster_barney"
"origin" "0 0 36"
"m_iClass" "4"
}
```

## Class Descriptions

| Number | Description |
| :- | :- |
| 0| Behavior characteristic of this monster (default) |
| 1| Machine (for example, an automatic turret) |
| 2| Player |
| 3| Scientist |
| 4| Military |
| 5| Alien military (for example, **monster_alien_grunt**) |
| 6| Xen wildlife (indifferent to the surrounding world, just as it is indifferent to them) |
| 7 | Typical alien (for example, **monster_islave**) |
| 8 | Headcrab |
| 9 | Bullsquid |
| 10 | Cockroaches, rats |
| 11 | Barney |
| 12 | Hornetgun hornets fired by the player |
| 13 | Hornetgun hornets fired by an alien grunt |
| 14 | Class A (dislikes everyone except its own class) |
| 15 | Class B (dislikes everyone except its own class) |
| 16 | Class C (dislikes everyone except its own class) |
| 17 | Race X predator (for example, pit drones) |
| 18 | Race X with shock weapons (shock troopers) |
| 19 | Military allies of the player |
| 20 | Black Ops |
| 21 | Snark |
| 22 | Gargantua |
