# env_waterfall
Water that falls from an edge: a sheet with streaks that gets faster and breaks up on the way down, drops thrown up where it hits and mist below. No brushes and no textures are needed.

## Placing it
Put the entity at the **middle of the edge** and turn its yaw to where the water goes. Without a `height` the water falls until it meets the ground or the surface of water, slime or lava. In the editor HammerTime the waterfall tool does this by dragging a line along the edge.

## Properties
- **`Name`** - Entity name. Triggering turns the water on and off.
- **`Pitch Yaw Roll`** - The yaw is the direction over the edge.
- **`width`** - Length of the edge (64)
- **`height`** - Height of the fall; 0 (default) measures it when the map starts
- **`flowspeed`** - How fast the water leaves the edge (60). Faster water lands further out.
- **`density`** - 0.1 to 1 (1): fewer drops and a thinner sheet
- **`mist`** - Mist below, 0 to 2 (1)
- **`rendercolor`** - Colour of the water, `0 0 0` is white
- **`sound`** - A looping sound where the water hits, for example `ambience/waterfall1.wav` of Half-Life

## Spawnflags
- **`Start off`** - The water waits for its first trigger.

## Notes
The water is only drawn: it does not push and does not hurt. Use [func_water](./func_water.md) for a pool below and `trigger_push` for a current.

The height is measured once, when the map starts. A floor which moves later does not change it.

![A waterfall in two steps and a narrow one beside it](../../../static/img/screens/waterfall.jpg)

The sheet gets faster on the way down, drops are thrown up and mist lies where the water hits. It takes its light from the map, so it is warmer in the sun and cooler in the shadow.

![Spray and mist over the pool](../../../static/img/screens/waterfall_pool.jpg)

The test map `waterfall_test` (`devkit/example_maps/waterfall_test/build.sh`) shows three of them.
