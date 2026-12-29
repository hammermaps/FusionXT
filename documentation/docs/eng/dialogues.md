---
title: Dialogues and radio
---

# Dialogues and radio

Conversations are written in JSON and started by the entity `game_dialogue`.
They work with text only; sounds can be added later.

## The files

`dialogues.json` in the game folder for all maps, `maps/<map>_dialogues.json`
for one. Save them as UTF-8.

```json
{
	"radio_sound": "buttons/blip1.wav",
	"speakers": {
		"base": { "name": "Team Bravo", "radio": true, "color": [90, 200, 255] },
		"medic": { "name": "Medic", "entity": "med" }
	},
	"dialogues": {
		"tunnel": {
			"fight": "pause",
			"lines": [
				{ "speaker": "base", "text": "Alpha, this is Bravo.", "sound": "story/bravo01.wav", "duration": 3 },
				{ "speaker": "medic", "text": "Loud and clear.", "pause": 1, "target": "open_gate" }
			]
		}
	}
}
```

Speakers:

| Key | Meaning |
| --- | --- |
| `name` | shown above the text |
| `entity` | `targetname` of who speaks: the sound comes from there, the line is left out if that one is dead or down |
| `radio` | heard everywhere, shown with a signal |
| `color` | of the panel, without it the colour of the HUD |

Lines:

| Key | Meaning |
| --- | --- |
| `speaker` | a name from `speakers` |
| `text` | the text, or the name of one in `messages.<language>.json` |
| `sound` | optional recording |
| `duration` | seconds; without it by the length of the text |
| `pause` | silence after the line, 0.4 |
| `target` | fired when the line starts |

`fight` says what happens while someone near the player has an enemy: `pause`
(usual) waits, `talk` goes on, `stop` ends the dialogue.

## game_dialogue

`netname` is the name of the dialogue, `target` is fired after the last line.
"Use off" stops it, flag 1 lets it start again. Only one dialogue speaks at a
time, the others wait.

`cl_subtitles 0` hides the text.

For umlauts and accents the game switches the font to `con_charset cp1252`,
unless `ui_language` is a language with Cyrillic letters.
