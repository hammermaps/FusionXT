# env_tumbleweed

Dry bushes which the wind rolls across the ground. Each one is a ball of PhysX: it bounces over bumps, hops in gusts, stops at
walls and fences. The player walks through and kicks it away, explosions throw it. Bullets and monsters pass through it.

The entity keeps `count` of them on the way. New ones appear on a line across the wind through the entity; at the start they are
spread along the way. One which is older than `lifetime`, farther than `range`, stuck or in water fades out. The weeds are not
saved, after loading the entity makes new ones.

| Key | Meaning | Default |
|-----|---------|---------|
| `angles` | the yaw is the direction of the wind | 0 |
| `count` | number on the way, up to 16 | 6 |
| `radius` | half width of the line on which they appear | 400 |
| `range` | distance until they vanish | 2400 |
| `windspeed` | units per second | 160 |
| `gust` | 0 steady, 1 strong gusts | 0.5 |
| `lifetime` | seconds | 30 |
| `scalemin`, `scalemax` | size | 0.6, 1.2 |
| `renderamt` | opacity, 1 - 255 | 200 |
| `model` | another model, with three bodies and a radius of 22 units | `models/tumbleweed.mdl` |

Spawnflag 1: off at the start. Using the entity switches it on and off.

The model is made by `scripts/make_tumbleweed_model.py`. Without PhysX nothing appears. The map `cold_start` has two of these
entities.
