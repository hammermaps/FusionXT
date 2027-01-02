---
title: Mission objectives
---

# Mission objectives

A list of objectives which stays on the screen, with the direction and distance
to each one if wanted. It works without the suit. Nothing is shown until a
`game_objective` is used.

![A finished and a new objective, with the announcement and a radio message](../../static/img/screens/dialogue_objectives.jpg)

*A finished and a new objective, with the announcement and a radio message.*

## game_objective

| Key | Meaning |
| --- | --- |
| `netname` | name of the objective, the same one for later changes |
| `message` | the text, or the name of one in `messages.<language>.json` or `titles.json`; empty keeps the text |
| `action` | 0 show, 1 done, 2 failed, 3 remove |
| `marker` | `targetname` of the entity to point at, may move |

Flags: 1 it can be used again, 2 no sound. A finished objective stays for a
moment and then goes away. At most 8 are open at once; they are saved with the
game.

```
{
"classname" "game_objective"
"targetname" "obj_radio"
"netname" "radio"
"message" "Set up the radio station"
"marker" "radio_table"
}
```

## objectives.json

Optional, in the game folder:

```json
{
	"header": "OBJECTIVES",
	"x": 0.02, "y": 0.35,
	"color": [255, 180, 60], "done_color": [90, 220, 90], "failed_color": [255, 70, 50],
	"done_time": 6,
	"sound_new": "misc/talk.wav", "sound_done": "misc/talk.wav",
	"show_distance": true, "show_marker": true,
	"meters_per_unit": 0.0254,
	"width": 0.26,
	"text_color": [235, 240, 245],
	"background_color": [8, 12, 18], "background_alpha": 185,
	"show_banner": true, "banner_time": 4,
	"banner_new": "NEW OBJECTIVE",
	"banner_done": "OBJECTIVE COMPLETE",
	"banner_failed": "OBJECTIVE FAILED"
}
```

`color` is the accent of the panel, without it the colour of the HUD. The
header and the three banner texts may be names of texts. `background_alpha` 0
leaves the panel away.
