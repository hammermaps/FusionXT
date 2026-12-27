#!/usr/bin/env python3
"""Converts text data of Half-Life and its mods into the JSON files of PrimeXT.

  txt_to_json.py materials <materials.txt> [materials.json]
"""
import json
import sys


def materials(text):
	groups = {}
	for line in text.splitlines():
		words = line.split('//')[0].split()
		if len(words) >= 2 and len(words[0]) == 1:
			groups.setdefault(words[0].upper(), []).append(words[1])
	return {'textures': groups}


CONVERTERS = {'materials': materials}


def main():
	if len(sys.argv) not in (3, 4) or sys.argv[1] not in CONVERTERS:
		sys.exit(__doc__)
	with open(sys.argv[2], encoding='latin-1') as source:
		result = CONVERTERS[sys.argv[1]](source.read())
	text = json.dumps(result, indent='\t', ensure_ascii=False) + '\n'
	if len(sys.argv) == 4:
		with open(sys.argv[3], 'w', encoding='utf-8') as target:
			target.write(text)
	else:
		sys.stdout.write(text)


if __name__ == '__main__':
	main()
