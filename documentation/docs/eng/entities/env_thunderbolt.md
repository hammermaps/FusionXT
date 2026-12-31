# env_thunderbolt
Strokes of lightning. A stroke goes as in nature: a faint leader feels its way down with its branches, then the channel lights up and flickers a few times. Its light throws shadows, the clouds light up and the thunder arrives by its distance. Near ones shake the view and ring in the ears.

## Strength and danger
Every stroke has a strength. Most are usual ones, about one in three is small and one in twenty huge. It sets the width and branches of the channel, the light, the thunder, the reach and the fire.

- **Direct hit:** players and monsters die at once. Only big ones with more than 500 health survive and take heavy damage.
- **Near:** an electric shock, weaker with the distance, with a flash and shaking for players. Walls protect.
- **Huge ones** also send a wave along the ground with a faint white dome and dust. Players and monsters inside of the dome are thrown out.
- **Shaking:** every stroke shakes the ground around its spot, the stronger the wider and longer.

The ground gets a burnt spot and burns for a while. The fire hurts who stands in it. In water there is neither.

`env_lightning` is not this entity: it is the Half-Life name of [env_beam](./env_beam.md).

## Lightning of the weather
For a thunderstorm nothing else is needed: give [env_rain](./env_rain.md), [env_snow](./env_snow.md), `func_rainvolume` or `func_snowvolume` the key **`lightning`**, strokes per minute. Weather of the whole map strikes around the players, weather at a place or in a volume strikes inside it. Only places under open sky are hit, high ones more often.

## Properties
- **`Name`** - Entity name.
- **`rate`** - Strokes per minute. With `0` every trigger is one stroke, otherwise triggering turns the storm on and off.
- **`radius`** - Strikes at random under open sky this far around the entity. `0`: straight down from the entity.
- **`mindistance`** - No closer to the entity than this, with `radius`
- **`energy`** - Strength: `0` at random, `0.5` small, `1` usual, `2` and more huge (up to 5)
- **`damage`** - Shock next to the spot for a usual stroke (60), 0 makes the stroke harmless, also the direct hit
- **`damageradius`** - Reach of the shock for a usual stroke (220)
- **`firetime`** - Seconds the ground burns (8), 0 = no fire
- **`Target`** - Triggered with every stroke

As a brush entity it strikes inside the brush, from its top, also indoors.

## Spawnflags
- **`Start off`** (1) - A named entity with a `rate` waits for its trigger.
- **`No burnt spot`** (2)

![A bolt striking into the map](../../../static/img/screens/sky_lightning_bolt.jpg)

More pictures: [Effects of the sky](../sky_effects.md).
