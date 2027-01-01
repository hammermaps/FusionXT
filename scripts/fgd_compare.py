#!/usr/bin/env python3
# Copyright (C) 2026 PrimeXT contributors
# SPDX-License-Identifier: GPL-3.0-or-later
"""Compares the entities and keys of two FGD files, and of fusionxt.fgd with the server code.

  scripts/fgd_compare.py                     fusionxt.fgd with the FGD of halflife-featureful
  scripts/fgd_compare.py --code              entities in fusionxt.fgd without code and the reverse
  scripts/fgd_compare.py --keys              keys and values declared twice, keys which the code of the entity
                                             doesn't read and keys it reads which are not listed (a text search:
                                             look at each finding)
  scripts/fgd_compare.py --entity func_door  only this entity, "*" at the end is a wildcard
"""
import argparse
import fnmatch
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OURS = ROOT / "game_dir/fusionxt.fgd"
THEIRS = ROOT / "external/featureful-release/game/halflife_featureful.fgd"
# strings first, a "//" or a bracket inside them has no meaning
TOKEN = re.compile(r'"[^"\n]*"?|//[^\n]*|@\w+|[\[\]():=,+]|[^\s\[\]():=,+"]+')


def read_fgd(path):
    """Returns {entity: {key: number of choices or flags}} of all classes that can be placed, with inherited keys."""
    tokens = [t for t in TOKEN.findall(path.read_text(encoding="latin-1")) if not t.startswith("//")]
    classes, order = {}, []
    i = 0
    while i < len(tokens):
        kind = tokens[i].lower()
        i += 1
        if not kind.startswith("@") or not kind.endswith("class"):
            continue
        bases = []
        while i < len(tokens) and tokens[i] != "=":
            if tokens[i].lower() == "base" and tokens[i + 1] == "(":
                i += 2
                while tokens[i] != ")":
                    if tokens[i] != ",":
                        bases.append(tokens[i].lower())
                    i += 1
            i += 1
        name = tokens[i + 1].lower()
        i += 2
        while i < len(tokens) and tokens[i] != "[":
            i += 1
        i += 1
        keys, depth, key = {}, 1, None
        while i < len(tokens) and depth:
            token = tokens[i]
            if token == "[":
                depth += 1
            elif token == "]":
                depth -= 1
            elif depth == 1 and tokens[i + 1:i + 2] == ["("] and tokens[i + 3:i + 4] == [")"]:
                key = token.lower()
                keys[key] = 0
                i += 3
            elif depth == 2 and key and tokens[i + 1:i + 2] == [":"] and tokens[i - 1] != ":":
                keys[key] += 1
                i += 1
            i += 1
        # the base class "Light" and the entity "light" are two classes
        key = "@" + name if kind == "@baseclass" else name
        classes[key] = (kind, bases, keys)
        order.append(key)

    def collect(name, seen=()):
        result = {}
        if name in classes and name not in seen:
            for base in classes[name][1]:
                base = "@" + base if "@" + base in classes else base
                result.update(collect(base, seen + (name,)))
            result.update(classes[name][2])
        return result

    return {name: collect(name) for name in order if classes[name][0] != "@baseclass"}


def strip_code(text):
    """Without comments; strings stay."""
    return re.sub(r'("(?:\\.|[^"\\\n])*")|//[^\n]*|/\*.*?\*/', lambda m: m.group(1) or "", text, flags=re.S)


def body_at(text, start):
    """The block which begins with the first "{" from start on."""
    begin = text.find("{", start)
    depth = 0
    for i in range(begin, len(text)):
        if text[i] == "{":
            depth += 1
        elif text[i] == "}":
            depth -= 1
            if not depth:
                return text[begin:i + 1]
    return text[begin:]


KEY_READ = re.compile(r'(?:FStrEq|Q_stricmp|stricmp|strcmp|Q_strcmp|Q_strncmp|strncmp)\s*\(\s*pkvd->szKeyName\s*,\s*"([^"]+)"'
                      r'|Read\w*\s*\(\s*pkvd\s*,\s*"([^"]+)"')


