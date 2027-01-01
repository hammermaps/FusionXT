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

Every change is built automatically. The archives of the [latest build](https://github.com/hammermaps/FusionXT/releases/tag/continuous):

| Archive | For |
| --- | --- |
| `fusionxt-windows.zip` | Windows: game, engine and tools, ready to play |
| `fusionxt-linux.zip` | Linux: game, engine and tools, ready to play |
| `fusionxt-windows-x64-debug.zip`, `fusionxt-linux-x64-debug.zip` | for debugging, without the engine |

Unpack the archive, copy the folder `valve` of your own Half-Life into it (step 3) and start `fusionxt` (step 4).

The line at the bottom right of the main menu names the commits the build was made from, for example
`game 69156d2, engine 55df598`. A `-dirty` behind one means that it was built with changes which are not committed. Name
this line when you report a problem.

## 1. Get the sources

```sh
git clone --recursive https://github.com/hammermaps/FusionXT.git
cd FusionXT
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
