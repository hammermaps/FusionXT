# env_energywave

A wall of energy which starts at the entity and runs outwards in all directions, like a wave of water.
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
| `target` | fired when the wave is gone | |

Spawnflag 1: the entity removes itself after one wave.

Every trigger starts one wave; while it runs, further triggers are ignored.

The sounds are `EnergyWave.Start` and `EnergyWave.Hit` (see [sound scripts](../sound_scripts.md)).
The pictures are `gfx/effects/energywave_wall.png` (a strip which closes around, crest near the top) and
`gfx/effects/energywave_ring.png` (the ring on the floor): green is the body of the wave and takes the
colour, red is its glow.
