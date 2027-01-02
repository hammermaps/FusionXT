#!/usr/bin/env python3
"""Tests in the running game, driven over XRCON.

The staged game in mod/ is started in a window, console commands are sent, and after every
step a picture can be taken. config.cfg and opengl.cfg are put back afterwards.

With Xephyr installed, the game runs on an X server of its own: one window "FusionXT Tests",
which can be moved aside, holds all the windows of a run, and other programs on the desktop
are neither covered nor lose the focus. --desktop uses the desktop instead.

  game_test.py run <map> 'step|command|command|sleep 2' ...   a test by hand
  game_test.py check [case ...]                                the cases of tests/game_cases.json

A step is "name|command|...": commands go to the console, "sleep <seconds>" waits,
"!<keys>" presses keys (only if the game has the focus). "join" connects a second player
to a game started with "+maxplayers 2 ... -port <port>", "2:<command>" goes to their
console. Names starting with "-" take no picture. Pictures and logs go to build/game_test/.

Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
"""

import argparse
import atexit
import json
import os
import re
import shutil
import secrets
import threading
import signal
import socket
import subprocess
import sys
import time

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
GAME = os.path.join(ROOT, 'mod')
CONFIGS = ('config.cfg', 'opengl.cfg')


class TestError(Exception):
	pass


def free_port():
	with socket.socket() as sock:
		sock.bind(('127.0.0.1', 0))
		return sock.getsockname()[1]


_nested = None	# display of the Xephyr server of this run


