---
sidebar_position: 3
---

# Installation
FusionXT runs on 64-bit Linux and Windows. It is built from its sources, together with its own fork of the engine.

:::tip Tip
FusionXT comes with its own engine, see [Changes of the engine](./engine_changes.md). Other builds of Xash3D will not work properly.

Original maps in the format BSP30 get the same dynamic lights as maps built with our compilers: `env_dynlight`, the flashlight, explosions and glowing effects. What needs data of our compilers is missing there: cubemaps, smoothed normals, world lights, HDR and the dynamic sun.
:::

## Builds

Every change is built automatically. The archives of the [latest build](https://github.com/hammermaps/PrimeXT-GM/releases/tag/continious):

| Archive | For |
| --- | --- |
| `fusionxt-windows-x64-release.zip` | Windows, optimized |
| `fusionxt-windows-x64-debug.zip` | Windows, for debugging |
| `fusionxt-linux-x64-debug.zip` | Linux, for debugging |

They hold the game libraries, the tools and the game files, **not the engine** of FusionXT. To play, build the engine
as described below and unpack the archive into its folder.

## 1. Get the sources

```sh
git clone --recursive https://github.com/hammermaps/PrimeXT-GM.git
cd PrimeXT-GM
```

On Windows the links `common` and `engine` must point to the folders in `xash3d/`. If the compiler finds no headers,
make them again in the project folder with `mklink /D common xash3d\\common` and `mklink /D engine xash3d\\engine`.

## 2. Build

On Linux, with a compiler, CMake 3.24 or newer and Ninja:

```sh
scripts/build_all.sh --release
```

It builds the game, the engine, the master server and the editors and puts the finished game into `mod/`. On Windows
build the game with the CMake preset `windows-x64-release`.

## 3. Add the data of Half-Life

Copy the folder `valve` of your own [Half-Life](https://store.steampowered.com/app/70/HalfLife/) into `mod/`. Models,
sounds and maps of the games are not part of FusionXT.

## 4. Play

```sh
cd mod
./fusionxt_run -game fusionxt
```

`map sky_demo` in the console starts one of the [example maps](./example_maps.md).

`./pxlauncher` in the same folder starts the game, the editor and the tools from one window, see [pxlauncher](./tools/pxlauncher.md).
