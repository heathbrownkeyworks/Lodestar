"""Converts The Dragonborn's Bestiary's creature pictures to PNG, for the harness's Bestiary page.

The Bestiary shows a picture for each creature: interface\\creatures\\<category>\\<creature>\\<variant>.dds, from the
base mod and its add-ons. A browser cannot read .dds, so each winning picture is converted to a 512 pixel PNG with
texconv. The pictures are other authors' art: they go to web/packages/harness/bestiary-art/, which git ignores, at
the same path in lower case (beasts/bear/cave bear.png), which is where fixtures/build/bestiary.mjs points.

Which file wins is MO2's rule: of the enabled mods in the profile's modlist.txt, the one nearer the top.

  py -3 tools/bestiary/art.py ["<profile name>"]
"""
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

GAME = Path(r'D:\Nordic Souls')
PROFILE = sys.argv[1] if len(sys.argv) > 1 else 'Lodestar Test'
TEXCONV = Path(r'E:\Modding\Tools\DirectXTex\texconv.exe')
ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'web' / 'packages' / 'harness' / 'bestiary-art'


def creatures_folder(mod):
    """The mod's interface\\creatures folder, whatever the case of its letters, or None."""
    here = mod
    for part in ('interface', 'creatures'):
        match = next((p for p in here.iterdir() if p.is_dir() and p.name.lower() == part), None) if here.is_dir() else None
        if not match:
            return None
        here = match
    return here


def winners():
    """{ 'beasts/bear/cave bear': Path to the .dds } for the profile's enabled mods, the top one winning."""
    lines = (GAME / 'profiles' / PROFILE / 'modlist.txt').read_text(encoding='utf-8').splitlines()
    enabled = [line[1:] for line in lines if line.startswith('+')]
    found = {}
    for name in reversed(enabled):  # lowest priority first, so a higher one overwrites it
        folder = creatures_folder(GAME / 'mods' / name)
        if not folder:
            continue
        for dds in folder.rglob('*'):
            if dds.suffix.lower() == '.dds':
                found[dds.relative_to(folder).with_suffix('').as_posix().lower()] = dds
    return found


def main():
    pictures = winners()
    if OUT.exists():
        shutil.rmtree(OUT)
    with tempfile.TemporaryDirectory() as work:
        for key, dds in sorted(pictures.items()):
            target = OUT / (key + '.png')
            target.parent.mkdir(parents=True, exist_ok=True)
            # texconv names its output after its input; a copy under the wanted name, in a folder of its own.
            staged = Path(work) / (Path(key).name + '.dds')
            shutil.copyfile(dds, staged)
            done = subprocess.run([str(TEXCONV), '-nologo', '-y', '-ft', 'png', '-w', '512', '-h', '512', '-o', str(target.parent), str(staged)],
                                  capture_output=True, text=True)
            staged.unlink()
            if done.returncode != 0 or not target.exists():
                print(f'not converted: {dds}\n{done.stdout}{done.stderr}')
                continue
            # texconv tags a PNG from a texture that is not sRGB with a gamma of 1.0 (gAMA), which browsers honour
            # and draw the picture far too light. Written again without it: the colours are the game's sRGB ones.
            with Image.open(target) as picture:
                picture.load()
            picture.save(target)
    print(f'{len(pictures)} pictures into {OUT}')


if __name__ == '__main__':
    main()
