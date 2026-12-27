#!/usr/bin/env python3
"""Converts text data of Half-Life and its mods into the JSON files of PrimeXT.

  txt_to_json.py <materials|liquids|grass|decals|particles> <file.txt> [file.json]
"""
import json
import re
import sys


def materials(text):
	groups = {}
	for line in text.splitlines():
		words = line.split('//')[0].split()
		if len(words) >= 2 and len(words[0]) == 1:
			groups.setdefault(words[0].upper(), []).append(words[1])
	return {'textures': groups}


def words_of(text):
	"""words of a brace file; quoted words are one, "//" starts a comment; the line number goes with each"""
	for number, line in enumerate(text.splitlines()):
		for match in re.finditer(r'//.*|"([^"]*)"|([{}])|([^\s{}"]+)', line):
			if match.group(0).startswith('//'):
				break
			word = next(group for group in match.groups() if group is not None)
			yield number, word


def blocks(text):
	"""[(names before the brace, [lines of words])]"""
	names, lines, inside, last = [], [], False, None
	for number, word in words_of(text):
		if word == '{':
			inside, lines, last = True, [], None
		elif word == '}':
			yield names, lines
			names, inside = [], False
		elif inside:
			if number != last:
				lines.append([])
				last = number
			lines[-1].append(word)
		else:
			names.append(word)


def number(word):
	value = float(word)
	return int(value) if value == int(value) else value


def liquids(text):
	result = []
	for line in text.splitlines():
		words = line.split('//')[0].split()
		if len(words) >= 5:
			entry = {'texture': words[0], 'color': [int(w) for w in words[1:4]], 'density': int(words[4])}
			if len(words) > 5:
				entry['map'] = words[5]
			result.append(entry)
	return {'liquids': result}


def grass(text):
	result = []
	for line in text.splitlines():
		words = line.split('//')[0].split()
		if len(words) >= 5:
			entry = {'texture': words[0], 'image': words[1], 'density': number(words[2]),
				'minScale': number(words[3]), 'maxScale': number(words[4])}
			if len(words) > 5:
				entry['seed'] = int(words[5])
			result.append(entry)
	return {'grass': result}


def decals(text):
	groups = {}
	for names, lines in blocks(text):
		entries = []
		for words in lines:
			entry = {'texture': words[0].lstrip('$'), 'width': number(words[1]), 'height': number(words[2]),
				'overlay': number(words[3])}
			if words[0].startswith('$'):
				entry['solid'] = True
			entries.append(entry)
		for name in names:
			groups[name] = entries
	return {'decals': groups}


def particles(text):
	effects = {}
	for names, lines in blocks(text):
		effect = {}
		for key, *values in lines:
			if key == 'flags':
				effect[key] = [flag for value in values for flag in value.split('|') if flag.strip()]
			else:
				effect[key] = values[0] if len(values) == 1 else values
		effects[names[-1]] = effect
	return {'effects': effects}


CONVERTERS = {'materials': materials, 'liquids': liquids, 'grass': grass, 'decals': decals, 'particles': particles}


def main():
	if len(sys.argv) not in (3, 4) or sys.argv[1] not in CONVERTERS:
		sys.exit(__doc__)
	with open(sys.argv[2], encoding='latin-1') as source:
		result = CONVERTERS[sys.argv[1]](source.read())
	text = json.dumps(result, indent='\t', ensure_ascii=False) + '\n'
	# arrays of numbers and names stay on one line
	text = re.sub(r'\[[^\[\]{}]*\]', lambda m: '[ ' + ', '.join(p.strip() for p in m.group(0)[1:-1].split(',\n')) + ' ]', text)
	if len(sys.argv) == 4:
		with open(sys.argv[3], 'w', encoding='utf-8') as target:
			target.write(text)
	else:
		sys.stdout.write(text)


if __name__ == '__main__':
	main()
