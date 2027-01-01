<p align="center">
  <img src="documentation/static/img/fusionxt_banner.png" alt="FusionXT" width="100%">
</p>

# FusionXT 1.0 Beta

FusionXT is a game base and toolkit for the [Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) engine which brings
several Half-Life games and SDKs together in one game library: one build plays their maps, offers their monsters,
weapons and map entities, and comes with the compilers and editors to make new content. Mappers and modders do not have
to pick one SDK and give up the features of the others.

It grew out of [PrimeXT](https://github.com/SNMetamorph/PrimeXT), a modernized toolkit with PhysX physics and an improved
renderer (which in turn is based on XashXT and Spirit of Half-Life). The repository keeps the name `PrimeXT-GM`, the
game folder is still `fusionxt`.

| Part | Version | What comes from it |
| --- | --- | --- |
| [PrimeXT](https://github.com/SNMetamorph/PrimeXT) | 0.8 | the base: renderer, PhysX, map compilers |
| [halflife-featureful](https://github.com/FreeSlave/halflife-featureful) | 2026-12-26 | map entities, templates, monsters, sound and weapon systems |
| [Half-Life Opposing Force Updated](https://github.com/twhl-community/halflife-op4-updated) | 1.0.0 | reference for the monsters and weapons of Opposing Force |
| [Spirit of Half-Life](https://github.com/sohl-modders/Spirit-of-Half-Life-1.9) | 1.9 | states of entities, map logic and more keys |
| Azure Sheep | 1.0 | its additional weapons and characters |
| Half-Life: Decay | | its characters and cooperative rules |

Not every function of these projects is here yet. FusionXT is a development version: saved games, own file formats and
the network protocol may change. It uses its own engine branch
([xash3d-fwgs-gm](https://github.com/hammermaps/xash3d-fwgs-gm)). Data of the games (models, sounds, maps) is **not**
part of the repository, you need your own copies.

## Screenshots

<table>
<tr>
<td width="50%"><img src="documentation/static/img/screens/rain_wet.jpg" alt="Weather: rain, puddles, lightning"><br><sub>Weather: rain, puddles, lightning</sub></td>
<td width="50%"><img src="documentation/static/img/screens/vegetation.jpg" alt="Vegetation"><br><sub>Vegetation</sub></td>
</tr>
<tr>
<td width="50%"><img src="documentation/static/img/screens/materials_pbr.jpg" alt="Materials and HDR"><br><sub>Materials and HDR</sub></td>
<td width="50%"><img src="documentation/static/img/screens/dynamic_lights.jpg" alt="Dynamic light"><br><sub>Dynamic light</sub></td>
</tr>
<tr>
<td width="50%"><img src="documentation/static/img/screens/explosion.jpg" alt="Explosions"><br><sub>Explosions</sub></td>
<td width="50%"><img src="documentation/static/img/screens/energy_wave.jpg" alt="Energy wave"><br><sub>Energy wave</sub></td>
</tr>
<tr>
<td width="50%"><img src="documentation/static/img/screens/team_orders.jpg" alt="A team which takes orders"><br><sub>A team which takes orders</sub></td>
<td width="50%"><img src="documentation/static/img/screens/video.jpg" alt="Movies on screens and on the radio"><br><sub>Movies on screens and on the radio</sub></td>
</tr>
<tr>
<td width="50%"><img src="documentation/static/img/screens/vehicle.jpg" alt="PhysX vehicle"><br><sub>PhysX vehicle</sub></td>
<td width="50%"><img src="documentation/static/img/screens/night_vision.jpg" alt="Night vision"><br><sub>Night vision</sub></td>
</tr>
</table>

Taken in the running game on the test maps of this repository. Models and textures of the games shown in some of them are not part of it.

## What FusionXT adds to PrimeXT

The full list with a page per topic: [Features](documentation/docs/eng/features.md).

**Maps and compilers**
- [PXWM](documentation/docs/eng/pxwm_maps.md), a map format for large worlds: cells with visibility, streamed light,
  textures and geometry, 4096 light styles
- [Round shapes](documentation/docs/eng/round_shapes.md), finer curves, LZ4 packed maps
- Higher [limits](documentation/docs/eng/engine_limits.md): 32768 entities, 16384 models, 128 weapons,
  127 kinds of ammunition, 4096 sequences per model

**Picture** ([lighting and rendering](documentation/docs/eng/rendering.md))
- HDR light maps, light probes and vertex light
- One pipeline for BSP30 and PXWM, light and shadow budgets, shadows of moving objects, quality menu
- [Vegetation](documentation/docs/eng/vegetation.md), coloured [liquids](documentation/docs/eng/liquids.md),
  [fog](documentation/docs/eng/fog.md), seamless sky, clouds; the sky hides what is behind it
- [Weather](documentation/docs/eng/weather.md): rain, snow, wet ground, lightning, dust
- [Explosions and effects](documentation/docs/eng/explosions_and_effects.md), night vision, flashlight

**Game**
- [Physics](documentation/docs/eng/physics.md): vehicle, crates, gibs, ropes, debris with PhysX
- [Monsters](documentation/docs/eng/more_monsters.md), allies and weapons of Opposing Force, content of Azure Sheep and
  Half-Life: Decay with [cooperative rules](documentation/docs/eng/decay_coop.md)
- Features of halflife-featureful and Spirit: [map entities](documentation/docs/eng/more_map_entities.md),
  [map values](documentation/docs/eng/map_values.md), [game switches](documentation/docs/eng/game_features.md)
- [Player templates and inventory](documentation/docs/eng/player_and_inventory.md), hints, journal
- [Soldier AI](documentation/docs/eng/soldier_ai.md) with squads and a team which takes orders,
  [dialogues and radio](documentation/docs/eng/dialogues.md) with movies, [objectives](documentation/docs/eng/objectives.md)
- [Cooperative games](documentation/docs/eng/cooperative_game.md): the players meet at the exit and keep their equipment

**Modding without code**
- JSON files with schemas for [entity templates](documentation/docs/eng/entity_templates.md),
  [weapon templates](documentation/docs/eng/weapon_templates.md), [visuals](documentation/docs/eng/visuals.md),
  [sounds](documentation/docs/eng/sound_scripts.md), [subtitles](documentation/docs/eng/subtitles.md),
  [screen texts](documentation/docs/eng/screen_texts.md) and materials

**Tools** and [compiler options](documentation/docs/eng/compiler_options.md)
- [pxlandscape](documentation/docs/eng/tools/pxlandscape.md), [pxterrain](documentation/docs/eng/tools/pxterrain.md),
  [pxmap2mdl](documentation/docs/eng/tools/pxmap2mdl.md), [pxfoliage](documentation/docs/eng/tools/pxfoliage.md),
  [pxdata](documentation/docs/eng/tools/pxdata.md), [pxbrush](documentation/docs/eng/tools/pxbrush.md)
- [pxlz4](documentation/docs/eng/tools/pxlz4.md), `pxwmdump`, `pxwmrun`
- HLAM, HammerTime and the XashMS master server

**Stability and engine**
- SDL3, more audio formats, fixed simulation steps, bounded string functions, fixes found with AddressSanitizer,
  Dear ImGui 1.93.1

## Trying it

The sources of the test maps are in `game_dir/devkit/example_maps`, some are compiled in `game_dir/maps`. After building and
staging:

```sh
cd mod && ./fusionxt_run -game fusionxt                       # menu
cd mod && ./fusionxt_run -game fusionxt +map env_cubemap    # a test map
```

The game needs the data of Half-Life (folder `valve`). Data of other games and mods is not part of the repository.

## Building

> Clone with git, a source archive lacks the submodules.

```sh
git clone --recursive https://github.com/hammermaps/PrimeXT-GM.git
cd PrimeXT-GM
```

On Linux (Ubuntu, Debian):

```sh
sudo apt-get install g++ cmake ninja-build curl zip unzip pkgconfig qtbase5-dev
external/vcpkg/bootstrap-vcpkg.sh
scripts/build_all.sh --release      # game, engine, master server and tools, staged into mod/
```

Single parts: `scripts/build_fusionxt.sh`, `build_xash3d.sh`, `build_pxmaptools.sh` (.NET 10 SDK), `build_hlam.sh`,
`build_hammertime.sh`; `scripts/stage_mod.sh` copies the results into `mod/`. Without `--release` a debug build is made,
which runs much slower.

On Windows open the folder as a CMake project in Visual Studio 2022 and choose a preset of
[`CMakePresets.json`](CMakePresets.json). FusionXT is developed on Linux, Windows builds are not tested as often.

## Documentation

The pages are in [`documentation/docs/eng`](documentation/docs/eng) and build a website:

```sh
cd documentation && npm ci && npm run start
```

## License and credits

See `LICENSE`, `THIRD_PARTY_NOTICES.md` and `CREDITS.md`. Code ported from halflife-featureful is under the Half-Life 1
SDK license: it may only be distributed for free.
