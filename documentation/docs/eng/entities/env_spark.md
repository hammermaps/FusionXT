# env_spark

Entity that emits electrical sparks.

## Properties

- **`Name`** - Entity name
- **`Parent`** - Name of the entity to attach to
- **`Pitch Yaw Roll`** - Angles
- **`Max Delay`** - Maximum time in seconds between spark emissions

## More keys

- **`streak_count`** - Number of streaks
- **`streak_velocity`** - Speed of the streaks
- **`spark_duration`** - Seconds the flash is shown
- **`spark_scale_min`** - Smallest size of the flash
- **`spark_scale_max`** - Largest size of the flash
- **`spark_volume`** - Factor on the volume of the spark sound
- **`spark_silent`** - `1` plays no sound
- **`model`** - Sprite of the flash

## Spawnflags

- **`Toggle`** - Allows the spark to be switched on and off
- **`Start ON`** - Starts the spark enabled (used with Toggle)
