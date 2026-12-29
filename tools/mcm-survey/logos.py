"""Converts the logos the harness's mod configuration menus show to PNG, for fixtures/build/mcm.mjs.

A mod's menu shows a picture on its opening page with LoadCustomContent (or MCM Helper's customContent). The
game reads the .dds; a browser cannot, so each is converted to PNG with texconv. The pictures are other
authors' art: they go to web/packages/harness/mcm-art/, which git ignores.

Each logo is taken loose from its mod's folder or out of its mod's .bsa (with BSArch, into build/mcm-art-src/).

  py -3 tools/mcm-survey/logos.py ["<mods folder>"]
"""
import shutil
import subprocess
import sys
from pathlib import Path

MODS = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(r'D:\Nordic Souls\mods')
BSARCH = Path(r'E:\Modding\Tools\ESLifier\bsarch\BSArch.exe')
TEXCONV = Path(r'E:\Modding\Tools\DirectXTex\texconv.exe')
ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'web' / 'packages' / 'harness' / 'mcm-art'
WORK = ROOT / 'build' / 'mcm-art-src'

# (PNG name, mod folder, path in Data, the .bsa it is in or None when loose)
LOGOS = [
    ('TGRTitle.png', 'Thieves Guild Requirements SE', r'interface\thievesguildreq\tgrtitle.dds',
     'thieves guild requirements - textures.bsa'),
    ('AHLSplash.png', "A Horse's Life", r'interface\ahl\ahlsplash.dds', 'AHorsesLife.bsa'),
    ('DynDOLOD.png', 'DynDOLOD Resources SE', r'Interface\DynDOLOD\DynDOLOD.dds', None),
    ('HeelsFixLogo.png', 'Heels Fix', r'interface\heelsfix\logo446.dds', None),
    ('FertilityModeLogo.png', 'Fertility Mode', r'interface\fertilitymode\logo.dds', 'Fertility Mode - Textures.bsa'),
]


def find(folder, inner):
    """The file at a Data path under a folder, whatever the case of its letters."""
    here = folder
    for part in inner.split('\\'):
        if not here.is_dir():
            return None
        match = next((p for p in here.iterdir() if p.name.lower() == part.lower()), None)
        if match is None:
            return None
        here = match
    return here if here.is_file() else None


def source(mod, inner, bsa):
    if bsa is None:
        return find(MODS / mod, inner)
    unpacked = WORK / Path(bsa).stem
    found = find(unpacked, inner) if unpacked.is_dir() else None
    if found is None:
        unpacked.mkdir(parents=True, exist_ok=True)
        filter_ = inner.rsplit('\\', 1)[-1]
        subprocess.run([str(BSARCH), 'unpack', str(MODS / mod / bsa), str(unpacked), filter_, '-q'],
                       check=True, stdout=subprocess.DEVNULL)
        found = find(unpacked, inner)
    return found


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    named = WORK / 'named'
    named.mkdir(parents=True, exist_ok=True)
    failed = 0
    for png, mod, inner, bsa in LOGOS:
        dds = source(mod, inner, bsa)
        if dds is None:
            print(f'missing: {mod}: {inner}' + (f' in {bsa}' if bsa else ''))
            failed += 1
            continue
        # texconv names its output after its input: copy the .dds to the PNG's name first.
        staged = named / (Path(png).stem + '.dds')
        shutil.copyfile(dds, staged)
        subprocess.run([str(TEXCONV), '-nologo', '-y', '-ft', 'png', '-o', str(OUT), str(staged)],
                       check=True, stdout=subprocess.DEVNULL)
        print(f'{png}  <-  {mod}: {inner}')
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
