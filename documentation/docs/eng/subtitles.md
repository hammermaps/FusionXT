---
sidebar_position: 20
---

# Subtitles

The game shows the text of spoken sentences at the bottom of the screen. Only sentences and sounds that have an entry in `sound/captions.json` get a subtitle, and only players who are close enough to hear them see it.

```json
{
	// colors of the speakers: two lowercase letters, red, green, blue
	"profiles": {
		"sc": [ 225, 225, 225 ],
		"ba": [ 0, 115, 255 ]
	},
	// the name of the sentence from sound/sentences.json
	"captions": {
		"BA_LATE": { "speaker": "ba", "text": "Morning, Mr. Freeman." },
		"SC_LONG": { "speaker": "sc", "text": "This text stays for 12 seconds.", "duration": 12 },
		"SC_ANSWER": { "speaker": "sc", "text": "This text appears after 3 seconds.", "delay": 3 }
	}
}
```

- `duration` is the time in seconds. Without it, the time depends on the length of the text.
- `delay` shows the text later.
- For the sound of an [ambient_generic](entities/ambient_generic.md) that does not loop, use the file name as it is written in the entity.
- Save the file as UTF-8. The case of the names does not matter.

A translation goes to `sound/captions_<language>.json`, for example `sound/captions_german.json`. It is used if `ui_language` has this value, and replaces the texts that it contains. The colors of `captions.json` apply to it too.

The text files of halflife-featureful are converted while staging (`scripts/stage_json_data.sh`).

## Settings

`cl_subtitles 0` turns the subtitles off, as does "Subtitles" in the audio settings of the menu. The size follows `con_fontscale` and `hud_scale`.

The console shows every wrong entry when a map is loaded. The files are read again with each map.
