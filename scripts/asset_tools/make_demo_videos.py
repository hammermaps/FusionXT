#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Creates the demo movies in game_dir/media, both drawn and synthesized here:
comm_officer.mp4 (head of an invented radio operator, mouth follows the voice) and
screen_loop.mp4 (a monitor picture which loops without a seam, for surfaces in maps).

usage: make_demo_videos.py [--voice recording.wav [--output name.mp4]]

With --voice only the radio operator is drawn, speaking a recording of yours; the mouth
follows its loudness. "comm_officer_<language>.mp4" is taken by the game for that language.

Needs Pillow and the ffmpeg program.
"""

import argparse
import array
import math
import os
import random
import struct
import subprocess
import tempfile
import wave

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, 'game_dir', 'media')
FPS = 25
RATE = 44100
ORANGE = (255, 138, 36)
LIGHT = (255, 214, 150)


def encode(path, size, frames, sound=None):
	command = ['ffmpeg', '-y', '-loglevel', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', '%dx%d' % size,
		'-r', str(FPS), '-i', '-']
	if sound:
		command += ['-i', sound, '-c:a', 'aac', '-b:a', '96k', '-shortest']
	command += ['-c:v', 'libx264', '-pix_fmt', 'yuv420p', '-crf', '23', '-g', str(FPS), '-movflags', '+faststart', path]
	process = subprocess.Popen(command, stdin=subprocess.PIPE)
	for frame in frames:
		process.stdin.write(frame.tobytes())
	process.stdin.close()
	if process.wait():
		raise SystemExit('ffmpeg failed for ' + path)


def voice(seconds):
	"""Syllables of a buzzing voice through a radio; returns samples and the mouth opening per frame."""
	rand = random.Random(7)
	samples = [0.0] * int(seconds * RATE)
	vowels = ((730, 1090), (530, 1840), (390, 1990), (570, 840), (440, 1020))
	at = 0.25
	while at < seconds - 0.5:
		for _ in range(rand.randint(2, 6)):
			length = rand.uniform(0.11, 0.22)
			formants = rand.choice(vowels)
			pitch = rand.uniform(105, 135)
			start, count = int(at * RATE), int(length * RATE)
			for i in range(min(count, len(samples) - start)):
				t = i / RATE
				envelope = math.sin(math.pi * i / count) ** 0.6
				value = 0.0
				for harmonic in range(1, 24):
					f = harmonic * pitch
					gain = sum(1.0 / (1.0 + ((f - formant) / 110.0) ** 2) for formant in formants)
					value += gain * math.sin(2 * math.pi * f * t) / harmonic ** 0.3
				samples[start + i] += value * envelope * 0.22
			at += length + rand.uniform(0.0, 0.05)
			if at >= seconds - 0.4:
				break
		at += rand.uniform(0.18, 0.45)
	step = RATE // FPS
	mouth = []
	for frame in range(int(seconds * FPS)):
		part = samples[frame * step:(frame + 1) * step]
		mouth.append(min(1.0, math.sqrt(sum(v * v for v in part) / max(len(part), 1)) * 3.2))
	return [max(-1.0, min(1.0, v + rand.uniform(-0.012, 0.012))) for v in samples], mouth


def officer_frame(number, opening, size=320):
	s = 3 * size / 320.0
	image = Image.new('RGB', (size * 3, size * 3), (14, 20, 28))
	draw = ImageDraw.Draw(image)
	t = number / FPS
	dx = math.sin(t * 1.3) * 3
	dy = math.sin(t * 2.1) * 1.5

	def box(x0, y0, x1, y1, shift=1.0):
		return [(x0 + dx * shift) * s, (y0 + dy * shift) * s, (x1 + dx * shift) * s, (y1 + dy * shift) * s]

	def poly(points, fill, shift=1.0):
		draw.polygon([((x + dx * shift) * s, (y + dy * shift) * s) for x, y in points], fill=fill)

	for y in range(0, size * 3, 12):
		draw.line([(0, y), (size * 3, y)], fill=(18, 27, 37), width=3)
	# jacket and neck
	poly([(20, 320), (52, 262), (118, 238), (202, 238), (268, 262), (300, 320)], (52, 62, 58), 0.3)
	poly([(112, 240), (160, 292), (208, 240), (196, 232), (124, 232)], ORANGE, 0.3)
	draw.rectangle(box(136, 196, 184, 256, 0.6), fill=(168, 118, 92))
	draw.ellipse(box(136, 232, 184, 266, 0.6), fill=(168, 118, 92))
	# head with a shaded side
	draw.ellipse(box(92, 56, 228, 228), fill=(178, 126, 98))
	draw.ellipse(box(94, 58, 218, 224), fill=(212, 157, 124))
	draw.ellipse(box(80, 128, 102, 166), fill=(190, 137, 108))
	draw.ellipse(box(218, 128, 240, 166), fill=(178, 126, 98))
	# hair
	draw.chord(box(88, 40, 232, 168), 178, 362, fill=(44, 34, 30))
	poly([(92, 100), (116, 82), (170, 92), (130, 100), (100, 128)], (44, 34, 30))
	# eyes, brows, nose
	blink = 0.12 if (number % 87) in (0, 1, 2) else 1.0
	look = math.sin(t * 0.9) * 2
	for x in (132, 188):
		draw.ellipse(box(x - 13, 139 - 7 * blink, x + 13, 139 + 7 * blink), fill=(240, 236, 228))
		if blink > 0.5:
			draw.ellipse(box(x - 5 + look, 134, x + 5 + look, 144), fill=(52, 74, 96))
			draw.ellipse(box(x - 2 + look, 137, x + 2 + look, 141), fill=(8, 10, 14))
		lift = opening * 3
		draw.line(box(x - 15, 124 - lift, x + 15, 121 - lift), fill=(52, 38, 32), width=int(5 * s))
	draw.line(box(160, 142, 154, 172), fill=(170, 117, 90), width=int(4 * s))
	draw.line(box(154, 172, 166, 174), fill=(170, 117, 90), width=int(4 * s))
	# mouth
	high = 3 + opening * 22
	wide = 25 - opening * 6
	draw.ellipse(box(160 - wide, 192 - high / 2, 160 + wide, 192 + high / 2), fill=(96, 40, 38))
	if opening > 0.25:
		draw.chord(box(160 - wide + 5, 192 - high / 2 + 1, 160 + wide - 5, 192 - high / 2 + 11), 0, 180, fill=(232, 226, 214))
	draw.arc(box(160 - wide - 3, 192 - high / 2 - 4, 160 + wide + 3, 192 + high / 2 + 4), 200, 340, fill=(150, 86, 74), width=int(3 * s))
	# headset
	draw.arc(box(84, 40, 236, 200), 185, 355, fill=(30, 32, 36), width=int(11 * s))
	for x in (76, 214):
		draw.rounded_rectangle(box(x, 118, x + 30, 176), radius=10 * s, fill=(30, 32, 36))
		draw.rounded_rectangle(box(x + 8, 128, x + 22, 166), radius=5 * s, fill=ORANGE)
	draw.line(box(92, 170, 138, 212), fill=(30, 32, 36), width=int(6 * s))
	draw.ellipse(box(132, 204, 152, 220), fill=(30, 32, 36))
	return image.resize((size, size), Image.LANCZOS)


def mouth_of(samples):
	step = RATE // FPS
	levels = []
	for start in range(0, len(samples) - step + 1, step):
		part = samples[start:start + step]
		levels.append(math.sqrt(sum(v * v for v in part) / step))
	# the loud parts of any recording open the mouth fully
	loud = sorted(levels)[int(len(levels) * 0.95)] or 1.0
	return [min(1.0, level / loud) if level > loud * 0.08 else 0.0 for level in levels]


def recording(path):
	data = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-f', 's16le', '-ac', '1', '-ar', str(RATE), '-'],
		stdout=subprocess.PIPE, check=True).stdout
	samples = [v / 32768.0 for v in array.array('h', data)]
	if len(samples) < RATE // FPS:
		raise SystemExit('no sound in ' + path)
	return samples, mouth_of(samples)


def officer(path, source=None, seconds=8):
	samples, mouth = recording(source) if source else voice(seconds)
	gain = 32000 if source else 26000
	with tempfile.TemporaryDirectory() as folder:
		sound = os.path.join(folder, 'voice.wav')
		with wave.open(sound, 'wb') as out:
			out.setnchannels(1)
			out.setsampwidth(2)
			out.setframerate(RATE)
			out.writeframes(struct.pack('<%dh' % len(samples), *[int(v * gain) for v in samples]))
		encode(path, (320, 320),
			(officer_frame(i, mouth[i]) for i in range(len(mouth))), sound)


def font(size):
	for path in ('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf', 'C:/Windows/Fonts/arialbd.ttf'):
		if os.path.exists(path):
			return ImageFont.truetype(path, size)
	return ImageFont.load_default(size)


def loop_frame(phase, width=640, height=480):
	"""phase runs from 0 to 1, everything which moves does whole turns in that time"""
	image = Image.new('RGB', (width, height), (10, 12, 18))
	draw = ImageDraw.Draw(image)
	turn = 2 * math.pi * phase
	for x in range(0, width, 40):
		draw.line([(x, 0), (x, height)], fill=(24, 30, 42))
	for y in range(0, height, 40):
		draw.line([(0, y), (width, y)], fill=(24, 30, 42))

	# radar with a sweep and contacts which light up when it passes
	cx, cy, r = 205, 265, 170
	for ring in range(1, 5):
		draw.ellipse([cx - r * ring / 4, cy - r * ring / 4, cx + r * ring / 4, cy + r * ring / 4], outline=(120, 74, 30), width=2)
	draw.line([(cx - r, cy), (cx + r, cy)], fill=(120, 74, 30))
	draw.line([(cx, cy - r), (cx, cy + r)], fill=(120, 74, 30))
	for step in range(40):
		angle = turn * 2 - step * 0.028
		shade = 1.0 - step / 40.0
		draw.line([(cx, cy), (cx + math.cos(angle) * r, cy + math.sin(angle) * r)],
			fill=tuple(int(c * shade) for c in ORANGE), width=5)
	for angle, distance in ((0.6, 0.55), (2.4, 0.8), (4.1, 0.35), (5.3, 0.68)):
		age = ((turn * 2 - angle) % (2 * math.pi)) / (2 * math.pi)
		px, py = cx + math.cos(angle) * r * distance, cy + math.sin(angle) * r * distance
		size = 4 + 4 * (1 - age)
		draw.ellipse([px - size, py - size, px + size, py + size], fill=tuple(int(c * (1 - 0.8 * age)) for c in LIGHT))

	# turning wireframe globe
	gx, gy, gr = 510, 190, 85
	draw.ellipse([gx - gr, gy - gr, gx + gr, gy + gr], outline=ORANGE, width=2)
	for i in range(6):
		w = abs(math.cos(turn / 6 * 1 + i * math.pi / 6)) * gr
		draw.ellipse([gx - w, gy - gr, gx + w, gy + gr], outline=(170, 100, 40))
	for lat in (-50, -25, 0, 25, 50):
		y = gy + math.sin(math.radians(lat)) * gr
		w = math.cos(math.radians(lat)) * gr
		draw.line([(gx - w, y), (gx + w, y)], fill=(170, 100, 40))

	# level bars
	for i in range(14):
		level = 0.5 + 0.35 * math.sin(turn * (1 + i % 3) + i * 1.3) + 0.12 * math.sin(turn * 5 + i * 2.7)
		x = 410 + i * 15
		draw.rectangle([x, 430 - int(level * 120), x + 10, 430], fill=ORANGE if level < 0.8 else (255, 70, 40))

	draw.rectangle([0, 0, width, 62], fill=(20, 16, 18))
	draw.text((22, 12), 'Fusion', font=font(34), fill=(235, 235, 235))
	draw.text((22 + draw.textlength('Fusion', font=font(34)), 12), 'XT', font=font(34), fill=ORANGE)
	draw.text((width - 210, 20), 'PERIMETER', font=font(24), fill=LIGHT)
	if int(phase * 8) % 2 == 0:
		draw.ellipse([width - 250, 23, width - 232, 41], fill=(255, 60, 40))
	draw.rectangle([0, 456, width, height], fill=(20, 16, 18))
	ticker = 'SECTOR 7 CLEAR   +++   LINK STABLE   +++   '
	length = draw.textlength(ticker, font=font(16))
	x = -phase * length
	while x < width:
		draw.text((x, 459), ticker, font=font(16), fill=LIGHT)
		x += length
	return image


def screen_loop(seconds=8):
	count = seconds * FPS
	encode(os.path.join(OUT, 'screen_loop.mp4'), (640, 480), (loop_frame(i / count) for i in range(count)))


if __name__ == '__main__':
	parser = argparse.ArgumentParser(description='creates the demo movies')
	parser.add_argument('--voice', help='a recording which the radio operator shall speak')
	parser.add_argument('--output', default=os.path.join(OUT, 'comm_officer.mp4'), help='where the operator goes')
	args = parser.parse_args()
	os.makedirs(OUT, exist_ok=True)
	officer(args.output, args.voice)
	if not args.voice:
		screen_loop()
