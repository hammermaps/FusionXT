---
sidebar_position: 8
description: "Explosions, the energy wave, smoke and fire, and the light of effects."
---

# Explosions and effects

## Explosions

Explosions have fire, earth, flying chunks, sparks, a shock ring and a flash, in several variants. Near ones shake the
view, blur the sight and leave a ringing in the ears. Each part can be switched off.

The smoke takes its shapes from the sheet `gfx/particles/smoke_puffs.tga` (4x4 clouds lit from above): each cloud leans
a little, drifting turbulence tears its border while it ages. Without the file the shader draws round smoke.

| Setting | Part |
|---|---|
| `r_blast_effects` | all of it |
| `r_blast_fire`, `r_blast_sparks`, `r_blast_dust`, `r_blast_chunks`, `r_blast_ring`, `r_blast_wave`, `r_blast_flash` | single parts |
| `r_blast_water` | explosions under water: a pulsing gas bubble, rising bubbles, silt and, close to the surface, a fountain with spray and rings (0: only the sprite) |
| `r_blast_feel`, `r_blast_ringing` | what the player feels and hears |
| `r_blast_variant`, `r_blast_scale` | which variant, how large |
| `sv_blast_debris` | pieces of the ground as bodies |

![Fire, smoke and the light of an explosion](../../static/img/screens/explosion.jpg)

*Fire, smoke and the light of an explosion.*

## Energy wave

[env_energywave](./entities/env_energywave.md) sends a wall of energy outwards, with colour variants, directed forms,
lightning, dust, a turning pillar and fog inside.

![Inside the wall of an energy wave: fog and lightning](../../static/img/screens/energy_wave.jpg)

*Inside the wall of an energy wave: fog and lightning.*

## Smoke, fire and light

Smoke and fire particles are soft and lit. Sprites, models and beams which glow get dynamic lights from a list, see
[effect lights](./effect_lights.md).

## Sparks and sprites on the graphics card

All sparks (bullet hits, `env_spark`, armour, explosions, burning spots, energy waves) are simulated on the graphics card
and bounce off what the camera sees (`r_gpu_particles`). Sprites and particle quads which follow each other are sent to
the card in one call (`r_sprite_batch`), which matters as soon as many are visible, see
[renderer performance](./renderer_performance.md).

## Trying it

`entity_create env_explosion origin "x y z" iMagnitude 100` then `entity_fire env_explosion`; the energy wave is flown
past in the map `cold_start` (build it from `devkit/example_maps`).
