# monster_alienflyer

A flying alien which follows [path_corner](path_corner.md)s and burns what is within 320 units below it. Without a path it goes after its enemy. A corner with flag 8 or 16 makes it attack there for 2.5 seconds. Small arms only hurt it at its weak spots. The model and sounds come from your copy of the mod (`scripts/stage_extra_mods.sh`).
It takes the common [keys of monsters](../monster_keys.md).

## Keys

| Key | Meaning |
| --- | --- |
| `target` | first path_corner |
| `death_target` | fired when it dies |

## Flags

| Flag | Meaning |
| --- | --- |
| 64 | hidden until it is triggered |

More: [figures of Azure Sheep and Decay](../mod_figures.md).
