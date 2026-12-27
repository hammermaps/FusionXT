# Core
Shared library of the tools, no program.

- `MapWriter.cs` brushes in Valve 220 format. A face has its outside where `cross(a - b, c - b)` of its three points goes; wrong order makes pxbsp drop the brush without an error.
- `MapFile.cs` reads maps. `Wad.cs`/`WadReader.cs` write and read WAD3 (sizes multiple of 16, names up to 15). `Images.cs` PNG without libraries.
- `Terrain*.cs`, `Sky.cs`, `Textures.cs`, `Noise.cs` landscape. `ModelMesh.cs`, `RoundShapes.cs` mesh from brushes (`RoundShapes` must match `utils/pxcsg/roundbrush.cpp`).
- `Compiler.cs` finds and runs `pxcsg`/`pxbsp`/`pxvis`/`pxrad` (PXWM).
