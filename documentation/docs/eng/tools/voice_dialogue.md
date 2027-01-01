---
title: "pxvoice: speech for dialogues"
---

# pxvoice: speech for dialogues

`pxvoice` speaks new lines with the voices of the game's characters and writes
conversations with a local language model. Everything runs on your computer.

The recordings imitate the voices of real speakers of the games. Keep them for
yourself unless you have the right to pass them on, and do not commit them.

## Setup

Start `sdk/pxmaptools/pxvoice` (or `build/pxmaptools/pxvoice`) and press
"Einrichten" on the tab "Einrichtung", or run `pxvoice --setup`. It loads an own
Python, PyTorch with CUDA, the speech model
[Chatterbox](https://github.com/resemble-ai/chatterbox) (MIT) and `ffmpeg`,
about 10 GB, into `~/.local/share/fusionxt-voice` (Windows:
`%LOCALAPPDATA%\fusionxt-voice`; `FUSIONXT_VOICE_HOME` moves it). Nothing is
installed into the system. The graphics card is used if 5 GB of it are free,
otherwise the processor, which takes much longer.

## Voices

A voice is learned once from all its recordings and stored as a small file
`voices/<name>.voice`. After that the game sounds are not needed any more.

- "Alle Spielstimmen lernen": soldiers, guards, scientist and the other
  characters whose sounds are in `mod/fusionxt/sound` or `mod/valve/sound`.
- "Aus Dateien lernen": an own voice from recordings you choose.

With the German games installed (`*_german` folders of Half-Life in Steam, or
`HALF_LIFE_DIR`) the voices also exist as `<name>_de`, learned from the German
recordings. German lines use them by themselves; they sound much closer than
the English voice speaking German. The German soldiers of Half-Life are a few
robot lines, so `hgrunt_de` has to be chosen.

`scripts/voice_dialogue.py compare original.wav spoken.wav` gives length, pitch
and a likeness of the speakers. The likeness is only a rough hint: different
speakers can reach 0.9. Judge by ear.

## Speaking

Pick the NPC, type the text (one recording per line), choose German or English,
radio sound, excitement and pace. Another "Variante" gives another take. The
recordings go to `build/voice/story`; "Ins Spiel übernehmen" copies them to
`mod/fusionxt/sound/story`, "Dialogzeilen kopieren" gives the lines for a
[dialogue file](../dialogues.md).

## Radio

A radio line is spoken clean first. The radio is laid over it afterwards: the
key opens, a narrow, overdriven and noisy voice with short drops, the end tone
and a tail of noise. The clean recording stays in the folder `clean` beside it,
so "Auswahl als Funkspruch" or `voice_dialogue.py radio in.wav out.wav
--strength 0.8` can redo it with another strength.

The sounds are part of the recording: leave `radio_sound` of the dialogue file
empty, or it beeps twice.

## Conversations

The tab "Gespräch" asks [LM Studio](https://lmstudio.ai) for a dialogue. Start
its local server; if it asks for an API token, create one in LM Studio and enter
it. Describe the scene and the speakers (`name=voice`, the first one is heard
over the radio), change the text as you like and record all lines.

## Monster test lines

`maps/ai_test_dialogues.json` has two German lines for every monster, the
dialogue `test_<monster>`. Creatures have no speech of their own: the file
`*.voices.json` beside it gives each a voice, `name@0.6` at a lower pitch.
`voice_dialogue.py speak <copy of the file> --install` records them (Ogg).
In the game: `entity_create game_dialogue targetname t netname test_houndeye`,
then `entity_fire t`.

## Two languages

English is the base (`game_dir`), German the language folder
(`game_dir_german`, staged to `fusionxt_german`) with the same file names; the
engine takes it with `ui_language german` and `fs_mount_l10n 1`.
`scripts/voice_lines.py` records every line of the dialogue files and of
`scripts/guard_lines.json` which is still missing into
`build/voice/<language>/sound`, `scripts/stage_languages.py` (run by
`stage_mod.sh`) copies them into the game, adds sounds and durations to the
dialogue files and the new sentences of the guards to `sentences.json`.

In `guard_lines.json` lines named `q..` are questions, `a..` answers, `own..`
idle talk, `re..` replies to certain questions of Barney (sentence group
`KA_R_<question>_`).

## Without the window

`scripts/voice_dialogue.py` does the work and has the commands `learn`, `write`
and `speak` (`--help`).
