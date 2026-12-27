# FusionXT 1.0 Beta

FusionXT (repository PrimeXT-GM) brings several games and SDKs together: PrimeXT 0.8, halflife-featureful 2026-12-26,
Half-Life Opposing Force Updated 1.0.0, Spirit of Half-Life 1.9, Azure Sheep 1.0 and Half-Life: Decay.

PrimeXT-GM is a fork of [PrimeXT](https://github.com/SNMetamorph/PrimeXT), the modernized toolkit for the Xash3D FWGS
engine with PhysX physics and an improved renderer. PrimeXT is based on XashXT and Spirit of Half-Life. The fork uses its
own engine branch ([xash3d-fwgs-gm](https://github.com/hammermaps/xash3d-fwgs-gm)) and is a development version: saved
games, own file formats and the network protocol may change.

## What the fork adds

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
cd mod && ./primext_run -game primext +map env_cubemap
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
sudo apt-get install gcc-multilib g++-multilib cmake ninja-build curl zip unzip pkgconfig qtbase5-dev
external/vcpkg/bootstrap-vcpkg.sh
scripts/build_all.sh --release      # game, engine, master server and tools, staged into mod/
```

Single parts: `scripts/build_primext.sh`, `build_xash3d.sh`, `build_pxmaptools.sh` (.NET 10 SDK), `build_hlam.sh`,
`build_hammertime.sh`; `scripts/stage_mod.sh` copies the results into `mod/`. Without `--release` a debug build is made,
which runs much slower.

On Windows open the folder as a CMake project in Visual Studio 2022 and choose a preset of
[`CMakePresets.json`](CMakePresets.json). The fork is developed on Linux, Windows builds are not tested as often.

## Documentation

The pages are in [`documentation/docs/eng`](documentation/docs/eng) and build a website:

```sh
cd documentation && npm ci && npm run start
```

## License and credits

See `LICENSE`, `THIRD_PARTY_NOTICES.md` and `CREDITS.md`. Code ported from halflife-featureful is under the Half-Life 1
SDK license: it may only be distributed for free.
