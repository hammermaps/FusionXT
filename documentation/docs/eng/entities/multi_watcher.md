# multi_watcher

Entity for implementing an if-else logic condition. It fires when specified entities are in the required states.

## Properties

- **`Name`** - Entity name
- **`Target('SmartEdit' for multiple)`** - Target activated when all conditions are met
- **`Delay`** - Time before firing
- **`Logic`** - Logic mode (AND, OR, NAND, NOR, XOR, XNOR). Enter the word in parentheses directly in the **logic** field.
- **`State To Watch`** - Shared state to watch for all entities. Leave blank to specify each entity's state individually. Valid states: ON, OFF, TURN ON, TURN OFF, IN USE, DEAD. Enter these words directly in the **state** field or beside each target name
- **`Target On Deactivation`** - Target activated when **multi_watcher** changes from ON (valid) to OFF (invalid).

## Spawnflags

- **`Start Off`** - Starts disabled; activate the entity to start watching (further activations toggle it on and off)

## Notes

- This entity can implement nearly any logic condition based on the internal state of entities. States are closely related to each entity's purpose: some entities, such as logic entities like **trigger_relay** and **trigger_auto**, are always off. Others can be IN USE while a player is using them. Elevators are ON while moving, and so on.

- Logic modes in plain language:
  - AND — All watched entities must enter the state specified in **multi_watcher** settings.
  - OR — One or more watched entities must enter the specified state.
  - NAND — Inverse of AND. Swaps **target** and **offtarget**.
  - NOR — Inverse of OR. Swaps **target** and **offtarget**.
  - XOR — Exclusive OR. Exactly one watched entity must enter the required state while the others remain in a known "false" state.
  - XNOR — Inverse of XOR.
- This entity is versatile and can be used for anything from combination locks to complex interactive scripted scenes that account for player actions.
- The entity is useful as a …

## Which states entities report

| Entity | States |
| --- | --- |
| doors, buttons, platforms, trains | ON and OFF at the two ends, TURN ON / TURN OFF while moving |
| `func_rotating` | OFF, TURN ON while it speeds up, ON at full speed, TURN OFF while it slows down |
| `func_pendulum` | ON while it swings, TURN OFF while it returns, OFF |
| `func_wall`, `func_wall_toggle` | ON when toggled (visible and solid), OFF |
| `func_breakable`, `func_pushable` | ON while intact, DEAD while it breaks (a breakable is removed right after) |
| `multi_manager` | ON while it works through its list (not for the copies of "multithreaded") |
| `env_beam`, `env_laser`, `env_bubbles` | ON, OFF |
| `env_shake` | ON for its duration |
| `env_fade` | TURN ON while the screen fades out, ON while it holds; with "Fade From": ON while it holds, TURN OFF while it fades in |
| `env_beverage` | ON while a can waits to be taken |
| `func_tankcontrols` | IN USE while a player is on them |

`trigger_relay` and `trigger_auto` have no state and are always OFF.
