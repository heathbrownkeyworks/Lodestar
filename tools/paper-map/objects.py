"""The game's object LOD (meshes\\terrain\\<world>\\objects\\<world>.<level>.<x>.<y>.bto) seen from straight above, as
a mask on a picture's square: the truth for a world with no LAND records whose only ground is placed objects
(Apocrypha's floating stacks of books, platforms and towers; its terrain LOD is a flat filler at -2048). worlds.py uses
it where a world asks for it ('objects' in its WORLDS entry).

The base game's archives only (Data\\*.bsa, as terrain.py reads only the plugins that make a world): the pictures ship
to everyone, so they follow the objects every player has, not a LOD generator's output.

  py -3 tools/paper-map/objects.py --world DLC2ApocryphaWorld [--size 2048] [--out mask.png]

Each BTO is a NIF (20.2.0.7, SSE) whose BSSubIndexTriShapes carry their place in the world in their own transform
(the chunk's south-west corner and a scale of 4 at level 4); their positions are floats, as all SSE geometry.
"""
import argparse
import re
import struct
import subprocess
from pathlib import Path

import cv2
import numpy as np
from PIL import Image

import gamefiles
import kit

SHAPES = ('BSTriShape', 'BSSubIndexTriShape', 'BSMeshLODTriShape')


def shapes(path):
    """[(positions (n, 3) in world units, triangles (m, 3) int32)] for each tri-shape of a BTO."""
    d = Path(path).read_bytes()
    o = d.index(b'\n') + 1 + 5
    _user, nb = struct.unpack_from('<II', d, o)
    o += 12
    for _ in range(3):                                  # author, process script, export script
        o += 1 + d[o]
    nt, = struct.unpack_from('<H', d, o)
    o += 2
    types = []
    for _ in range(nt):
        n, = struct.unpack_from('<I', d, o)
        types.append(d[o + 4:o + 4 + n].decode('latin1'))
        o += 4 + n
    bt = struct.unpack_from(f'<{nb}H', d, o)
    o += 2 * nb
    bs = struct.unpack_from(f'<{nb}I', d, o)
    o += 4 * nb
    ns, _ = struct.unpack_from('<II', d, o)
    o += 8
    for _ in range(ns):
        n, = struct.unpack_from('<I', d, o)
        o += 4 + n
    ng, = struct.unpack_from('<I', d, o)
    o += 4 + 4 * ng
    out = []
    for i in range(nb):
        q, o = o, o + bs[i]
        if types[bt[i]] not in SHAPES:
            continue
        _name, ne = struct.unpack_from('<iI', d, q)
        q += 8 + 4 * ne + 8                             # extra data refs, controller, flags
        tr = np.array(struct.unpack_from('<3f', d, q), np.float64)
        rot = np.array(struct.unpack_from('<9f', d, q + 12), np.float64).reshape(3, 3)
        sc, = struct.unpack_from('<f', d, q + 48)
        q += 52 + 4 + 16 + 12                           # collision, bounding sphere, skin/shader/alpha
        desc, = struct.unpack_from('<Q', d, q)
        ntri, nv = struct.unpack_from('<HH', d, q + 8)
        q += 16
        vs = (desc & 0xF) * 4
        raw = np.frombuffer(d, np.uint8, nv * vs, q).reshape(nv, vs)
        pos = raw[:, :12].copy().view(np.float32).reshape(nv, 3).astype(np.float64)
        tris = np.frombuffer(d, np.uint16, ntri * 3, q + nv * vs).reshape(ntri, 3).astype(np.int32)
        out.append(((pos @ rot.T) * sc + tr, tris))
    return out


def files(folder, level):
    """{name: path on disk} of the world's BTOs at a level, from the base game's archives (each archive holding some
    unpacked once, the whole folder at a time); a later archive's copy wins."""
    sub = f'meshes\\terrain\\{folder}\\objects'
    prefix = f'{sub}\\{folder}.{level}.'
    out = {}
    for archive in sorted(gamefiles.DATA.glob('*.bsa')):
        names = [n for n in gamefiles._listing(archive) if n.startswith(prefix) and n.endswith('.bto')]
        if not names:
            continue
        dest = gamefiles.CACHE / 'files' / re.sub(r'[^\w.-]', '_', archive.name)
        if not all((dest / n).exists() for n in names):
            subprocess.run([str(gamefiles.BSARCH), 'unpack', str(archive), str(dest), sub, '-q'], check=True, capture_output=True)
        for n in names:
            if (dest / n).exists():
                out[n.rsplit('\\', 1)[1]] = dest / n
    return out


def raster(w, S, level=4):
    """(mask, top): where the objects are seen from above on the picture's S x S pixels, and the height of the
    highest object there (NaN where there is none)."""
    west, south, east, north = kit.square(w)
    sx, sy = S / (east - west), S / (north - south)
    mask = np.zeros((S, S), np.uint8)
    top = np.full((S, S), -np.inf, np.float32)
    for name, path in sorted(files(w['folder'], level).items()):
        for pos, tris in shapes(path):
            px, py = (pos[:, 0] - west) * sx, (north - pos[:, 1]) * sy
            c0, r0 = max(int(px.min()) - 1, 0), max(int(py.min()) - 1, 0)
            c1, r1 = min(int(px.max()) + 2, S), min(int(py.max()) + 2, S)
            if c0 >= c1 or r0 >= r1:
                continue
            pts = np.round(np.stack([px - c0, py - r0], -1) * 16).astype(np.int32)
            # Each triangle drawn at its mean height; the highest wins where they overlap.
            z = pos[tris, 2].mean(1)
            layer = np.full((r1 - r0, c1 - c0), -np.inf, np.float32)
            for level_z in np.unique(np.round(z, -2)):           # heights to 100 units: one fill per height band
                sel = np.round(z, -2) == level_z
                band = np.zeros(layer.shape, np.uint8)
                cv2.fillPoly(band, list(pts[tris[sel]]), 1, cv2.LINE_8, 4)
                layer = np.where(band > 0, np.maximum(layer, level_z), layer)
            mask[r0:r1, c0:c1] |= (layer > -np.inf).astype(np.uint8)
            top[r0:r1, c0:c1] = np.maximum(top[r0:r1, c0:c1], layer)
    return mask > 0, np.where(np.isfinite(top), top, np.nan)


if __name__ == '__main__':
    import json
    ap = argparse.ArgumentParser()
    ap.add_argument('--world', default='DLC2ApocryphaWorld')
    ap.add_argument('--size', type=int, default=2048)
    ap.add_argument('--level', type=int, default=4)
    ap.add_argument('--out', default='objects.png')
    a = ap.parse_args()
    layout = json.loads((Path(__file__).resolve().parent / 'layout.json').read_text(encoding='utf-8'))
    w = next(x for x in layout['worlds'] if x['world'].lower() == a.world.lower())
    m, t = raster(w, a.size, a.level)
    Image.fromarray((m * 255).astype(np.uint8)).save(a.out)
    print(f'objects cover {m.mean():.2%} of the square; heights {np.nanmin(t):.0f} to {np.nanmax(t):.0f}')
