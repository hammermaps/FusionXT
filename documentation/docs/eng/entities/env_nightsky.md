# env_nightsky

Stars, the milky way, shooting stars and the moon. They are drawn by the sky shader behind the clouds, so clouds hide the
moon, and they show up in water. Stars and shooting stars are only seen where the sky picture is dark. The newest active
entity decides; without a name it is active from the start.

## Properties

- **`stars`** - Stars, 0 to 1
- **`milkyway`** - Milky way, 0 to 1
- **`rotation`** - Turning of the stars in degrees per minute
- **`meteors`** - Shooting stars per minute
- **`fireballs`** - Share of them which are large fireballs that light the sky around them, 0 to 1
- **`moon`** - Brightness of the moon, 0 for no moon
- **`angles`** - The yaw is the direction of the moon
- **`moonheight`** - Degrees of the moon above the horizon
- **`moonsize`** - Degrees across; the real moon has half a degree, 4 looks right in a game
- **`moonphase`** - 0 new moon, 0.25 half, 0.5 full, 1 new again
- **`fadetime`** - Seconds to appear or vanish when used

The moon does not light the map: its light belongs into `light_environment`.

## Spawnflags

- **`Start active`** - On from the start although it has a name

## Cvar

`r_sky_night 0` hides all of it. The graphics level `low` does that too.

![Stars, milky way and moon](../../../static/img/screens/sky_moon.jpg)

More pictures: [Effects of the sky](../sky_effects.md).
