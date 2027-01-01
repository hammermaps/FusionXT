#!/usr/bin/env python3
"""Packs the data of the mod into one .pxpak archive for each purpose.

    scripts/pack_mod.py                      our own data: the files of game_dir which git tracks
    scripts/pack_mod.py --from mod/fusionxt  everything of an installed mod, own game data included

The result is build/pak/<name>/: the archives and the files which must stay loose. The engine mounts
every archive of the game folder, a loose file of the same name wins.
"""
import argparse
import shutil
import struct
import subprocess
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# the first folder of a file decides its archive
FOLDERS = {
	'textures': ('textures',),
	'models': ('models',),
	'sounds': ('sound', 'media'),
	'maps': ('maps', 'levelshots'),
	'gui': ('gfx', 'resource', 'ui'),
	'effects': ('sprites', 'particles', 'aurora', 'events'),
	'system': ('glsl', 'scripts', 'features', 'templates', 'texts'),
}
# folders of the root which are written at run time, belong to the tools or hold libraries
LEFT_OUT = ('devkit', 'cache', 'save', 'logs', 'scrshots', 'downloaded')
# read before or without the archives, changed by the game, or to be read by people
LOOSE_NAMES = ('gameinfo.txt', 'liblist.gam', 'fusionxt.rc', 'notice', 'license')
LOOSE_SUFFIXES = ('.cfg', '.bak', '.md', '.log', '.ico')
LOOSE_FOLDERS = ('bin', 'licenses')
# compressed already
STORED = ('.ogg', '.mp3', '.mp4', '.webm', '.avi', '.png', '.jpg', '.wad')


def package_of(path):
	"""The archive of a file, '' for a loose one, None for one which is left out."""
	first = path.parts[0].lower()
	name = path.name.lower()
	if len(path.parts) > 1:
		if first in LEFT_OUT:
			return None
		if first in LOOSE_FOLDERS:
			return ''
		for package, folders in FOLDERS.items():
			if first in folders:
				return package
		return 'system'
	if name.endswith('.fgd'):
		return None
	if name in LOOSE_NAMES or path.suffix.lower() in LOOSE_SUFFIXES:
		return ''
	if path.suffix.lower() == '.wad':
		return 'textures'
	if path.suffix.lower() == '.fnt':
		return 'gui'
	return 'system'


def write_pak(target, source, files):
	"""PXPK version 1, described in xash3d/filesystem/pxpak.c."""
	directory = bytearray()
	total = stored_total = 0
	with open(target, 'wb') as out:
		out.write(bytes(64))
		for path in files:
			data = (source / path).read_bytes()
			method, packed = 0, data
			if data and path.suffix.lower() not in STORED:
				squeezed = zlib.compress(data, 6)
				# not worth the time to unpack it for less than a tenth
				if len(squeezed) < len(data) * 0.9:
					method, packed = 1, squeezed
			name = path.as_posix().encode('utf-8')
			directory += struct.pack('<IIIIQQQII', 0, method, 0, zlib.crc32(data), out.tell(),
				len(packed), len(data), len(name), 0) + name
			out.write(packed)
			total += len(data)
			stored_total += len(packed)
		offset = out.tell()
		out.write(directory)
		out.seek(0)
		out.write(struct.pack('<4sHHIIQQII24x', b'PXPK', 1, 64, 0, len(files), offset, len(directory),
			zlib.crc32(directory), 0))
	return total, stored_total


def check_pak(target):
	"""Reads every file back and compares the checksums."""
	with open(target, 'rb') as pak:
		magic, _, _, _, count, offset, size, crc, _ = struct.unpack('<4sHHIIQQII24x', pak.read(64))
		pak.seek(offset)
		directory = pak.read(size)
		assert magic == b'PXPK' and zlib.crc32(directory) == crc, target
		cursor = 0
		for _ in range(count):
			_, method, _, crc, data_offset, stored, length, name_length, _ = struct.unpack_from('<IIIIQQQII', directory, cursor)
			cursor += 48 + name_length
			pak.seek(data_offset)
			data = pak.read(stored)
			if method == 1:
				data = zlib.decompress(data)
			assert len(data) == length and zlib.crc32(data) == crc, (target, data_offset)


def main():
	parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
	parser.add_argument('--from', dest='source', help='pack every file of this folder')
	parser.add_argument('--out', help='default: build/pak/fusionxt')
	args = parser.parse_args()

	if args.source:
		source = Path(args.source).resolve()
		files = [p.relative_to(source) for p in source.rglob('*') if p.is_file()]
	else:
		source = ROOT / 'game_dir'
		listed = subprocess.run(['git', 'ls-files', '-z', '.'], cwd=source, capture_output=True, check=True).stdout
		files = [Path(name) for name in listed.decode('utf-8').split('\0') if name and (source / name).is_file()]

	target = Path(args.out).resolve() if args.out else ROOT / 'build' / 'pak' / 'fusionxt'
	if target == source or source in target.parents:
		parser.error('the result must not lie inside the source')
	if target.exists():
		# only a folder which this script made may be replaced
		if not (target / '.pack_mod').is_file():
			parser.error(f'{target} exists and was not made by this script')
		shutil.rmtree(target)
	target.mkdir(parents=True)
	(target / '.pack_mod').touch()

	packages = {}
	for path in sorted(files, key=lambda p: p.as_posix().lower()):
		package = package_of(path)
		if package is not None:
			packages.setdefault(package, []).append(path)

	for path in packages.pop('', []):
		(target / path).parent.mkdir(parents=True, exist_ok=True)
		shutil.copy2(source / path, target / path)

	for package, members in sorted(packages.items()):
		archive = target / f'{package}.pxpak'
		total, stored = write_pak(archive, source, members)
		check_pak(archive)
		print(f'{archive.name:16} {len(members):6} files {total / 1e6:9.1f} MB -> {stored / 1e6:9.1f} MB')
	print(target)


if __name__ == '__main__':
	main()
