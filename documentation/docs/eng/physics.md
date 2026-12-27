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
| Ejected shells and spark sources | automatic | `sv_physics_shells` |
| Pieces thrown up by explosions | automatic | `sv_blast_debris` |
| Dry bushes in the wind | [env_tumbleweed](./entities/env_tumbleweed.md) | |

`sv_fps` sets fixed simulation steps (60 in single player), so that ropes and bodies behave alike at every frame rate.

## Trying it

`func_physbox`, `env_physbox`, `push_test`, `rope_test`.

## PhysX version

The build uses PhysX 4.1. PhysX 5.5 can be chosen instead:

```sh
ENABLE_PHYSX5=1 scripts/build_primext.sh   # or -DENABLE_PHYSX5=ON
ENABLE_PHYSX5=0 scripts/build_primext.sh   # back to 4.1
```

| | PhysX 4.1 (default) | PhysX 5.5 |
|---|---|---|
| Platforms | all which build with PhysX | 64 bit desktop only, tested on Linux x64 |
| vcpkg port | `vcpkg_ports/physx` | `external/vcpkg/ports/physx`, downloads NVIDIA's GPU binaries which are not used |
| Ropes | joints with projection | PhysX 5 has no projection |

Cooked collision meshes in `cache/` of one version are rejected by the other one and built again on the next load
("Deprecated mesh cooking format" in the console, once per model).

Time of one physics step with falling boxes (release build, i.e. `RelWithDebInfo`, two runs each):

| Boxes | PhysX 4.1 | PhysX 5.5 |
|---|---|---|
| about 60 | 0.05 ms | 0.04 ms |
| about 200 | 0.42 and 0.54 ms | 0.36 and 0.38 ms |

At 60 steps a second both are small against a frame.
