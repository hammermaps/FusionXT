# trigger_enddecay

The end of a mission, by touch or use: holds all players, fades to black, shows `message` and goes on after `holdtime` + 3 seconds (7 without).

## Keys

| Key | Meaning |
| --- | --- |
| `message` | text to show |
| `success` | 0 the map starts again, 1 go to `nextmap`, without one the game ends |
| `nextmap` | map after a success |
| `holdtime` | seconds until it goes on |

## Flags

| Flag | Meaning |
| --- | --- |
| 1 | by use only |
| 2 | nothing happens after a success |

More: [cooperative play](../decay_coop.md).
