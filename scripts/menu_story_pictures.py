#!/usr/bin/env python3
"""Takes the pictures of the story tiles of the HTML main menu from the game.

They show maps of other people (Half-Life, mods, props of the user), so they are
kept in build/menu_stories and never committed; stage_mod.sh copies them to
mod/fusionxt/ui/html/stories. Needs the staged game in mod/ and a desktop.

  scripts/menu_story_pictures.py [map ...]
"""
import argparse
import os
import shutil
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = os.path.join(ROOT, 'mod', 'fusionxt')
OUT = os.path.join(ROOT, 'build', 'menu_stories')
STAGED = os.path.join(GAME, 'ui', 'html', 'stories')

# map -> where to look from: "setpos x y z", "setang p y r"; without it the start of the player
VIEWS = {
	'c0a0': [],
	'of0a0': [],
	'ba_tram1': [],
	'asmapin': [],
	'cold_start': [],
	'testcenter': [],
	'weather_demo': [],
}


def main():
	parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
	parser.add_argument('maps', nargs='*', help='default: all tiles whose map is there')
	args = parser.parse_args()

	os.makedirs(OUT, exist_ok=True)
	os.makedirs(STAGED, exist_ok=True)
	failed = 0
	for name in args.maps or VIEWS:
		if not any(os.path.exists(os.path.join(ROOT, 'mod', folder, 'maps', name + ext))
				for folder in ('fusionxt', 'valve') for ext in ('.bsp', '.pxwm')):
			print('%s: no map, skipped' % name)
			continue

		with tempfile.TemporaryDirectory() as work:
			step = 'view|' + '|'.join(['god'] + VIEWS.get(name, []) + ['sleep 3'])
			result = subprocess.run([sys.executable, os.path.join(ROOT, 'scripts', 'game_test.py'), '--out', work, 'run', name, '--', step])
			shots = [f for f in os.listdir(work) if f.endswith('_view.png')]
			if result.returncode or not shots:
				print('%s: failed' % name)
				failed += 1
				continue
			shot = os.path.join(work, shots[0])
			picture = os.path.join(OUT, name + '.jpg')
			subprocess.run(['convert', shot, '-resize', '640x360^', '-gravity', 'center', '-extent', '640x360', '-quality', '85', picture], check=True)
			shutil.copy2(picture, os.path.join(STAGED, name + '.jpg'))
			print(picture)
	return 1 if failed else 0


if __name__ == '__main__':
	sys.exit(main())
