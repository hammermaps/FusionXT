#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Converts the sounds of the staged game folders to Ogg Vorbis.

The engine finds "x.ogg" when a map or the code asks for "x.wav", but a "x.wav"
in any search path wins, so all of them are converted. The originals move to
build/sound_originals and come back with --restore. Loop points of a WAV become
the LOOPSTART comment, the rate stays.
"""
import argparse
import concurrent.futures
import os
import shutil
import struct
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MOD = os.path.join(ROOT, "mod")
BACKUP = os.path.join(ROOT, "build", "sound_originals")


def chunks(data):
	at = 12
	while at + 8 <= len(data):
		name, size = data[at:at + 4], struct.unpack_from("<I", data, at + 4)[0]
		yield name, data[at + 8:at + 8 + size]
		at += 8 + size + (size & 1)


def loop_of(path):
	"""(start, end) in samples as the engine reads them, None without a loop"""
	with open(path, "rb") as f:
		data = f.read()
	start = length = None
	for name, body in chunks(data):
		if name == b"cue " and len(body) >= 28:
			start = struct.unpack_from("<I", body, 24)[0]
		elif name == b"LIST" and start is not None and body[20:24] == b"mark" and len(body) >= 20:
			length = struct.unpack_from("<I", body, 16)[0]
	if start is None:
		return None
	return start, start + length if length else None


def sounds(extension):
	for game in sorted(os.listdir(MOD)):
		for folder, _, files in os.walk(os.path.join(MOD, game, "sound")):
			for name in files:
				if name.lower().endswith(extension):
					yield os.path.join(folder, name)


def convert(source):
	target = os.path.splitext(source)[0] + ".ogg"
	command = ["ffmpeg", "-v", "error", "-y", "-i", source]
	loop = loop_of(source)
	if loop:
		if loop[1]:
			command += ["-af", "atrim=end_sample=%d" % loop[1]]
		command += ["-metadata", "LOOPSTART=%d" % loop[0]]
	command += ["-c:a", "libvorbis", "-q:a", "5", target]
	result = subprocess.run(command, capture_output=True, text=True)
	if result.returncode or not os.path.getsize(target):
		if os.path.exists(target):
			os.remove(target)
		return source, result.stderr.strip().splitlines()[-1:] or ["empty"]
	keep = os.path.join(BACKUP, os.path.relpath(source, MOD))
	os.makedirs(os.path.dirname(keep), exist_ok=True)
	shutil.move(source, keep)
	return None, bool(loop)


def restore():
	count = 0
	for folder, _, files in os.walk(BACKUP):
		for name in files:
			keep = os.path.join(folder, name)
			source = os.path.join(MOD, os.path.relpath(keep, BACKUP))
			os.makedirs(os.path.dirname(source), exist_ok=True)
			shutil.move(keep, source)
			converted = os.path.splitext(source)[0] + ".ogg"
			if os.path.exists(converted):
				os.remove(converted)
			count += 1
	print("%d originals restored" % count)


def main():
	parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
	parser.add_argument("--restore", action="store_true", help="bring the WAV files back")
	args = parser.parse_args()
	if args.restore:
		restore()
		return 0
	if not shutil.which("ffmpeg"):
		print("error: ffmpeg is missing", file=sys.stderr)
		return 1
	done, looped, failed = 0, 0, []
	with concurrent.futures.ThreadPoolExecutor(os.cpu_count()) as pool:
		for source, info in pool.map(convert, list(sounds(".wav"))):
			if source:
				failed.append((source, info[0]))
			else:
				done += 1
				looped += info
	print("%d sounds converted to Ogg Vorbis (%d with a loop), %d kept as WAV" % (done, looped, len(failed)))
	for source, reason in failed[:10]:
		print("  %s: %s" % (os.path.relpath(source, MOD), reason))
	return 0


if __name__ == "__main__":
	sys.exit(main())
