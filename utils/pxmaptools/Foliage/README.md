# pxfoliage
Editor for the vegetation profiles (`scripts/foliage.json` and files like it) with a 3D preview.

```sh
pxfoliage [--game <dir>]
pxfoliage --game <dir> --render out.png [--profile name | --model name] [--patch units]   # without window
```
- `Profiles.cs` reading and resolving, `Scene.cs` scattering, `Studio.cs` reads MDL, `Renderer.cs` software renderer (also used by pxlandscape).
- Scattering and spacing are those of `client/render/gl_foliage.cpp` (`Scene.cs` `Spacing`): change both together. A new profile key needs the schema in `game_shared/foliage_profiles.h` too.
Docs: `documentation/docs/eng/tools/pxfoliage.md`, `documentation/docs/eng/vegetation.md`.
