# HTML main menu (experimental)

The main menu can be drawn from `ui/html/` in the game folder (`menu.html`,
`menu.css`, `menu.js`): start page, new game, load and save, settings and
multiplayer. Linux only so far. The menu texts of these pages are German.

Not in the HTML pages yet: touch and gyroscope settings, spray logos and custom
games. "Settings → Game" opens the usual menu for them.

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

The page asks the game for something with `console.log("fusionxt:<command>")`.
It can't run console commands of its own, and it reads and writes only the
settings listed in `g_settings` (`mainui/html/HtmlPages.cpp`), because it shows
names which servers and saved games give.

| Command | Effect |
| --- | --- |
| `play <skill> <map>`, `newgame <skill>`, `hazard <skill>` | starts a single player game |
| `resume`, `quit` | back to the game, end it |
| `saves`, `load <name>`, `save <name>`, `delete <name>` | saved games |
| `cvars <name> …`, `set <name> <value>`, `apply` | reads, sets and stores settings |
| `keys`, `grab <action>`, `unbind <action>`, `keydefaults` | key bindings, only actions of `gfx/shell/kb_act.lst` |
| `modes`, `vidmode <number>`, `vidsize <width> <height>` | video modes |
| `quality <low\|medium\|high\|ultra\|check>` | levels of the graphics quality |
| `servers <lan\|internet>`, `connect <address> <protocol>` | server browser |
| `maps`, `host <map> <players> <mode>` | own server: 0 deathmatch, 1 teams, 2 cooperative |
| `models` | player models |
| `preview <x> <y> <width> <height> <yaw>`, `preview off` | the game draws the player model into this box of the page |
| `have <map> …` | which of these maps the game has |
| `text <0\|1>` | text input for a field |
| `menu_options`, `menu_multiplayer`, `menu_loadgame`, `menu_touch` | a page of the usual menu |

The game calls `gameState()` in the page with what has changed, e.g.
`{ ingame: true }` or `{ open: true }` when the menu comes back. Lists come as
`{ saves: [...], first: true }`, long ones in several parts with `first: false`.

On "Multiplayer → Player" the figure is shown in 3D with its colors. Drag it
with the mouse, or select it and press left or right, to turn it.

## Story tiles

A button with `data-map="<map>"` is a story tile. It shows up only if the game
has that map and starts it. Its picture is `stories/<map>.jpg` next to the page;
without one the tile is plain. With more tiles than fit, the area scrolls (mouse
wheel, or by moving to a tile with the arrows).

`scripts/menu_story_pictures.py` takes the pictures from the staged game into
`build/menu_stories`, and `scripts/stage_mod.sh` copies them from there. They
show content of other people, so they are not part of the repository.

## Keyboard and gamepad

Arrows and the direction pad move to the next control that way, Enter and the A
button press it; left and right change a slider. Escape, B and Start close a
list or a question, then go back to the start page, then to the running game.
