#!/usr/bin/env python3
"""Creates the sounds a player hears after an explosion (game_dir/sound/player/blast_*.wav).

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
	path = os.path.join(os.path.dirname(__file__), '..', 'game_dir', 'sound', 'player', name)
	os.makedirs(os.path.dirname(path), exist_ok=True)
	peak = max(abs(value) for value in samples)
	with wave.open(path, 'wb') as out:
		out.setnchannels(1)
		out.setsampwidth(2)
		out.setframerate(RATE)
		out.writeframes(b''.join(struct.pack('<h', int(value / peak * 0.8 * 32767)) for value in samples))


def fade(t, length, attack):
	return min(t / attack, 1.0) * min((length - t) / (length * 0.25), 1.0)


def ringing(length, decay):
	# two close tones beat against each other, a weak higher one on top
	samples = []
	for i in range(int(length * RATE)):
		t = i / RATE
		tone = math.sin(2 * math.pi * 4550 * t) + 0.7 * math.sin(2 * math.pi * 4568 * t) + 0.15 * math.sin(2 * math.pi * 7900 * t)
		samples.append(tone * math.exp(-t / decay) * fade(t, length, 0.03))
	return samples


def noise(length, cutoff, decay, attack, tone=0.0):
	# noise without its high parts: two simple low pass filters in a row
	rng = random.Random(1234)
	k = 1.0 - math.exp(-2 * math.pi * cutoff / RATE)
	a = b = 0.0
	samples = []
	for i in range(int(length * RATE)):
		t = i / RATE
		a += k * (rng.uniform(-1, 1) - a)
		b += k * (a - b)
		value = b * 6.0 + tone * math.sin(2 * math.pi * (55 - 20 * t / length) * t)
		samples.append(value * math.exp(-t / decay) * fade(t, length, attack))
	return samples


write('blast_ring_long.wav', ringing(5.0, 1.8))
write('blast_ring_short.wav', ringing(2.0, 0.6))
write('blast_thump.wav', noise(0.9, 180, 0.22, 0.005, 1.0))
write('blast_rumble.wav', noise(2.8, 110, 1.0, 0.25, 0.3))
