"""The game's terrain LOD (meshes\\terrain\\<world>\\<world>.<level>.<x>.<y>.btr) as heights and water levels on a
picture's square, for a world whose LAND records cover only part of it (Beyond Skyrim's BSHeartland: the playable
County Bruma has LAND, the rest of Cyrodiil around it is LOD only). worlds.py uses it where a world asks for it
('lod' in its WORLDS entry), and only where the LAND records have nothing.

Each BTR is a NIF (20.2.0.7, SSE) holding a 'land' BSTriShape (the terrain) and, where the chunk has water, a 'WATER'
one (flat quads at each water's height), both in the chunk's own units from its south-west corner.
"""
import struct

import cv2
import numpy as np

import gamefiles
import kit

CELL = 4096


def read_btr(path):
    """[('land' or 'water', positions (n, 3) in chunk units, triangles (m, 3) int32)] for each BSTriShape."""
    d = Path_bytes(path)
    o = d.index(b'\n') + 1
    o += 5
    _user, nblocks = struct.unpack_from('<II', d, o)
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
    bt = struct.unpack_from(f'<{nblocks}H', d, o)
    o += 2 * nblocks
    bs = struct.unpack_from(f'<{nblocks}I', d, o)
    o += 4 * nblocks
    ns, _ = struct.unpack_from('<II', d, o)
    o += 8
    strs = []
    for _ in range(ns):
        n, = struct.unpack_from('<I', d, o)
        strs.append(d[o + 4:o + 4 + n].decode('latin1'))
        o += 4 + n
    ng, = struct.unpack_from('<I', d, o)
    o += 4 + 4 * ng
    out = []
    for i in range(nblocks):
        q, o = o, o + bs[i]
        if types[bt[i]] != 'BSTriShape':
            continue
        name, ne = struct.unpack_from('<iI', d, q)
        q += 8 + 4 * ne + 4 + 4                          # extra data refs, controller, flags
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
        # The terrain has texture coordinates; the water (flat quads, under the 'WATER' node) has positions only.
        kind = 'land' if (desc >> 44) & 0x2 else 'water'
        out.append((kind, (pos @ rot.T) * sc + tr, tris))
    return out


def Path_bytes(path):
    with open(path, 'rb') as f:
        return f.read()


def chunks(folder, level):
    """{(x, y): path} of the world's BTRs at a LOD level, loose files over archives as in the game."""
    prefix = f'meshes\\terrain\\{folder}\\{folder}.{level}.'
    names = set()
    for archive in gamefiles.archives():
        names |= {n for n in gamefiles._listing(archive) if n.startswith(prefix) and n.endswith('.btr')}
    for mod in gamefiles.enabled_mods():
        if gamefiles.PAPER.search(mod.name):
            continue
        base = mod / 'meshes' / 'terrain'
        if base.is_dir():
            for sub in base.iterdir():
                if sub.name.lower() == folder and sub.is_dir():
                    names |= {f'meshes\\terrain\\{folder}\\{p.name.lower()}' for p in sub.glob('*.btr')
                              if p.name.lower().startswith(f'{folder}.{level}.')}
    out = {}
    for n in names:
        x, y = (int(v) for v in n[len(prefix):-4].split('.'))
        out[(x, y)] = n
    return out


