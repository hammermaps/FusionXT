---
title: env_skyweather
---

Weather of the sky: heat lightning on the horizon, a rainbow and a sandstorm. Lightning and rainbow are drawn by the sky only;
the sandstorm also wraps the map in thick brown fog. Without a name it is on from the start, else it is turned on and off by its targets; of several
which are on the newest decides.

| Key | Meaning |
|---|---|
| `flashes` | Heat lightning per minute, 0: none |
| `rumble` | Volume of the thunder which follows some seconds later (0-1) |
| `rainbow` | Brightness of the rainbow (0-1). It stands opposite of the sun of the map; a high sun counts as a low one, else the bow would be below the horizon |
| `sandstorm` | Height of the sandstorm wall (0-1) |
| `visibility` | How far one sees in the sandstorm, in units. 0: the wall stays on the horizon and there is no fog |
| `angles` | The yaw tells where the lightning and the sandstorm are |
| `fadetime` | Seconds to come and go. A long time lets the sandstorm come closer: first the wall rises, then the fog arrives |

Heat lightning is a sight for a dull or dark sky; in front of a bright noon sky it hardly shows. The rainbow needs the
dynamic sun of the map.

Monsters lose sight as far as the player does: once the fog is there they do not notice anyone beyond `visibility`
(half as far again for the enemy they are after). This holds if one of the two stands under the open sky; allies still
see the player. When the storm is turned off they see clearly at once. While the storm is around, gusts of wind
(`ambience/des_wind1-3.wav` of Half-Life) are heard, quieter inside of buildings.

`r_sky_weather 0` turns the sky effects off (also with the quality level "low"), the fog of the sandstorm stays, `r_sky_weather_info` prints what is shown.

## Harm

With `damage` above 0, a player who stays too long takes damage every two seconds; `exposure` is the time until then (30
seconds). Halfway there a warning shows. This is the choking in the sandstorm: it needs a sandstorm with a `visibility` above 0 and only reaches under the open sky. Out of it one recovers three times as fast as the harm built up.

![Rainbow](../../../static/img/screens/sky_rainbow.jpg)

More pictures: [Effects of the sky](../sky_effects.md).
