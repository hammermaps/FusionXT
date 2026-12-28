# HTML main menu (experimental)

The start page of the main menu can be drawn from `ui/html/menu.html` in the game
folder. All other menu pages stay as they are. Linux only so far.

## Setup

1. Unpack a CEF binary package (`linux64_minimal`, from
   `cef-builds.spotifycdn.com`) to `external/cef/unpacked`.
2. `scripts/build_cefmenu.sh`, then stage with `scripts/stage_mod.sh`. The
   program lands in `cefmenu/` next to the engine (about 370 MB).
3. Start the game and set `ui_html 1`.

Without the program or the page the usual menu appears. `ui_html 0` goes back
to it at any time.

## The page

The page is drawn by a program of its own, without network access and limited to
local files. Its background is transparent, so the background map of the game
shows through. Avoid animations over the whole page: CEF draws them on the CPU.

The page asks the game for something with `console.log("fusionxt:<command>")`:

| Command | Effect |
| --- | --- |
| `play <map>` | loads the map |
| `have <map> <map> …` | asks which of these maps the game has |
| `resume` | closes the menu while a game runs |
| `menu_newgame`, `menu_loadgame`, `menu_multiplayer`, `menu_options`, `menu_quit` | opens that page of the usual menu |

The game calls `gameState()` in the page with what has changed:
`{ ingame: true }` when a game starts or ends, `{ have: ["c0a0"] }` as the answer
to `have`. The answer is cut off at about 230 characters.

## Story tiles

A button with `data-map="<map>"` is a story tile. It shows up only if the game
has that map and starts it. Its picture is `stories/<map>.jpg` next to the page;
without one the tile is plain. With more tiles than fit, the area scrolls (mouse
wheel, or by moving to a tile with the arrows).

`scripts/menu_story_pictures.py` takes the pictures from the staged game into
`build/menu_stories`, and `scripts/stage_mod.sh` copies them from there. They
show content of other people, so they are not part of the repository.

## Keyboard and gamepad

Arrows and the direction pad move to the next button that way, Enter and the A
button press it. Escape, B and Start go back to a running game.
