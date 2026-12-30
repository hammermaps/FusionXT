---
title: env_skyweather
---

Far weather in the sky: heat lightning on the horizon, a rainbow and the wall of a sandstorm. All of it is drawn by the sky
only, nothing reaches the map. Without a name it is on from the start, else it is turned on and off by its targets; of several
which are on the newest decides.

| Key | Meaning |
|---|---|
| `flashes` | Heat lightning per minute, 0: none |
| `rumble` | Volume of the thunder which follows some seconds later (0-1) |
| `rainbow` | Brightness of the rainbow (0-1). It stands opposite of the sun of the map; a high sun counts as a low one, else the bow would be below the horizon |
| `sandstorm` | Height of the sandstorm wall (0-1) |
| `angles` | The yaw tells where the lightning and the sandstorm are |
| `fadetime` | Seconds to come and go. A long time lets the sandstorm come closer |

Heat lightning is a sight for a dull or dark sky; in front of a bright noon sky it hardly shows. The rainbow needs the
dynamic sun of the map.

`r_sky_weather 0` turns it off (also with the quality level "low"), `r_sky_weather_info` prints what is shown.
