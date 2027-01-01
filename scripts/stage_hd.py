#!/usr/bin/env python3
# Copyright (C) 2027 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Installs the HD pack of external/opfor-hd (if it is there) to mod/fusionxt_hd and mod/valve_hd.

The engine mounts these folders with "fs_mount_hd 1". The pack is third party data and is never committed.
Models which break scripts are left out, and in the copies the animations are fitted to the times of the weapons.
"""
import os
import shutil
import struct
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PACK = ROOT / 'external' / 'opfor-hd'
MOD = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / 'mod'
# world textures of Half-Life ReSrced, converted once and linked into the game
RESRCED = ROOT / 'external' / 'Half-Life_ReSrced_HD_Graphics_Mod_v1' / 'Half-Life ReSrced download (v1)' / 'STEP 4'
CACHE = ROOT / 'build' / 'hd_textures'
CONVERTER = ROOT / 'build' / 'pxmaptools' / 'pxmaterials'

LEFT_OUT = {
	'barney.mdl',		# sequences of scripts are empty
	'houndeye.mdl',		# two sequences are missing
	'hgrunt_opfor.mdl',	# script events are missing
}
# sequence -> seconds the weapon takes
TIMES = {
	'v_9mmar.mdl': {3: 1.5},
	'v_9mmhandgun.mdl': {5: 1.5, 6: 1.5},
	'v_desert_eagle.mdl': {7: 1.64, 8: 1.64},
	'v_shotgun.mdl': {3: 0.56},
}
# the game plays these sounds itself, the events of the model would double them
SILENT = {'v_crossbow.mdl': (4, 5, 6)}


def fit(path):
	data = bytearray(path.read_bytes())
	number, index = struct.unpack_from('<ii', data, 164)
	for seq, seconds in TIMES.get(path.name, {}).items():
		if seq < number:
			base = index + seq * 176
			frames = struct.unpack_from('<i', data, base + 56)[0]
			struct.pack_into('<f', data, base + 32, (frames - 1) / seconds)
	for seq in SILENT.get(path.name, ()):
		if seq < number:
			base = index + seq * 176
			count, events = struct.unpack_from('<ii', data, base + 48)
			for i in range(count):
				event = events + i * 76 + 4
				if struct.unpack_from('<i', data, event)[0] == 5004:
					struct.pack_into('<i', data, event, 0)
	path.write_bytes(data)


def copy(source, target):
	for file in sorted(source.rglob('*')):
		if not file.is_file():
			continue
		relative = file.relative_to(source)
		if relative.parts[0] not in ('models', 'sound', 'sprites', 'gfx') or file.name.lower() in LEFT_OUT:
			continue
		copied = target / relative
		copied.parent.mkdir(parents=True, exist_ok=True)
		shutil.copyfile(file, copied)
		if relative.parts[0] == 'models' and (file.name in TIMES or file.name in SILENT):
			fit(copied)


def link(source, target):
	for file in source.rglob('*'):
		if not file.is_file():
			continue
		linked = target / file.relative_to(source)
		linked.parent.mkdir(parents=True, exist_ok=True)
		linked.unlink(missing_ok=True)
		try:
			os.link(file, linked)
		except OSError:
			shutil.copyfile(file, linked)


def textures():
	if not CONVERTER.is_file():
		print('note: no pxmaterials (scripts/build_pxmaptools.sh), the HD textures are left out')
		return
	for game in ('valve', 'gearbox'):
		source = RESRCED / game / 'materials' / 'common'
		done = CACHE / game / '.done'
		if source.is_dir() and not done.is_file():
			subprocess.run([CONVERTER, 'textures', source, CACHE / game], check=False)
			done.parent.mkdir(parents=True, exist_ok=True)
			done.touch()
	for game, folder in (('valve', 'valve_hd'), ('valve', 'fusionxt_hd'), ('gearbox', 'fusionxt_hd')):
		if (CACHE / game).is_dir():
			link(CACHE / game, MOD / folder / 'textures')
		sky = RESRCED / game / 'gfx' / 'env'
		if sky.is_dir():
			link(sky, MOD / folder / 'gfx' / 'env')
	# normal maps for the textures inside of the installed models
	for folder in ('valve_hd', 'fusionxt_hd'):
		if (MOD / folder / 'models').is_dir():
			subprocess.run([CONVERTER, 'models', MOD / folder / 'models', MOD / folder / 'textures'], check=False)


def main():
	if not (PACK / 'valve_hd').is_dir():
		print('note: no HD pack in external/opfor-hd, it is optional')
		return
	# fusionxt holds the models of Opposing Force, so its HD folder needs both, Opposing Force on top
	for source, target in (('valve_hd', 'valve_hd'), ('valve_hd', 'fusionxt_hd'), ('gearbox_hd', 'fusionxt_hd')):
		copy(PACK / source, MOD / target)
	wad = PACK / 'valve' / 'halflife.wad'
	if wad.is_file():
		shutil.copyfile(wad, MOD / 'valve_hd' / 'halflife.wad')
	textures()
	print('HD pack installed, switch it on with fs_mount_hd 1')


main()
