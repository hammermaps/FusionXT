# HammerTime
The map editor, in `mod/hammertime`. This page covers working with objects; running the map and watching it live is described in the [console reference](../console_reference.md#link-to-the-map-editor).

## Selecting and changing
With the select tool, in the 2D views:

| Action | How |
|---|---|
| Select | click; **Ctrl+click** adds or removes |
| Select with a box | drag from a place beside the selection; what lies completely inside is selected |
| Move | drag the selection, or use the arrow keys (one grid step) |
| Resize | drag one of the handles around selected brushes |
| Move along one axis | drag the red (X), green (Y) or blue (Z) arrow, in any view including the 3D view |
| Drop the selection | Escape |
| Group, ungroup | Ctrl+G, Ctrl+U; Ctrl+W selects group members one by one |
| Hide, show all | H, U; named sets under View > VisGroups |
| Go to an ID | Ctrl+Shift+G, the number which `whatis` shows in the game |

The **Map objects** list folds every group into one entry: click it to select the whole group, unfold it to pick a single member.
Below the groups the objects are sorted into folders by kind (`info_*`, `monster_*`, patches, world brushes). The search field above
finds them by class, `targetname` or ID.

**Ctrl+P** (Edit > Find object) searches from anywhere in the editor: type a part of the name or class, choose with the arrow keys and
press Enter. The object gets selected and all four views go there. A double click in the list does the same.

## Path tool

Builds a **tunnel**, **pipe**, **rod** or **wall** along a path. Choose the tool, click points in the 2D views and drag them; each view moves
the two coordinates it shows, so heights are set in the front or side view. A right click or Backspace removes a point, Enter builds,
Escape removes all points. The preview shows the brushes in all four views; a red path cannot be built (bend too sharp or part too short).

Width and height are the inside of a tunnel and pipe, whose wall thickness is set separately. The path is the floor of a tunnel and wall and
the middle of a pipe and rod. Sides makes pipes and rods rounder, curve steps turns the path into a curve through the points. The texture is
the one of new blocks. The brushes belong to the world in one group, so a closed tunnel can seal the map; tick **Detail** for a
`func_detail`.

## Entity properties

The **Properties** tab of the inspector shows every property which the FGD knows for the selected entity. A brush entity is selected by clicking one of
its brushes; with nothing selected the world is shown.

- **Class** lists the attributes with their values; the field below the list edits the chosen one. Its kind follows the FGD: a list for choices, a
  colour button, a file list for models, sprites and sounds.
- The **yaw wheel** turns the selected entities: drag it (Ctrl snaps to 15 degrees), type an angle, or use the up and down buttons.
- **Pitch** and **Roll** sliders below the wheel tilt the entities.
- A model or sprite is shown below its field; drag a model sideways to turn it. In the file list a click only previews, **Use** or a double
  click takes the file. Sounds play with the play button or on a click in the list (needs `ffplay`, `pw-play`, `paplay` or `aplay`; on Windows
  without `ffplay` only WAV).
- Keys which name another entity have the target list and the pick button, also where the FGD lists them as text (`master`, `killtarget`, ...).
- **Flags** are check boxes, **VisGroups** shows the groups the selection belongs to and makes new ones.
- **SmartEdit** off shows the keys as they are written in the map. **Help** explains the chosen attribute and the class.
- **Copy** and **Paste** carry the keys of one entity to others.
- Text is written with Enter or by clicking elsewhere. An empty field removes the key. Set properties are shown in bold.
- With several entities selected, a change applies to all of them. Only what they have in common is listed.
- The button with the class name gives the entity another class; its keys and brushes stay.
- Keys which the FGD does not know, such as the targets of a `multi_manager`, are listed at the end and can be added or removed.
- Below them are the links: what the entity fires and what fires it, with the problems found in them.

## Waterfalls
Select the brush of the cliff, choose the waterfall tool and drag along the edge in the top view. The result is an [env_waterfall](../entities/env_waterfall.md); the 2D views show the way of its water.

## The game inside the editor
**Build > Game in the camera view** shows the game which Run (F9) starts in the place of the camera view (Linux with X11). Click into it to play; **Ctrl+Alt+G** releases mouse and keyboard, then click into the editor to work there. Switching the entry off puts the game back into a window of its own, which also happens when the editor is closed.

## Terrain
The **Terrain** tool turns box brushes into ground which can be shaped: select a box, set the cell size and choose **Make terrain from the selected boxes**. Drag over it in the top view or the camera view; the orange ring shows the reach of the brush.

- Modes: **Raise**, **Lower**, **Smooth**, **Roughen**; Ctrl swaps raising and lowering, Shift smooths. Radius and strength are set beside them.
- One drag is one step of undo.
- The terrain is a `func_detail` with `"_terrain" "1"` made of triangular prisms, so every compiler reads it. A room around it is still needed against leaks.
- **Paint texture** gives the tops of the triangles below the brush the texture of new blocks.
- At most 4096 brushes per terrain at once. A wire outline follows the pointer at once; on large terrains the textured views follow less often.

## Rocks and soft selection
**Make rock from the selected boxes** (Brush tab) puts a rock of the size of each box in its place: choose corners, roughness (0 to 1), the number of stones and the number of the shape; **Another shape** tries the next one. A rock is a `func_detail` with `"_rock" "1"`; select it to make it anew in the space it takes.

With the **Vertex** tool, **Soft selection** is a reach in units: corners of the selected brushes near the dragged ones follow, less the farther away they are.

## Round shapes
Select a box brush (or several) and choose **Round shape** in the Brush tab: column, pipe, arch, wall with opening, ball or dome, with direction, segments, wall thickness and top size. The brushes move into a `func_detail_round`; the file keeps the boxes, the views show what the compiler builds. Resize the box to change the shape, choose **Box** to get it back. Texture seams of closed shapes can differ a little from the compiled map.

## Tools of FusionXT
The menu **Tools** works with the other programs of the SDK:

- **Model from the selected brushes** runs `pxmap2mdl` and puts an `env_static` with the new model where the brushes were (undo brings them back). The editor shows it as a point, not as a model.
- **Open the model of the selection in HLAM** opens the model of the selected entity.
- **Check the game data** runs `pxdata --check`, the result is in the output tab.
- **External tools** starts Landscape, Foliage, Game data, HLAM and the profiler.

## Problems and entity flow
The **Problems** tab below the views lists what is wrong with the links of the map: missing targets, invalid `multi_manager` times, sequences nothing fires, named doors which never open, possible circles. A click selects the entity. **View > Entity flow and dependencies** draws who fires whom, with the delays.

## Assistant
The speech bubble tab of the side panel lets a language model explain and build. It works with any service with the OpenAI interface, by default LM Studio on the same computer; the model has to support tool calls.

1. Press **Settings…** and enter the address (ending in `/v1`), the model and, if the service needs one, the key.
2. Write what you want and press Enter.

The model reads the map and the entity classes and creates, changes, moves and removes brushes and entities. Everything one request changes is **one step of undo**; a request which fails or is stopped changes nothing. Look at what it built: models make mistakes.

The model can only use what exists. Classes, keys and values are checked against the FGD; textures, models, sprites and sounds against the files of the game. A refused call tells it what is allowed.

It also works on the logic of a map: it shows which entity fires which, creates and rewrites `multi_manager` sequences with delays, renames a targetname together with everything that refers to it, and checks for missing targets, sequences nothing fires and named doors which never open.

:::note
Your requests and the objects of the open map are sent to the address you enter. The key is stored in your settings folder (`Hammertime/llm.json`), never in a map. The environment variable `HAMMERTIME_LLM_KEY` takes its place.
:::

![The assistant tab after a request](../../../static/img/screens/editor_assistant.jpg)

- Answers appear while the model writes them.
- The assistant can check the map for leaks: it runs `pxcsg` and `pxbsp` on the map as it is (also unsaved changes), without light, and gets the entity and the way of the leak.
- Before it deletes anything which was there before your request, removes a key or drops a step of a `multi_manager`, the editor asks you.

## Quick corrections

The **Problems** tab reports targets which do not exist, also in `master` and the `trigger_...` keys. If exactly one `targetname` is
close enough to be a typing error, the line has a button **Use 'name'** which corrects that one entity; Undo takes it back. Names
which differ only in a number (`door2`, `door3`) are never proposed.

## Turning brushes

Besides **Rotate 90°** (Ctrl+R) the selection turns by any angle, about its middle:

- **By number:** in the brush panel under *Rotate selection*, choose the axis (Z, Y, X), enter the degrees and press **Rotate**.
  Positive angles run counterclockwise, seen from the positive end of the axis.
- **By the corners:** a second click on a selected brush turns the square resize handles of the 2D views into round ones; drag one
  of them. Another click brings the square ones back.
- **By the ball** in the middle of the selection: pull it out and move it around the middle. In the camera view it turns about Z.

The **pivot** the turn goes about is the middle unless you move it: **Shift+drag the ball** in a 2D view; it snaps to the corners of
the selection and to the grid, and a cross marks it. It can also be typed in (X, Y, Z). **Shift+click** the ball or press **Middle**
to take it back. It moves along with the selection.

*Turning steps* (kept between sessions) sets what the two mouse ways snap to (free, 1°, 5°, 15°, 22.5°, 45°, 90°); Esc gives up a drag. Point entities
with `angles` which turn along about Z get the new yaw. Curved patches turn, move and resize in the same ways; the 2D views draw the control net of every patch faintly (orange while selected), and a click on a net line selects the patch. At slanted angles corners leave the grid.

