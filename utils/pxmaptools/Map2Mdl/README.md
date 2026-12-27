# pxmap2mdl
Makes a model that can be walked on from the brushes of a map.

```sh
pxmap2mdl <file.map> --game <mod folder> [--name n] [--only target] [--box "x y z x y z"] [--origin "x y z"]
```
Without arguments it lists all options. Needs `pxstudiomdl` (next to the program or `--compiler`); it turns models by 90 degrees and clips texture coordinates without `$freecoords`.
Test: `python3 tests/pxmaptools_model_test.py --tool build/pxmaptools/pxmap2mdl --compiler <devkit>/pxstudiomdl`.
Docs: `documentation/docs/eng/tools/pxmap2mdl.md`.
