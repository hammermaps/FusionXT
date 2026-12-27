#!/usr/bin/env python3
"""Creates the thunder of the lightning strokes (game_dir/sound/weather/*.wav).

Everything is computed here, so the files hold no foreign material.
Copyright (C) 2026 PrimeXT contributors
SPDX-License-Identifier: GPL-3.0-or-later
"""

import math
import os
import random
import struct
import wave

RATE = 22050


def write(name, samples):
	path = os.path.join(os.path.dirname(__file__), '..', 'game_dir', 'sound', 'weather', name)
	os.makedirs(os.path.dirname(path), exist_ok=True)
	peak = max(abs(value) for value in samples)
	with wave.open(path, 'wb') as out:
		out.setnchannels(1)
		out.setsampwidth(2)
		out.setframerate(RATE)
		out.writeframes(b''.join(struct.pack('<h', int(value / peak * 0.9 * 32767)) for value in samples))


def burst(samples, rng, start, length, cutoff, gain, attack=0.002):
	# one clap: noise through two low pass filters, dying away
	k = 1.0 - math.exp(-2 * math.pi * cutoff / RATE)
	a = b = 0.0
	norm = gain / math.sqrt(k)
	first = int(start * RATE)
	for i in range(int(length * RATE)):
		if first + i >= len(samples):
			break
		t = i / RATE
		a += k * (rng.uniform(-1, 1) - a)
		b += k * (a - b)
		samples[first + i] += b * norm * min(t / attack, 1.0) * math.exp(-4.0 * t / length)


def thunder(seed, length, crack, claps, cutoff, rumble):
	rng = random.Random(seed)
	samples = [0.0] * int(length * RATE)
	# the tearing crack of a near one: many sharp pieces shortly after each other
	when = 0.0
	for i in range(crack):
		burst(samples, rng, when, 0.18, 5000 - i * 200, 1.3 if i == 0 else rng.uniform(0.4, 0.9))
		when += rng.uniform(0.008, 0.05)
	# the parts of the channel which are farther away arrive later, from all sides
	for _ in range(claps):
		start = rng.uniform(0.05, length * 0.55)
		burst(samples, rng, start, rng.uniform(0.4, 1.4), rng.uniform(0.6, 1.4) * cutoff, rng.uniform(0.15, 0.5) * (1.0 - start / length), 0.03)
	burst(samples, rng, 0.02, length, cutoff * 0.25, rumble, 0.15)
	# nothing clips the end
	fade = int(RATE * 0.4)
	for i in range(fade):
		samples[-1 - i] *= i / fade
	return samples


write('thunder_close.wav', thunder(11, 5.0, 14, 12, 900, 0.9))
write('thunder_mid.wav', thunder(23, 6.0, 4, 14, 420, 1.0))
write('thunder_far.wav', thunder(37, 7.0, 0, 16, 160, 1.0))
