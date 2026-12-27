# env_thunderbolt
Strokes of lightning. A stroke goes as in nature: a faint leader feels its way down with its branches, then the channel lights up and flickers a few times. Its light throws shadows, the clouds light up and the thunder arrives by its distance. Near ones shake the view and ring in the ears.

Where it hits, what is near takes damage, the ground gets a burnt spot and burns for a while. The fire hurts who stands in it. In water there is neither.

`env_lightning` is not this entity: it is the Half-Life name of [env_beam](./env_beam.md).

## Lightning of the weather
For a thunderstorm nothing else is needed: give [env_rain](./env_rain.md), [env_snow](./env_snow.md), `func_rainvolume` or `func_snowvolume` the key **`lightning`**, strokes per minute. Weather of the whole map strikes around the players, weather at a place or in a volume strikes inside it. Only places under open sky are hit, high ones more often.

## Properties
- **`Name`** - Entity name.
- **`rate`** - Strokes per minute. With `0` every trigger is one stroke, otherwise triggering turns the storm on and off.
- **`radius`** - Strikes at random under open sky this far around the entity. `0`: straight down from the entity.
- **`mindistance`** - No closer to the entity than this, with `radius`
- **`damage`** - At the spot (60), 0 is harmless
- **`damageradius`** - Reach of the damage (160)
- **`firetime`** - Seconds the ground burns (8), 0 = no fire
- **`Target`** - Triggered with every stroke

As a brush entity it strikes inside the brush, from its top, also indoors.

## Spawnflags
- **`Start off`** (1) - A named entity with a `rate` waits for its trigger.
- **`No burnt spot`** (2)
