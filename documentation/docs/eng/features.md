---
sidebar_position: 2
description: "Everything FusionXT adds to PrimeXT, with the page that explains it and a map to try it."
---

# Features of FusionXT

Version 1.0 Beta.

What the fork adds, by area. Each line links to the page which explains it. The test maps are built from
`devkit/example_maps/` (sources). Some are in `maps/` already compiled and start with `map <name>`; compile the others
first, see [Compiler options](./compiler_options.md).

## In pictures

Taken in the running game, on the test maps of the repository. More pictures are on the pages of the topics.

| | |
|---|---|
| ![Weather](../../static/img/screens/rain_wet.jpg)<br/>Weather | ![Vegetation](../../static/img/screens/vegetation.jpg)<br/>Vegetation |
| ![Materials](../../static/img/screens/materials_pbr.jpg)<br/>Materials | ![Dynamic light](../../static/img/screens/dynamic_lights.jpg)<br/>Dynamic light |
| ![Explosions](../../static/img/screens/explosion.jpg)<br/>Explosions | ![Energy wave](../../static/img/screens/energy_wave.jpg)<br/>Energy wave |
| ![Orders for the team](../../static/img/screens/team_orders.jpg)<br/>Orders for the team | ![Movies and radio](../../static/img/screens/video.jpg)<br/>Movies and radio |
| ![Story HUD](../../static/img/screens/story_hud.jpg)<br/>Story HUD | ![Inventory](../../static/img/screens/inventory.jpg)<br/>Inventory |
| ![Waterfalls](../../static/img/screens/waterfall.jpg)<br/>Waterfalls | |
| ![Keypad](../../static/img/screens/keypad.jpg)<br/>Keypad | ![Note pages](../../static/img/screens/note_page.jpg)<br/>Note pages |
| ![Launcher](../../static/img/screens/tool_launcher.jpg)<br/>Launcher | ![Settings](../../static/img/screens/menu_settings.jpg)<br/>Settings |

## Maps and compilers

| Feature | Explained in | Try it on |
|---|---|---|
| PXWM, a map format without the limits of BSP30 | [PXWM maps](./pxwm_maps.md) | `dyn_pxwm`, `round_test` |
| Round shapes and curves | [Round shapes](./round_shapes.md) | `round_test` |
| LZ4 packed maps and archives | [pxlz4](./tools/pxlz4.md) | |
| New compiler options and map keys | [Compiler options](./compiler_options.md) | |
| Higher limits of engine and compilers | [Engine limits](./engine_limits.md) | |
| Own engine: fixed simulation steps, new sound and movie formats, 64 bit only | [Changes of the engine](./engine_changes.md) | |

## Picture

