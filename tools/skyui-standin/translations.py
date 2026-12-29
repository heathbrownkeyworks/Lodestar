"""Writes data/Interface/Translations/MCMHelper_<language>.txt: the few words of SkyUI's translation files that mods'
menus pass as "$" keys and the game's own translations lack. The game loads a plugin's translation file by the
plugin's name and merges every loaded file into one table, so these load with Lodestar's MCMHelper.esp stand-in.
Not SkyUI_SE_<language>.txt: SkyUI reskins (Vel'dun UI, Dear Diary, VIGOR) ship SkyUI's whole file under that
name, with their own menus' words, and Lodestar's few would hide theirs. MCM Helper's own file of this name holds
only its two "key already mapped" questions, which Lodestar does not ask; MCM Helper is off wherever Lodestar is on.

Which keys: those that the menus in Heath's load order use, that SkyUI defines and the game does not (found by
build/fm/used.py on 2026-11-24): $On $Enabled $None $Melee $Weapon $Magnitude, and $Off, which SkyUI spelled "Off"
where the game has "OFF". $Default is added for mods that pass it.

  py -3 -I tools/skyui-standin/translations.py [SkyUI_SE.bsa]
Reads SkyUI's own files from its archive (default: D:\\Nordic Souls\\mods\\SkyUI\\SkyUI_SE.bsa), in every language it has.
"""
import subprocess
import sys
import tempfile
from pathlib import Path

KEYS = ['$On', '$Off', '$Enabled', '$None', '$Default', '$Melee', '$Weapon', '$Magnitude']
BSARCH = r'E:\Modding\Tools\ESLifier\bsarch\BSArch.exe'
OUT = Path(__file__).resolve().parents[2] / 'data' / 'Interface' / 'Translations'


def main():
    archive = sys.argv[1] if len(sys.argv) > 1 else r'D:\Nordic Souls\mods\SkyUI\SkyUI_SE.bsa'
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run([BSARCH, 'unpack', archive, tmp, 'translations', '-q'], capture_output=True, check=True)
        files = sorted(Path(tmp).rglob('skyui_se_*.txt'))
        if not files:
            sys.exit(f'no translation files in {archive}')
        for source in files:
            language = source.stem.split('_', 2)[2]
            text = source.read_bytes().decode('utf-16')
            table = {}
            for line in text.splitlines():
                if '\t' in line:
                    key, value = line.split('\t', 1)
                    table[key.lower()] = value.rstrip('\r')
            lines = [f'{key}\t{table[key.lower()]}' for key in KEYS if key.lower() in table]
            missing = [key for key in KEYS if key.lower() not in table]
            target = OUT / f'MCMHelper_{language}.txt'
            # As the game's own: UTF-16 little-endian with a byte order mark, lines ending in CR LF.
            target.write_bytes('\ufeff'.encode('utf-16-le') + '\r\n'.join(lines + ['']).encode('utf-16-le'))
            print(f'{target.name}: {len(lines)} keys' + (f' (SkyUI has none for {", ".join(missing)})' if missing else ''))


if __name__ == '__main__':
    main()
