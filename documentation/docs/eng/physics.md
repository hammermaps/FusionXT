---
sidebar_position: 7
description: "What PhysX moves in PrimeXT-GM and how to switch it on."
---

# Physics

| What | How | Switch |
|---|---|---|
| Crates and barrels which tip, stack, float and are thrown by explosions | [func_pushable](./entities/func_pushable.md) with `physics 1` | `sv_physics_pushables 1` for all, to try it |
| Free brush bodies | [func_physbox](./entities/func_physbox.md), [env_physbox](./entities/env_physbox.md), [physboxmaker](./entities/physboxmaker.md) | |
| A car which can be driven | [func_vehicle](./entities/func_vehicle.md) | |
| Ropes as chains of capsules | [env_rope](./entities/env_rope.md) with `physics 1` | |
| Gibs | automatic near players | `sv_physics_gibs` (most at once, 0 = none) |
| Lying ammunition and weapons | automatic | `sv_physics_items` |
| Thrown hand grenades, spores and satchel charges | automatic: grenades bounce and roll, spores bounce, satchels tumble, lie flat and swim | `sv_physics_grenades` (0 = flight of the engine) |
| Blast of explosions | monsters, items and bodies are thrown away, big ones less, walls shield; players are pushed by the damage as before | `sv_blast_push` (strength, 0 = off), `sv_blast_push_water` (factor under water, 1.6: further, harder and without lifting) |
| Ejected shells and spark sources | automatic | `sv_physics_shells` |
| Pieces thrown up by explosions | automatic | `sv_blast_debris` |
| Dry bushes in the wind | [env_tumbleweed](./entities/env_tumbleweed.md) | |

`sv_fps` sets fixed simulation steps (60 in single player), so that ropes and bodies behave alike at every frame rate.

![The drivable vehicle (`vehicles_demo`)](../../static/img/screens/vehicle.jpg)

*The drivable vehicle (`vehicles_demo`).*

![A rope to climb and swing on (`rope_test`)](../../static/img/screens/rope.jpg)

*A rope to climb and swing on (`rope_test`).*

## Trying it

`func_physbox`, `env_physbox`, `push_test`, `rope_test`.

## PhysX version

The build uses PhysX 5.5 from the port of vcpkg (`external/vcpkg/ports/physx`), on 64 bit only. The port also
downloads NVIDIA's GPU binaries, which are not used. CMake 3.24 or newer is needed.

Collision meshes in `cache/` which an older version of the game has cooked with PhysX 4.1 are rejected and built
again on the next load ("Deprecated mesh cooking format" in the console, once per model).
