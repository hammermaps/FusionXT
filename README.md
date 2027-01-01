<p align="center">
  <img src="documentation/static/img/fusionxt_banner.png" alt="FusionXT" width="100%">
</p>

<p align="center">
  <b>One game library for several Half-Life games and SDKs, with a modern renderer, its own engine branch and the tools to make content.</b><br>
  Version 1.0 Beta · Linux and Windows, 64 bit · OpenGL 4.6
</p>

<p align="center">
  <a href="#what-you-get">What you get</a> ·
  <a href="#fusionxt-compared-with-primext">Compared with PrimeXT</a> ·
  <a href="#quick-start">Quick start</a> ·
  <a href="#tools">Tools</a> ·
  <a href="documentation/docs/eng/features.md">All features</a>
</p>

---

FusionXT is a game base and toolkit for the [Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) engine. It grew out of
[PrimeXT](https://github.com/SNMetamorph/PrimeXT) and brings the maps, monsters, weapons and map logic of several SDKs
together in one build. Mappers and modders do not have to pick one SDK and give up the features of the others.

> **Development version.** Saved games, own file formats and the network protocol may still change. Data of the games
> (models, sounds, maps) is **not** part of the repository, you need your own copies.

<table>
<tr>
<td width="33%"><img src="documentation/static/img/screens/rain_wet.jpg" alt="Weather"><br><sub>Rain, puddles, lightning</sub></td>
<td width="33%"><img src="documentation/static/img/screens/vegetation.jpg" alt="Vegetation"><br><sub>Vegetation</sub></td>
<td width="33%"><img src="documentation/static/img/screens/materials_pbr.jpg" alt="Materials"><br><sub>Materials and HDR</sub></td>
</tr>
<tr>
<td><img src="documentation/static/img/screens/dynamic_lights.jpg" alt="Dynamic light"><br><sub>Dynamic light</sub></td>
<td><img src="documentation/static/img/screens/explosion.jpg" alt="Explosions"><br><sub>Explosions</sub></td>
<td><img src="documentation/static/img/screens/energy_wave.jpg" alt="Energy wave"><br><sub>Energy wave</sub></td>
</tr>
<tr>
<td><img src="documentation/static/img/screens/team_orders.jpg" alt="Team orders"><br><sub>A team which takes orders</sub></td>
<td><img src="documentation/static/img/screens/vehicle.jpg" alt="Vehicle"><br><sub>PhysX vehicle</sub></td>
<td><img src="documentation/static/img/screens/menu_settings.jpg" alt="Main menu"><br><sub>Main menu in HTML</sub></td>
</tr>
</table>

<sub>Taken on the test maps of this repository, the menu with sample data. Models and textures of the games shown in some of them are not part of it.</sub>

## What you get

| | |
|---|---|
| **Large worlds** | [PXWM](documentation/docs/eng/pxwm_maps.md) maps with visibility cells and streamed light, textures and geometry; [higher limits](documentation/docs/eng/engine_limits.md): 32768 entities, 16384 models, 4096 light styles; [round shapes](documentation/docs/eng/round_shapes.md), LZ4 packed maps |
| **Picture** | [HDR light maps, probes, shadows](documentation/docs/eng/rendering.md), ambient occlusion, [vegetation](documentation/docs/eng/vegetation.md), [weather](documentation/docs/eng/weather.md), [sky](documentation/docs/eng/sky_effects.md), [fog](documentation/docs/eng/fog.md), [liquids](documentation/docs/eng/liquids.md), [explosions and sparks on the graphics card](documentation/docs/eng/explosions_and_effects.md) |
| **Game** | [monsters and allies](documentation/docs/eng/monsters.md), weapons of Opposing Force, content of Azure Sheep and [Half-Life: Decay](documentation/docs/eng/decay_coop.md), [soldier AI with a team](documentation/docs/eng/soldier_ai.md), [radio and movies](documentation/docs/eng/dialogues.md), [objectives](documentation/docs/eng/objectives.md), [cooperative games](documentation/docs/eng/cooperative_game.md), [PhysX vehicles, ropes and debris](documentation/docs/eng/physics.md) |
| **Modding without code** | JSON files with schemas for [entities](documentation/docs/eng/entity_templates.md), [weapons](documentation/docs/eng/weapon_templates.md), [visuals](documentation/docs/eng/visuals.md), [sounds](documentation/docs/eng/sound_scripts.md), [subtitles](documentation/docs/eng/subtitles.md), [screen texts](documentation/docs/eng/screen_texts.md) and materials |

## FusionXT compared with PrimeXT

PrimeXT is the foundation: PhysX, HDR rendering, dynamic shadows, normal and parallax mapping, parallax-corrected
cubemaps and the map compilers come from there. FusionXT builds on it and takes a different direction. The comparison
refers to PrimeXT as of December 2026, the last state FusionXT took over.

### Technical base

| | PrimeXT | FusionXT |
|---|---|---|
| Aim | modernized toolkit for mod makers | game base which joins several SDKs, plus toolkit |
| Graphics | OpenGL 3.0 (GLSL 1.30) | OpenGL 4.6 (GLSL 4.60), compute shaders |
| Physics | PhysX 4.1 | PhysX 5.5 |
| Engine | Xash3D FWGS | own branch [FusionXT-Engine](https://github.com/hammermaps/FusionXT-Engine), required |
| Platforms | 32 and 64 bit | 64 bit Linux and Windows only |
| Map formats | BSP | BSP30 and PXWM |
| Entity classes in the server code | about 300 | about 650 |
| Documentation | English and Russian | English |

### What FusionXT adds

- **Maps:** the PXWM format with streaming, round brushes, LZ4 containers, more compiler options.
- **Renderer:** one pipeline for both map formats, light and shadow budgets with a quality menu, shadows of moving
  objects in baked light, vegetation, weather with wet ground and snow, a new sky, coloured liquids, night vision,
  sparks on the graphics card, sprites and particles drawn together.
- **Game:** map entities and templates of halflife-featureful and Spirit, monsters and weapons of Opposing Force, Azure
  Sheep and Decay content, a soldier AI with squads and orders, story HUD, inventory, keypads, cooperative rules.
- **Engine:** SDL3, more audio formats, movies, fixed simulation steps, higher limits of the network protocol.
- **Tools:** landscape, terrain, foliage, model, data and brush tools, a launcher, HLAM and HammerTime.

### Where PrimeXT may suit you better

- Your graphics card or driver has no OpenGL 4.6.
- You need 32 bit builds, or compatibility with mods and saved games made for PrimeXT.
- You want to stay close to the upstream project and its community, or need the Russian documentation.
- You work mainly on Windows: FusionXT is developed on Linux, its Windows builds are tested less often.

## Where the content comes from

| Project | Version | What comes from it |
| --- | --- | --- |
| [PrimeXT](https://github.com/SNMetamorph/PrimeXT) (based on XashXT and Spirit) | 0.8 | the base: renderer, PhysX, map compilers |
| [halflife-featureful](https://github.com/FreeSlave/halflife-featureful) | 2026-12-26 | map entities, templates, monsters, sound and weapon systems |
| [Half-Life Opposing Force Updated](https://github.com/twhl-community/halflife-op4-updated) | 1.0.0 | reference for the monsters and weapons of Opposing Force |
| [Spirit of Half-Life](https://github.com/sohl-modders/Spirit-of-Half-Life-1.9) | 1.9 | states of entities, map logic and more keys |
| Azure Sheep | 1.0 | its additional weapons and characters |
| Half-Life: Decay | | its characters and cooperative rules |

Not every function of these projects is here yet.

## Quick start

Clone with git, a source archive lacks the submodules.

```sh
git clone --recursive https://github.com/hammermaps/FusionXT.git
cd FusionXT
```

**Linux** (Ubuntu, Debian):

```sh
sudo apt-get install g++ cmake ninja-build curl zip unzip pkgconfig qtbase5-dev
external/vcpkg/bootstrap-vcpkg.sh
scripts/build_all.sh --release      # game, engine, master server and tools, staged into mod/
```

Put the data of your Half-Life (folder `valve`) into `mod/`, then:

```sh
cd mod && ./fusionxt_run -game fusionxt                       # main menu
cd mod && ./fusionxt_run -game fusionxt +map env_cubemap    # a test map
```

Single parts: `scripts/build_fusionxt.sh`, `build_xash3d.sh`, `build_pxmaptools.sh` (.NET 10 SDK), `build_hlam.sh`,
`build_hammertime.sh`; `scripts/stage_mod.sh` copies the results into `mod/`. Without `--release` a debug build is made,
which runs much slower.

**Windows:** open the folder as a CMake project in Visual Studio 2022 and choose a preset of
[`CMakePresets.json`](CMakePresets.json).

## Tools

| Tool | For |
|---|---|
| [pxlauncher](documentation/docs/eng/tools/pxlauncher.md) | starting the game, the editor and the tools from one window |
| [HammerTime](https://github.com/hammermaps/FusionXT-HammerTime) | map editor (cross-platform version still in progress) |
| [HLAM](https://github.com/hammermaps/FusionXT-HLAM) | models, sprites, textures and packages |
| [pxlandscape](documentation/docs/eng/tools/pxlandscape.md), [pxterrain](documentation/docs/eng/tools/pxterrain.md) | outdoor maps, landscapes and skies |
| [pxfoliage](documentation/docs/eng/tools/pxfoliage.md) | vegetation profiles with a preview |
| [pxmap2mdl](documentation/docs/eng/tools/pxmap2mdl.md), [pxstudiomdl](documentation/docs/eng/tools/pxstudiomdl.md) | models |
| [pxdata](documentation/docs/eng/tools/pxdata.md), [pxbrush](documentation/docs/eng/tools/pxbrush.md), [pxlz4](documentation/docs/eng/tools/pxlz4.md) | game data, brushes from pictures, packing |
| [XashMS](https://github.com/hammermaps/FusionXT-MasterServer) | master server |

## Documentation

The pages are in [`documentation/docs/eng`](documentation/docs/eng), starting with the
[features](documentation/docs/eng/features.md), and build a website:

```sh
cd documentation && npm ci && npm run start
```

The sources of the test maps are in `game_dir/devkit/example_maps`, some are compiled in `game_dir/maps`.

## License and credits

See [`LICENSE`](LICENSE), [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) and [`CREDITS.md`](CREDITS.md). Code ported
from halflife-featureful is under the Half-Life 1 SDK license: it may only be distributed for free.
