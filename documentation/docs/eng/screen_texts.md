---
sidebar_position: 27
---

# Hints, Message Boxes and the Journal

Entities send the name of a text, the text itself is in a file. This way a map can be translated without changing it. All files are optional; names and keys are those of [Half-Life Featureful](https://github.com/FreeSlave/halflife-featureful). They are read when a map is loaded.

## Texts

`messages.en.json` in the game folder contains the texts, `messages.json` and then `messages.<language>.json` (the language of the menu, cvar `ui_language`) replace single ones. Upper and lower case of the names does not matter. A long text can be in its own file:

```json
{
    "LAB_NOTE": "The door code is 1-4-7.",
    "LAB_LOG": { "file": "texts/lab_log.txt" }
}
```

A name that is not found is looked up in `titles.json`, then it is shown as it is.

## HTML in text windows

`game_messagebox` and the message of the day can be written in a small part of HTML. Such a text begins with `<html>`
(or `<!DOCTYPE html>`), every other text is shown as it is written. The player turns the formatting on with
`cl_html_text 1` ("Options → Game → Help" in the menu, off by default); without it the tags are removed and the text is
shown plainly.

```html
<html>
<h1>Welcome</h1>
<p>Text with <b>bold</b>, <u>underlined</u> and <font color="#40c0ff">coloured</font> words.</p>
<ul><li>an entry of a list</li></ul>
<hr>
<center><img src="sprites/320_train.spr"></center>
</html>
```

| Understood | Notes |
|---|---|
| `h1`, `h2`, `h3` | colours and a line below `h1`; there is only one font size |
| `p`, `div`, `br`, `hr`, `center`, `align="center"` | |
| `b`, `strong`, `i`, `em`, `u`, `a` | bold and italic are shown with colours, `a` is only underlined |
| `font color`, `span style="color: …"` | `#rgb`, `#rrggbb` or a usual name like `red` |
| `ul`, `ol`, `li`, `tr`, `td` | tables become one line per row |
| `img src` | only `.spr` files below `sprites/` of the game, in their own size; a picture which does not fit into the window is left out |
| `&amp;`, `&lt;`, `&gt;`, `&quot;`, `&nbsp;`, `&#228;`, `&auml;` … | text is UTF-8 |

Other tags are left out and their text stays; `head`, `style` and `script` are not shown. Nothing is run or loaded from
elsewhere, so a foreign server can not do anything with it. A long text is best kept in its own file, see [Texts](#texts).

## Message of the day

In a multiplayer or cooperative game a joining player sees the file of the cvar `motdfile` (default `motd.txt` in the
game folder) in a window like a message box. It scrolls with the mouse wheel and closes with use, attack or jump. Up to
4095 bytes are sent.

## env_hudhint

Shows for 5 seconds which key the player has bound to a command. `command` is the console command (`+use`, `+jump`, `impulse 100`), `message` the text. Without a text the usual name of the command is shown.

## game_messagebox

Shows `message` in a window. The mouse wheel and the page keys scroll it; use, attack and jump close it, as does the command `messagebox_close`.

- `distance`: the window opens only for a player who is not farther away, and closes when the player leaves (0: never).
- `position`: where the distance is measured from, an entity or `x y z`. Default is the entity itself.
- Flag 1: all players see it, otherwise only the one who has triggered it.

Up to 8 boxes can be open, the newest one is on top. Open boxes are kept in saved games.

![A message box](../../static/img/screens/messagebox.jpg)

*A message box.*

## game_journal

Writes the text `message` into the section `netname` of the journal and replaces the old text there. An empty `message` clears the section. The entity is removed after use unless flag 1 is set; with flag 2 the player gets no notification.

In single player the journal is shown while the key of `+showscores` is held. Up to 8 sections are saved with the player. `journal.json` describes them, in the order in which they are shown:

```json
{
    "sections": {
        "objective": {
            "header": "OBJECTIVE_HEADER",
            "notification": "NEW_OBJECTIVE_LEFT",
            "notification_right": "NEW_OBJECTIVE_RIGHT",
            "sound": true
        },
        "inventory": { "header": "INVENTORY_HEADER", "show_inventory": true }
    }
}
```

| Key of a section | Meaning |
| --- | --- |
| `header` | Text above the section. |
| `notification`, `notification_right` | Text for a new record. If the right part is given, the name of the journal key is put between both. |
| `sound` | `true` for `misc/talk.wav`, or a sound file. |
| `show_inventory` | Also shows the icons of the inventory. The last section is placed at the bottom then. |
| `always_show` | Shows the section even when it is empty. |

The look of the journal and of the message boxes is set by these optional parts of the file. Sizes and positions are parts of the screen from 0 to 1, colors are `[255, 128, 0]`, `"255 128 0"` or `"#FF8000"`:

| Part | Keys |
| --- | --- |
| `geometry` | `width`, `height` (0.7), `padding_horizontal`, `padding_vertical` (0.05 of the window) |
| `notification_position` | `x` (1/18), `y` (0.2) |
| `render` | `text_color`, `notification_text_color`, `frame_color` (default: color of the HUD), `background_color` (black), `background_alpha` (160), `frame_alpha` (255), `background_additive`, `frame_additive` |

## Inventory on the screen

`sprites/hud_inventory.json` says which items of the [inventory](player_and_inventory.md) are visible. An item that is not listed, or whose sprite is missing in `sprites/hud.json`, is not shown.

```json
{
    "sprite_alpha": 175,
    "text_alpha": 225,
    "items": {
        "battery_red": { "sprite": "item_battery", "position": "bottom", "color": [255, 0, 0] }
    }
}
```

| Key of an item | Meaning |
| --- | --- |
| `sprite` | Name in `sprites/hud.json`. Default is the name of the item. |
| `color`, `alpha` | Default: color of the HUD, `sprite_alpha`. |
| `position` | `topleft` (or `status`), `topright`, `bottom`, or `hide` for only the journal. |
| `show_in_history` | Show the item like other pickups (on). |
| `show_in_journal` | Show the item in the journal (on). |
| `show_count_when_one` | Show the count also for a single item (off). |
| `title`, `description` | Name and text in the inventory of the story HUD. Without a title, the name of the item is used (`keycard_red` → "Keycard red"). |
| `show_in_inventory` | Show the item in that inventory (on). Switch it off for items which only serve the logic of the map. |

`special_items` changes the same keys for `item_antidote`, `item_radiation` and `item_adrenaline`, which are shown without an entry too.

### Inventory of the story HUD

![The inventory of the story HUD](../../static/img/screens/inventory.jpg)

With the [story HUD](soldier_ai.md#story-hud) the player holds `i` (or a key bound to `+inventory`) and sees everything
carried: keycards, tools, documents, with name, count, description and the icon if the item has a sprite. An item needs no
entry in the file for this. Picking something up shows a short line "Received: …". Titles, descriptions and the words
`INVENTORY`, `Received` and `Nothing carried` can be translated in `messages.<language>.json`.

```json
{
    "items": {
        "keycard_red": { "sprite": null, "title": "Red keycard", "description": "Opens the laboratory." }
    }
}
```

## Keypads

![A keypad with a code which was found](../../static/img/screens/keypad.jpg)

The brush entity `func_keypad` is a keypad at a wall or a door. Using it shows a panel with the digits; the player types the
code with the number keys or the number pad, or moves the cursor with the mouse and clicks. The right code fires `target`
(a door with a `targetname`, for example), a wrong one `fail_target`. Backspace removes a digit, the use key, Escape or the
right mouse button close the panel, and so does walking away. The code is checked on the server only, one try per second.

| Key | Meaning |
| --- | --- |
| `code` | 1 to 8 digits. |
| `title` | Words over the display, can be translated in `messages.<language>.json`. |
| `target`, `fail_target` | Fired after the right and after a wrong code. |
| `master` | The keypad works only while the master is on. |

Flag 1 "Stays open": after the right code, using it fires `target` without asking again. Flag 2 "Once": it does nothing any
more afterwards. Triggering the entity with "off" or "reset" asks for the code again. The console command
`keypad_press <0-9|c|x>` presses a button, for bindings and tests. The sounds are the sound scripts `Keypad.Open`,
`Keypad.Accept` and `Keypad.Deny`. Example map: `devkit/example_maps/keypad_test` (code 4711).

### Help with a found code

A code counts as found for the whole team when somebody has read a note with the key `keypad` set to the name of the
keypad, or has entered it. The keypad then shows it underneath. The player turns this off in the settings under
*Game* (`cl_keypad_hint 0`). On the difficulty *hard* the server never sends the code, so the switch is locked there.

## Note pages

![A note page smeared with blood](../../static/img/screens/note_page.jpg)

The papers which come with the game:

![The seven papers](../../static/img/screens/note_papers.jpg)

A page of paper with words on it, for codes, orders or things on the side. `func_note` is a brush which the player reads
with the use key (and which then fires its `target`), `game_note` shows a page to the player who triggers it, or to
everybody. The key `note` names the page. Use, Escape, a mouse button or walking away close it, the mouse wheel and the
arrow keys scroll.

The pages stand in `scripts/notes.json` and, for one map, in `maps/<map>_notes.json`; the file is read with every page.

```json
{
    "papers": {
        "wet": { "image": "gfx/notes/wet.png", "ink": [20, 30, 60] }
    },
    "notes": {
        "lab_code": { "paper": "bloody", "title": "Laboratory", "text": "I changed the code to 4711.\n\nDr. Weber" },
        "plan": { "paper": "old", "title": "#plan_title", "text": "#plan_text", "picture": "gfx/notes/plan.png", "picture_height": 0.4 }
    }
}
```

The papers `clean` (the default), `lined`, `old`, `bloody`, `burnt`, `creased` (folded, with wrinkles) and
`crumpled` (balled up and flattened again) come with the game
(`scripts/asset_tools/make_note_papers.py` draws them). A mod adds or replaces one under `papers`: a picture of 4:5, PNG
with transparency, and the colour of the ink. `picture` puts a drawing or photo above the text. `title` and `text`
starting with `#` are taken from `messages.<language>.json`.

## Markers at usable objects

`templates/objecthint.json` puts sprites at entities: at the one that the use key would reach, and at all near ones that are worth finding. Without the file nothing is marked. The file is read on the server when a map is loaded.

```json
{
    "visuals": {
        "usable": { "sprite": "sprites/hud_brackets.spr", "color": [255, 200, 50] },
        "lock": { "sprite": "sprites/hud_brackets.spr", "color": [255, 50, 0] }
    },
    "templates": {
        "button": { "interaction": { "default": "usable", "unusable": null, "locked": "lock" } },
        "pickup": { "scan": { "default": "usable" }, "distance": 256 }
    },
    "entity_mapping": { "func_button": "button" },
    "pickup_mapping": { "battery_red": "pickup" },
    "category_mapping": { "ammo": "pickup", "weapon": "pickup" }
}
```

- `visuals`: `sprite`, `color` (default: color of the HUD) and `scale`. The size follows the entity.
- `templates`: `interaction` is the marker of the entity in reach of the use key, `scan` the one of all visible entities within `distance` in front of the player. Both have a `default`; `unusable` is shown when the entity is of no use at the moment (an empty charger, a pressed button, a medkit at full health), `locked` when its master is off. If one of the two is missing the default is used, `null` shows nothing. `vertical_offset` moves the marker.
- `entity_mapping`, `pickup_mapping` and `category_mapping` connect class names, names of inventory items (for `item_pickup`) and all ammunition or weapons with a template.

Every entity can also name its template itself with the key `objecthint`. An empty template (`"hidden": {}`) hides the marker of a single entity.

## Name and health of what you look at

The server setting `sp_allowmonsterinfo` (`mp_allowmonsterinfo` in multiplayer) is off by default:

| Value | Shown for |
| --- | --- |
| 0 | nothing |
| 1 | all monsters |
| 2 | allies |
| 3 | allies, while the medkit is in hand |

A `func_breakable` or `func_pushable` with the flag 32 shows its strength with every value.

The name comes from the key `displayname` of the entity, otherwise from the class name. `displaynames.json` in the game folder replaces names:

```json
{ "Security Guard": "Wachmann", "Zombie": "Zombie" }
```

The words `Health`, `Strength` and `Power Shield` can be replaced with the titles `__SHOWINFO_HEALTH`, `__SHOWINFO_STRENGTH` and `__SHOWINFO_POWERSHIELD` in `titles.json`. The player switches the display off with `hud_showmonsterinfo 0`.
