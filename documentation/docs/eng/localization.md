---
sidebar_position: 12
---

# Languages

The language of the texts and the language of the speech are set separately, under Settings → Game.

| Setting | Console variable | Effect |
| --- | --- | --- |
| Text language | `ui_language` | menu, HUD, captions, texts of dialogues |
| Speech | `ui_voice_language` | sounds from `primext_<language>/`; empty: like the text |

`stage_mod.sh` fills `primext_german/` with the own recordings and, if installed, the voices of the German Half-Life,
Blue Shift and Opposing Force.

English is the base and lies in `primext/`. A change takes full effect after a restart. Both are saved in `vfs.cfg`.

## Files of a translation

- Speech: the same file names as the English ones, below `primext_<language>/sound/`.
- Dialogues: `maps/<map>_dialogues.json` (or `dialogues.json`) has the dialogues. `<name>_<language>.json` beside it
  replaces only the names of the speakers and the texts of the lines, so it works with the speech of any language.
  A dialogue needs the same number of lines in both files.
- Sounds and durations come from `<name>.json`. The speech folder may have its own one for its recordings.

## Texts of a map

A map writes `#NAME` instead of a text, in `game_text`, `game_objective`, `game_dialogue` and `teamname`. The names are
looked up in `messages.json` of the game and in the files of the map:

```json
// maps/c1_messages.json
{ "RADIO_GOAL": "Set up the radio station" }
// maps/c1_messages.german.json
{ "RADIO_GOAL": "Die Funkstation aufbauen" }
```

A name which is not found is shown as it is. The font of `game_text` has no accented letters; a translated text shows
`ä ö ü ß` there as `ae oe ue ss`.

Not all texts are translatable yet: some fixed texts of the HUD stay as they are.
