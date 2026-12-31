# multisource

The multisource entity activates another entity only after several conditions have been met. It takes up to 64 inputs, more are ignored and reported in the console. With `developer 1` the console also reports a multisource without inputs, which always counts as on, and a target which does not exist.

## Properties

- **`Name`** - Entity name
- **`Target`** - Entity to activate
- **`Target when Off`** - Activated when the states change in the reverse direction
- **`Global State Master`** - Name of the global variable set by **env_global** to control the multisource state
