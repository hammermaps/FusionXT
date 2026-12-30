#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""The spoken lines of the game in both languages: where the texts are and how the files are called.

English is the base (game_dir), German the language folder (game_dir_german). Both use the
same file names below sound/. "voice_lines.py" records what is missing with pxvoice into
build/voice/<language>/sound; stage_languages.py copies it into the game.
"""
import glob
import json
import os
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LANGUAGES = {"english": ("game_dir", "en"), "german": ("game_dir_german", "de")}
MAPS = ("ai_test", "follow_test", "story_test")
GUARDS = ("kate", "barniel")

# Barney's sentences which get an answer of their own (banter_*_01 ..., re01 ...), "new01" is not in the game
OPENERS = ["new01", "ba_seethat", "gladof38", "coldone", "ba_later", "targetpractice", "youtalkmuch",
	"rightway", "stench", "aintscared", "beertopside", "bigmess", "ba_shot4"]


def read_json(path):
	with open(path, encoding="utf-8") as f:
		return json.loads("".join(line for line in f if not line.startswith("//")))


def dialogue_path(language, name):
	return os.path.join(ROOT, LANGUAGES[language][0], "maps", name + "_dialogues.json")


def sound_of(dialogue, index):
	"""the file of a line, below sound/"""
	if dialogue.startswith("banter_"):
		if index == 0:
			return "story/banter/barney_%s.ogg" % OPENERS[int(dialogue.rsplit("_", 1)[1]) - 1]
		return "story/banter/%s.ogg" % dialogue
	if dialogue.startswith("prof_"):
		return "story/prof/%s_%02d.ogg" % (dialogue[5:], index + 1)
	return "story/%s_%02d.ogg" % (dialogue, index + 1)


def recorded(language, relative):
	return os.path.join(ROOT, "build", "voice", language, "sound", relative)


def requests(language):
	"""relative file -> request for pxvoice"""
	found = {}

	def add(relative, voice, text, radio=False):
		voice, _, pitch = voice.partition("@")
		if language == "english":
			voice = voice.removesuffix("_de")
		found[relative] = {"voice": voice, "pitch": float(pitch or 1.0), "text": text, "radio": radio,
			"lang": LANGUAGES[language][1], "out": recorded(language, relative)}

	for name in MAPS:
		data = read_json(dialogue_path(language, name))
		voices = read_json(os.path.join(ROOT, "game_dir", "maps", name + "_dialogues.voices.json"))
		for title, dialogue in data["dialogues"].items():
			for i, line in enumerate(dialogue["lines"]):
				relative = sound_of(title, i)
				# Barney's openers are his own recordings, only the new one is spoken
				if title.startswith("banter_") and i == 0 and not relative.endswith("new01.ogg"):
					continue
				speaker = data["speakers"][line["speaker"]]
				add(relative, voices.get(line["speaker"], "grunt"), line["text"], speaker.get("radio", False))
	lines = read_json(os.path.join(ROOT, LANGUAGES[language][0], "scripts", "guard_lines.json"))
	for who, texts in lines.items():
		for name, text in texts.items():
			add("%s/%s.ogg" % (who, name), who, text)
	return found


def main():
	for language in LANGUAGES:
		# a line can make the model fail: again with another seed, in a new process
		for attempt in range(1, 9):
			missing = [r for r in requests(language).values() if not os.path.exists(r["out"])]
			print("%s: %d lines to record" % (language, len(missing)), flush=True)
			if not missing:
				break
			# the failed one last, so that it does not stop the others again
			missing = missing[attempt - 1:] + missing[:attempt - 1]
			feed = "".join(json.dumps(dict(r, seed=attempt)) + "\n" for r in missing)
			answers = subprocess.run(["python3", os.path.join(ROOT, "scripts", "voice_dialogue.py"), "serve"],
				input=feed, capture_output=True, text=True).stdout.splitlines()
			errors = [a[:150] for a in answers if '"status": "error"' in a]
			print("%s: %d recorded, %d errors %s" % (language, sum('"status": "done"' in a for a in answers), len(errors), errors[:1]), flush=True)


if __name__ == "__main__":
	main()
