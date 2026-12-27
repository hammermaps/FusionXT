# pxlandscape
Outdoor maps: templates, top view for placing mountains and paths, 3D view, export and compile.

```sh
pxlandscape [project.json] [--game <dir>]
pxlandscape --game <dir> --template "lake valley" [--seed n] --compile | --export | --render out.png   # without window
```
Templates: meadow hills, mountains, winter peaks, forest, lake valley, island, canyon, desert mesas, volcano (`Templates.cs`).
`Project.cs` file format, `Ground.cs` terrain and plants, `Assets.cs` textures and sky, `Export.cs` map, `TopView.cs`/`MainWindow.cs` GUI. Uses the renderer of `../Foliage`.
Docs: `documentation/docs/eng/tools/pxlandscape.md`.
