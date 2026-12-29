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
  characters whose sounds are in `mod/primext/sound` or `mod/valve/sound`.
- "Aus Dateien lernen": an own voice from recordings you choose.

## Speaking

Pick the NPC, type the text (one recording per line), choose German or English,
radio sound, excitement and pace. Another "Variante" gives another take. The
recordings go to `build/voice/story`; "Ins Spiel übernehmen" copies them to
`mod/primext/sound/story`, "Dialogzeilen kopieren" gives the lines for a
[dialogue file](../dialogues.md).

## Conversations

The tab "Gespräch" asks [LM Studio](https://lmstudio.ai) for a dialogue. Start
its local server; if it asks for an API token, create one in LM Studio and enter
it. Describe the scene and the speakers (`name=voice`, the first one is heard
over the radio), change the text as you like and record all lines.

## Without the window

`scripts/voice_dialogue.py` does the work and has the commands `learn`, `write`
and `speak` (`--help`).
