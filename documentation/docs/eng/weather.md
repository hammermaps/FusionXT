---
sidebar_position: 6
description: "Rain, snow, wet and snowy ground, clouds, lightning and dust."
---

# Weather

## What there is

| Part | Entity | Notes |
|---|---|---|
| Rain and snow over the map | [env_rain](./entities/env_rain.md), [env_snow](./entities/env_snow.md) | computed on the graphics card, lit by lamps, stopped by roofs, models and plants |
| Changes over time | [env_rainmodify](./entities/env_rainmodify.md) | |
| Rain in a room or box | [func_rainvolume](./entities/func_rainvolume.md), [func_snowvolume](./entities/func_snowvolume.md) | |
| Wet and snowy ground, puddles, mist | with `env_rain` | footsteps sound wet or snowy under the open sky |
| Drops on the camera, splashes and rings on water | automatic | |
| Clouds and sheet lightning | [env_clouds](./entities/env_clouds.md) | |
| Lightning which strikes | weather map buttons | hurts, shocks and shakes; a very large stroke raises a dome which throws out who is inside |
| Heat lightning, rainbow, wall of a sandstorm | [env_skyweather](./entities/env_skyweather.md) | the sandstorm wraps the map in brown fog |
| Sky at night, polar lights | [env_nightsky](./entities/env_nightsky.md), [env_aurora](./entities/env_aurora.md) | |
| Footprints of players and monsters | with `env_rain` and `env_snow` | in snow and on wet ground, see [env_rain](./entities/env_rain.md) |
| Harm of cold and sandstorm | [env_rain](./entities/env_rain.md), [env_skyweather](./entities/env_skyweather.md) | only under the open sky, with a warning |
| Sand and dust in the air | [env_airdust](./entities/env_airdust.md) | |
| Dry bushes rolled by the wind | [env_tumbleweed](./entities/env_tumbleweed.md) | PhysX bodies |

![A storm: rain, puddles and reflections on the wet ground (`weather_test`)](../../static/img/screens/rain_wet.jpg)

*A storm: rain, puddles and reflections on the wet ground (`weather_test`).*

![Falling and lying snow on the same map](../../static/img/screens/snow.jpg)

*Falling and lying snow on the same map.*

Pictures of all effects of the sky: [Effects of the sky](./sky_effects.md).

## Settings

`r_weather_wet` and `r_weather_snow` set wetness and snow from 0 to 1 for testing (-1 takes the map).
`r_weather_particles 0` draws rain and snow the old way.

Snow that lies somewhere stays for a while when something covers the place, a passing platform for
example: `r_weather_cover_time` sets the seconds until it is gone (120).

The snow on the ground takes its picture from `gfx/weather/snow.tga` (repeating, one texture covers
256 units) and is plain white without the file. With an installed Opposing Force the staging script
`stage_opfor.sh` takes `snow_01` of its textures. Put a picture of your own there to change it.

## Trying it

`map weather_test` (and `weather_bsp` for BSP30): all kinds of weather, switched with buttons.
