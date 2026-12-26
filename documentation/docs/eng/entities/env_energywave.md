# env_energywave

A wall of energy which starts at the entity and runs outwards in all directions, like a wave of water.
It ripples and flows, weaker waves follow it, lightning jumps from the centre to the front, sparks fly
ahead. A rolling wall of dust follows the ground below the front and settles after the wave is gone.
When it reaches its radius it is gone and fires its target.

A player it touches is blinded in its colour, hears a hit and feels the pressure (blurred sight,
shaken view). Walls stop it: what is behind them is not touched.

| Key | Meaning | Default |
|---|---|---|
| `radius` | radius it reaches, in units | 1000 |
| `speed` | units a second | 700 |
| `height` | height of a ring shaped wall standing on the origin, 0 = a sphere | 0 |
| `rendercolor` | colour of the wave, its light and the blinding | 64 255 96 |
| `damage` | damage to everything it reaches which can take it | 0 |
| `blind` | seconds the player is blinded, 0 = not | 1.5 |
| `blindalpha` | strength of the blinding, 0 - 255 | 160 |
| `pressure` | wave the player feels, 1 = like a grenade, 0 = none | 1 |
| `opacity` | 0 to 1, how much of the picture behind it the wave covers | 1 |
| `column` | height of a pillar of light rising from the centre, 0 = none | 0 |
| `core` | radius of a glowing core on the ground at the centre, 0 = none | 0 |
| `dust` | wall of dust the front pushes over the ground, 0 = none, up to 2 | 1 |
| `light` | strength of the dynamic lights, 0 = none, up to 5. A light over the centre with shadows, eight which run with the front and short flashes of the lightning; they need `r_effect_lights` | 1 |
| `shake` | screen shake while the wave runs, 0 - 16 | 0 |
| `target` | fired when the wave is gone | |

Spawnflag 1: the entity removes itself after one wave.

Every trigger starts one wave; while it runs, further triggers are ignored.

## As a scene of a flight

For a picture only, seen from far away, switch off what the wave does to the player and make it large:

```
env_energywave: radius 12000, speed 1800, column 4000, core 500, shake 6, blind 0, pressure 0
```

Above a radius of 3000 the start sound is `EnergyWave.StartHuge`, which is deep and heard everywhere.
Run the flight itself with `trigger_camera` and `path_corner`, and start both with a `multi_manager`.
The example map [cold_start](../example_maps.md) has such a scene.

The sounds are `EnergyWave.Start` and `EnergyWave.Hit` (see [sound scripts](../sound_scripts.md)).
The pictures are `gfx/effects/energywave_wall.png` (a strip which closes around, crest near the top) and
`gfx/effects/energywave_ring.png` (the ring on the floor): green is the body of the wave and takes the
colour, red is its glow.
