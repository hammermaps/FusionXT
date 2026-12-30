#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""What a translation lacks: fixed texts of the code, lines of dialogues and of the guards.

usage: lang_check.py            exit code 1 if something is missing
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ENGLISH = ROOT / "game_dir"
LANGUAGES = {"german": ROOT / "game_dir_german"}

# texts which the code looks up in messages.<language>.json
CODE = (("client", r'HudNotes_Text\( *"([^"]+)"'),
	("client", r'\{ ORDER_\w+, "([^"]+)" \}'),
	("server", r'UTIL_HudNotice\([^"]*"([^"]+)"'),
	("server", r'UTIL_HudNotice\([^"]*"[^"]+", *(?:\w+ \? )?"([^"]+)"'),
	("server", r'UTIL_HudNotice\([^"]*"[^"]+", *\w+ \? "[^"]+" : "([^"]+)"'),
	("server", r'DMG_\w+,\s*"([^"]+)"'),
	("server", r'DMG_\w+,\s*"[^"]+", "([^"]+)"'),
	("server", r'HUD_PRINTCENTER, *(?:\w+ \? )?"([^"#%]+)"'),
	("server", r'HUD_PRINTCENTER, *\w+ \? "[^"]+" : "([^"#%]+)"'))


def read(path):
	# the game allows whole lines of comments
	text = "\n".join(line for line in path.read_text(encoding="utf-8").splitlines() if not line.lstrip().startswith("//"))
	return json.loads(text)


def code_texts():
	found = set()
	for folder, pattern in CODE:
		for path in (ROOT / folder).rglob("*.cpp"):
			found.update(re.findall(pattern, path.read_text(encoding="utf-8", errors="replace")))
	return found


def main():
	problems = []
	for language, folder in LANGUAGES.items():
		messages = read(folder / ("messages.%s.json" % language))
		for text in sorted(code_texts() - set(messages)):
			problems.append("%s: no text for \"%s\"" % (language, text))

		for english in sorted((ENGLISH / "maps").glob("*_dialogues.json")):
			other = folder / "maps" / english.name
			if not other.exists():
				problems.append("%s: %s is missing" % (language, english.name))
				continue
			a, b = read(english), read(other)
			for key in ("speakers", "dialogues"):
				for name in sorted(set(a.get(key, {})) ^ set(b.get(key, {}))):
					problems.append("%s: %s: %s \"%s\" in one language only" % (language, english.name, key, name))
			for name, dialogue in a["dialogues"].items():
				if name in b["dialogues"] and len(dialogue["lines"]) != len(b["dialogues"][name]["lines"]):
					problems.append("%s: %s: \"%s\" has another number of lines" % (language, english.name, name))

		a, b = read(ENGLISH / "scripts" / "guard_lines.json"), read(folder / "scripts" / "guard_lines.json")
		for who in a:
			for name in sorted(set(a[who]) - set(b.get(who, {}))):
				problems.append("%s: guard_lines.json: %s has no line \"%s\"" % (language, who, name))

	for problem in problems:
		print(problem)
	print("%d problems" % len(problems))
	return 1 if problems else 0


if __name__ == "__main__":
	sys.exit(main())
