"""Finds what in an MO2 profile's load order uses UIExtensions' menus, for replacing them.

  - every script (.pex, loose or in a .bsa) that names one of UIExtensions' scripts, copied to
    build/uiext-survey/pex/ (UIExtensions' own scripts too, under pex/uiextensions/)
  - every SKSE plugin (.dll) that names one of them
  - every movie that replaces one of UIExtensions' movies (Interface/<name>.swf), copied to build/uiext-survey/swf/

Writes build/uiext-survey/uiext.json.
  py -3 tools/uiext-survey/uiext.py ["<profile name>" ...]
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
OUT = Path(__file__).resolve().parents[2] / 'build' / 'uiext-survey'
OWN = {'uiextensions', 'uimenubase', 'uimenuload', 'uilistmenu', 'uiwheelmenu', 'uitextentrymenu', 'uiselectionmenu',
       'uicosmeticmenu', 'uidyemenu', 'uistatsmenu', 'uimagicmenu', 'cosmeticmenu'}
NAMES = re.compile(rb'\b(?:' + b'|'.join(n.encode() for n in sorted(OWN)) + rb')\b', re.I)
MOVIES = {'listmenu', 'wheelmenu', 'textentrymenu', 'selectionmenu', 'cosmeticmenu', 'dyemenu', 'statssheetmenu',
          'magicmenuext', 'followermenu', 'messagebox', 'bottombar', 'meter', 'buttonart'}


def enabled_mods(profile):
    lines = (MO2 / 'profiles' / profile / 'modlist.txt').read_text(encoding='utf-8').splitlines()
    return list(reversed([l[1:] for l in lines if l.startswith('+') and not l.endswith('_separator')]))


def main():
    profiles = sys.argv[1:] or ['Nordic Souls - ENB', 'Lodestar Test']
    on = {p: set(enabled_mods(p)) for p in profiles}
    mods = []
    for p in profiles:
        mods += [m for m in enabled_mods(p) if m not in mods]
    if OUT.exists():
        shutil.rmtree(OUT)
    (OUT / 'pex' / 'uiextensions').mkdir(parents=True)
    (OUT / 'swf').mkdir(parents=True)
    scripts, dlls, swfs = [], [], []

    for mod in mods:
        root = MO2 / 'mods' / mod
        if not root.is_dir():
            continue
        where_on = [p for p in profiles if mod in on[p]]

        def script(path, where):
            data = path.read_bytes()
            if path.stem.lower() in OWN:
                shutil.copy(path, OUT / 'pex' / 'uiextensions' / path.name.lower())
                return
            found = sorted({m.decode().lower() for m in NAMES.findall(data)})
            if found:
                shutil.copy(path, OUT / 'pex' / path.name.lower())
                scripts.append({'script': path.stem, 'mod': mod, 'from': where, 'names': found, 'profiles': where_on})

        def movie(path, rel, where):
            dest = OUT / 'swf' / mod / rel
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(path, dest)
            swfs.append({'swf': rel, 'mod': mod, 'from': where, 'profiles': where_on})

        def is_movie(low):
            return low.startswith('interface/') and low.endswith('.swf') and low.count('/') <= 2 \
                and Path(low).stem in MOVIES

        for f in root.rglob('*'):
            low = str(f.relative_to(root)).lower().replace('\\', '/')
            if f.suffix.lower() == '.pex' and low.startswith('scripts/'):
                script(f, 'loose')
            elif f.suffix.lower() == '.dll' and low.startswith('skse/plugins/'):
                found = sorted({m.decode().lower() for m in NAMES.findall(f.read_bytes())})
                if found:
                    dlls.append({'dll': f.name, 'mod': mod, 'names': found, 'profiles': where_on})
            elif is_movie(low):
                movie(f, low, 'loose')
        for archive in [p for p in root.iterdir() if p.suffix.lower() == '.bsa']:
            with tempfile.TemporaryDirectory() as tmp:
                # The filter must come first and is matched as part of the path ("*.pex" matches nothing).
                for kind in ('.pex', '.swf'):
                    subprocess.run([str(BSARCH), 'unpack', str(archive), tmp, kind], capture_output=True)
                for f in Path(tmp).rglob('*'):
                    low = str(f.relative_to(tmp)).lower().replace('\\', '/')
                    if f.suffix.lower() == '.pex':
                        script(f, archive.name)
                    elif is_movie(low):
                        movie(f, low, archive.name)

    (OUT / 'uiext.json').write_text(json.dumps({'profiles': profiles, 'scripts': scripts, 'dlls': dlls, 'swfs': swfs},
                                               indent=2), encoding='utf-8')
    for s in scripts:
        print(f"script {s['script']:40} {s['mod']} [{s['from']}] {', '.join(s['names'])} | {', '.join(s['profiles'])}")
    for d in dlls:
        print(f"dll    {d['dll']:40} {d['mod']} {', '.join(d['names'])} | {', '.join(d['profiles'])}")
    for s in swfs:
        print(f"swf    {s['swf']:40} {s['mod']} [{s['from']}] | {', '.join(s['profiles'])}")


if __name__ == '__main__':
    main()
