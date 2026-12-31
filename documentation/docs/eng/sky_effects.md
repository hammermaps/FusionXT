---
sidebar_position: 6
description: "Clouds, stars, moon, shooting stars, polar lights, lightning bolts, rainbow and sandstorm, with pictures."
---

# Effects of the sky

The effects are drawn over the sky picture of the map, so they need no new skybox. Most of them also show in water.
The pictures were taken in the running game on `weather_test`, with a sunset sky and a plain night sky.

![The sunset sky without any effect](../../static/img/screens/sky_plain.jpg)

*The sky picture alone, for comparison.*

## Clouds

[env_clouds](./entities/env_clouds.md) lets two layers of clouds drift over the sky. `coverage` sets how much of the sky
they hide, `darkness` and `overcast` how heavy they look. Without the entity, clouds gather by themselves while rain or
snow falls on the whole map.

![Loose clouds](../../static/img/screens/sky_clouds_broken.jpg)

*`coverage 0.55`, `darkness 0.45`.*

![A closed cloud cover](../../static/img/screens/sky_clouds_overcast.jpg)

*`coverage 0.95`, `darkness 0.95`, `overcast 0.7`: the sky turns grey.*

## Stars and milky way

[env_nightsky](./entities/env_nightsky.md) adds stars and the milky way, which turn slowly. They only show where the sky
picture is dark.

![Stars and milky way](../../static/img/screens/sky_stars.jpg)

*`stars 1`, `milkyway 1`.*

## Moon

The same entity draws the moon, with its phase, size, height and direction. Clouds pass in front of it. The moon does
not light the map.

![The moon](../../static/img/screens/sky_moon.jpg)

*`moon 1`, `moonphase 0.4`, `moonsize 5`.*

![The moon between clouds](../../static/img/screens/sky_moon_clouds.jpg)

*The same with `env_clouds`.*

## Shooting stars

`meteors` sets how many cross the sky per minute, `fireballs` the share of large ones which light the sky around them.

![A fireball](../../static/img/screens/sky_fireball.jpg)

*A fireball.*

## Polar lights

[env_aurora](./entities/env_aurora.md) hangs drifting curtains of light in the night sky. `rendercolor` and `uppercolor`
colour the lower edge and the top.

![Polar lights in front of the milky way](../../static/img/screens/sky_aurora.jpg)

*`strength 1` with the default colours, together with stars.*

## Lightning which strikes

[env_thunderbolt](./entities/env_thunderbolt.md) lets forked bolts strike into the map, once for each trigger or
`rate` times a minute. A stroke lights up its surroundings, leaves a burnt spot and a fire and shocks who stands next
to it. `energy` sets its strength.

![A bolt striking into the map](../../static/img/screens/sky_lightning_bolt.jpg)

*`energy 1.6`.*

## Heat lightning

[env_skyweather](./entities/env_skyweather.md) with `flashes` lights up the clouds far away; `rumble` sets the volume of
the thunder which follows. It shows best on a dark or dull sky. There is no bolt to see, only the clouds light up.

![A flash in the clouds](../../static/img/screens/sky_heat_lightning.jpg)

*A flash behind the horizon.*

## Rainbow

`rainbow` of `env_skyweather` draws the bow and its fainter second one opposite of the sun. It needs the dynamic sun of
the map.

![Rainbow with its second bow](../../static/img/screens/sky_rainbow.jpg)

*`rainbow 1`.*

## Sandstorm

`sandstorm` of `env_skyweather` raises a wall of dust. With `visibility` 0 it stays on the horizon; with a distance it
reaches the map as brown fog, and monsters see no farther than the player. With `damage` it also harms who stays under
the open sky.

![The wall of a sandstorm on the horizon](../../static/img/screens/sky_sandstorm_wall.jpg)

*`sandstorm 0.45`, `visibility 0`: the storm on the horizon.*

![Inside of the sandstorm](../../static/img/screens/sky_sandstorm_fog.jpg)

*`sandstorm 0.8`, `visibility 6000`: the storm has arrived.*

## Changing the sky, 3D sky

[env_skyzone](./entities/env_skyzone.md) exchanges the sky picture while the game runs. [env_sky](./entities/env_sky.md)
projects a room of the map into the sky, to show distant buildings or landscape.

![A 3D sky](../../static/img/screens/sky_room.jpg)

*A 3D sky.*

## Trying it

The map `sky_demo` has a button for each effect; the name of a button shows in front of it, the last one switches all
off. It lies compiled in `maps/`, so `map sky_demo` in the console starts it. Its source and the script which writes
it are in [devkit/example_maps/sky_demo](https://github.com/hammermaps/PrimeXT-GM/tree/master/game_dir/devkit/example_maps/sky_demo).

On any map the console command `sky` shows ready looks:

```
sky storm        // or cloudy, overcast, rainbow, sandstorm, night, meteors, aurora, clear
sky night 10     // fades over 10 seconds
sky map          // the sky of the map again
```

The looks are in `scripts/sky_presets.json`, where own ones can be added. `sky` alone lists the names.

Single entities can be made as well: `entity_create env_aurora strength 1`, and `entity_remove env_aurora` takes it
away again.

`r_sky_clouds`, `r_sky_night`, `r_sky_aurora` and `r_sky_weather` set to 0 turn the groups off. The quality level "low"
does the same for the night sky, polar lights and the sky weather.
