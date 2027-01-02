---
sidebar_position: 9
description: "What the engine of FusionXT does differently from Xash3D FWGS."
---

# Changes of the engine

FusionXT ships its own fork of Xash3D FWGS, [FusionXT-Engine](https://github.com/hammermaps/FusionXT-Engine), which
follows the changes of FWGS. Use it for the game: many features depend on its changes. The documentation of the engine
itself, with building and data formats, is [in its repository](https://github.com/hammermaps/FusionXT-Engine/tree/master/Documentation).

## Platforms

* 64-bit Linux and Windows only. Android and the 32-bit targets are gone.
* SDL3 is the platform layer of the builds. FFmpeg is optional and loaded at run time.

## Maps and limits

* [PXWM maps](./pxwm_maps.md) are loaded like BSP maps, also by a dedicated server, and listed with them.
* Maps and archives may be [packed with LZ4](./tools/pxlz4.md).
* More entities, models, sounds, weapons, ammunition and light styles, see [Engine limits](./engine_limits.md). The
  network protocol is version 53 for this: older builds and Xash3D FWGS cannot connect, and game libraries must be built
  against the headers of this engine. Connecting to GoldSrc servers still works.
* Skies may be PNG or KTX2 pictures.
* JSON files replace the text files of Half-Life for [sentences](./supported_formats.md#sentences),
  [screen texts and music tracks](./supported_formats.md#screen-texts-and-music-tracks) and
  [HUD sprite lists](./supported_formats.md#hud-sprite-lists).
* `maps/<name>.ent` replaces the entities of PXWM maps too.

## Simulation

* `sv_fps` runs the game in fixed steps: -1 (default) means 60 in single player and every frame in multiplayer, 0 every
  frame, or a number of steps. The client draws entities one step later and smooths between the steps.

## Sound and video

* FLAC, and WAV with 24 and 32 bit, see [Supported formats](./supported_formats.md).
* A sound given as `.wav` is also found as `.ogg`.
* Mouths follow the vowels of a recording.
* 2048 static sounds; a new one plays even when all channels are taken.
* `snd_muffle` muffles everything but the sounds of the player, the game uses it after explosions.
* Movies are decoded in threads of their own and can play on surfaces and in the radio window, see
  [Dialogues and radio](./dialogues.md).

## Menu, language and text

* The line at the bottom of the main menu names the commits of game and engine.
* The language of texts and of speech can be chosen apart from each other, see [Localization](./localization.md).
* Fonts for Western European characters (`con_charset cp1252`).
* The main menu can run a map behind it and has pages for the graphics quality; an [HTML menu](./html_menu.md) is in
  its first version.

## Servers

* A second player can join a listen server.
* The [XashMS master server](https://github.com/hammermaps/FusionXT-MasterServer) is built with the project.

## Games of GoldSrc

The engine still starts other games whose libraries are built for 64 bit, and widens the messages those libraries write
where the protocol has changed. `scripts/build_hlsdk.sh` builds the Half-Life libraries of `hlsdk-portable` for it.
