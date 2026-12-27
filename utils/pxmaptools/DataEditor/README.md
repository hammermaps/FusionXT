# pxdata
Editor for the JSON files of a game folder.

```sh
pxdata [--game <dir>] [file]
pxdata --game <dir> --check     # all files, without window; exit 1 on errors
```
- `Catalog.cs` which files exist, their purpose and rules. `Schema.cs` reads the schemas out of the C++ sources, which `PxData.csproj` embeds. `JsonFile.cs` read/write with header comment and `.bak`.
- `MaterialsView.cs` textures and materials, `FormView.cs` form for all other files.
- A new data file: entry in `Catalog.cs`, its source in `PxData.csproj`. Renaming a schema variable in C++ needs the same here.
Docs: `documentation/docs/eng/tools/pxdata.md`.
