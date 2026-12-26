#!/usr/bin/env bash
# Copies the voices and models of single figures from mods the user put into external/ (not part of the
# repository, their data must not be committed): monster_barniel and monster_kate from Azure Sheep
# (external/asheep), monster_wheelchair and monster_rosenberg from Half-Life: Decay (external/decay).
# Only files which neither mod/primext nor mod/valve have, and their sentences are appended.
# stage_mod.sh calls it. Usage: scripts/stage_extra_mods.sh
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MOD="${MOD:-$ROOT/mod}"

if [ ! -d "$ROOT/external/asheep" ] && [ ! -d "$ROOT/external/decay" ]; then
	echo "note: no external/asheep or external/decay, their figures are optional"
	exit 0
fi
if [ ! -d "$MOD/primext" ]; then
	echo "error: $MOD/primext is missing, run stage_mod.sh first" >&2
	exit 1
fi

python3 -I - "$ROOT/external" "$MOD" <<'PY'
import fnmatch, os, re, struct, sys

external, mod = sys.argv[1:]
MODS = (
	# folder, wanted files (small letters), sentence groups
	('asheep', ('sound/barniel/*.wav', 'sound/kate/*.wav', 'sound/common/kick.wav', 'sound/common/punch.wav',
		'sound/fvox/health_kate.wav', 'sound/weapons/kmedkit_sayhealth.wav',
		'models/barniel*.mdl', 'models/kate*.mdl'), (b'BN_', b'KA_')),
	('decay/decay', ('sound/keller/*.wav', 'sound/wheelchair/*.wav', 'sound/rosenberg/*.wav',
		'models/wheelchair_sci*.mdl', 'models/scientist_rosenberg*.mdl'), (b'DK_', b'RO_')),
)

def files(root):
	"""name in small letters -> function returning the content; loose files win over pak0.pak"""
	found = {}
	pak = os.path.join(root, 'pak0.pak')
	if os.path.isfile(pak):
		with open(pak, 'rb') as f:
			magic, offset, length = struct.unpack('<4sii', f.read(12))
			if magic == b'PACK':
				f.seek(offset)
				table = f.read(length)
				for i in range(0, len(table) - 63, 64):
					name, start, size = struct.unpack_from('<56sii', table, i)
					name = name.split(b'\0')[0].decode('latin-1').lower()
					def read(start=start, size=size):
						with open(pak, 'rb') as f:
							f.seek(start)
							return f.read(size)
					found[name] = read
	for folder, _, names in os.walk(root):
		for n in names:
			path = os.path.join(folder, n)
			found[os.path.relpath(path, root).replace(os.sep, '/').lower()] = lambda path=path: open(path, 'rb').read()
	return found

def entries(data):
	for line in data.splitlines():
		words = line.split()
		if words and not words[0].startswith(b'//'):
			yield re.sub(rb'\d+$', b'', words[0]).upper(), line

sentences = os.path.join(mod, 'primext/sound/sentences.txt')
for folder, wanted, groups in MODS:
	root = os.path.join(external, folder)
	if not os.path.isdir(root):
		continue
	source = files(root)
	copied = 0
	for name, read in sorted(source.items()):
		# names of a pak are data: nothing may lead out of the folder
		if '..' in name.split('/') or not any(fnmatch.fnmatchcase(name, w) for w in wanted):
			continue
		if any(os.path.exists(os.path.join(mod, base, name)) for base in ('primext', 'valve')):
			continue
		target = os.path.join(mod, 'primext', name)
		os.makedirs(os.path.dirname(target), exist_ok=True)
		with open(target, 'wb') as out:
			out.write(read())
		copied += 1
	added = 0
	if 'sound/sentences.txt' in source and os.path.isfile(sentences):
		known = {group for group, line in entries(open(sentences, 'rb').read())}
		new = [line for group, line in entries(source['sound/sentences.txt']())
			if group.startswith(groups) and group not in known]
		if new:
			with open(sentences, 'ab') as out:
				out.write(b'\n// appended by stage_extra_mods.sh from ' + folder.encode() + b'\n' + b'\n'.join(new) + b'\n')
		added = len(new)
	print(f'{folder}: {copied} files copied, {added} sentences appended')
PY