def nested_display():
	"""Starts an X server inside a window, once per run; None if there is no Xephyr."""
	global _nested
	if _nested is None and shutil.which('Xephyr'):
		read, write = os.pipe()
		server = subprocess.Popen(['Xephyr', '-displayfd', str(write), '-screen', '1280x720', '-ac', '-title', 'FusionXT Tests'],
			pass_fds=(write,), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
		os.close(write)
		with os.fdopen(read) as pipe:
			number = pipe.readline().strip()
		if not number:
			raise TestError('Xephyr did not start, --desktop runs without it')
		atexit.register(server.terminate)
		_nested = ':' + number
	return _nested


class Game:
	def __init__(self, map_name, log_path, args):
		self.env = dict(os.environ, LD_LIBRARY_PATH='.')
		self.env.setdefault('DISPLAY', ':0')
		gdm = '/run/user/%d/gdm/Xauthority' % os.getuid()
		if os.path.exists(gdm):
			self.env.setdefault('XAUTHORITY', gdm)
		display = None if args.desktop else nested_display()
		if display:
			self.env.update(DISPLAY=display, SDL_VIDEODRIVER='x11', SDL_VIDEO_DRIVER='x11')
			self.env.pop('WAYLAND_DISPLAY', None)
			if shutil.which('nvidia-smi'):
				# without this the nested server renders in software
				self.env.update(__NV_PRIME_RENDER_OFFLOAD='1', __GLX_VENDOR_LIBRARY_NAME='nvidia')
		if args.audio:
			# the sound goes to a file instead of the speakers
			self.env.update(SDL_AUDIODRIVER='disk', SDL_AUDIO_DRIVER='disk', SDL_AUDIO_DISK_OUTPUT_FILE=os.path.abspath(args.audio))
		else:
			self.env.setdefault('SDL_AUDIODRIVER', 'dummy')

		self.port = str(free_port())
		self.log_path = log_path
		self.devlink = None
		link = []
		if getattr(args, 'devlink', False):
			# the link of the map editor, see server/devlink.h
			self.devlink = (free_port(), secrets.token_hex(16))
			link = ['-devlink', str(self.devlink[0]), '-devlink_token', self.devlink[1]]
		self.devlink_lines = []
		command = ['./fusionxt_run', '-game', 'fusionxt', '-log', '-dev', '2', '-windowed', '-width', '1280', '-height', '720',
			'+xrcon_enable', '1', '+xrcon_address', '127.0.0.1:' + self.port, '+sv_cheats', '1', '+snd_mute_losefocus', '0',
			*link,
			*args.game_args.split(), '+map', map_name]
		self.game_args = args.game_args.split()
		self.second = None
		self.log = open(log_path, 'w')
		self.process = subprocess.Popen(command, cwd=GAME, env=self.env, stdout=self.log, stderr=self.log, start_new_session=True)
		self.window = None
		if self.devlink:
			threading.Thread(target=self.listen, daemon=True).start()

	def listen(self):
		"""Reads what the game reports to an editor."""
		port, token = self.devlink
		while self.process.poll() is None:
			try:
				with socket.create_connection(('127.0.0.1', port), timeout=5) as link:
					link.sendall((token + '\n').encode())
					link.settimeout(None)
					for line in link.makefile(encoding='utf-8', errors='replace'):
						self.devlink_lines.append(line)
			except OSError:
				pass	# not listening yet, or closed with the game
			time.sleep(0.5)

	def text(self):
		with open(self.log_path, errors='ignore') as log:
			return re.sub(r'\x1b\[[0-9;]*m', '', log.read())

	def second_text(self):
		with open(self.second_log.name, errors='ignore') as log:
			return log.read()

	def alive(self):
		text = self.text()
		crash = text.find('Crash: signal')
		if crash >= 0:
			raise TestError('the game crashed:\n' + text[crash:crash + 1500])
		if self.process.poll() is not None:
			raise TestError('the game ended with code %s' % self.process.returncode)

	def join(self):
		"""Starts the game once more, which connects to the first one."""
		host = self.game_args[self.game_args.index('-port') + 1]
		self.second_port = str(free_port())
		# without ports of their own the client would take the packets of the server
		command = ['./fusionxt_run', '-game', 'fusionxt', '-dev', '2', '-windowed', '-width', '1280', '-height', '720',
			'-port', str(int(host) + 1), '-clientport', str(int(host) + 2), '+name', 'second',
			'+xrcon_enable', '1', '+xrcon_address', '127.0.0.1:' + self.second_port]
		self.second_log = open(self.log_path[:-4] + '_second.log', 'w')
		self.second = subprocess.Popen(command, cwd=GAME, env=self.env, stdout=self.second_log, stderr=self.second_log, start_new_session=True)
		# the background of the menu comes first and would drop a "+connect"
		end = time.time() + 90
		while 'level loaded' not in self.second_text().lower():
			self.alive()
			if time.time() > end:
				raise TestError('the second game did not start')
			time.sleep(1)
		time.sleep(2)
		self.send('connect 127.0.0.1:' + host, port=self.second_port)
		while not re.search(r'command: connect [\s\S]*client connected at', self.second_text()):
			self.alive()
			if time.time() > end:
				raise TestError('the second player did not join')
			time.sleep(1)
		time.sleep(2)

	def send(self, *commands, read=0.15, port=None):
		# a leading "-" would be taken as an option
		commands = [';' + c if c.startswith('-') else c for c in commands]
		subprocess.run([sys.executable, os.path.join(ROOT, 'scripts', 'xrcon_cmd.py'), '--port', port or self.port, '--read', str(read), *commands],
			capture_output=True, text=True, timeout=60)

	def wait(self, seconds):
		end = time.time() + seconds
		while time.time() < end:
			self.alive()
			time.sleep(min(0.5, max(end - time.time(), 0)))

	def load(self, timeout, settle):
		end = time.time() + timeout
		while 'level loaded' not in self.text().lower():
			self.alive()
			if time.time() > end:
				errors = [line for line in self.text().splitlines() if 'Error' in line and len(line) < 400]
				raise TestError('the level did not load: %s' % errors[:5])
			time.sleep(1)
		time.sleep(settle)
		self.send('noclip', 'hud_draw 0', 'r_drawviewmodel 0', 'developer 0', 'cl_showpos 0')

	def output(self, *command):
		return subprocess.run(command, env=self.env, capture_output=True, text=True).stdout

	def own(self, window):
		return str(self.process.pid) in self.output('xprop', '-id', window, '_NET_WM_PID').split()

	def screenshot(self, path):
		if self.second:
			# the window of the second player covers the other one, so the picture shows their view
			time.sleep(0.7)
			subprocess.run(['import', '-window', 'root', path], env=self.env, check=True)
			return
		if not self.window:
			for line in self.output('xwininfo', '-root', '-tree').splitlines():
				if re.search(r'"(fusionxt|Half-Life)', line, re.I) and 'mutter' not in line and self.own(line.split()[0]):
					self.window = line.split()[0]
			if not self.window:
				raise TestError('the window of the game was not found')
		time.sleep(0.7)
		subprocess.run(['import', '-window', self.window, path], env=self.env, check=True)

	def keys(self, keys):
		active = self.output('xprop', '-root', '_NET_ACTIVE_WINDOW').split()[-1]
		if not self.own(active):
			raise TestError('the game has no focus, keys are not sent')
		subprocess.run([sys.executable, os.path.join(ROOT, 'scripts', 'xinput_xtest.py'), 'key', *keys.split()], env=self.env, check=True)
		time.sleep(0.3)

	def run_step(self, step, prefix, pictures):
		name, *commands = step.split('|')
		for command in commands:
			self.alive()
			if command.startswith('sleep '):
				self.wait(float(command[6:]))
			elif command == 'join':
				self.join()
			elif command.startswith('2:'):
				self.send(command[2:], port=self.second_port)
			elif command.startswith('!'):
				self.keys(command[1:])
			else:
				self.send(command)
		if pictures and not name.startswith('-'):
			self.screenshot('%s_%s.png' % (prefix, name))

	def stop(self, process, port):
		if process.poll() is None:
			try:
				# a game which hangs does not answer anymore
				self.send('exit', port=port)
				process.wait(40)
			except subprocess.TimeoutExpired:
				# only our own process group
				os.killpg(process.pid, signal.SIGKILL)
				process.wait()

	def close(self):
		if self.second:
			self.stop(self.second, self.second_port)
			self.second_log.close()
		self.stop(self.process, self.port)
		self.log.close()


def run(name, map_name, steps, args, pictures=True):
	"""Runs the steps and returns the console log."""
	if not os.path.exists(os.path.join(GAME, 'fusionxt_run')):
		raise TestError('no staged game in mod/, run scripts/stage_mod.sh')
	os.makedirs(args.out, exist_ok=True)
	prefix = os.path.join(os.path.abspath(args.out), name)

	saved = []
	for config in CONFIGS:
		path = os.path.join(GAME, 'fusionxt', config)
		if os.path.exists(path + '.game_test'):
			os.replace(path + '.game_test', path)	# left over by a run which was killed
		if os.path.exists(path):
			shutil.copy2(path, path + '.game_test')
			saved.append(path)

	game = Game(map_name, prefix + '.log', args)
	try:
		game.load(args.load_timeout, args.settle)
		for step in steps:
			game.run_step(step, prefix, pictures)
	finally:
		game.close()
		for path in saved:
			os.replace(path + '.game_test', path)
	# what the editor link has said counts like the console
	if game.devlink:
		with open(prefix + '.devlink', 'w') as log:
			log.writelines(game.devlink_lines)
	text = game.text() + ''.join(game.devlink_lines)
	# also one while the game is closed: the steps have all passed by then
	if 'Crash: signal' in text:
		raise TestError('the game crashed, see %s.log' % prefix)
	return text


def check(args):
	with open(os.path.join(ROOT, 'tests', 'game_cases.json')) as source:
		cases = json.load(source)
	unknown = set(args.cases) - {case['name'] for case in cases}
	if unknown:
		raise TestError('unknown case: ' + ', '.join(sorted(unknown)))

	failed = []
	for case in cases:
		if args.cases and case['name'] not in args.cases:
			continue
		try:
			# a case may need arguments of its own, for example a cooperative game
			own = argparse.Namespace(**vars(args))
			own.game_args = ' '.join(filter(None, (args.game_args, case.get('args'))))
			own.devlink = case.get('devlink', False)
			text = run(case['name'], case['map'], case['steps'], own, pictures=args.pictures)
			missing = [pattern for pattern in case.get('expect', []) if not re.search(pattern, text)]
			found = [pattern for pattern in case.get('forbid', []) if re.search(pattern, text)]
			if missing or found:
				raise TestError('missing %s, unwanted %s' % (missing, found))
			print('ok      %s' % case['name'])
		except TestError as error:
			print('FAILED  %s: %s' % (case['name'], error))
			failed.append(case['name'])
	print('%d failed' % len(failed))
	return 1 if failed else 0


def main():
	parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
	parser.add_argument('--out', default=os.path.join(ROOT, 'build', 'game_test'), help='folder for logs and pictures')
	parser.add_argument('--audio', help='record the sound of the game into this raw file (16 bit, 44.1 kHz, stereo)')
	parser.add_argument('--game-args', default='', help='more arguments for the game')
	parser.add_argument('--load-timeout', type=float, default=90)
	parser.add_argument('--settle', type=float, default=2, help='seconds to wait after loading')
	parser.add_argument('--desktop', action='store_true', help='open the game on the desktop, not in a nested X server')
	commands = parser.add_subparsers(dest='command', required=True)
	by_hand = commands.add_parser('run')
	by_hand.add_argument('map')
	by_hand.add_argument('steps', nargs='*')
	cases = commands.add_parser('check')
	cases.add_argument('cases', nargs='*')
	cases.add_argument('--pictures', action='store_true', help='take the pictures of the steps, too')
	args = parser.parse_args()
	# a stopped run still has to close the game and put the settings back
	signal.signal(signal.SIGTERM, lambda number, frame: sys.exit(1))

	try:
		if args.command == 'check':
			return check(args)
		run(args.map, args.map, args.steps, args)
		print('pictures and log in', args.out)
		return 0
	except TestError as error:
		print(error)
		return 1


if __name__ == '__main__':
	sys.exit(main())
