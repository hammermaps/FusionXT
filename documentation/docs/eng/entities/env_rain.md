# env_rain

Creates rain. There are two ways to use it:

- **Controlled by [env_rainmodify](./env_rainmodify):** `Drops for each period` is 0. It fades between amounts and has wind. This kind can also snow.
- **On its own:** `Drops for each period` is set. It is turned on and off with its name and can be limited to an area. For snow there is [env_snow](env_snow.md), for an area with the shape of a brush [func_rainvolume](func_rainvolume.md) and [func_snowvolume](func_snowvolume.md).

## Properties for rain on its own

- **`Name`** - Entity name. Without one, it is active from the start
- **`Drops for each period`** (`intensity`) and **`Period`** (`update_period`) - Together they are the amount: 150 every 0.3 seconds is normal, 0 stands for `env_rainmodify`
- **`Color`** (`rendercolor`) - Without a color it has the color of the sky. Only for a limited area
- **`Visibility`** (`renderamt`) - Only for a limited area
- **`Distance from the center`** (`distance`), **`Lowest start`**, **`Highest start`** (`min_height`, `max_height`) - The area with `Localized`. The drops begin in the middle between both heights and fall to the ground or the water
- **`Place`** (`position`) - Center as [map value](../map_values.md), it may move
- Flags: **`Start active`**, **`Localized`** (only around the entity, also below a roof), **`Distance is a radius`**, **`No splashes`**

Without `Localized` it rains everywhere below the sky, no matter where the entity is. If several are active, the newest one counts. The keys for the size, speed and sprites of single drops of other projects have no effect, the drops are drawn by the renderer.

## Properties for `env_rainmodify`

- **`Rain Distance`** - Radius around the player in which rain or snow falls
- **`Weather Type`** - Precipitation type
- **`Wet surfaces at the start`** (`m_flWetness`) - 0 is dry, 1 is wet with puddles
- **`Snow on surfaces at the start`** (`m_flSnow`) - 0 is none, 1 is a closed cover
- **`Mist on the ground while it rains`** (`m_flMist`) - Factor for the density, 0 is off, default 1

:::info Note
With `env_rainmodify`, the entity's height determines the global height from which the rain falls.
:::

## Lightning
With the key **`lightning`** (strokes per minute) the weather brings a thunderstorm, see [env_thunderbolt](./env_thunderbolt.md). It works with rain on its own, not together with the properties of `env_rainmodify`.

## Wet and snowy surfaces

Rain makes the surfaces of the map darker and smoother, and puddles that reflect the sky appear on level ground. Snow covers everything that isn't too steep. No settings of the materials are needed.

- What is below a roof stays dry. The renderer measures from the height of the entity where drops land, so place it below the sky and above all roofs. Rain on its own always falls from the sky.
- Models placed with [env_static](./env_static) keep rain and snow off as well, solid or not. Their real shape counts, so a building may be a model. Fences and leaves (masked textures), [env_model](./env_model) and models that move let everything through.
- The strength depends on `Drips per second` of [env_rainmodify](./env_rainmodify), 1000 is the full effect. Surfaces get wet within 30 seconds and dry within 120 seconds. Weather that is already active when the map starts has its full effect at once.
- Snow stays when it stops snowing.
- Players hear steps in snow wherever the cover lies under the open sky: while it snows, after it has stopped and on maps which start with `m_flSnow` above 0.2. They are added to the step of the ground and need `player/pl_snow1` to `pl_snow4` (data of Opposing Force). While it only rains, the steps sound wet. `sv_weather_footsteps 0` turns both off.
- Players leave footprints in the snow under the open sky, which point where they face and fade after `r_footprint_time` seconds (60). Ground which the rain has made wet shows fainter prints, which dry after a quarter of that time. `r_footprints 0` turns them off. Monsters leave them as well: `scripts/footprints.json` says by the name of the model whether it is a boot, a claw or a paw, how large and how far apart (`shape`, `size`, `stride`, `spread`); a model which is not listed leaves none. `r_footprints_reload` reads the file again, `r_footprints_info` counts the prints which can be seen.
- The picture of the snow cover is set with `Picture of the snow cover` (`snow_texture`) on `env_rain` or [env_snow](env_snow.md): a `tga`, `dds` or `png` file such as `gfx/weather/snow.tga`, which is also used when the key is empty. It repeats every 256 units and is brightened a little. `none` gives plain white, as does a map without any such file. Pictures up to 32 pixels wide are not used.
- `m_flWetness` and `m_flSnow` are for a map that is wet or snowy without rain. When rain or snow falls, the values follow the weather.
- Models, grass and plants get wet or white, too. Players, monsters and what they carry keep less snow than things that lie still. The weapon in the hands of the player is not changed.
- Puddles reflect only the sky, not buildings.

