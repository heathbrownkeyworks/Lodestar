"""Reads a worldspace's land from the base game's plugins, for drawing a paper map's guide (guide.py, worlds.py):
every exterior cell's heights (LAND VHGT), its water height, and the hold its location belongs to.

  py -3 tools/paper-map/terrain.py [--world Tamriel]      -> %TEMP%\\lodestar-paper-map\\terrain\\<world>.npz

The base game only (Skyrim.esm, Update.esm and the three DLCs), and for a mod's worldspace (Wyrmstooth's, say) the
plugin that makes it, never the patches over it: the pictures ship to everyone, so they follow the land every
player of that mod has. The file holds, for the cells x0..x1 by y0..y1:

  height   (rows, cols) float32, 32 samples per cell, row 0 the NORTH edge; NaN where the game has no land
  water    (cells y, cells x) float32, each cell's water height; NaN where the cell has no water
  hold     (cells y, cells x) int8, an index into `holds`, -1 where the cell's location is in no hold
  holds    the hold locations' editor IDs
  roads    (n, 2) float32, the world x and y of every piece of road (the game's roads are placed stone pieces)
  x0, y0   the south-west cell
"""
import argparse
import struct
import zlib
from pathlib import Path

import numpy as np

import gamefiles

BASE = ['skyrim.esm', 'update.esm', 'dawnguard.esm', 'hearthfires.esm', 'dragonborn.esm']
NO_WATER = 3.4e38


def fields(data):
    off, big = 0, None
    while off < len(data):
        name, size = data[off:off + 4], struct.unpack_from('<H', data, off + 4)[0]
        off += 6
        if name == b'XXXX':
            big = struct.unpack_from('<I', data, off)[0]
            off += size
            continue
        if big is not None:
            size, big = big, None
        yield name, data[off:off + size]
        off += size


def body(block, off, size, flags):
    data = block[off + 24:off + 24 + size]
    return zlib.decompress(data[4:]) if flags & 0x40000 else data


def records(f, end):
    """The top-level records and groups of a plugin from f's place to `end`: (24-byte header, whole size, offset)."""
    while f.tell() < end:
        at = f.tell()
        head = f.read(24)
        if len(head) < 24:
            return
        size = struct.unpack_from('<I', head, 4)[0]
        whole = size if head[:4] == b'GRUP' else size + 24
        yield head, whole, at
        f.seek(at + whole)


def makers(world_name):
    """The plugins outside the base game that make the worldspace (not those that only change it): [(name, path)],
    from the mod list that has it (gamefiles.source_of: Lumina for The Frozen Heart's ksws07World)."""
    wanted, found = world_name.lower().encode(), []
    for name, path in gamefiles.plugins(gamefiles.source_of(world_name)):
        if path is None or name.lower() in BASE:
            continue
        with path.open('rb') as f:
            size = struct.unpack_from('<I', f.read(24), 4)[0]
            masters = sum(1 for k, _ in fields(f.read(size)) if k == b'MAST')
            for g, whole, at in records(f, path.stat().st_size):
                if g[:4] != b'GRUP' or g[8:12] != b'WRLD':
                    continue
                f.seek(at + 24)
                for r, _, _ in records(f, at + whole):  # the worlds themselves; their children's groups are skipped
                    if r[:4] != b'WRLD' or struct.unpack_from('<I', r, 12)[0] >> 24 != masters:
                        continue
                    here = f.tell()
                    data = f.read(struct.unpack_from('<I', r, 4)[0])
                    f.seek(here)
                    data = zlib.decompress(data[4:]) if struct.unpack_from('<I', r, 8)[0] & 0x40000 else data
                    if dict(fields(data)).get(b'EDID', b'').rstrip(b'\0').lower() == wanted:
                        found.append((name, path))
                break
    return found


