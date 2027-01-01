---
sidebar_position: 12
---
# Example maps
The sources of the example maps are in `sdk/example_maps/` next to the game directory (`game_dir/devkit/example_maps/` in the repository). Compile them inside `fusionxt/maps/`, so that the compilers find the textures and WAD files.

![Hall of featureful_demo with signs for the groups of entities](../../static/img/screens/demo_featureful.jpg)

*`featureful_demo`: one station for each group of entities, from the Half-Life Featureful SDK.*

## sky_demo
A yard under an open sky with a button for every [effect of the sky](./sky_effects.md): clouds, night, shooting stars,
polar lights, lightning, rainbow and sandstorm. Compiled in `maps/`, start it with `map sky_demo`.

## cold_start
A large outdoor area made with [pxterrain](./tools/pxterrain.md): a terraced pit with a walkway, floodlights, ramps down to the bottom and a drain which falls into a basin, two broken radar dishes, a watch tower, a camp, and a bunker with stairs down to a maintenance station (corridor, generator room, supplies, store hall). It shows terrain, a painted sky, fog and `sky_sun`. Its textures, sky and `coldstart.wad` come with the game; people and some sprites are those of Half-Life.

```sh
cp sdk/example_maps/cold_start.map sdk/example_maps/cold_start_foliage.json fusionxt/maps/
cd fusionxt/maps
pxcsg cold_start && pxbsp cold_start && pxvis cold_start
pxrad -fastsky -bounce 4 "$PWD/cold_start"
```

Dry grass, scrub and dead trees are scattered over the ground by [vegetation profiles](./vegetation.md)
(`cold_start_foliage.json`); single plants at the crater rim are `env_foliage` entities.
The wind carries sand over the ground ([env_airdust](./entities/env_airdust.md)); in the bunker only calm dust floats.
Tumbleweeds cross the road ([env_tumbleweed](./entities/env_tumbleweed.md)).

Call the compilers with their path in `sdk/`. The map sets `_format pxwm` itself. Start it with `+map cold_start`.

A scripted flight shows the experiment below ground going wrong: a camera flies towards the crater,
an [energy wave](./entities/env_energywave.md) with its pillar of light breaks out and catches it. It is
started by the name `cascade` (console: `entity_fire cascade`); a map can fire that name with any trigger.

To change the landscape, edit `terrain.json`, `make_scene.py`, `pit.py` (the pit) or `bunker.py` (entrance and rooms) in `example_maps/cold_start/` and run `build.sh` there; this needs the repository.

## background
A frozen copy of the site (changes to cold_start do not reach it) without a player, as the picture behind the main menu. The camera circles the pit, flies down through the bunker
portal, follows the stairs and the corridor to the generator room and the store hall, fades to black and starts again. Below the
ground dynamic lights ([env_dynlight](./entities/env_dynlight.md)) flicker and pulse, two of them turn as warning beacons.

## outlands

The demo maps of Spirit of Half-Life as one world which is walked through: the court of `spiritdemo` leads through a cave to the canyon of `weathdemo`, the hall of `gruntbattledemo` lies behind the service door beside its start room, and a corridor leads from that room to the store hall of `cold_start`. Every connection is marked at both ends with a frame in yellow and black. Built by `game_dir/devkit/example_maps/outlands/build.sh` from `external/spirit-of-half-life` into `mod/fusionxt/maps`; the data is not ours and is not part of the repository.

A pair of portals shortens each long way: from the first room to the canyon and back, and from the start room of `weathdemo` to the store hall and back. The dust of `cold_start` (`env_airdust` named `cold_dust`) is switched on and off by triggers in its corridor. The test center has a niche which leads here, when `outlands` was built before it.

## tram_station
A tram station below the facility: the car of the monorail hangs from its rail over the pit, yokes on both sides carry the rail
from the ceiling, the tunnel behind it glows red. The camera
drifts on its own, the map is one of the pictures behind the main menu. `tram.py` next to the other scripts of cold_start writes it; `--model` puts a model of your own in place of the built car. A
model source can be made from a group of the Red Faction level editor with `scripts/asset_tools/rfg2smd.py`.

## Objects of your own
`scripts/stage_local_maps.sh` builds variants of the cold_start maps with things which are not part of the repository:
the car of a monorail (`external/monorail/source/`) and the crates, cabinets, barrels and chargers of the prefab collection
of the Half-Life SDK (`external/prefabs/halflife_prefabs.rmf`, textures from your `valve` folder). The station also wears textures of
Half-Life then (warning stripes, floor gratings, concrete, doors). Where which object stands and which texture takes the
place of which is written in `cold_start/prefabs.json`; `scripts/asset_tools/prefab_map.py collection.rmf --list` shows the numbers.

## map2mdl
`shed.map` is a small building. `map2mdl_test.map` places it twice: once made of brushes and as a [model](./tools/pxmap2mdl.md), also turned and at half size. Convert the building first, then compile the test map:

```sh
pxmap2mdl sdk/example_maps/map2mdl/shed.map --game fusionxt --origin "0 0 0"
cp sdk/example_maps/map2mdl/map2mdl_test.map fusionxt/maps/
cd fusionxt/maps
pxcsg -format pxwm map2mdl_test && pxbsp map2mdl_test && pxvis map2mdl_test
pxrad "$PWD/map2mdl_test"
```
