# env_skyzone

Changes the sky while the game runs, for example on the way through a tunnel. The new sky
pictures are loaded and the reflections (`env_cubemap` and the cubemap of the sky) are
rendered again, one cubemap per frame.

As a brush it is a zone which the player walks through, as a point entity it is switched by
triggers. Place it where the sky cannot be seen: the change is immediate.

## Keys

| Key | Meaning |
| --- | --- |
| `skyname` | Sky in `gfx/env/`, without the side suffix |
| `backsky` | Sky when walking against `angles`. Empty: `skyname` in both directions |
| `angles` | Direction of the zone, only used with `backsky` |
| `target` | Fired when switched to `skyname` |
| `backtarget` | Fired when switched to `backsky` |
| `master` | Multisource which has to be active |

`target` and `backtarget` are meant for what belongs to the other side: `env_fog`,
`env_clouds`, music.

## Use

`on` shows `skyname`, `off` shows `backsky`, `toggle` swaps between the two. The state is
`on` while `skyname` is shown.

## Limits

- The sky is the server variable `sv_skyname`, so all players of a multiplayer game see the same one.
- Light which `light_environment` baked into the lightmaps stays as it is.
- The 3D sky of `env_sky` is not switched.

## Example

`devkit/example_maps/skyzone_demo.map`: a tunnel between two yards, the zone in its middle.
`scripts/build_weather_demo.sh` compiles it.