def read_keys():
    """Returns ({entity: class}, {class: base}, {class: keys it reads itself})."""
    texts = [strip_code(p.read_text(encoding="latin-1"))
             for folder in ("server", "game_shared") for p in (ROOT / folder).rglob("*") if p.suffix in (".cpp", ".h")]
    entities, bases, keys, helpers, uses = {}, {}, {}, {}, {}

    def literals(body):
        return {(a or b).lower() for a, b in KEY_READ.findall(body)}

    for text in texts:
        for name, cls in re.findall(r"LINK_ENTITY_TO_CLASS\s*\(\s*(\w+)\s*,\s*(\w+)", text):
            entities[name.lower()] = cls
        for name, base in re.findall(r"\busing\s+(\w+)\s*=\s*(\w+)\s*<", text):
            bases[name] = base
        for base, name in re.findall(r"\btypedef\s+(\w+)\s*<[^;]*>\s*(\w+)\s*;", text):
            bases[name] = base
        for m in re.finditer(r"\bclass\s+(\w+)\s*(?:final\s*)?(?::\s*public\s+(\w+))?[^;{()]*\{", text):
            if m.group(2):
                bases[m.group(1)] = m.group(2)
            body = body_at(text, m.start())
            for f in re.finditer(r"\b(\w*KeyValue)\s*\(\s*KeyValueData\s*\*\s*pkvd\s*\)[^;{]*\{", body):
                part = body_at(body, f.start())
                keys.setdefault(m.group(1), set()).update(literals(part))
                uses.setdefault(m.group(1), set()).update(re.findall(r"\b(\w+)\s*\(\s*(?:this\s*,\s*)?pkvd\b", part))
        # methods outside of their class and free helpers
        for m in re.finditer(r"(?:(\w+)\s*::\s*)?\b(\w+)\s*\([^;{()]*KeyValueData\s*\*\s*\w+[^;{()]*\)[^;{]*\{", text):
            part = body_at(text, m.start())
            if m.group(1) and m.group(2) == "KeyValue":
                keys.setdefault(m.group(1), set()).update(literals(part))
                uses.setdefault(m.group(1), set()).update(re.findall(r"\b(\w+)\s*\(\s*(?:this\s*,\s*)?pkvd\b", part))
            elif m.group(2) != "KeyValue":
                helpers.setdefault(m.group(2), set()).update(literals(part))
    # "m_events.KeyValue( pkvd )": a member which reads keys, take every string of the file which does it
    members = {}
    for path in (ROOT / "server").rglob("*.cpp"):
        text = strip_code(path.read_text(encoding="latin-1"))
        for cls in re.findall(r"\b(?:bool|BOOL)\s+(\w+)\s*::\s*KeyValue\s*\(\s*(?:const\s+)?KeyValueData", text):
            members[cls] = {s.lower() for s in re.findall(r'"([A-Za-z_]\w*)"', text)}
    holders = {}
    for text in texts:
        for m in re.finditer(r"\b(\w+)\s+(m_\w+)\s*;", text):
            if m.group(1) in members:
                holders[m.group(2)] = members[m.group(1)]
    for text in texts:
        for m in re.finditer(r"(\w+)\s*::\s*KeyValue\s*\(", text):
            part = body_at(text, m.end())
            for member in re.findall(r"\b(m_\w+)\s*\.\s*KeyValue\s*\(", part):
                keys.setdefault(m.group(1), set()).update(holders.get(member, ()))
    for cls, names in uses.items():
        for name in names:
            keys.setdefault(cls, set()).update(helpers.get(name, ()))
    return entities, bases, keys


def read_generic():
    """Keys which every entity takes: the fields of entvars_t and DispatchKeyValue."""
    table = strip_code((ROOT / "server/saverestore.cpp").read_text(encoding="latin-1"))
    names = set(re.findall(r"DEFINE_ENTITY\w*FIELD\w*\(\s*(\w+)", table))
    dispatch = strip_code((ROOT / "server/dll_int.cpp").read_text(encoding="latin-1"))
    return {n.lower() for n in names} | {a.lower() for a, _ in KEY_READ.findall(dispatch) if a}


def all_strings(folders=("server", "client", "game_shared", "xash3d/engine")):
    """Every short string literal below the folders."""
    found = set()
    for folder in folders:
        for path in (ROOT / folder).rglob("*"):
            if path.suffix in (".c", ".cpp", ".h"):
                found.update(s.lower() for s in re.findall(r'"([A-Za-z_][\w ]{0,40})"', path.read_text(encoding="latin-1")))
    return found


def named_in_sources(classes):
    """Literals of the source files of each class: keys which are read through a table are found there."""
    found = {cls: set() for cls in classes}
    for folder in ("server", "game_shared"):
        for path in (ROOT / folder).rglob("*.cpp"):
            text = strip_code(path.read_text(encoding="latin-1"))
            here = set(re.findall(r"\b(\w+)\s*::\s*\w+\s*\(", text))
            here.update(re.findall(r"LINK_ENTITY_TO_CLASS\s*\(\s*\w+\s*,\s*(\w+)", text))
            here &= found.keys()
            if here:
                literals = {s.lower() for s in re.findall(r'"([A-Za-z_]\w*)"', text)}
                for cls in here:
                    found[cls] |= literals
    return found


