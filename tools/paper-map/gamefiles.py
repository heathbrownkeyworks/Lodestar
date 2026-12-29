"""Finding the game's files in D:\\Nordic Souls: loose in the mods, or inside an archive, and the plugins of a profile.
Shared by tools/paper-map/build.py and kit.py.

D:\\Lumina is a second source, for the worldspaces and map packs only it has (The Frozen Heart's ksws07World, and the
packs for Skuldafn, Dayspring Canyon and Deepwood Vale): every function reads Nordic Souls unless given `src`, and
source_of(world) names the list a worldspace's land and markers are read from: Nordic Souls whenever it has the world.
"""
import re
import shutil
import struct
import subprocess
import tempfile
import zlib
from dataclasses import dataclass
from pathlib import Path

ROOT = Path(r'D:\Nordic Souls')
MODS = ROOT / 'mods'
DATA = ROOT / 'Game Root' / 'Data'
PROFILE = ROOT / 'profiles' / 'Lodestar Test'
BSARCH = Path(r'E:\Modding\Tools\ESLifier\bsarch\BSArch.exe')
TEXCONV = Path(r'E:\Modding\Tools\DirectXTex\texconv.exe')
CACHE = Path(tempfile.gettempdir()) / 'lodestar-paper-map'

# Mods whose files are the paper maps themselves, never a source for the game's own land.
PAPER = re.compile(r'paper map|fwmf|flat world map|lodestar', re.I)


@dataclass(frozen=True)
class Source:
    """A mod list: its mods, its game's Data folder, and the profile whose mods and plugins are read."""
    name: str
    mods: Path
    data: Path
    profile: Path


NORDIC = Source('Nordic Souls', MODS, DATA, PROFILE)
LUMINA = Source('Lumina', Path(r'D:\Lumina\mods'), Path(r'D:\Lumina\Stock Games\Data'),
                Path(r'D:\Lumina\profiles\Lumina - Lodestar Test'))
SOURCES = [NORDIC, LUMINA]


def enabled_mods(src=NORDIC):
    """The profile's enabled mods, highest priority first (modlist.txt lists them that way)."""
    lines = (src.profile / 'modlist.txt').read_text(encoding='utf-8-sig').splitlines()
    return [src.mods / l[1:] for l in lines if l.startswith('+')]


def archives(src=NORDIC):
    """Every archive the game can read, the base game's first."""
    yield from sorted(src.data.glob('*.bsa'))
    for mod in enabled_mods(src):
        if not PAPER.search(mod.name):
            yield from sorted(mod.glob('*.bsa'))


def _listing(archive):
    CACHE.mkdir(exist_ok=True)
    key = CACHE / (re.sub(r'[^\w.-]', '_', str(archive)) + f'.{archive.stat().st_mtime_ns}.txt')
    if not key.exists():
        out = subprocess.run([str(BSARCH), str(archive), '-list'], capture_output=True, text=True, errors='replace').stdout
        key.write_text('\n'.join(l.strip().lower() for l in out.splitlines() if '\\' in l), encoding='utf-8')
    return set(key.read_text(encoding='utf-8').splitlines())


def find(relative, loose_first=True, src=NORDIC):
    """The game's copy of a file (relative to Data, any case), as a path on disk, extracting it from an archive
    if it is in one; None when no mod or archive has it. Loose files win over archives, as in the game."""
    rel = relative.replace('/', '\\').lower()
    if loose_first:
        for mod in enabled_mods(src):
            if PAPER.search(mod.name):
                continue
            hit = _ifind(mod, rel)
            if hit:
                return hit
    for archive in archives(src):
        if rel in _listing(archive):
            out = CACHE / 'files' / (('' if src is NORDIC else f'{src.name}_') + re.sub(r'[^\w.-]', '_', archive.name))
            out.mkdir(parents=True, exist_ok=True)
            target = out / rel
            if not target.exists():
                subprocess.run([str(BSARCH), 'unpack', str(archive), str(out), rel, '-q'], check=True, capture_output=True)
            return target if target.exists() else None
    return None


