# multi_manager

This entity can activate up to 64 other entities after specified delays. To use it, turn off "SmartEdit", click "Add", and enter the entity name as the "Key" and its activation time as the "Value". Repeat for each entity. Targets beyond the 64th are ignored and reported in the console.

To name the same target more than once, add a number after `#` to the key: `door#1`, `door#2`.

A key with the name of an entity field, such as `target`, `angles`, `delay` or `master`, sets that field and is not a target. So an entity with such a name cannot be in the list.

`entity_check` in the console reports targets of the list which do not exist. With `developer 1` the console also names a target which does not exist when it is fired (once per target), a manager without targets, a delay which is not a number and a manager locked by its master.

## Use types

The delay of a target can have a suffix: `1.5#off`, `#on` or `#toggle` (default). `#kill` removes the target, `#forward` passes on the received type and `#reverse` turns it around.

## Properties

- **`Name`** - Entity name
- **`Master`** - Master name required for activation
- **`Delay`** - Time before the list starts, added to the delay of every target

## Spawnflags

- **`Multithreaded`** - Allows multi_manager to be started again while it is already running
- **`Loop`** - Loops until it is triggered again. `Multithreaded` has no effect then, so that there is one loop to stop.
- **`Kill after fire`** - Remove after activation
- **`Start On`** - Initially on
- **`Instant`** - Targets without delay are fired in the same frame

Triggered with the use type "set", all targets fire at once without their delays.

Entities which trigger each other without a delay, such as `Instant` managers or a `trigger_relay` which targets itself, would run forever. Such a chain is stopped after 128 nested or 4096 activations, with an error in the console.