def read(world_name, extra=()):
    """The land, from the base game's plugins and then `extra` ([(name, path)] in load order)."""
    wanted = world_name.lower()
    locations = {}  # (plugin, id) -> (editor ID, parent)
    cells = {}      # (x, y) -> {'water': float or None, 'location': key or None, 'heights': 33x33 or None}
    road_pieces = set()  # the statics named Road...
    roads = {}      # (plugin, id) of a placed piece -> (x, y), or None when a later plugin takes it away
    default_water = -14000.0
    def base_path(name):
        path = gamefiles.DATA / name
        return path if path.exists() else next((p for n, p in gamefiles.plugins() if n.lower() == name and p), None)
    for name, path in [(n, base_path(n)) for n in BASE] + list(extra):
        if path is None:
            continue
        with path.open('rb') as f:
            head = f.read(24)
            size = struct.unpack_from('<I', head, 4)[0]
            masters = [v.rstrip(b'\0').decode('latin1').lower() for k, v in fields(f.read(size)) if k == b'MAST']

            def owner(form):
                i = form >> 24
                return (masters[i] if i < len(masters) else name), form & 0xFFFFFF

            while True:
                g = f.read(24)
                if len(g) < 24:
                    break
                gsize, label = struct.unpack_from('<I4s', g, 4)
                if label not in (b'WRLD', b'LCTN', b'STAT'):
                    f.seek(gsize - 24, 1)
                    continue
                block = f.read(gsize - 24)
                if label == b'LCTN':
                    off = 0
                    while off < len(block):
                        size, flags, form = struct.unpack_from('<III', block, off + 4)
                        d = dict(fields(body(block, off, size, flags)))
                        parent = owner(struct.unpack('<I', d[b'PNAM'])[0]) if b'PNAM' in d else None
                        locations[owner(form)] = (d.get(b'EDID', b'').rstrip(b'\0').decode('latin1'), parent)
                        off += 24 + size
                    continue
                if label == b'STAT':
                    off = 0
                    while off < len(block):
                        size, flags, form = struct.unpack_from('<III', block, off + 4)
                        edid = next((v for k, v in fields(body(block, off, size, flags)) if k == b'EDID'), b'')
                        if edid.lower().startswith(b'road'):
                            road_pieces.add(owner(form))
                        off += 24 + size
                    continue

                state = {'world': False, 'cell': None}

                def walk(off, end):
                    nonlocal default_water
                    while off < end:
                        kind = block[off:off + 4]
                        size = struct.unpack_from('<I', block, off + 4)[0]
                        if kind == b'GRUP':
                            gtype = struct.unpack_from('<I', block, off + 12)[0]
                            if gtype != 1 or state['world']:  # a world's children only when the world is the wanted one
                                walk(off + 24, off + size)
                            off += size
                            continue
                        flags, form = struct.unpack_from('<II', block, off + 8)
                        if kind == b'WRLD':
                            d = dict(fields(body(block, off, size, flags)))
                            state['world'] = d.get(b'EDID', b'').rstrip(b'\0').decode('latin1').lower() == wanted
                            if state['world'] and b'DNAM' in d:
                                default_water = struct.unpack_from('<ff', d[b'DNAM'])[1]
                        elif kind == b'CELL':
                            d = dict(fields(body(block, off, size, flags)))
                            state['cell'] = None
                            if b'XCLC' in d:
                                x, y = struct.unpack_from('<ii', d[b'XCLC'])
                                cell = cells.setdefault((x, y), {'water': None, 'location': None, 'heights': None})
                                has_water = bool(d.get(b'DATA', b'\0')[0] & 0x02)
                                if has_water:
                                    level = struct.unpack('<f', d[b'XCLW'])[0] if b'XCLW' in d else NO_WATER
                                    cell['water'] = None if abs(level) > 1e6 else level  # beyond that: the worldspace's default
                                    cell['has_water'] = True
                                else:
                                    cell['has_water'] = False
                                if b'XLCN' in d:
                                    cell['location'] = owner(struct.unpack('<I', d[b'XLCN'])[0])
                                state['cell'] = cell
                        elif kind == b'LAND' and state['cell'] is not None:
                            d = dict(fields(body(block, off, size, flags)))
                            if b'VHGT' in d:
                                base = struct.unpack_from('<f', d[b'VHGT'])[0] * 8
                                grad = np.frombuffer(d[b'VHGT'], dtype=np.int8, count=1089, offset=4).reshape(33, 33).astype(np.float32) * 8
                                rows = base + np.cumsum(grad[:, 0])           # each row starts from the one south of it
                                grad[:, 0] = 0
                                state['cell']['heights'] = rows[:, None] + np.cumsum(grad, axis=1)
                        elif kind == b'REFR' and state['world'] and not flags & 0x40000:
                            at = block.find(b'NAME' + bytes((4, 0)), off + 24, off + 24 + size)
                            if at >= 0 and owner(struct.unpack_from('<I', block, at + 6)[0]) in road_pieces:
                                d = dict(fields(block[off + 24:off + 24 + size]))
                                roads[owner(form)] = None if flags & 0x20 or b'DATA' not in d else struct.unpack_from('<ff', d[b'DATA'])
                            elif owner(form) in roads:
                                roads[owner(form)] = None
                        off += 24 + size

                walk(0, len(block))

    def hold_of(key):
        seen = set()
        while key and key not in seen:
            seen.add(key)
            edid, parent = locations.get(key, ('', None))
            if edid.endswith('HoldLocation'):  # not WinterholdLocation, the town
                return edid
            key = parent
        return None

    land = [k for k, c in cells.items() if c['heights'] is not None]
    x0, x1 = min(k[0] for k in land), max(k[0] for k in land)
    y0, y1 = min(k[1] for k in land), max(k[1] for k in land)
    nx, ny = x1 - x0 + 1, y1 - y0 + 1
    height = np.full((ny * 32, nx * 32), np.nan, dtype=np.float32)
    water = np.full((ny, nx), np.nan, dtype=np.float32)
    hold = np.full((ny, nx), -1, dtype=np.int8)
    holds = sorted({h for h in (hold_of(c['location']) for c in cells.values()) if h})
    for (x, y), c in cells.items():
        if not (x0 <= x <= x1 and y0 <= y <= y1):
            continue
        col, row = x - x0, y1 - y  # row 0 is the north edge
        if c['heights'] is not None:
            height[row * 32:row * 32 + 32, col * 32:col * 32 + 32] = c['heights'][:32, :32][::-1]
        if c.get('has_water'):
            water[row, col] = default_water if c['water'] is None else c['water']
        h = hold_of(c['location'])
        if h:
            hold[row, col] = holds.index(h)
    return {'height': height, 'water': water, 'hold': hold, 'holds': np.array(holds), 'x0': x0, 'y0': y0,
            'roads': np.array([v for v in roads.values() if v is not None], np.float32).reshape(-1, 2)}


def load(world_name):
    path = gamefiles.CACHE / 'terrain' / f'{world_name.lower()}.npz'
    if not path.exists():
        path.parent.mkdir(parents=True, exist_ok=True)
        np.savez_compressed(path, **read(world_name, [] if world_name.lower() == 'tamriel' else makers(world_name)))
    return np.load(path)


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('--world', default='Tamriel')
    t = load(ap.parse_args().world)
    h = t['height']
    print(f'cells from {t["x0"]},{t["y0"]}: {h.shape[1] // 32} by {h.shape[0] // 32}; land in {np.isfinite(h).mean():.0%}; '
          f'heights {np.nanmin(h):.0f} to {np.nanmax(h):.0f}')
    print('water heights:', sorted({float(v) for v in t['water'][np.isfinite(t['water'])]})[:12], '...')
    for i, name in enumerate(t['holds']):
        print(f'  {name}: {(t["hold"] == i).sum()} cells')
    print(f'  no hold: {(t["hold"] < 0).sum()} cells')
    print(f'{len(t["roads"])} pieces of road')
