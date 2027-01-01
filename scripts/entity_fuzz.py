#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Creates entities of every class in the running game, uses them in every way and saves and
loads them, to find the classes which crash on unusual settings.

usage: entity_fuzz.py [--pass plain|keys|save|all] [--all-classes] [class ...]

Without class names: every class of server/ except monsters, items, weapons and ammo
(--all-classes takes those, too). The map logic_test has to be built
(game_dir/devkit/example_maps/logic_test/build.sh). Exit code 1 if anything crashed.
"""

import argparse
import glob
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import game_test  # noqa: E402

MAP = 'logic_test'
# they leave the map or are not made to be created
EXCLUDED = {'worldspawn', 'player', 'trigger_changelevel', 'trigger_endsection', 'game_end'}
# name, keys which every entity of the pass gets
PASSES = {
	'plain': [],
	'keys': ['delay', '0.1', 'target', 'fz', 'message', 'fz_none', 'netname', 'fz_none', 'master', 'fz', 'killtarget', 'fz_none'],
}
SAVE_CHUNK = 40


def create_command(name, keys=()):
	# brush entities get a brush of the test map: one without ends the game when something hits it,
	# which a map cannot produce
	brush = ['model', '*1'] if name.startswith(('func_', 'trigger_')) else []
	return ' '.join(['entity_create', name, 'targetname', 'fz', *brush, *keys])


def classes(everything):
	names = set()
	for path in glob.glob(os.path.join(game_test.ROOT, 'server', '**', '*.cpp'), recursive=True):
		with open(path, encoding='latin-1') as source:
			names.update(re.findall(r'^\s*LINK_ENTITY_TO_CLASS\(\s*(\w+)', source.read(), re.M))
	if not everything:
		names = {n for n in names if not re.match(r'(monster|item|weapon|ammo)_', n)}
	return sorted(names - EXCLUDED)


class Fuzz:
	def __init__(self, args):
		self.args = args
		self.game = None
		self.crashes = []
		self.log = os.path.join(args.out, 'entity_fuzz.log')

	def start(self):
		if not self.game:
			self.game = game_test.Game(MAP, self.log, self.args)
			self.game.load(self.args.load_timeout, self.args.settle)
			self.game.send('god', 'notarget')

	def stop(self):
		if self.game:
			self.game.close()
			self.game = None

	def step(self, what, commands, wait):
		"""False if the game did not survive the commands."""
		self.start()
		try:
			self.game.send(*commands)
			self.game.wait(wait)
			self.game.alive()
			# the process stays, but the map is gone
			if 'Host_Error' in self.game.text():
				raise game_test.TestError('Host_Error')
			return True
		except (game_test.TestError, game_test.subprocess.TimeoutExpired):
			text = self.game.text()
			found = [text.find(mark) for mark in ('Crash: signal', 'Host_Error') if mark in text]
			crash = text[min(found):][:1200] if found else text[-600:]
			self.crashes.append((what, crash))
			print('CRASH  %s' % what, flush=True)
			self.stop()
			return False

	def run(self, names, keys, label):
		for name in names:
			create = create_command(name, keys)
			uses = ['entity_fire fz %s' % how for how in ('on', 'off', 'toggle', 'set 1', 'reset')]
			self.step('%s (%s)' % (name, label), [create, *uses, 'entity_inspect fz'], 0.3)
			if self.game:
				self.step('%s (%s, removed)' % (name, label), ['entity_remove fz'], 0.05)

	def loaded(self, names):
		"""A save or load which fails leaves the game running, so the log has to tell."""
		self.game.send('entity_list fz', read=1.0)
		text = self.game.text()
		after = text[text.rfind('Loading game from'):] if 'Loading game from' in text else ''
		count = re.search(r'entity_list: (\d+) of', after)
		if 'Host_Error' in text or not count:
			self.crashes.append(('save/load without crash, but not loaded: ' + ' '.join(names),
				'\n'.join(l for l in text.splitlines() if 'rror' in l)[-1200:]))
			print('FAILED save/load (%d classes)' % len(names), flush=True)
			return False
		else:
			print('loaded %d classes, %s entities back' % (len(names), count.group(1)), flush=True)
		return True

	def save(self, names):
		"""Saves and loads many at once; a chunk which crashes is split."""
		if not names:
			return
		self.stop()	# every chunk on a fresh map
		self.start()
		create = [create_command(name) for name in names]
		# one call each: a long command line could be cut
		for command in create:
			if not self.step('created together before saving: ' + command, [command], 0.02):
				return
		if self.step('save/load of ' + ' '.join(names) if len(names) == 1 else 'split',
				['entity_fire fz on', 'save fz_save', 'load fz_save'], 6) and self.loaded(names):
			return
		if len(names) > 1:
			self.crashes.pop()
			self.save(names[:len(names) // 2])
			self.save(names[len(names) // 2:])


def main():
	parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
	parser.add_argument('classes', nargs='*')
	parser.add_argument('--pass', dest='which', default='all', choices=['all', 'save', *PASSES])
	parser.add_argument('--all-classes', action='store_true')
	parser.add_argument('--out', default=os.path.join(game_test.ROOT, 'build', 'game_test'))
	parser.add_argument('--game-args', default='')
	parser.add_argument('--load-timeout', type=float, default=90)
	parser.add_argument('--settle', type=float, default=2)
	parser.add_argument('--desktop', action='store_true')
	args = parser.parse_args()
	args.audio = None
	os.makedirs(args.out, exist_ok=True)
	names = args.classes or classes(args.all_classes)

	configs = [os.path.join(game_test.GAME, 'fusionxt', c) for c in game_test.CONFIGS]
	saved = {path: open(path, 'rb').read() for path in configs if os.path.exists(path)}
	fuzz = Fuzz(args)
	try:
		for label, keys in PASSES.items():
			if args.which in ('all', label):
				print('== %s: %d classes' % (label, len(names)), flush=True)
				fuzz.run(names, keys, label)
		if args.which in ('all', 'save'):
			print('== save: %d classes' % len(names), flush=True)
			for i in range(0, len(names), SAVE_CHUNK):
				fuzz.save(names[i:i + SAVE_CHUNK])
	finally:
		fuzz.stop()
		for path, content in saved.items():
			with open(path, 'wb') as config:
				config.write(content)
		for path in glob.glob(os.path.join(game_test.GAME, 'fusionxt', 'save', 'fz_save.*')):
			os.remove(path)

	for what, crash in fuzz.crashes:
		print('\n== %s\n%s' % (what, crash))
	print('%d crashes' % len(fuzz.crashes))
	return 1 if fuzz.crashes else 0


if __name__ == '__main__':
	sys.exit(main())
