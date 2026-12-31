---
sidebar_position: 6
---
# pxdata
An editor for the JSON data files of a game directory. It shows which files there are and what each one does, offers the fields which the game knows and tells at once whether the game will take the file.

The tool needs the .NET 10 runtime. It is in `sdk/pxmaptools/` next to the game directory, `scripts/build_pxmaptools.sh` builds it from source.

```sh
pxdata                              # start the editor
pxdata sound/materials.json         # open one file
pxdata --check                      # check all files, without a window
```

`--game <dir>` chooses the game directory if the tool does not find it itself.

The rules of each file are the ones the game code uses: they are read from its sources when the tool is built, so a tool belongs to the game it was built with.

![The files on the left, the form of the materials on the right](../../../static/img/screens/tool_pxdata.jpg)

*The files on the left, the form of the materials on the right.*

## Textures and materials
`sound/materials.json` has its own view. It lists every entry as texture and material, and beside it the textures of the WAD files which have no material yet.

1. Select one or several textures on the right, or type a name.
2. Choose the material: the letter and name from `scripts/materials.def` and `features/materials.json`.
3. "set material". A texture which had another material moves.

"all names which begin like this (*)" covers a whole family of textures; the game compares the first 12 characters.

## Other files
The "form" tab shows the file as a tree. "add a field" offers the keys which are possible at that place, files with free names (templates, profiles) have a field for a new name. Fields for models, sprites and sounds suggest the files of the game.

The "text" tab edits the file directly. Saving from the form writes the file anew: a comment at its top stays, comments between the entries are lost (the tool says so when a file has some). Before the first change the old file is kept as `<name>.bak`.