def find_original(relative, src=NORDIC):
    """The copy of a file its author shipped, not what a later mod (a LOD generator's output, say) put over it: from
    an archive if one has it, else from the lowest-priority mod that has it loose."""
    found = find(relative, loose_first=False, src=src)
    if found:
        return found
    rel = relative.replace('/', '\\').lower()
    for mod in reversed(enabled_mods(src)):
        if not PAPER.search(mod.name):
            hit = _ifind(mod, rel)
            if hit:
                return hit
    return None


def _ifind(base, rel):
    """base/rel matched without regard to case."""
    path = base
    for part in rel.split('\\'):
        if not path.is_dir():
            return None
        exact = path / part
        if exact.exists():
            path = exact
            continue
        match = next((p for p in path.iterdir() if p.name.lower() == part), None)
        if match is None:
            return None
        path = match
    return path if path.is_file() else None


def to_png(dds, png):
    """A DDS converted to PNG with texconv."""
    png.parent.mkdir(parents=True, exist_ok=True)
    work = CACHE / 'png'
    work.mkdir(parents=True, exist_ok=True)
    subprocess.run([str(TEXCONV), '-ft', 'png', '-f', 'R8G8B8A8_UNORM', '-y', '-o', str(work), str(dds)], check=True, capture_output=True)
    shutil.move(str(work / (dds.stem + '.png')), png)
    return png


def plugins(src=NORDIC):
    """The profile's active plugins in load order, each as a path on disk (None if not found)."""
    order = [l.strip() for l in (src.profile / 'loadorder.txt').read_text(encoding='utf-8-sig').splitlines() if l.strip() and not l.startswith('#')]
    active = {l.strip().lstrip('*').lower() for l in (src.profile / 'plugins.txt').read_text(encoding='utf-8-sig').splitlines() if l.startswith('*')}
    base = {'skyrim.esm', 'update.esm', 'dawnguard.esm', 'hearthfires.esm', 'dragonborn.esm'}
    where = {}
    for mod in reversed(enabled_mods(src)):  # lowest priority first, so a higher one wins
        for p in mod.glob('*.es[pml]'):
            where[p.name.lower()] = p
    for p in src.data.glob('*.es[pml]'):
        where.setdefault(p.name.lower(), p)
    for p in (src.mods / 'Official DLC').glob('*.esm'):
        where.setdefault(p.name.lower(), p)
    return [(name, where.get(name.lower())) for name in order if name.lower() in active or name.lower() in base]


_WORLDS, _PLUGINS = {}, {}


def _worlds_in(path):
    """The editor IDs of the worldspace records in a plugin (new ones and overrides), lower case."""
    if path not in _WORLDS:
        found = set()
        with path.open('rb') as f:
            f.seek(struct.unpack_from('<I', f.read(24), 4)[0], 1)
            while True:
                g = f.read(24)
                if len(g) < 24:
                    break
                size = struct.unpack_from('<I', g, 4)[0]
                if g[8:12] != b'WRLD':
                    f.seek(size - 24, 1)
                    continue
                end = f.tell() + size - 24
                while f.tell() < end:
                    r = f.read(24)
                    rsize = struct.unpack_from('<I', r, 4)[0]
                    if r[:4] != b'WRLD':
                        f.seek(rsize - 24, 1)  # a world's children
                        continue
                    data = f.read(rsize)
                    if struct.unpack_from('<I', r, 8)[0] & 0x40000:
                        data = zlib.decompress(data[4:])
                    if data[:4] == b'EDID':
                        found.add(data[6:6 + struct.unpack_from('<H', data, 4)[0]].rstrip(b'\0').decode('latin1').lower())
                break
        _WORLDS[path] = found
    return _WORLDS[path]


def source_of(world):
    """The mod list a worldspace's land and markers are read from: the first whose active plugins have the world."""
    for src in SOURCES:
        if src not in _PLUGINS:
            _PLUGINS[src] = plugins(src)
        if any(path and world.lower() in _worlds_in(path) for _, path in _PLUGINS[src]):
            return src
    raise SystemExit(f'no plugin in {", ".join(s.name for s in SOURCES)} has the worldspace {world}')
