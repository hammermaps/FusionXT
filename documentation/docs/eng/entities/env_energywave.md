# env_energywave

A wall of energy which starts at the entity and runs outwards in all directions, like a wave of water.
It ripples and flows, weaker waves follow it, lightning jumps from the centre to the front, sparks fly
ahead. A rolling wall of dust follows the ground below the front and settles after the wave is gone.
When it reaches its radius it is gone and fires its target.

A player it touches is blinded in its colour, hears a hit and feels the pressure (blurred sight,
shaken view). Walls stop it: what is behind them is not touched.

| Key | Meaning | Default |
|---|---|---|
| `style` | colour variant: 0 emerald green, 1 ice blue, 2 violet, 3 amber | 0 |
| `shape` | 0 dome to all sides, 1 ring shaped wall, 2 directed along `angles` | 0 |
| `spread` | directed: half angle of the wave in degrees, 5 - 80 | 35 |
| `radius` | radius it reaches, in units | 1000 |
| `speed` | units a second | 700 |
| `height` | height of the ring wall; a value above 0 alone also makes a dome into a wall | 192 |
| `rendercolor` | an own colour instead of the variant | none |
| `damage` | damage to everything it reaches which can take it | 0 |
| `blind` | seconds the player is blinded, 0 = not | 1.5 |
| `blindalpha` | strength of the blinding, 0 - 255 | 160 |
| `pressure` | wave the player feels, 1 = like a grenade, 0 = none | 1 |
| `opacity` | 0 to 1, how much of the picture behind it the wave covers | 1 |
| `column` | height of a pillar of light rising from the centre, 0 = none | 0 |
| `orb` | radius of a churning ball of energy over the centre which lives for 1.5 seconds, 0 = none | 0 |
| `core` | radius of a glowing core on the ground at the centre, 0 = none | 0 |
| `dust` | wall of dust the front pushes over the ground, 0 = none, up to 2 | 1 |
| `light` | strength of the dynamic lights, 0 = none, up to 5. A light over the centre with shadows, eight which run with the front and short flashes of the lightning; they need `r_effect_lights` | 1 |
| `spin` | how fast the pillar and the strands around it turn, turns a second; negative turns the other way, 0 stands | 0.5 |
| `fog` | fog on the ground inside the wave in its colour, for a radius of 1000 and more; 0 = none, up to 2 | 1 |
| `shake` | screen shake while the wave runs, 0 - 16 | 0 |
| `target` | fired when the wave is gone | |

Spawnflags: 1 the entity removes itself after one wave, 2 no lightning, 4 no sparks, 8 no following
waves, 16 no ring on the floor, 32 no fog inside. Pillar, core, dust and light are switched off with their keys.

A directed wave (a thrust or an approaching front) only hits what is inside its angle.

Every trigger starts one wave; while it runs, further triggers are ignored.

A voltigore which bursts shows a small violet ring wall with such a ball, and bent violet beams run from
its centre to the flying parts (visual `Voltigore.GibBeam`, sound `Voltigore.DeathBurst`). It leaves a burnt spot on the floor.

## As a scene of a flight

For a picture only, seen from far away, switch off what the wave does to the player and make it large:

```
env_energywave: radius 12000, speed 1800, column 4000, core 500, shake 6, blind 0, pressure 0
```

Above a radius of 3000 the start sound is `EnergyWave.StartHuge`, which is deep and heard everywhere.
Run the flight itself with `trigger_camera` and `path_corner`, and start both with a `multi_manager`.
The example map [cold_start](../example_maps.md) has such a scene.

The sounds are `EnergyWave.Start` and `EnergyWave.Hit` (see [sound scripts](../sound_scripts.md)).
The pictures are in `gfx/effects/`: `energywave_wall.png` (a strip which closes around, crest near the
top), `energywave_ring.png` (the ring on the floor) and `energywave_side.png` (the side view of a
directed wave, front to the right). Those of the variants carry `blue_`, `violet_` or `amber_` in
their names and show their own colours. The green ones are used for an own colour: there green is the
body of the wave and takes the colour, red is its glow.
