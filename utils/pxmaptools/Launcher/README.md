# pxlauncher

One window for the game, the editor and the tools with a window. `stage_mod.sh` puts the starter `pxlauncher`
into the root of `mod/`; the program itself is in `sdk/pxmaptools/`.

```sh
mod/pxlauncher                  # the window
mod/pxlauncher --check          # which programs are there
pxlauncher --root <game folder> # another staged game folder
```

The list of programs is `programs.json` (built in). A file `launcher.json` of the same form in the game folder
replaces it: `game` (`path`, `arguments`, `maps`) and `groups` of `programs` (`name`, `path`, `description`,
`arguments`). Paths are relative to the game folder; on Windows `.exe` or `.cmd` is added. A program which is
not there is shown greyed. The game starts in the game folder with it on `LD_LIBRARY_PATH`, a tool in its own.

Code: `Programs.cs` (list, maps, start), `MainWindow.cs` (colours of the main menu).

No automatic test. Checked by hand: a `--root` with small scripts in place of the programs, which write down
their arguments, and clicks on a private X server (Xephyr, `scripts/xinput_xtest.py`).