def check_keys(ours, wanted):
    entities, bases, keys = read_keys()
    generic = read_generic()
    anywhere = all_strings()
    compiler = all_strings(("utils/common", "utils/pxcsg", "utils/pxbsp", "utils/pxvis", "utils/pxrad"))
    named = named_in_sources(set(entities.values()) | set(bases.values()))
    unread, dead, unlisted = [], [], []
    for name in sorted(wanted(set(ours) & set(entities))):
        cls, own, chain = entities[name], set(), []
        while cls and cls not in chain:
            chain.append(cls)
            own |= keys.get(cls, set())
            cls = bases.get(cls)
        listed = {k.lower() for k in ours[name]} - {"spawnflags"}
        # target1, delay1 and so on are found by their beginning
        numbered = {k for k in listed if re.sub(r"\d+$", "", k) in own}
        by_table = set().union(*(named.get(c, set()) for c in chain))
        for key in sorted(listed - own - generic - numbered - compiler - by_table):
            (unread if key in anywhere else dead).append(f"{name} ({entities[name]}): {key}")
        # keys of the base classes of all entities are not to be listed for each
        common = keys.get("CBaseEntity", set()) | keys.get("CBaseDelay", set()) | keys.get("CBaseMonster", set()) | keys.get("CBaseToggle", set())
        missing = sorted(own - listed - generic - common)
        if missing:
            unlisted.append(f"{name} ({entities[name]}): {' '.join(missing)}")
    print_list("keys which no code knows", dead)
    print_list("keys not read by the class, the name appears elsewhere", unread)
    print_list("keys read by the class, but not in the FGD", unlisted)


def check_syntax(path):
    """Keys and values which a class declares twice."""
    text = strip_code(path.read_text(encoding="latin-1"))
    problems = []
    for block in re.split(r"(?m)^(?=@)", text):
        head = re.match(r"@\w+[^\n=]*=\s*(\w+)", block)
        if not head:
            continue
        seen, values, key = set(), set(), None
        for line in block.splitlines()[1:]:
            declared = re.match(r"\s*(\w+)\s*\(\s*(\w+)\s*\)", line)
            value = re.match(r'\s*(-?\d+|"[^"]*")\s*:\s*"', line)
            if declared and declared.group(2).lower() not in ("input", "output"):
                key, values = declared.group(1).lower(), set()
                if key in seen:
                    problems.append(f"{head.group(1)}: key {key} twice")
                seen.add(key)
            elif value and key:
                if value.group(1) in values:
                    problems.append(f"{head.group(1)}: {key} has the value {value.group(1)} twice")
                values.add(value.group(1))
    print_list("declared twice", problems)


def read_code():
    names = set()
    for path in (ROOT / "server").rglob("*.cpp"):
        text = re.sub(r"//[^\n]*|/\*.*?\*/", "", path.read_text(encoding="latin-1"), flags=re.S)
        names.update(m.lower() for m in re.findall(r"LINK_ENTITY_TO_CLASS\s*\(\s*(\w+)", text))
    return names


def print_list(title, names):
    print(f"\n{title}: {len(names)}")
    for name in sorted(names):
        print(f"  {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--ours", type=Path, default=OURS)
    parser.add_argument("--theirs", type=Path, default=THEIRS)
    parser.add_argument("--entity", default="*", help="name or pattern")
    parser.add_argument("--code", action="store_true", help="compare --ours with the server code")
    parser.add_argument("--keys", action="store_true", help="compare the keys of --ours with the server code")
    args = parser.parse_args()
    for path in [args.ours] if args.code or args.keys else [args.ours, args.theirs]:
        if not path.is_file():
            sys.exit(f"{path} is missing" + (", run scripts/fetch_featureful_assets.sh" if path == THEIRS else ""))

    def wanted(names):
        return {n for n in names if fnmatch.fnmatchcase(n, args.entity.lower())}

    ours = read_fgd(args.ours)
    if args.keys:
        check_syntax(args.ours)
        check_keys(ours, wanted)
        return
    if args.code:
        code = read_code()
        print_list("in the FGD, but not in the code", wanted(set(ours) - code))
        print_list("in the code, but not in the FGD", wanted(code - set(ours)))
        return

    theirs = read_fgd(args.theirs)
    print_list(f"only in {args.theirs.name}", wanted(set(theirs) - set(ours)))
    print_list(f"only in {args.ours.name}", wanted(set(ours) - set(theirs)))
    print("\nsame entity, other keys (+ only there, ~ more choices or flags there):")
    count = 0
    for name in sorted(wanted(set(ours) & set(theirs))):
        new = [f"+{k}" for k in theirs[name] if k not in ours[name]]
        new += [f"~{k}" for k, n in theirs[name].items() if n > ours[name].get(k, n)]
        if new:
            count += 1
            print(f"  {name}: {' '.join(new)}")
    print(f"{count} entities")


if __name__ == "__main__":
    main()
