#!/usr/bin/env python3
"""Creates the sounds of explosions and of the energy wave (game_dir/sound/player/*.wav).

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


def surge(length, hit=False):
	# the energy wave: a falling whine over a rush of noise, crackling
	rng = random.Random(77)
	low = 0.0
	phase = 0.0
	samples = []
	for i in range(int(length * RATE)):
		t = i / RATE
		part = t / length
		pitch = (900 - 700 * part) if hit else (90 + 260 * min(part * 3, 1.0) - 150 * part)
		phase += 2 * math.pi * pitch / RATE
		low += (0.35 if hit else 0.08) * (rng.uniform(-1, 1) - low)
		crackle = rng.uniform(-1, 1) if rng.random() < 0.012 * (1 - part) else 0.0
		value = 0.5 * math.sin(phase) + 0.25 * math.sin(phase * 2.01) + 1.4 * low + 0.6 * crackle
		samples.append(value * fade(t, length, 0.01 if hit else 0.12) * (math.exp(-t / 0.35) if hit else 1.0))
	return samples


write('energywave_start.wav', surge(2.2))
write('energywave_hit.wav', surge(1.0, hit=True))


def burst(length):
	# a ball of energy which swells, tears and falls in
	rng = random.Random(91)
	low = 0.0
	phase = 0.0
	samples = []
	for i in range(int(length * RATE)):
		t = i / RATE
		part = t / length
		pitch = 180 + 700 * min(t * 6, 1.0) - 620 * part
		phase += 2 * math.pi * pitch * (1 + 0.04 * math.sin(2 * math.pi * 31 * t)) / RATE
		low += 0.22 * (rng.uniform(-1, 1) - low)
		crackle = rng.uniform(-1, 1) if rng.random() < 0.03 * (1 - part) else 0.0
		warp = math.sin(phase + 2.5 * math.sin(phase * 0.5))
		value = 0.55 * warp + 1.1 * low * math.exp(-t / 0.3) + 0.8 * crackle + 0.5 * math.sin(2 * math.pi * 55 * t) * math.exp(-t / 0.4)
		samples.append(value * fade(t, length, 0.008) * (1 - part) ** 0.5)
	return samples


write('energy_burst.wav', burst(1.6))
