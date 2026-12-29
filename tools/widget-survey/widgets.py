"""Finds what in an MO2 profile's load order uses SkyUI's HUD widget system, for replacing it.

  - every script (.pex, loose or in a .bsa) that names SKI_WidgetBase or SKI_WidgetManager, or the
    widget loader's paths (WidgetContainer, widgetLoaderContainer), copied to build/widget-survey/pex/
  - every SWF under Interface/exported/widgets (loose or in a .bsa), copied to build/widget-survey/swf/

Writes build/widget-survey/widgets.json.
  py -3 tools/widget-survey/widgets.py ["<profile name>" ...]
"""
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

MO2 = Path(r'D:\Nordic Souls')
BSARCH = Path(r'E:\Modding\Tools\ESLifier\bsarch\BSArch.exe')
OUT = Path(__file__).resolve().parents[2] / 'build' / 'widget-survey'
NAMES = re.compile(rb'ski_widgetbase|ski_widgetmanager|widgetcontainer|widgetloadercontainer|skiwf_\w+', re.I)


def enabled_mods(profile):
    lines = (MO2 / 'profiles' / profile / 'modlist.txt').read_text(encoding='utf-8').splitlines()
    return list(reversed([l[1:] for l in lines if l.startswith('+') and not l.endswith('_separator')]))


def main():
    profiles = sys.argv[1:] or ['Nordic Souls - ENB', 'Lodestar Test']
    mods = []
    for p in profiles:
        mods += [m for m in enabled_mods(p) if m not in mods]
    (OUT / 'pex').mkdir(parents=True, exist_ok=True)
    (OUT / 'swf').mkdir(parents=True, exist_ok=True)
    scripts, swfs = [], []

    for mod in mods:
        root = MO2 / 'mods' / mod
        if not root.is_dir() or mod == 'SkyUI':
            continue

        def script(path, where):
            data = path.read_bytes()
            if path.stem.lower().startswith('ski_'):
                return
            found = sorted({m.decode().lower() for m in NAMES.findall(data)})
            if found:
                shutil.copy(path, OUT / 'pex' / path.name.lower())
                scripts.append({'script': path.stem, 'mod': mod, 'from': where, 'names': found})

        def swf(path, rel, where):
            dest = OUT / 'swf' / mod / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(path, dest)
            swfs.append({'swf': rel.replace('\\', '/'), 'mod': mod, 'from': where})

        for f in root.rglob('*'):
            low = str(f.relative_to(root)).lower().replace('\\', '/')
            if f.suffix.lower() == '.pex' and low.startswith('scripts/'):
                script(f, 'loose')
            elif f.suffix.lower() == '.swf' and low.startswith('interface/exported/widgets/'):
                swf(f, low[len('interface/exported/widgets/'):], 'loose')
        for archive in [p for p in root.iterdir() if p.suffix.lower() == '.bsa']:
            with tempfile.TemporaryDirectory() as tmp:
                # The filter must come first and is matched as part of the path ("*.pex" matches nothing). A flag
                # where the filter goes (-q or -mt with no filter) is taken as the filter, and nothing is unpacked.
                for kind in ('.pex', '.swf'):
                    subprocess.run([str(BSARCH), 'unpack', str(archive), tmp, kind], capture_output=True)
                for f in Path(tmp).rglob('*'):
                    low = str(f.relative_to(tmp)).lower().replace('\\', '/')
                    if f.suffix.lower() == '.pex':
                        script(f, archive.name)
                    elif f.suffix.lower() == '.swf' and low.startswith('interface/exported/widgets/'):
                        swf(f, low[len('interface/exported/widgets/'):], archive.name)

    (OUT / 'widgets.json').write_text(json.dumps({'profiles': profiles, 'scripts': scripts, 'swfs': swfs}, indent=2),
                                      encoding='utf-8')
    for s in scripts:
        print(f"script {s['script']:40} {s['mod']} [{s['from']}] {', '.join(s['names'])}")
    for s in swfs:
        print(f"swf    {s['swf']:40} {s['mod']} [{s['from']}]")


if __name__ == '__main__':
    main()
