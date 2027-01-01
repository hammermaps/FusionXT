#!/usr/bin/env python3
# Copyright (C) 2027 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Installs the HD pack of external/opfor-hd (if it is there) to mod/fusionxt_hd and mod/valve_hd.

The engine mounts these folders with "fs_mount_hd 1". The pack is third party data and is never committed.
Models which break scripts are left out, and in the copies the animations are fitted to the times of the weapons.
"""
import os
import re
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
CUSTOM = ROOT / 'external' / 'custom_hd'
CONVERTER = ROOT / 'build' / 'pxmaptools' / 'pxmaterials'
# better normal and gloss maps from neural networks, if built (scripts/build_pxpbr.sh)
PBR = ROOT / 'build' / 'pxpbr' / 'pxpbr'

# figures taken from external/Extended_High_Definition_Pack, if it is there: those which the pack above has not, and
# two which it has with frozen animations (barney, zombie). Each was compared with the original model: sequences,
# activities, script events, body parts, skins, attachments and controllers.
EXTENDED = ROOT / 'external' / 'Extended_High_Definition_Pack_v16.4' / 'Extended High Definition Pack v16.4'
FIGURES = (
	'baby_headcrab', 'barnacle', 'barney', 'barney_helmet', 'barney_vest', 'civ_paper_scientist', 'civ_scientist',
	'console_civ_scientist', 'construction', 'controller', 'deadhaz', 'drill', 'garg', 'geneworm', 'gonome',
	'gordon_scientist', 'hassault', 'headcrab', 'leech', 'miniturret', 'pit_drone', 'recruit', 'turret', 'zombie',
	'zombie_barney', 'zombie_soldier',
)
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
		if not file.is_file() or file.name.startswith('.'):
			continue
		linked = target / file.relative_to(source)
		linked.parent.mkdir(parents=True, exist_ok=True)
		linked.unlink(missing_ok=True)
		try:
			os.link(file, linked)
		except OSError:
			shutil.copyfile(file, linked)


def metal_list(game, source):
	"""The textures which sound/materials.txt calls metal, grating or vent, and those named so."""
	def key(name):
		name = name.upper()
		if name[:1] in '-+' and len(name) > 2:
			name = name[2:]
		if name[:1] in '{!~ ':
			name = name[1:]
		return name[:12]

	listed = set()
	materials = MOD / 'valve' / 'sound' / 'materials.txt'
	if materials.is_file():
		for line in materials.read_text('latin1').splitlines():
			words = line.split()
			if len(words) >= 2 and words[0].upper() in ('M', 'V', 'G'):
				listed.add(words[1].upper()[:12])
	named = re.compile(r'met(al)?[_0-9]|metal|steel|iron|vent|duct|pipe|grat|chrome', re.I)
	names = sorted(file.stem.lower() for file in source.glob('*.tga'))
	found = [n for n in names if key(n) in listed or (named.search(n) and 'sign' not in n.lower())]
	path = CACHE / f'metal_{game}.txt'
	path.parent.mkdir(parents=True, exist_ok=True)
	path.write_text('\n'.join(found) + '\n')
	return path


def convert(mode, source, target, metal=None):
	"""Runs the converters once; a run which fails (the graphics card may be full) is repeated next time."""
	for tool, mark in ((CONVERTER, '.done'), (PBR, '.pbr')):
		done = target / mark
		if not tool.is_file() or done.is_file():
			continue
		# depth only for the textures of the world, models would swim
		options = ['--height'] if tool == PBR and mode == 'textures' else []
		if options and metal:
			options += ['--metal', metal]
		if subprocess.run([tool, mode, source, target, *options], check=False).returncode == 0:
			done.touch()


def floor_list(game, metals):
	"""The metal textures which the maps of the game use on floors."""
	found = set()
	metal = set(metals.read_text().split())
	for path in sorted((MOD / ('valve' if game == 'valve' else 'fusionxt') / 'maps').glob('*.bsp')):
		data = path.read_bytes()
		if len(data) < 124 or struct.unpack_from('<i', data)[0] != 30:
			continue
		planes, texdata, texinfo, faces = (struct.unpack_from('<i', data, 4 + lump * 8)[0] for lump in (1, 2, 6, 7))
		count = struct.unpack_from('<i', data, texdata)[0]
		names = [data[texdata + offset:texdata + offset + 16].split(b'\0')[0].decode('latin1').lower() if offset >= 0 else ''
			for offset in struct.unpack_from(f'<{count}i', data, texdata + 4)]
		for face in range(struct.unpack_from('<i', data, 4 + 7 * 8 + 4)[0] // 20):
			plane, side, _, _, info = struct.unpack_from('<HHiHH', data, faces + face * 20)
			up = struct.unpack_from('<f', data, planes + plane * 20 + 8)[0] * (-1 if side else 1)
			if up > 0.7:
				name = names[struct.unpack_from('<i', data, texinfo + info * 40 + 32)[0]]
				if name in metal:
					found.add(name)
	return found


def coarsen(game, source, metals):
	"""Gives the normal maps of metal floors a coarse relief, again when maps bring new ones."""
	done = CACHE / game / '.coarse'
	had = set(done.read_text().split()) if done.is_file() else set()
	wanted = floor_list(game, metals) - had
	if not PBR.is_file() or not wanted:
		return
	work = CACHE / 'work'
	shutil.rmtree(work, ignore_errors=True)
	work.mkdir(parents=True)
	for file in source.glob('*'):
		if file.suffix.lower() == '.tga' and file.stem.lower() in wanted:
			shutil.copyfile(file, work / file.name.lower())
	names = CACHE / f'floor_{game}.txt'
	names.write_text('\n'.join(sorted(wanted)) + '\n')
	# written into the files which the packs are linked to
	if subprocess.run([PBR, 'textures', work, CACHE / game, '--coarse', names, '--metal', metals], check=False).returncode == 0:
		done.write_text('\n'.join(sorted(had | wanted)) + '\n')
	shutil.rmtree(work)


def figures():
	"""Copies the figures of the extended pack and makes the maps of their textures."""
	if not EXTENDED.is_dir():
		return
	packs = [EXTENDED / f'{name}_hd' / 'models' for name in ('valve', 'gearbox', 'bshift', 'decay')]
	for folder in ('valve_hd', 'fusionxt_hd'):
		cache = CACHE / ('models_' + folder)
		changed = []
		for name in FIGURES:
			# plain Half-Life needs only its own figures
			if folder == 'valve_hd' and not (MOD / 'valve' / 'models' / f'{name}.mdl').is_file():
				continue
			found = next((pack for pack in packs if (pack / f'{name}.mdl').is_file()), None)
			if not found:
				continue
			# the model, its textures and its sequence groups
			parts = [file for file in found.iterdir() if re.fullmatch(rf'{name}(t|\d\d)?\.mdl', file.name, re.I)]
			target = MOD / folder / 'models'
			target.mkdir(parents=True, exist_ok=True)
			for file in parts:
				shutil.copyfile(file, target / file.name.lower())
			stamp = cache / f'.{name}'
			size = str(sum(file.stat().st_size for file in parts))
			if not stamp.is_file() or stamp.read_text() != size:
				changed.append((name, stamp, size, [target / file.name.lower() for file in parts]))
		if not changed or not CONVERTER.is_file():
			continue
		work = CACHE / 'work'
		shutil.rmtree(work, ignore_errors=True)
		work.mkdir(parents=True)
		for name, _, _, files in changed:
			# maps of another model of this name would not fit
			for suffix in ('', 't'):
				shutil.rmtree(cache / (name + suffix), ignore_errors=True)
				shutil.rmtree(MOD / folder / 'textures' / (name + suffix), ignore_errors=True)
			for file in files:
				shutil.copyfile(file, work / file.name)
		tools = [tool for tool in (CONVERTER, PBR) if tool.is_file()]
		if all(subprocess.run([tool, 'models', work, cache], check=False).returncode == 0 for tool in tools):
			for _, stamp, size, _ in changed:
				stamp.parent.mkdir(parents=True, exist_ok=True)
				stamp.write_text(size)
		shutil.rmtree(work)
		link(cache, MOD / folder / 'textures')


def textures():
	if not CONVERTER.is_file():
		print('note: no pxmaterials (scripts/build_pxmaptools.sh), the HD textures are left out')
		return
	for game in ('valve', 'gearbox'):
		source = RESRCED / game / 'materials' / 'common'
		if source.is_dir():
			metals = metal_list(game, source)
			convert('textures', source, CACHE / game, metals)
			coarsen(game, source, metals)
	for game, folder in (('valve', 'valve_hd'), ('valve', 'fusionxt_hd'), ('gearbox', 'fusionxt_hd')):
		if (CACHE / game).is_dir():
			link(CACHE / game, MOD / folder / 'textures')
		sky = RESRCED / game / 'gfx' / 'env'
		if sky.is_dir():
			link(sky, MOD / folder / 'gfx' / 'env')
	# normal and gloss maps for the textures inside of the installed models
	for folder in ('valve_hd', 'fusionxt_hd'):
		if (MOD / folder / 'models').is_dir():
			cache = CACHE / ('models_' + folder)
			convert('models', MOD / folder / 'models', cache)
			link(cache, MOD / folder / 'textures')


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
	figures()
	# own textures replace the converted ones
	if (CUSTOM / 'textures').is_dir():
		for folder in ('valve_hd', 'fusionxt_hd'):
			link(CUSTOM / 'textures', MOD / folder / 'textures')
	print('HD pack installed, switch it on with fs_mount_hd 1')


main()
