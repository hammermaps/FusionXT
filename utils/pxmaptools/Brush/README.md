# pxbrush
Brush objects from a picture: a language model writes a recipe (JSON), the tool builds geometry, textures and entity.

```sh
pxbrush make <picture.png> [--llm claude|openai] [--model m] [--rounds n] [--out dir] [--game dir --compile]
pxbrush build <recipe.json> [--image png] [--out dir] [--game dir --compile]
pxbrush prompt <picture.png>
```
For agents: you can be the model yourself. Run `pxbrush prompt`, look at the picture, write the JSON, run `pxbrush build`, look at `preview.png`, correct.

- `Recipe.cs` format and checks, `Model.cs` brushes, textures, hinge, entity keys; `Output.cs` map/WAD/test room; `Preview.cs`; `Llm.cs` question and backends.
- The preview does not prove that the map compiles: check `faces=` in the compile log or run the test.
- Test: `python3 tests/pxmaptools_brush_test.py --tool build/pxmaptools/pxbrush [--compilers <devkit> --game mod/fusionxt]`.
Docs: `documentation/docs/eng/tools/pxbrush.md`.
