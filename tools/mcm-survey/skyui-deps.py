"""Finds what in an MO2 profile's load order depends on SkyUI's scripts or its plugin, for replacing SkyUI.

  - every script (.pex, loose or in a .bsa) that names one of SkyUI's scripts (SKI_*), and which
  - every plugin that has SkyUI_SE.esp as a master
  - every script that asks whether SkyUI is installed (names "SkyUI_SE.esp" or "SkyUI")

Writes build/mcm-survey/skyui-deps.json.
  py -3 tools/mcm-survey/skyui-deps.py ["<profile name>"]
"""
import json
import re
import subprocess
import sys
import tempfile
from collections import defaultdict
from pathlib import Path

MO2 = Path(r'D:\Nordic Souls')
BSARCH = Path(r'E:\Modding\Tools\ESLifier\bsarch\BSArch.exe')
OUT = Path(__file__).resolve().parents[2] / 'build' / 'mcm-survey' / 'skyui-deps.json'
SKI = re.compile(rb'\bSKI_\w+', re.I)


def enabled_mods(profile):
    lines = (MO2 / 'profiles' / profile / 'modlist.txt').read_text(encoding='utf-8').splitlines()
    return list(reversed([l[1:] for l in lines if l.startswith('+') and not l.endswith('_separator')]))


def masters(path):
    head = path.open('rb').read(65536)
    return [m.decode('latin-1') for m in re.findall(rb'MAST..([^\x00]+)\x00', head, re.S)]


def main():
    profile = sys.argv[1] if len(sys.argv) > 1 else 'Nordic Souls - ENB'
    uses = defaultdict(set)  # SKI_ name -> scripts that name it
    owners = {}  # script -> mod
    asks = set()
    plugins = []
    for mod in enabled_mods(profile):
        root = MO2 / 'mods' / mod
        if not root.is_dir():
            continue
        for plugin in [p for p in root.iterdir() if p.suffix.lower() in ('.esp', '.esm', '.esl')]:
            if any(m.lower() == 'skyui_se.esp' for m in masters(plugin)):
                plugins.append({'plugin': plugin.name, 'mod': mod})

        def read(name, data):
            if name.lower().startswith('ski_'):
                return  # SkyUI's own scripts
            for found in {m.decode().lower() for m in SKI.findall(data)}:
                uses[found].add(name)
                owners[name] = mod
            if b'SkyUI_SE.esp' in data or b'skyui_se.esp' in data.lower():
                asks.add(f'{name} ({mod})')

        scripts = next((p for p in root.iterdir() if p.is_dir() and p.name.lower() == 'scripts'), None)
        if scripts:
            for f in scripts.glob('*.pex'):
                read(f.stem, f.read_bytes())
        for archive in [p for p in root.iterdir() if p.suffix.lower() == '.bsa']:
            with tempfile.TemporaryDirectory() as tmp:
                subprocess.run([str(BSARCH), 'unpack', str(archive), tmp, '.pex', '-q', '-mt'], capture_output=True)
                for f in Path(tmp).rglob('*.pex'):
                    read(f.stem, f.read_bytes())

    result = {
        'skiScripts': {k: {'scripts': len(v), 'mods': sorted({owners[s] for s in v})} for k, v in sorted(uses.items(), key=lambda kv: -len(kv[1]))},
        'pluginsMasteringSkyUI': plugins,
        'scriptsNamingSkyUIPlugin': sorted(asks),
    }
    OUT.write_text(json.dumps(result, indent=2), encoding='utf-8')
    print(f"{len(uses)} SkyUI scripts named, {len(plugins)} plugins master SkyUI_SE.esp, {len(asks)} scripts name SkyUI_SE.esp")


if __name__ == '__main__':
    main()
