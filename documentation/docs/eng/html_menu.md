# HTML main menu (experimental)

The main menu can be drawn from `ui/html/` in the game folder (`menu.html`,
`menu.css`, `menu.js`, `lang.js`): start page, new game, load and save,
settings, multiplayer and mods. Linux only so far.

Only in the usual menu: touch controls and the gyroscope built into a device.

## Setup

1. Unpack a CEF binary package (`linux64_minimal`, from
   `cef-builds.spotifycdn.com`) to `external/cef/unpacked`.
2. `scripts/build_cefmenu.sh`, then stage with `scripts/stage_mod.sh`. The
   program lands in `cefmenu/` next to the engine (about 370 MB).
3. Start the game; the HTML menu is on by default (`ui_html 1`).

Without the program or the page the usual menu appears. `ui_html 0` goes back
to it at any time. A `config.cfg` which already holds `ui_html 0` keeps the old menu.

## Language

The pages are available in German and English. Choose under "Options → Game →
Language", or set `ui_html_language` to `german`, `english` or `auto`. `auto`
(default) is German if `ui_language` or the language of the system is German.

The words of the page are written in German in `menu.html` and `menu.js`;
`lang.js` gives the English ones. A new word needs an entry there. Names of
keys and titles of saved games come from the game and follow `ui_language`.

## The page

![Settings of the game in the HTML menu](../../static/img/screens/menu_settings.jpg)

Below the start page each page has a sidebar with symbols, a head line and cards for its sections; the keys which work
are listed at the bottom. Switches, sliders and the tiles of the stories are made for mouse, keyboard and gamepad.
"Options → Game → View" holds the lively first person view, "Graphics quality" the ambient occlusion.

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
| `logos`, `logo <name> [<r> <g> <b>]`, `logopreview <x> <y> <width> <height>\|off` | spray logos, the chosen one and its picture on the page |
| `mods`, `game <folder>` | the installed games, only where the launcher can switch them |
| `preview <x> <y> <width> <height> <yaw>`, `preview off` | the game draws the player model into this box of the page |
| `have <map> …` | which of these maps the game has |
| `text <0\|1>` | text input for a field |

The game calls `gameState()` in the page with what has changed, e.g.
`{ ingame: true }` or `{ open: true }` when the menu comes back. Lists come as
`{ saves: [...], first: true }`, long ones in several parts with `first: false`.

On "Multiplayer → Player" the figure is shown in 3D with its colors. Drag it
with the mouse, or select it and press left or right, to turn it.

"Multiplayer → Player" also holds the spray logo. Logos with a palette can take
a color.

## Switching games

"Mods" lists the installed games with their icon (`game.ico`). It shows up only
if the launcher can restart the engine with another game and more than one is
installed. A game without a client library for the engine is grayed out: the
Half-Life files of Steam bring 32 bit libraries only, so `valve` needs a 64 bit
build of its own (`cl_dlls/client_amd64.so`, `dlls/hl_amd64.so`).
`scripts/build_hlsdk.sh` builds them from
[hlsdk-portable](https://github.com/FWGS/hlsdk-portable) with the structs of our
engine (`patches/hlsdk-portable/`) and copies them to `mod/valve`. The engine
widens the shorter weapon animation and beam messages of such libraries itself.

The other game has no HTML pages. Its main menu is built from
`resource/GameMenu.res` with the background of `resource/BackgroundLayout.txt`
and the animated title, as the Steam games look. A game without that file gets
the menu of the WON version. FusionXT itself takes only a `GameMenu.res` of its
own folder, none of `valve`.

"Change game" in that menu (hidden while a game runs) leads back.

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
