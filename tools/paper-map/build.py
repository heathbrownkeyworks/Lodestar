"""Builds Lodestar's own paper map meshes from tools/paper-map/layout.json (docs/design/05-paper-map.md), so a paper
map needs nothing from Flat World Map Framework: for each worldspace, the game's own LOD 32 chunk (land and water,
from the archive or mod that ships it) with Lodestar's paper layers added by tools/paper-map/mesh.

The output is a mod folder:
  meshes\\terrain\\<world>\\<world>.32.X.Y.btr
  textures\\terrain\\<world>\\paper.dds    the picture
  textures\\terrain\\<world>\\back.dds     what lies beyond the picture's edge; also how Lodestar knows the map is paper

Pictures come from --pictures DIR, as the kit's BRIEF.md asks for them: DIR\\<world>\\paper.png (or .dds) and
back.png, or one DIR\\back.png for every worldspace; a PNG is made BC1 with mipmaps. A worldspace without one there
borrows its FWMF pack's picture from Nordic Souls, which is for testing only and must never be shipped; one whose pack
only Lumina has is left out until its picture is delivered, or built alone with --meshes-only.

  E:\\Modding\\Tools\\NiflySharp\\.dotnet\\dotnet.exe build -c Release -o C:\\b\\papermesh tools\\paper-map\\mesh
  py -3 tools/paper-map/build.py [--pictures DIR] [--out DIR] [--world NAME ...] [--meshes-only]
"""
import argparse
import json
import shutil
import subprocess
from pathlib import Path

import gamefiles
from layout import PAPER_MESH

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
TOLERANCE = 0.5


def chunk_name(w):
    x, y = w['chunk']
    return f'{w["folder"]}.32.{x}.{y}.btr'


def land(w):
    """The game's own chunk as the worldspace's author shipped it, not a LOD generator's output over it (from the mod
    list that has the world: gamefiles.source_of)."""
    return gamefiles.find_original(f'meshes\\terrain\\{w["folder"]}\\{chunk_name(w)}', gamefiles.source_of(w['world']))


def job(w, out, land_path):
    folder = w['folder']
    tex = f'textures\\terrain\\{folder}'
    layers = [
        {'name': 'LodestarBack', **w['back'], 'texture': f'{tex}\\back.dds', 'style': 'plain'},
        {'name': 'LodestarPaper', **w['paper'], 'z': 180000, 'texture': f'{tex}\\paper.dds'},
    ]
    if w['under']:
        layers.insert(0, {'name': 'LodestarSheet', **w['under'], 'texture': '', 'style': 'blank'})
    return {'out': str(out / 'meshes' / 'terrain' / folder / chunk_name(w)), 'land': str(land_path) if land_path else None, 'layers': layers}


def check(w, built):
    """The built mesh measured back: one picture, one back, the sheet if any, where the layout puts them."""
    shapes = {s['name']: s for s in json.loads(subprocess.run([str(PAPER_MESH), 'measure', built], capture_output=True, text=True, check=True).stdout)[0]['shapes']}
    want = {'LodestarPaper': {**w['paper'], 'z': 180000}, 'LodestarBack': w['back']}
    if w['under']:
        want['LodestarSheet'] = w['under']
    for name, square in want.items():
        s = shapes.get(name)
        if s is None:
            raise SystemExit(f'{built}: no {name}')
        got = {'x': s['x'], 'y': s['y'], 'z': s['z'], 'half': s['maxX'] * s['scale']}
        for k in ('x', 'y', 'z', 'half'):
            if k in square and abs(got[k] - square[k]) > TOLERANCE:
                raise SystemExit(f'{built}: {name} {k} is {got[k]}, layout says {square[k]}')
    paper = shapes['LodestarPaper']
    if (paper['alphaFlags'] is not None) != (w['paper']['style'] == 'paper'):
        raise SystemExit(f'{built}: the picture\'s style is not {w["paper"]["style"]}')


def picture(pictures, folder, name):
    """A delivered picture: <world>\\paper or back, as .dds or .png; a back.png at the top serves every worldspace."""
    stem = Path(name).stem
    for path in (pictures / folder / f'{stem}.dds', pictures / folder / f'{stem}.png'):
        if path.exists():
            return path
    shared = pictures / f'{stem}.png'
    return shared if stem == 'back' and shared.exists() else None


