---
sidebar_position: 7
---
# pxbrush
Builds a brush object for the map editor from a picture: brushes, textures and, for doors and the like, the entity. A language model looks at the picture and describes the object; the tool does the geometry.

The tool needs the .NET 10 runtime. It is in `sdk/pxmaptools/` next to the game directory, `scripts/build_pxmaptools.sh` builds it from source.

## The picture
A PNG with a **straight front view** of the object, without perspective. Top and side views in the same picture help with the depths. Such sheets ("front, top, side") can be made with an image generator.

## Use
```sh
pxbrush make door.png                              # ask a model, build
pxbrush make door.png --game mod/fusionxt --compile # and compile a test room
pxbrush build fire_door/recipe.json                # build again after a change
pxbrush prompt door.png                            # the question, for a chat by hand
```

In a chat, attach the picture, paste the question, save the answer as `answer.json` and run `pxbrush build answer.json --image door.png`.

| Option | Meaning |
| --- | --- |
| `--llm claude` | the command line of Claude Code with its login (default) |
| `--llm openai` | any server with the chat completions interface: `PXBRUSH_URL` (default OpenAI), `PXBRUSH_KEY` or `OPENAI_API_KEY`, `PXBRUSH_MODEL`. A local server like Ollama is `PXBRUSH_URL=http://localhost:11434/v1` |
| `--model <name>` | model to use |
| `--rounds <n>` | the model compares the preview with the picture and corrects, n times (1) |
| `--out <folder>` | default: a folder named after the object next to the picture |
| `--game <folder>` | copy textures and test map into the game |
| `--compile` | compile the test map |

`make` sends the picture to the chosen model.

## What comes out
| File | Use |
| --- | --- |
| `<name>.map` | import into the editor: the fixed parts as `func_detail`, the moving parts as one entity |
| `<name>.wad` | the textures; add it to the WAD list of the editor |
| `textures/*.png` | the same in the resolution of the picture, used by the game (copy to `<game>/textures`) |
| `preview.png` | from the front, turned, and opened |
| `recipe.json` | what the model read; edit it and run `build` |
| `<name>_test.map` | the object in a lit room with a player start |

## Recipe
`front_view` is the outline of the object in the picture and `height` its height in map units. Every part has a `rect` or a convex `polygon` in pixels, a `depth` `[front, back]` in units, and optionally `round` (`vertical`, `horizontal`, `front`), `side` (a material for edges) and `moving`. `entity` names the class (`func_door_rotating`, `func_door`, `func_button`, `func_breakable`, `func_pushable`, `func_wall`), with `hinge`/`opens` or `slide`; `keys` adds further entity keys.

A moving part which overlaps a fixed one is refused.

## Limits
Parts are boxes, prisms and eight-sided cylinders. Only the front view gives textures; other faces get a material or a plain color. Check the result: a model can misjudge depths.
