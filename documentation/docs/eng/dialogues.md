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
| `video` | movie in `media/`, shown in a window at the top right while this one speaks |

## Movies

A speaker with `"video": "comm_officer.mp4"` gets a window at the top right
with name, signal bars and the picture; its sound plays like a radio call. A
movie which is shorter than the line starts again, the next line of the same
speaker goes on with it. The window stays when subtitles are off. It opens and
closes with a moment of interference; `cl_commvideo 0` shows no window, the
voice stays.

A file `comm_officer_german.mp4` beside `comm_officer.mp4` is used when
`ui_language` is `german`, so the voice can differ by language.
`scripts/asset_tools/make_demo_videos.py --voice recording.wav --output
game_dir/media/comm_officer_german.mp4` draws the demo operator speaking a
recording of yours.

The same files run on surfaces with `func_screenmovie` (`movie`, relative to
`media/`; the texture of the brush begins with `movie`). Flag 4 repeats it
without end. Movies with and without sound work.

Movies stand while a single player game is paused. A screen without sound
(flag 16 off) also waits while it is out of view, so it costs nothing then.
Decoding and the conversion of the pictures run in threads of their own; only
the upload to the graphics card stays on the main thread. 640x480 is plenty for
a screen.

A screen lights what is in front of it in the average colour of its picture.
`r_movie_light` sets how strong (1.5), 0 switches it off.

mp4, webm and avi are read by FFmpeg, which `scripts/build_ffmpeg.sh` builds
before `scripts/build_xash3d.sh`; without it the game runs, movies stay dark.
H.264 with AAC in mp4 is a good choice. `scripts/asset_tools/make_demo_videos.py`
creates the two demo movies, the map
`devkit/example_maps/video_test` shows both.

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

![A movie on a wall and one in the radio window (`video_test`)](../../static/img/screens/video.jpg)

*A movie on a wall and one in the radio window (`video_test`).*

## game_dialogue

`netname` is the name of the dialogue, `target` is fired after the last line.
"Use off" stops it, flag 1 lets it start again. Only one dialogue speaks at a
time, the others wait.

`cl_subtitles 0` hides the text.

For umlauts and accents the game switches the font to `con_charset cp1252`,
unless `ui_language` is a language with Cyrillic letters.
