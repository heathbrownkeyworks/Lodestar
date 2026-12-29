"""Writes tools/paper-map/layout.json: where each worldspace's paper map lies, measured from the installed Flat World
Map Framework map packs' meshes (docs/design/05-paper-map.md). Lodestar's own maps keep this layout, so a new picture
is painted to the same square and needs no new camera numbers.

For each worldspace: the LOD 32 chunk the paper is put in, the paper square (its centre in the chunk's units and its
half side; always at height 180,000, where Lodestar lifts the markers), the back square under it, FWMF's flat sheet
under Tamriel's, and the pack whose picture the test build borrows.

The packs are read from D:\\Nordic Souls\\mods, and then from D:\\Lumina\\mods for the worldspaces no pack in Nordic
Souls covers (Skuldafn, Dayspring Canyon, Deepwood Vale, The Frozen Heart's ksws07World).

  py -3 tools/paper-map/layout.py      (needs tools/paper-map/mesh built: see build.py)
"""
import json
import re
import subprocess
from pathlib import Path

from gamefiles import LUMINA, MODS

HERE = Path(__file__).resolve().parent
TABLE = HERE.parents[1] / 'src' / 'surfaces' / 'map' / 'PaperTable.h'
PAPER_MESH = Path(r'C:\b\papermesh\PaperMesh.exe')
PAPER_HEIGHT = 180000

# The mesh that defines each worldspace's layout, and the pack whose picture the test build uses. Tamriel's mesh is
# FWMF's (Caro Tuts' map ships the same file byte for byte); every other pack's mesh is its own.
SOURCES = {
    'Tamriel': ('Flat World Map Framework', 'Skyrim Paper Map by Caro Tuts for FWMF'),
}
SEASON = re.compile(r'\.(aut|spr|sum|win)\.btr$', re.I)


def world_names():
    return re.findall(r'\{ "(\w+)", "', TABLE.read_text(encoding='utf-8'))


def packs(root=MODS):
    for mod in sorted(root.iterdir()):
        if not (mod / 'meshes' / 'terrain').is_dir() or 'With Labels' in mod.name or 'Lodestar' in mod.name:
            continue
        # Lumina's Skuldafn mesh is in 'Updates to various maps for FWMF'.
        if 'Paper' in mod.name or mod.name == 'Flat World Map Framework' or (root != MODS and 'FWMF' in mod.name):
            for btr in (mod / 'meshes' / 'terrain').rglob('*.32.*.btr'):
                if not SEASON.search(btr.name):
                    yield mod, btr


def main():
    names = {n.lower(): n for n in world_names()}
    found = {}
    mod_root = {}
    for root in (MODS, LUMINA.mods):
        covered = set(found)   # a second root's packs only for worldspaces the first has none for
        for mod, btr in packs(root):
            folder = btr.parent.name.lower()
            world = names.get(folder)
            if world is None:
                raise SystemExit(f'{btr}: no worldspace {folder} in {TABLE.name}')
            if world in covered:
                continue
            mesh_mod, picture_mod = SOURCES.get(world, (mod.name, mod.name))
            if mod.name not in (mesh_mod, picture_mod):
                continue
            found.setdefault(world, {})[mod.name] = btr
            mod_root[world] = root

    worlds = []
    for world, by_mod in sorted(found.items(), key=lambda kv: (kv[0] != 'Tamriel', kv[0].lower())):
        mesh_mod, picture_mod = SOURCES.get(world, (next(iter(by_mod)),) * 2)
        btr = by_mod[mesh_mod]
        measured = json.loads(subprocess.run([str(PAPER_MESH), 'measure', str(btr)], capture_output=True, text=True, check=True).stdout)[0]
        shapes = measured['shapes']
        for s in shapes:
            if s['texture'] and not (s['minX'] == s['minY'] == -s['maxX'] == -s['maxY']):
                raise SystemExit(f'{btr}: {s["name"]} is not a square centred on its origin')
        textured = [s for s in shapes if s['texture']]
        back = [s for s in textured if s['texture'].lower().endswith('\\back.dds')]
        paper = [s for s in textured if s not in back]
        under = [s for s in shapes if not s['texture']]
        if len(paper) != 1 or len(back) != 1 or len(under) > 1:
            raise SystemExit(f'{btr}: expected one picture, one back and at most one sheet')
        paper, back = paper[0], back[0]
        if paper['z'] != PAPER_HEIGHT:
            raise SystemExit(f'{btr}: the picture is at {paper["z"]}, not {PAPER_HEIGHT}')

        x, y = (int(v) for v in re.search(r'\.32\.(-?\d+)\.(-?\d+)\.btr$', btr.name).groups())
        pack = mod_root[world] / picture_mod
        picture = (pack / 'textures').rglob(Path(paper['texture']).name)
        picture = next((p for p in picture if p.parent.name.lower() == btr.parent.name.lower()), None)

        def square(s, **extra):
            return {'x': round(s['x'], 3), 'y': round(s['y'], 3), 'half': round(s['maxX'] * s['scale'], 3), **extra}

        worlds.append({
            'world': world,
            'folder': btr.parent.name.lower(),
            'chunk': [x, y],
            'paper': square(paper, style='paper' if paper['alphaFlags'] is not None else 'plain'),
            'back': square(back, z=back['z']),
            # FWMF's sheet is a 26,366-vertex flat grid, very nearly square; Lodestar's is a square of the same reach.
            'under': {'x': under[0]['x'], 'y': under[0]['y'], 'z': under[0]['z'],
                      'half': max(abs(under[0][k]) for k in ('minX', 'maxX', 'minY', 'maxY')) * under[0]['scale']} if under else None,
            'pack': picture_mod,
            'packPicture': str(picture.relative_to(pack)) if picture else None,
        })
        print(f'{world:22} chunk {x},{y}  paper centre ({paper["x"]:.0f}, {paper["y"]:.0f}) half {worlds[-1]["paper"]["half"]:.0f}  from {mesh_mod}')

    out = HERE / 'layout.json'
    out.write_text(json.dumps({'paperHeight': PAPER_HEIGHT, 'worlds': worlds}, indent=2) + '\n', encoding='utf-8')
    print(f'{len(worlds)} worldspaces -> {out}')


if __name__ == '__main__':
    main()
