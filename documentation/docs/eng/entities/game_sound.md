# game_sound

Plays a sound which has no place in the map: it sounds the same everywhere, for example a voice or a signal in the
player's helmet. Use `ambient_generic` for sounds which come from somewhere.

## Properties

- **`Name`** - Entity name
- **`Sound`** - The sound file, relative to `sound/`
- **`Volume`** - 1 to 10, default 10

## Spawnflags

- **`All players`** - Everybody hears it. Without the flag only the player who fired the entity does (in single player
  always the player).
- **`Only once`** - The entity is removed after it has played

## Triggering

`Use` plays the sound, `USE_OFF` stops it.