def to_dds(png, dds):
    """BC1 (its one bit of alpha is all the paper's alpha test reads) with a full chain of mipmaps."""
    subprocess.run([str(gamefiles.TEXCONV), '-f', 'BC1_UNORM', '-m', '0', '-y', '-o', str(dds.parent), str(png)], check=True, capture_output=True)
    (dds.parent / (png.stem + '.dds')).replace(dds)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--pictures', type=Path, help='finished pictures: DIR\\<world>\\paper.dds and back.dds')
    ap.add_argument('--out', type=Path, default=REPO / 'build' / 'paper-map' / 'Lodestar Paper Maps')
    ap.add_argument('--world', action='append', help='only this worldspace (editor ID; may be given again)')
    ap.add_argument('--meshes-only', action='store_true', help='the meshes alone, no pictures (for a world not painted yet)')
    args = ap.parse_args()

    layout = json.loads((HERE / 'layout.json').read_text(encoding='utf-8'))
    worlds = layout['worlds']
    if args.world:
        wanted = {n.lower() for n in args.world}
        worlds = [w for w in worlds if w['world'].lower() in wanted]
        if len(worlds) != len(wanted):
            raise SystemExit(f'not in layout.json: {sorted(wanted - {w["world"].lower() for w in worlds})}')
    if args.out.exists():
        shutil.rmtree(args.out)
    jobs_dir = REPO / 'build' / 'paper-map' / 'jobs'
    jobs_dir.mkdir(parents=True, exist_ok=True)

    borrowed = []
    for w in worlds:
        # The pictures: delivered in --pictures, or borrowed from the world's pack in Nordic Souls for testing. A pack
        # only Lumina has is never borrowed from; its world waits for its own picture (or is built --meshes-only).
        pack = gamefiles.MODS / w['pack']
        pictures = {}
        for name, fallback in (('paper.dds', pack / w['packPicture']), ('back.dds', pack / 'textures' / 'terrain' / w['folder'] / 'back.dds')):
            mine = picture(args.pictures, w['folder'], name) if args.pictures else None
            if mine is None and not fallback.exists():
                fallback = next((p for p in (pack / 'textures').rglob(name) if p.parent.name.lower() == w['folder']), None)
            pictures[name] = (mine, None if mine else fallback)
        if not args.meshes_only and any(m is None and f is None for m, f in pictures.values()):
            print(f'{w["world"]:22} left out: no picture in --pictures, and no pack in {gamefiles.MODS} to borrow from')
            continue

        land_path = land(w)
        spec = job(w, args.out, land_path)
        path = jobs_dir / f'{w["folder"]}.json'
        path.write_text(json.dumps(spec, indent=2), encoding='utf-8')
        subprocess.run([str(PAPER_MESH), 'build', str(path)], check=True)
        check(w, spec['out'])

        tex = args.out / 'textures' / 'terrain' / w['folder']
        for name, (mine, fallback) in pictures.items():
            if args.meshes_only:
                break
            tex.mkdir(parents=True, exist_ok=True)
            if mine and mine.suffix.lower() == '.png':
                to_dds(mine, tex / name)
            elif mine:
                shutil.copy2(mine, tex / name)
            else:
                shutil.copy2(fallback, tex / name)
                borrowed.append(f'{w["world"]} {name}')
        source = land_path.relative_to(gamefiles.CACHE) if land_path and gamefiles.CACHE in land_path.parents else land_path
        print(f'{w["world"]:22} {chunk_name(w):34} land: {source or "none found (paper layers only)"}')

    if borrowed:
        (args.out / 'NOT FOR RELEASE.txt').write_text(
            'These pictures are borrowed from Flat World Map Framework map packs for testing. They are other authors\' art:\n'
            + ''.join(f'  {b}\n' for b in borrowed), encoding='utf-8')
        print(f'{len(borrowed)} pictures borrowed from the FWMF packs (testing only): see NOT FOR RELEASE.txt')
    print(f'-> {args.out}')


if __name__ == '__main__':
    main()
