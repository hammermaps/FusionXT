# env_airdust

Sand, soot and dust in the air, as tiny specks which hang in the air and drift a little to and fro. In the open a wind (`windspeed`) can carry them over the ground,
in clouds and with gusts. Under a roof the dust stays calm. The motes are lit by the sky and by lamps, the flashlight included.

The newest entity that is on decides. One without a name is on from the start.

| Key | Meaning | Default |
|-----|---------|---------|
| `density` | 0 - 1 | 0.5 |
| `windspeed` | speed of the wind in units per second, 0: the dust stays in place | 0 |
| `angles` | the yaw is the direction of the wind | 0 |
| `motesize` | size of the motes | 1 |
| `rendercolor` | colour, 0 0 0 is sand | 0 0 0 |

Spawnflag 1: on at the start, for an entity with a name.

The setting `r_weather_particles` (0 - 1) lowers the number of motes like that of rain and snow, 0 turns them off.
