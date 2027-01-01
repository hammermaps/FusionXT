#!/usr/bin/env python3
"""Converts text data of Half-Life and its mods into the JSON files of FusionXT.

  txt_to_json.py <materials|liquids|grass|decals|particles|landscapes|foliage|sentences> <file.txt> [file.json]
  txt_to_json.py append-sentences <sentences.json> <file.txt> <label> [group prefix ...]
"""
import json
import re
import sys


def materials(text):
	groups = {}
	for line in text.splitlines():
		words = line.split('//')[0].split()
		if len(words) >= 2 and len(words[0]) == 1:
			# these lists know 12 characters only, "*" keeps longer texture names matching
			name = words[1][:12]
			groups.setdefault(words[0].upper(), []).append(name + '*' if len(name) == 12 else name)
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


def landscapes(text):
	result = {}
	for names, lines in blocks(text):
		entry, layers = {}, {}
		for key, *values in lines:
			if key.lower().startswith('layer'):
				layers[int(key[5:] or 0)] = values[0]
			elif key.lower() in ('tesssize', 'texscale'):
				entry['tessSize' if key.lower() == 'tesssize' else 'texScale'] = number(values[0])
			else:
				entry['indexMap' if key.lower() == 'indexmap' else 'diffuseMap'] = values[0]
		if layers:
			entry['layers'] = [layers.get(i, '') for i in range(max(layers) + 1)]
		result[names[-1]] = entry
	return {'landscapes': result}


def foliage(text):
	profiles, textures = {}, {}
	current, pending = None, None
	for line in text.splitlines():
		words = line.split('//')[0].replace('{', ' { ').replace('}', ' } ').split()
		if not words:
			continue
		if current is not None:
			if words[0] == '}':
				current = None
			elif words[0] == 'include':
				entry = {'include': words[1]}
				if len(words) > 2:
					entry['factor'] = number(words[2])
				current.append(entry)
			elif words[0] != '{':
				entry = {'model': words[0]}
				for key, value in zip(('density', 'minScale', 'maxScale', 'seed', 'groups'), words[1:]):
					entry[key] = number(value)
				current.append(entry)
		elif words[0] == 'profile':
			current = profiles[words[1].lower()] = []
		elif words[0] == 'texture':
			entry = {'profile': words[2]}
			if len(words) > 3:
				entry['factor'] = number(words[3])
			textures[words[1]] = entry
	result = {}
	if profiles:
		result['profiles'] = profiles
	if textures:
		result['textures'] = textures
	return result


def hud_sprites(text):
	"""count, then per sprite: name, resolution, picture, x, y, width, height"""
	words = [word for _, word in words_of(text)]
	result = {}
	for at in range(1, min(len(words) - 6, int(words[0]) * 7 if words else 0), 7):
		name, resolution, picture, *rect = words[at:at + 7]
		result.setdefault(resolution, {}).setdefault(name, [picture] + [int(v) for v in rect])
	return result


def captions(text):
	"""profiles "sc r g b" and captions "NAME !duration ^delay sc Text" """
	profiles, entries = {}, {}
	for line in text.splitlines():
		words = line.split()
		if not words or words[0].startswith('/'):
			continue
		if re.fullmatch('[a-z]{2}', words[0]):
			if len(words) >= 4:
				profiles[words[0]] = [int(v) for v in words[1:4]]
			continue
		name, rest = words[0], line.split(None, 1)[1] if len(words) > 1 else ''
		entry = {}
		while True:
			word, _, tail = rest.strip().partition(' ')
			if not word or not (word[0].isdigit() or len(word) > 1 and word[0] in '!^'):
				break
			value = float(word.lstrip('!^'))
			entry['duration' if word[0] == '!' else 'delay'] = int(value) if value == int(value) else value
			rest = tail
		if re.fullmatch('[a-z]{2}', word):
			entries[name] = {'speaker': word, 'text': tail.strip(), **entry}
	result = {'profiles': profiles} if profiles else {}
	result['captions'] = entries
	return result


def titles(text):
	"""$ lines set the values of the messages which follow; "NAME { text }" """
	sizes = {'position': 2, 'color': 3, 'color2': 3, 'effect': 1, 'fadein': 1, 'fadeout': 1, 'holdtime': 1, 'fxtime': 1}
	values, messages, name, lines = {}, {}, '', None
	for line in text.splitlines():
		trimmed = line.strip()
		if lines is not None:
			if trimmed.startswith('}'):
				# the engine takes the first message of a name
				messages.setdefault(name, {'text': '\n'.join(lines), **values})
				lines = None
			else:
				lines.append(line)
		elif not trimmed or trimmed.startswith('//'):
			continue
		elif trimmed.startswith('$'):
			words = trimmed.split()
			key = words[0][1:].lower()
			if key in sizes and len(words) > sizes[key]:
				found = [float(re.match(r'-?[0-9]*\.?[0-9]*', w).group(0) or 0) for w in words[1:sizes[key] + 1]]
				found = [int(v) if v == int(v) else v for v in found]
				values[key] = found if sizes[key] > 1 else found[0]
		elif trimmed.startswith('{'):
			lines = []
		else:
			name = trimmed
	return {'messages': messages}


def cdaudio(text):
	"""one track per word, "blank" for none"""
	return {'tracks': ['' if word.lower() == 'blank' else word for _, word in words_of(text)]}


def sentence_entries(text):
	"""(name, words) of the lines which are sentences"""
	for line in text.splitlines():
		words = line.split('//')[0].split(None, 1)
		if len(words) == 2 and words[0][0].isalpha():
			yield words[0], words[1].strip().replace('\\', '/').replace('"', '')


def sentences(text):
	result = {}
	for name, words in sentence_entries(text):
		result.setdefault(name, words)	# the first one of a name is found
	return {'sentences': result}


CONVERTERS = {'titles': titles, 'cdaudio': cdaudio, 'captions': captions, 'hud_sprites': hud_sprites, 'sentences': sentences, 'landscapes': landscapes, 'foliage': foliage, 'materials': materials, 'liquids': liquids, 'grass': grass, 'decals': decals, 'particles': particles}


def append_sentences(target, source, label, prefixes):
	"""Adds the groups of a mod which the file doesn't know at all, as a whole."""
	with open(target, encoding='utf-8') as file:
		known = json.loads(''.join(l for l in file if not l.lstrip().startswith('//')))['sentences']
	groups = {re.sub(r'\d+$', '', name).upper() for name in known}
	with open(source, encoding='latin-1') as file:
		new = {}
		for name, words in sentence_entries(file.read()):
			group = re.sub(r'\d+$', '', name).upper()
			if group not in groups and (not prefixes or group.startswith(tuple(prefixes))) and name not in known:
				new.setdefault(name, words)
	if new:
		known.update(new)
		with open(target, 'w', encoding='utf-8') as file:
			file.write(json.dumps({'sentences': known}, indent='\t', ensure_ascii=False) + '\n')
	print(f'{label}: {len(new)} sentences appended')


def main():
	if len(sys.argv) >= 5 and sys.argv[1] == 'append-sentences':
		append_sentences(sys.argv[2], sys.argv[3], sys.argv[4], sys.argv[5:])
		return
	if len(sys.argv) not in (3, 4) or sys.argv[1] not in CONVERTERS:
		sys.exit(__doc__)
	# the captions are UTF-8, the other files of the game are not
	encoding = 'utf-8-sig' if sys.argv[1] == 'captions' else 'latin-1'
	with open(sys.argv[2], encoding=encoding, errors='replace') as source:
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
