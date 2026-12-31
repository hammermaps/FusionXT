---
sidebar_position: 1
description: FusionXT is a game base and toolkit for the Xash3D FWGS engine which brings several Half-Life games and SDKs together in one game library.
---

# Introduction

FusionXT is a game base and toolkit for the [Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs) engine. One build plays the maps of several Half-Life games and SDKs, offers their monsters, weapons and map entities, and comes with the compilers and editors to make new content.

It grew out of [PrimeXT](https://github.com/SNMetamorph/PrimeXT), which is based on XashXT and Spirit of Half-Life. It runs on 64-bit Linux and Windows. The repository keeps the name `PrimeXT-GM` and the game folder is `primext`.

![Rain and wet ground](../../static/img/screens/rain_wet.jpg)

## Where to start

- [Features](./features.md): everything FusionXT adds, with pictures and a map to try it on.
- [Installation](./installation.md) and [modding introduction](./modding_introduction.md).
- [Example maps](./example_maps.md) and [compiler options](./compiler_options.md).

## In short

- Improved renderer: HDR, materials, dynamic light and shadows, vegetation, weather, fog, effects.
- PhysX physics: vehicle, ropes, crates, gibs.
- PXWM, a map format for large worlds.
- Monsters, weapons and map logic of several SDKs, soldiers with their own AI, cooperative games.
- Data of the game in JSON files: templates, sounds, subtitles, dialogues, objectives.
- Tools for landscapes, models, vegetation and textures.

FusionXT is a development version: saved games, own file formats and the network protocol may change. Data of the games (models, sounds, maps) is not part of it, you need your own copies.

## Developers and contributors
- **SNMetamorph** - Lead developer
- **Velaron** - Help with porting to Linux
- **CASPERX69X** - Testing, documentation, logo
- **ncuxonaT** - Help with renderer development
- **Lev** - Help with renderer development
- **g-cont** - Help with common development
- **Next Day** - Testing
- **NightFox** - Testing
- **Aynekko** - Testing
- **ThomasvonWinkler** - Testing
- **KorteZZ** - Testing

If you wish, you can also take part in the development of PrimeXT - any contribution will be important for us.

More details you can find out about contributing in development on the project [Discord server](https://discord.gg/BxQUMUescJ).

## License and credits

Many of the entities, monsters and weapons are ported from [Half-Life Featureful SDK](https://github.com/FreeSlave/halflife-featureful) by FreeSlave. That code is under the Half-Life 1 SDK license: it may only be distributed for free. The full list of authors is in [CREDITS.md](https://github.com/hammermaps/PrimeXT-GM/blob/master/CREDITS.md).