| Feature | Explained in | Try it on |
|---|---|---|
| HDR, physically based light, cubemaps, shadows, sky, streaming | [Lighting and rendering](./rendering.md) | `pbr_test`, `env_cubemap` |
| Quality levels, budgets, GPU times | [Renderer performance](./renderer_performance.md) | |
| Grass, trees, bushes, flowers, water plants | [Vegetation](./vegetation.md) | `foliage_test` |
| Clouds, stars, moon, polar lights, rainbow, sandstorm | [Effects of the sky](./sky_effects.md) | `sky_demo` |
| Fog and coloured liquids | [Fog](./fog.md), [Liquids](./liquids.md) | |
| Waterfalls with spray and mist | [env_waterfall](./entities/env_waterfall.md) | `waterfall_test` |
| Rain, snow, wet ground, footprints, clouds, lightning, sandstorm, night sky, dust | [Weather](./weather.md) | `weather_test`, `weather_bsp` |
| Ambient occlusion in screen space (`r_ssao`) | [Lighting and rendering](./rendering.md#ambient-occlusion) | any map |
| Sparks simulated on the graphics card, sprites and particles drawn together | [Explosions and effects](./explosions_and_effects.md#sparks-and-sprites-on-the-graphics-card) | `weather_test` |
| Explosions, energy wave, smoke and fire, lights of effects | [Explosions and effects](./explosions_and_effects.md) | `weather_test` |

## Game

| Feature | Explained in | Try it on |
|---|---|---|
| Lively first person view: breathing, weapon sway, knees after jumps, smooth ducking; can be switched off (`cl_viewfeel`, game options) | [Console reference](./console_reference.md) | any map |
| Soldier AI, a team with orders, radio, objectives, story HUD with player list, inventory, keypads, note pages | [Soldier AI](./soldier_ai.md), [Dialogues](./dialogues.md), [Objectives](./objectives.md) | `story_test` |
| Story HUD with heart monitor, stamina (`ai_story_hud`, `ai_stamina`) | [Soldier AI](./soldier_ai.md#story-hud) | `story_test` |
| Doors with a code on a keypad, note pages on seven kinds of paper | [Keypads and notes](./screen_texts.md#keypads) | `keypad_test` |
| Entities only on some difficulties (`skill`) or not in coop, deathmatch or team deathmatch | [Keys of monsters](./monster_keys.md#difficulty) | |
| Movies on screens and in the radio window | [Dialogues and radio](./dialogues.md) | `video_test` |
| Cooperative game: meeting at the exit, checkpoints, survival with watching, shared story | [Cooperative game](./cooperative_game.md) | `coop_test` |
| Languages of texts and speech, subtitles | [Localization](./localization.md), [Subtitles](./subtitles.md) | |
| Main menu in HTML with pages for all settings (experimental) | [HTML menu](./html_menu.md) | |
| PhysX: vehicles, crates, gibs, ropes, rolling weeds | [Physics](./physics.md) | `func_physbox`, `push_test`, `rope_test` |
| All monsters with pictures | [All monsters](./monsters.md) | |
| Monsters of Opposing Force and more | [More monsters](./more_monsters.md), [Opposing Force monsters](./opposing_force_monsters.md) | |
| Weapons, weapon templates | [Weapon templates](./weapon_templates.md), [Opposing Force weapons](./opposing_force_weapons.md), [Azure Sheep weapons](./azure_sheep_weapons.md) | |
| Entities and values for map logic | [More map entities](./more_map_entities.md), [Map values](./map_values.md) | |
| Cooperative play and figures of other mods | [Decay cooperative](./decay_coop.md), [Figures](./mod_figures.md) | `coop_test`, `decay_test`, `figures_test` |
| Player templates and inventory | [Player templates](./player_templates.md), [Player and inventory](./player_and_inventory.md) | |

## Data without code

| Feature | Explained in |
|---|---|
| Entity templates, visuals, warpballs | [Entity templates](./entity_templates.md), [Visuals](./visuals.md), [Warpballs](./warpballs.md) |
| Sounds by name, subtitles, screen texts | [Sound scripts](./sound_scripts.md), [Subtitles](./subtitles.md), [Screen texts](./screen_texts.md) |
| Materials and effect lights | [Materials](./working_with_materials.md), [Effect lights](./effect_lights.md) |
| Switches for game rules | [Game features](./game_features.md), [Map configuration](./map_config.md) |

## Tools

| Tool | For |
|---|---|
| [pxlandscape](./tools/pxlandscape.md) | outdoor maps with a preview |
| [pxterrain](./tools/pxterrain.md) | landscape, sky and textures from a description |
| [pxmap2mdl](./tools/pxmap2mdl.md) | a walkable model from map brushes |
| [pxfoliage](./tools/pxfoliage.md) | vegetation profiles with a preview |
| [pxlauncher](./tools/pxlauncher.md) | one window to start the game, the editor and the tools |
| [pxdata](./tools/pxdata.md) | editing and checking the JSON game data |
| [pxbrush](./tools/pxbrush.md) | a brush object from a picture, with a language model |
| [pxstudiomdl](./tools/pxstudiomdl.md) | models |
| [pxvoice](./tools/voice_dialogue.md) | speech and conversations of NPCs from voice samples |
| [Debugging utilities](./debugging_utils.md), [Console reference](./console_reference.md) | looking into the running game |

The repository also builds HLAM (model, sprite, texture and package editor), HammerTime (map editor) and the XashMS
master server.

HammerTime starts the map in the game with F9 and then shows live where players and monsters are and what fires what
([link to the map editor](./console_reference.md#link-to-the-map-editor)). Brushes and entities keep permanent editor numbers through compiling: `whatis` names them in the game, Ctrl+Shift+G finds them in the editor, and the
current selection is outlined red in the running game.

## Main menu and versions

* **Live background.** `scripts/chapterbackgrounds.txt` names maps which run behind the main menu (`.bsp` or `.pxwm`).
  `background` flies around the Cold Start site while the weather changes. Without the file, `gfx/shell/splash.bmp`
  is shown.
* **Languages.** Texts and speech are chosen apart from each other, see [Localization](./localization.md).
