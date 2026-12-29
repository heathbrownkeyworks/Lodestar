"""Collects every Mod Configuration menu in an MO2 profile's load order, for the MCM survey.

For each mod the profile has on, it takes:
  - every Papyrus script (.pex) that may be a menu's: one that names SKI_ConfigBase or MCM_ConfigBase,
    loose or in the mod's .bsa files
  - every MCM Helper config (MCM/Config/<name>/config.json, and keybinds.json beside it)
The winner of each file is the mod MO2 gives it to (the one lowest in modlist.txt). Duplicates are listed.

Output, in build/mcm-survey/ (git ignores build/):
  pex/<script>.pex       the winning copy of each candidate script
  helper/<name>/*.json   each MCM Helper config
  collected.json         where each came from

  py -3 tools/mcm-survey/collect.py ["<profile name>"]
"""
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

MO2 = Path(r'D:\Nordic Souls')
BSARCH = Path(r'E:\Modding\Tools\ESLifier\bsarch\BSArch.exe')
OUT = Path(__file__).resolve().parents[2] / 'build' / 'mcm-survey'
MARKS = (b'SKI_ConfigBase', b'ski_configbase', b'MCM_ConfigBase', b'mcm_configbase')


def enabled_mods(profile):
    """The profile's mods that are on, lowest priority first (modlist.txt lists the highest first)."""
    lines = (MO2 / 'profiles' / profile / 'modlist.txt').read_text(encoding='utf-8').splitlines()
    mods = [line[1:] for line in lines if line.startswith('+') and not line.endswith('_separator')]
    return list(reversed(mods))


def is_candidate(data):
    return any(mark in data for mark in MARKS)


def main():
    profile = sys.argv[1] if len(sys.argv) > 1 else 'Nordic Souls - ENB'
    if OUT.exists():
        shutil.rmtree(OUT)
    (OUT / 'pex').mkdir(parents=True)
    (OUT / 'helper').mkdir(parents=True)

    pex = {}  # script name (lower) -> { name, mod, from, bytes }
    helper = {}  # config folder (lower) -> { name, mod, files: {file: path} }
    seen = {}  # script name (lower) -> every mod that has it
    mods = enabled_mods(profile) + ['__overwrite']
    for i, mod in enumerate(mods):
        root = MO2 / 'overwrite' if mod == '__overwrite' else MO2 / 'mods' / mod
        if not root.is_dir():
            continue
        # Loose scripts.
        scripts = next((p for p in root.iterdir() if p.is_dir() and p.name.lower() == 'scripts'), None)
        if scripts:
            for file in scripts.glob('*.pex'):
                data = file.read_bytes()
                if is_candidate(data):
                    key = file.stem.lower()
                    seen.setdefault(key, []).append(mod)
                    pex[key] = {'name': file.stem, 'mod': mod, 'from': 'loose', 'data': data}
        # Scripts and configs inside the mod's archives.
        for archive in [p for p in root.iterdir() if p.suffix.lower() == '.bsa']:
            with tempfile.TemporaryDirectory() as tmp:
                subprocess.run([str(BSARCH), 'unpack', str(archive), tmp, '.pex', '-q', '-mt'], capture_output=True)
                subprocess.run([str(BSARCH), 'unpack', str(archive), tmp, '.json', '-q'], capture_output=True)
                for file in Path(tmp).rglob('*.pex'):
                    data = file.read_bytes()
                    if is_candidate(data):
                        key = file.stem.lower()
                        seen.setdefault(key, []).append(f'{mod} ({archive.name})')
                        pex[key] = {'name': file.stem, 'mod': mod, 'from': archive.name, 'data': data}
                for file in Path(tmp).rglob('*.json'):
                    parts = [p.lower() for p in file.relative_to(tmp).parts]
                    if len(parts) == 4 and parts[0] == 'mcm' and parts[1] == 'config':
                        entry = helper.setdefault(parts[2], {'name': file.parent.name, 'mod': mod, 'files': {}})
                        entry['mod'] = mod
                        entry['files'][file.name] = file.read_bytes()
        # Loose MCM Helper configs.
        config = root / 'MCM' / 'Config'
        if config.is_dir():
            for folder in config.iterdir():
                if not folder.is_dir():
                    continue
                entry = helper.setdefault(folder.name.lower(), {'name': folder.name, 'mod': mod, 'files': {}})
                entry['mod'] = mod
                for file in folder.glob('*.json'):
                    entry['files'][file.name] = file.read_bytes()
        if i % 200 == 0:
            print(f'{i}/{len(mods)} mods read')

    record = {'profile': profile, 'scripts': {}, 'helper': {}}
    for key, entry in sorted(pex.items()):
        (OUT / 'pex' / f"{entry['name']}.pex").write_bytes(entry['data'])
        record['scripts'][entry['name']] = {'mod': entry['mod'], 'from': entry['from'], 'also': [m for m in seen[key] if not m.startswith(entry['mod'])]}
    for key, entry in sorted(helper.items()):
        folder = OUT / 'helper' / entry['name']
        folder.mkdir(parents=True, exist_ok=True)
        for name, data in entry['files'].items():
            (folder / name).write_bytes(data)
        record['helper'][entry['name']] = {'mod': entry['mod'], 'files': sorted(entry['files'])}
    (OUT / 'collected.json').write_text(json.dumps(record, indent=2), encoding='utf-8')
    print(f"{len(record['scripts'])} candidate scripts, {len(record['helper'])} MCM Helper configs, into {OUT}")


if __name__ == '__main__':
    main()
