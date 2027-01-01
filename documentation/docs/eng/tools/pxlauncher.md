---
sidebar_position: 1
---
# pxlauncher

![The launcher](../../../static/img/screens/tool_launcher.jpg)

One window to start the game, the map editor and the tools. After a build it is `pxlauncher` (Windows:
`pxlauncher.cmd`) in the folder of the game.

- **Game:** choose a map or the main menu, a window or full screen, a cooperative server (needs a map) and the
  developer mode (`-dev 1 -log`), then "Play".
- **Editor and tools:** HammerTime, pxlandscape, pxfoliage, pxdata, HLAM and the Tracy profiler. What has not been
  built is greyed out.

The tools need the .NET 10 runtime. `pxlauncher --check` lists what is there.

A file `launcher.json` in the folder of the game replaces the list of programs, so a mod can add its own:

```json
{
    "game": { "path": "fusionxt_run", "arguments": ["-game", "mymod"], "maps": "mymod/maps" },
    "groups": [
        { "title": "Tools", "programs": [ { "name": "My tool", "path": "sdk/mytool", "description": "What it does", "arguments": [] } ] }
    ]
}
```
