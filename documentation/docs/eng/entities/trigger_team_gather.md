# trigger_team_gather

Calls the team to a zone and fires its `target` only when all of them are
there: a lift that waits for the team, a train, a story scene or an ambush.
A brush entity; the brush is the zone and has to include the floor.

Fire it from the button instead of the lift and give it the lift as `target`.
The team is every living teammate (see [allied soldiers](../soldier_ai.md)).
Without a team it fires at once. It works whatever the AI switches are set to.

The members walk to their places, so the map needs a way there (`info_node`
for anything but a straight line). Whoever lies on the ground is moved to the
zone when the others are there.

| Key | Meaning |
|---|---|
| `targetname` | Name the button fires. Fired again while the team is on its way it does nothing, `off` cancels. |
| `target` | Fired when all are in place and the player is in the zone. |
| `spot` | Targetname of point entities (for example `info_target`) used as places. They may lie outside of the zone. Blank: places in the zone. |
| `timeout` | Seconds to wait, 20 by default, 0 waits forever. |
| `fail_target` | Fired when the time is up and nobody is moved. |
| `message` | Shown to the player while waiting. |
| `master` | The usual lock. |

| Flag | Meaning |
|---|---|
| 1 | The team is teleported at once. |
| 2 | The player entering the zone calls, again only after leaving it. |
| 4 | Does not wait for the player. |
| 8 | Only once. |
| 16 | After the timeout the missing ones are teleported and it fires. |
| 32 | They stay at their places until it is fired again or switched off. |
| 64 | With 32: they crouch there. |

After firing, members who followed the player follow again. While they share a
moving lift or train with the player they ride along.

Test map: `devkit/example_maps/train_test/build.sh`, then `entity_fire gather`.
