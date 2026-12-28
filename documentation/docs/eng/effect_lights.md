---
sidebar_position: 28
---

# Effect Lights

Sprites, models and beams that glow also light up their surroundings: explosions, teleport effects, rockets, energy balls, spores, shock beams, lightning and the beams of the gauss and the gluon gun. The light belongs to what is visible, so it moves smoothly, fades with the animation and needs no network traffic. It works on PXWM and BSP30 maps, also on the original ones.

The file `scripts/effect_lights.json` in the game folder says what glows:

```json
{
    "entities": {
        "sprites/exit1.spr": { "radius": 300, "brightness": 4 },
        "models/rpgrocket.mdl": { "radius": 280, "brightness": 4, "flicker": 0.2, "color": [255, 170, 90] }
    },
    "beams": {
        "sprites/lgtning.spr": { "radius": 220, "brightness": 3.5, "flicker": 0.3 }
    }
}
```

`entities` are the files of sprites and models, `beams` the sprites of beams. Beams shorter than 64 units are weaker, in proportion to their length. Upper and lower case don't matter.

| Key | Meaning |
| --- | --- |
| `radius` | Reach in units at a scale of 1, 1 to 2000. It grows with the square root of the scale of the sprite. Required. |
| `brightness` | 0 to 20, default 1. |
| `flicker` | 0 to 1, default 0. |
| `shadows` | `true` lets the light cast shadows, which costs more. Default `false`. |
| `blast` | `true` marks the sprite of an explosion: when a temporary sprite of this name appears, the client adds a flash, a shock wave which bends the picture, glowing splinters and drifting lit smoke. The explosion has a boiling fireball, dark earth and smoke lit by the fire, a low wave of dust over the ground and many flying chunks. `r_blast_effects 0` switches this off. In narrow rooms the explosion is smaller by itself, `r_blast_scale` (0.2 - 2) scales it in addition. Each part has a switch: `r_blast_flash`, `r_blast_wave`, `r_blast_fire` (without it the sprite of the game is shown), `r_blast_sparks`, `r_blast_dust`, `r_blast_ring`, `r_blast_chunks`. `r_blast_variant` chooses how they differ: 0 random, 1 fiery, 2 earthy, 3 column, 4 always the same. The menu page "Explosions" behind the graphics quality has all of them. The player feels the explosion too, the closer the stronger: the view shakes, near ones blur the sight and leave a ringing in the ears, walls between take much of it, and a far one is a late, deep rumble. While the ears ring, the sounds of the world are muffled. The sonic attack of the houndeye, the stomp of the gargantua and `env_shockwave` with the key `pressure` (size, 1 is a grenade) do the same without the explosion sounds. `r_blast_feel` (0 - 1) sets the strength of shake and blur, `r_blast_ringing` (0 - 1) that of ringing and muffling; both are in the menus too. Explosions on the ground also throw up pieces of the material they hit, as PhysX bodies next to a player (`sv_blast_debris 0` switches that off). Under water the explosion has its own look: a gas bubble which pulses, rising bubbles, murky water and, close to the surface, a fountain (`r_blast_water`); counts, sizes and speeds (spikes `jets`, drops `spray`, the blue dome `dome_radius` and `dome_time`) are in the block `water_blast` of the file. Needs `r_effect_lights`. Default `false`. |
| `color` | `[r, g, b]`, `"#rrggbb"` or a number. Without it, the color is measured from the sprite; models are white. |

The color is multiplied by the render color of the entity, the brightness by its transparency (`renderamt`) and by the brightness of the current frame. A beam gives light at its end, a long one also in its middle.

Lamps of a map are not in the list: glow sprites such as `glow01.spr` only decorate a light that is already in the lightmap. If you use a sprite of the list as a decoration and don't want a light, use a copy of the file with another name.

`r_effect_lights_reload` reads the file again while the game is running. The console names mistakes in the file.

## Other lights

A light that the server sends at the same place, for example the `light` of a [warpball](warpballs.md) or of a [visual](visuals.md), replaces the automatic one unless it is much weaker. With `r_effect_lights 0` only those lights and the simple flashes of the engine are left.

## Performance

`r_effect_lights` (default 24, at most 32) is the number of effects that give light at the same time, the most important ones first. The quality levels set 8, 16, 24 and 32. `r_light_budget` limits all dynamic lights together, see [renderer performance](renderer_performance.md). 24 energy balls in view, with a light budget of 16, took 0.16 ms on an RTX 5060 and 0.85 ms on an Iris Xe (1280x720).
