# env_lasermirror

A mirror for [env_mirroredlaser](env_mirroredlaser.md): sends the beam along its own angles. Using it switches it off and on.

## Keys

| Key | Meaning |
| --- | --- |
| `activated_target` | fired when the beam arrives |
| `snoozed_target` | fired when the beam leaves |
| `searchdistance` | range from here |
| `globalstate` | global state which permits `activated_target` |
| `useglobalstatewhen` | permitted when the state is: -1 always, 0 off, 1 on, 2 dead |

## Flags

| Flag | Meaning |
| --- | --- |
| 1 | the beam ends here |
| 2 | fire `activated_target` only once |

More: [Half-Life: Decay entities](../decay_entities.md).
