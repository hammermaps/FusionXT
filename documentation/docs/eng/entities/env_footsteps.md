# env_footsteps
The steps of the player sound like another material, for example snow in a yard or metal under a thin floor texture.

- **`material`** - Name of a material in the [material files](../working_with_materials.md). Its step sounds are played.
- **`Name`** - For the use as a switch.

As a **brush** it is a zone: inside of it the steps are those of `material`. As a **point entity** triggering switches the material on and off for the activator (the first player if a trigger has none), it stays until it is switched off and is saved. A zone goes before the switch.

In water and on ladders the usual sounds stay.
