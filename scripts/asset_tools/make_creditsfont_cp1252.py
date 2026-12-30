#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""The font of the HUD messages (game_text) with Western letters: game_dir/creditsfont_cp1252.fnt.

The CREDITSFONT of game_dir/gfx.wad has Cyrillic letters from 0xC0 on. This copy has the
letters of cp1252 there, put together from its own glyphs: umlauts get the dots of the
Cyrillic "yo", the sharp s is a "B" which is open below, other accented letters are
written without their accent. The engine takes the file with con_charset "cp1252".
"""
import struct
import unicodedata
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ROW, TEXTURE = 19, 256
HEADER = 16 + 256 * 4


def lump(wad, name):
	data = wad.read_bytes()
	count, directory = struct.unpack("<ii", data[4:12])
	for i in range(count):
		entry = data[directory + i * 32:directory + i * 32 + 32]
		position, size = struct.unpack("<ii", entry[:8])
		if entry[16:].split(b"\0")[0] == name:
			return bytearray(data[position:position + size])
	raise SystemExit("no %s in %s" % (name, wad))


def main():
	font = lump(ROOT / "game_dir" / "gfx.wad", b"CREDITSFONT")
	old = bytes(font)
	info = [struct.unpack("<HH", old[16 + c * 4:20 + c * 4]) for c in range(256)]

	def glyph(code):
		offset, width = info[code]
		start = HEADER + offset
		return [list(old[start + y * TEXTURE:start + y * TEXTURE + width]) for y in range(ROW)]

	def dots(dotted, plain):
		"""the rows of the dotted letter above the plain one"""
		top = next(y for y, row in enumerate(glyph(plain)) if any(row))
		return [(y, row) for y, row in enumerate(glyph(dotted)[:top]) if any(row)]

	# Cyrillic "Yo"/"yo" (cp1251) against their letters without dots
	upper, lower = dots(0xA8, 0xC5), dots(0xB8, 0xE5)

	def with_dots(letter, marks):
		rows = glyph(ord(letter))
		width = len(rows[0])
		for y, mark in marks:
			shift = (width - len(mark)) // 2
			for x, pixel in enumerate(mark):
				if pixel and 0 <= x + shift < width:
					rows[y][x + shift] = pixel
		return rows

	def sharp_s():
		rows = glyph(ord("B"))
		inked = [y for y, row in enumerate(rows) if any(row)]
		left = next(x for x in range(len(rows[0])) if all(rows[y][x] for y in inked[2:-2]))
		for y in inked[-2:]:  # the lower bar does not reach the stem
			for x in range(left + 2, left + 4):
				rows[y][x] = 0
		stem = list(rows[inked[len(inked) // 2]][left:left + 2])
		for y in range(inked[-1] + 1, min(inked[-1] + 3, ROW)):  # the stem goes below the line
			rows[y][left:left + 2] = stem
		rows[inked[0]][left] = 0  # round above
		rows[inked[0]][left + 1] //= 2
		return rows

	new = {}
	for code in range(0xC0, 0x100):
		char = bytes([code]).decode("cp1252")
		base = unicodedata.normalize("NFD", char)[0]
		if char == "ß":
			new[code] = sharp_s()
		elif char in "ÄÖÜ":
			new[code] = with_dots(base, upper)
		elif char in "äöü":
			new[code] = with_dots(base, lower)
		elif ord(base) < 128:
			new[code] = glyph(ord(base))
		else:
			new[code] = glyph(ord("x" if char == "×" else "?"))

	x, y = 0, 8 * ROW  # free below the seven rows of the font
	for code, rows in new.items():
		width = len(rows[0])
		if x + width > TEXTURE:
			x, y = 0, y + ROW
		assert y + ROW <= TEXTURE
		for dy, row in enumerate(rows):
			start = HEADER + (y + dy) * TEXTURE + x
			font[start:start + width] = bytes(row)
		font[16 + code * 4:20 + code * 4] = struct.pack("<HH", y * TEXTURE + x, width)
		x += width + 1
	# the euro of cp1252 is elsewhere in cp1251
	font[16 + 0x80 * 4:20 + 0x80 * 4] = struct.pack("<HH", *info[0x88])

	target = ROOT / "game_dir" / "creditsfont_cp1252.fnt"
	target.write_bytes(font)
	print(target)


if __name__ == "__main__":
	main()