## Mist

While it rains, light mist lies on the low ground around the player, not on roofs and not inside of buildings. It has the brightness of the sky, comes up within 20 seconds and disappears within a minute after the rain. Snow has no mist.

## Rain, snow and drops on the camera

- The graphics card moves the drops and flakes, so their number costs hardly anything on the processor. They have the brightness of the sky, lamps of the map, dynamic lights and the flashlight brighten the ones around them. They are slanted by the wind of [env_rainmodify](./env_rainmodify) with gusts, and disappear in fog.
- Nothing falls below a roof. The renderer uses the same heights as for the wet surfaces.
- The eight strongest lamps around the player are used, and only lamps that rain can reach. A lamp may hang below a small cover, but not inside of a building.
- Rain splashes and leaves rings on level ground and on `func_water`.
- Drops of water collect on the camera when the player looks up in the rain. They blur the picture, run down and dry when the player looks down or goes below a roof. Snow leaves fewer drops.
- `Drips per second` 1000 is the full density. `Rain Distance` is only used by the classic drawing.

## Settings

`r_weather_particles` is the density from 0 to 1, 0 returns to the classic sprites. `r_weather_lens 0` switches the drops on the camera off. Both are saved.


Settings to try it out (not saved): `r_weather_wet` and `r_weather_snow` from 0 to 1 replace the value of the map, -1 ends it. `r_weather_wet_time` and `r_weather_dry_time` are the seconds until everything is wet or dry. `r_weather_surfaces 0` switches the wet and snowy surfaces off, `r_weather_mist 0` the mist.

The map `weather_test` shows all of it: a row of buttons in front of the start switches clear sky, drizzle, heavy rain with puddles, thunderstorm, snow, wind, fog, single and huge strokes of lightning, a test person and wet or snowy surfaces at once. Standing in front of a button shows what it does. `scripts/build_weather_demo.sh` compiles it into the staged game (`stage_mod.sh` does it too).

While a map has rain or snow of its own with a name, this weather decides. With all of it off, the amount and wind of `env_rainmodify` count again.

## Keys for rain and snow at a place or in a volume

These have an effect with the flag "Localized" and in `func_rainvolume`/`func_snowvolume`:

- `splash_rendercolor`, `ripple_rendercolor` (rain): colour of the splashes on the ground and on water.
- `raindrop_min_speed`/`raindrop_max_speed`, `snowflake_min_speed`/`snowflake_max_speed`: falling speed.
- `snowflake_min_size`/`snowflake_max_size`: size of the flakes, compared to the usual 2 to 2.5.
- Flag 128: no splashes on water. Flag 512: fall through water.

The drops and flakes are drawn by the renderer.

Rain of the whole map also brings clouds over the sky, see [env_clouds](./env_clouds.md).

## Harm

With `damage` above 0, a player who stays too long takes damage every two seconds; `exposure` is the time until then (30
seconds). Halfway there a warning shows. Only the open sky is cold: a roof or a room protects. Out of it one recovers three times as fast as the harm built up.
