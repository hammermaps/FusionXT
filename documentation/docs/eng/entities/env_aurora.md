# env_aurora

Polar lights in the night sky: curtains of light which drift behind the clouds and show up in water. They are only seen where the sky picture is dark. The newest active entity decides; without a name it is active from the start.

## Properties

- **`strength`** - Strength, 0 to 1
- **`rendercolor`** - Color at the lower edge, `0 0 0` is green
- **`uppercolor`** - Color further up (violet)
- **`angles`** - The yaw is the direction in which the curtains stand
- **`height`** - Degrees above the horizon where they start
- **`windspeed`** - How fast they drift, 1 is usual
- **`fadetime`** - Seconds to appear or vanish when used

## Spawnflags

- **`Start active`** - On from the start although it has a name

## Cvar

`r_sky_aurora 0` hides them. The graphics level `low` does that too.

![Polar lights](../../../static/img/screens/sky_aurora.jpg)

More pictures: [Effects of the sky](../sky_effects.md).
