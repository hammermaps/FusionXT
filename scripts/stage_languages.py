#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Puts the speech of both languages into the game, run by stage_mod.sh.

mod/fusionxt has English, mod/fusionxt_german the German files of the same names; the engine
takes them with ui_language "german" (fs_mount_l10n 1 in vfs.cfg). The dialogue files get
the sounds and durations of the recordings which exist, sentences.json gets the new lines
of the guards, the same for both languages. Barney's German is the one of the German
games (Steam): Half-Life, Blue Shift, Opposing Force, as far as installed. Nothing of this is
committed.
"""
import glob
import json
import os
import re
import shutil
import subprocess

import voice_lines as lines

MOD = os.environ.get("MOD", os.path.join(lines.ROOT, "mod"))
FOLDERS = {"english": os.path.join(MOD, "fusionxt"), "german": os.path.join(MOD, "fusionxt_german")}
# folders with speech; sounds of weapons and the sentence list stay as they are
VOICES = ("barney", "scientist", "hgrunt", "fgrunt", "gman", "holo", "nihilanth", "otis", "rosenberg", "ba_holo",
	"tride", "tram", "vox", "intro", "ops", "radio", "drill", "sentences")
GERMAN_GAMES = ("valve_german", "bshift_german", "gearbox_german")
STEAM = os.environ.get("HALF_LIFE_DIR", os.path.expanduser("~/.steam/steam/steamapps/common/Half-Life"))


def find(path_without_extension):
	return next((path_without_extension + e for e in (".ogg", ".wav") if os.path.exists(path_without_extension + e)), None)


def copy(source, target_without_extension):
	if source and not find(target_without_extension):
		os.makedirs(os.path.dirname(target_without_extension), exist_ok=True)
		shutil.copyfile(source, target_without_extension + os.path.splitext(source)[1].lower())


def barney_original(language, name):
	if language == "german":
		folders = [os.path.join(STEAM, game, "sound", "barney") for game in ("valve_german", "bshift_german")]
	else:
		folders = [os.path.join(MOD, game, "sound", "barney") for game in ("fusionxt", "valve")]
	return next(filter(None, (find(os.path.join(folder, name)) for folder in folders)), None)


def stage_sounds(language):
	sounds = os.path.join(FOLDERS[language], "sound")
	source = lines.recorded(language, "")
	for path in glob.glob(os.path.join(source, "**", "*.ogg"), recursive=True):
		target = os.path.join(sounds, os.path.relpath(path, source))
		os.makedirs(os.path.dirname(target), exist_ok=True)
		shutil.copyfile(path, target)
	if language == "german":
		# own recordings first, then the first game which has the file
		for game in GERMAN_GAMES:
			source = os.path.join(STEAM, game, "sound")
			for folder in VOICES:
				for path in glob.glob(os.path.join(source, folder, "**", "*.wav"), recursive=True):
					copy(path, os.path.join(sounds, os.path.splitext(os.path.relpath(path, source))[0].lower()))
	for name in lines.OPENERS:
		if name != "new01":
			copy(barney_original(language, name), os.path.join(sounds, "story", "banter", "barney_" + name))
	copy(find(os.path.join(sounds, "story", "banter", "barney_new01")), os.path.join(sounds, "barney", "new01"))


def stage_dialogues(language):
	sounds = os.path.join(FOLDERS[language], "sound")
	for name in lines.MAPS:
		data = lines.read_json(lines.dialogue_path(language, name))
		for title, dialogue in data["dialogues"].items():
			for i, line in enumerate(dialogue["lines"]):
				relative = lines.sound_of(title, i)
				path = find(os.path.join(sounds, os.path.splitext(relative)[0]))
				if path:
					seconds = subprocess.run(["ffprobe", "-v", "error", "-show_entries", "format=duration", "-of", "csv=p=0", path],
						capture_output=True, text=True, check=True).stdout
					line["sound"] = relative
					line["duration"] = round(float(seconds), 2)
		target = os.path.join(FOLDERS[language], "maps", name + "_dialogues.json")
		os.makedirs(os.path.dirname(target), exist_ok=True)
		with open(target, "w", encoding="utf-8") as f:
			json.dump(data, f, ensure_ascii=False, indent="\t")


def stage_dialogue_texts():
	"""the game shows them in ui_language, whatever the language of the speech is"""
	for language in FOLDERS:
		for name in lines.MAPS:
			target = os.path.join(FOLDERS["english"], "maps", "%s_dialogues_%s.json" % (name, language))
			os.makedirs(os.path.dirname(target), exist_ok=True)
			shutil.copyfile(lines.dialogue_path(language, name), target)


def stage_sentences():
	path = os.path.join(FOLDERS["english"], "sound", "sentences.json")
	if not os.path.isfile(path):
		return
	with open(path, encoding="utf-8") as f:
		data = json.load(f)
	sentences = data["sentences"]

	def has(who, name):
		return find(os.path.join(FOLDERS["english"], "sound", who, name)) is not None

	def add(group, value):
		"""at the end of the group, once; returns the number in the group"""
		number = 0
		while "%s%d" % (group, number) in sentences:
			if re.sub(r"\([^)]*\)", "", sentences["%s%d" % (group, number)]).strip().rstrip(".,!?") == value:
				return number
			number += 1
		sentences["%s%d" % (group, number)] = value
		return number

	texts = lines.read_json(os.path.join(lines.ROOT, "game_dir", "scripts", "guard_lines.json"))
	for prefix, who in (("KA", "kate"), ("BN", "barniel")):
		for name in texts[who]:
			kind = {"q": "QUESTION", "a": "ANSWER", "o": "IDLE"}.get(name[0])
			if kind and re.match(r"(q|a|own)\d+$", name) and has(who, name):
				add("%s_%s" % (prefix, kind), "%s/%s" % (who, name))
	for i, opener in enumerate(lines.OPENERS, 1):
		if not has("barney", opener):
			continue
		asked = add("BA_QUESTION", "barney/" + opener)
		for prefix, who in (("KA", "kate"), ("BN", "barniel")):
			if has(who, "re%02d" % i):
				add("%s_R_BA_QUESTION%d_" % (prefix, asked), "%s/re%02d" % (who, i))
	with open(path, "w", encoding="utf-8") as f:
		json.dump(data, f, ensure_ascii=False, indent="\t")
		f.write("\n")


def stage_texts():
	"""the other German files, e.g. messages.german.json"""
	source = os.path.join(lines.ROOT, lines.LANGUAGES["german"][0])
	for path in glob.glob(os.path.join(source, "**", "*"), recursive=True):
		relative = os.path.relpath(path, source)
		if os.path.isfile(path) and relative.split(os.sep)[0] not in ("maps", "scripts"):
			target = os.path.join(FOLDERS["german"], relative)
			os.makedirs(os.path.dirname(target), exist_ok=True)
			shutil.copyfile(path, target)


def mount_languages():
	"""the engine only looks into fusionxt_<language> with fs_mount_l10n 1"""
	path = os.path.join(FOLDERS["english"], "vfs.cfg")
	text = open(path, encoding="utf-8").read() if os.path.exists(path) else ""
	text, found = re.subn(r'fs_mount_l10n\s+"?\d+"?', 'fs_mount_l10n "1"', text)
	with open(path, "w", encoding="utf-8") as f:
		f.write(text if found else text + 'fs_mount_l10n "1"\n')


def main():
	if not os.path.isdir(FOLDERS["english"]):
		return
	for language in lines.LANGUAGES:
		stage_sounds(language)
		stage_dialogues(language)
	stage_dialogue_texts()
	stage_sentences()
	stage_texts()
	mount_languages()
	print("languages staged: English in fusionxt, German in fusionxt_german")


if __name__ == "__main__":
	main()