def raster(w, S, level=32):
    """(height, water level) on the picture's S x S pixels from the LOD at `level`; NaN where it has none. The
    hairline gaps the rasteriser leaves along chunk edges are filled from their neighbours."""
    west, south, east, north = kit.square(w)
    sx, sy = S / (east - west), S / (north - south)
    height = np.full((S, S), np.nan, np.float32)
    water = np.full((S, S), np.nan, np.float32)
    for (cx, cy), rel in sorted(chunks(w['folder'], level).items()):
        ox, oy = cx * CELL, cy * CELL
        if ox > east or oy > north or ox + level * CELL < west or oy + level * CELL < south:
            continue
        path = gamefiles.find(rel)
        if path is None:
            continue
        for kind, pos, tris in read_btr(path):
            px = (ox + pos[:, 0] - west) * sx
            py = (north - (oy + pos[:, 1])) * sy
            c0, r0 = max(int(px.min()) - 1, 0), max(int(py.min()) - 1, 0)
            c1, r1 = min(int(px.max()) + 2, S), min(int(py.max()) + 2, S)
            if c0 >= c1 or r0 >= r1:
                continue
            ids = np.zeros((r1 - r0, c1 - c0), np.int32)
            pts = np.round((np.stack([px - c0, py - r0], -1) - 0.5) * 16).astype(np.int32)   # pixel centres
            e1, e2 = pos[tris[:, 1], :2] - pos[tris[:, 0], :2], pos[tris[:, 2], :2] - pos[tris[:, 0], :2]
            flat = np.abs(e1[:, 0] * e2[:, 1] - e1[:, 1] * e2[:, 0]) > 1.0   # the skirts hanging down the chunk's
            for k in np.nonzero(flat)[0]:                                     # edges stand on end: left out
                cv2.fillConvexPoly(ids, pts[tris[k]], int(k) + 1, cv2.LINE_8, 4)
            hit = ids > 0
            if not hit.any():
                continue
            t = tris[ids[hit] - 1]
            yy, xx = np.nonzero(hit)
            x, y = xx + c0 + 0.5, yy + r0 + 0.5
            (x0, y0), (x1, y1), (x2, y2) = [(px[t[:, j]], py[t[:, j]]) for j in range(3)]
            den = (y1 - y2) * (x0 - x2) + (x2 - x1) * (y0 - y2)
            den = np.where(np.abs(den) < 1e-9, 1e-9, den)
            a = np.clip(((y1 - y2) * (x - x2) + (x2 - x1) * (y - y2)) / den, 0, 1)
            b = np.clip(((y2 - y0) * (x - x2) + (x0 - x2) * (y - y2)) / den, 0, 1)
            c = np.clip(1 - a - b, 0, 1)
            z = (a * pos[t[:, 0], 2] + b * pos[t[:, 1], 2] + c * pos[t[:, 2], 2]) / np.maximum(a + b + c, 1e-6)
            (water if kind == 'water' else height)[yy + r0, xx + c0] = z
    for m in (height, water):
        for _ in range(3):                                      # gaps of a pixel or two: their neighbours' mean
            ok = np.isfinite(m).astype(np.float32)
            num = cv2.blur(np.nan_to_num(m), (3, 3))
            den = cv2.blur(ok, (3, 3))
            gap = ~np.isfinite(m) & (den > 0.6)          # inside, not at an edge
            m[gap] = (num / np.maximum(den, 1e-6))[gap]
    return height, water


_cache = {}


def over(w, t, S, heights_on):
    """worlds.heights_on's (height, level) on S x S pixels with every pixel its LAND records do not wholly cover
    taken from the LOD instead (NaN height where the LOD has nothing either), and that mask of covered pixels."""
    height, level = heights_on(w, t, S)
    ones = dict(t)
    ones['height'] = np.where(np.isfinite(t['height']), 0, np.nan).astype(np.float32)
    known = heights_on(w, ones, S)[0] > -1                      # all four samples about the pixel are land
    R = min(S, 4096)
    if R not in _cache:
        _cache[R] = raster(w, R)
    lh, ll = _cache[R]
    if R != S:
        lh = cv2.resize(lh, (S, S), interpolation=cv2.INTER_LINEAR)
        ll = cv2.resize(ll, (S, S), interpolation=cv2.INTER_NEAREST)
    height = np.where(known, height, lh)
    level = np.where(known, level, ll)
    return height, level, known


def faint(img, known, height, paper=(236, 226, 200), amount=0.38):
    """The plain guide (G x G x 3 float) with the LOD-only country washed paler toward the paper, and plain paper
    where there is no land at all, so the model paints the playable land brightest."""
    a = cv2.GaussianBlur((~known).astype(np.float32), (0, 0), 36) * amount
    none = cv2.GaussianBlur((~np.isfinite(height)).astype(np.float32), (0, 0), 4)
    a = np.maximum(a, none)[..., None]
    return img * (1 - a) + np.array(paper, np.float32) * a


def clean(wet, cell_px, known):
    """wet without the lone water squares of exactly one LOD cell (a water quad over a cell whose LOD ground lies below
    it, with no water around it: artifacts of the LOD, not lakes), and, beyond the LAND records (outside `known`),
    with the LOD's angular shores rounded (its water is drawn in coarse flat quads)."""
    n, lab, st, _ = cv2.connectedComponentsWithStats(wet.astype(np.uint8), connectivity=8)
    for i in range(1, n):
        x, y, w, h, a = st[i]
        if a > 0.95 * w * h and abs(w - cell_px) < 4 and abs(h - cell_px) < 4:
            wet[y:y + h, x:x + w] &= lab[y:y + h, x:x + w] != i
    del lab
    r = max(1.0, wet.shape[0] / 2048)
    round_ = cv2.GaussianBlur(wet.astype(np.float32), (0, 0), 1.5 * r) > 0.5
    return np.where(known, wet, round_)
