# func_rainvolume

Rain inside of a brush, also below a roof. The brush itself is not visible. [env_rain](env_rain.md) does the same without a brush.

## Properties

- **`Name`** - Entity name. Without one, it is active from the start
- **`Drops for each period`** (`intensity`) and **`Period`** (`update_period`) - Together they are the amount: 150 every 0.3 seconds is normal
- **`Color`** (`rendercolor`) - Without a color it has the color of the sky. Only for a limited area
- **`Visibility`** (`renderamt`) - Only for a limited area
- **`Place`** (`position`) - Center as [map value](../map_values.md), it may move. The brush itself if empty

## Spawnflags

- **`Start active`**
- **`No splashes`**

## Notes

- It ends at the bottom of the brush, so let the brush end at the ground or at the surface of the water.
- It does not make the ground wet or white, and the wind has no influence.

## Harm

With `damage` above 0, a player who stays too long takes damage every two seconds; `exposure` is the time until then (30
seconds). Halfway there a warning shows. Everywhere inside the brush is cold, also under a roof, so it can be a freezer. Out of it one recovers three times as fast as the harm built up.
