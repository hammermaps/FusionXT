# info_portal_destination

An exact copy of [info_target](./info_target). Can be used as a camera for func_monitor. The **`Force to Client`** flag is enabled by default.

## Properties

- **`Name`** - Entity name
- **`Parent`**  - Name of the entity to attach to
- **`Pitch Yaw Roll`** (`angles`) - direction in which one comes out of a [func_portal](./func_portal). Who walks straight into the portal leaves it looking along the yaw of the destination; a look or movement at an angle to the entry is kept at the same angle to the exit. The picture seen in the portal turns with it.

The angles of the `func_portal` are the direction in which it is walked into. Leave room in the exit direction, and do not point the exit of one portal straight into another one which is close: who keeps walking passes it at once.
