"""Writes the kit for painting Lodestar's own paper maps (docs/design/05-paper-map.md): for each worldspace in
tools/paper-map/layout.json, pictures that line up exactly with the square the map shows, so a new map can be
painted to fit the game's land and markers.

  <kit>\\BRIEF.md                    what to paint, the file rules, every worldspace's numbers
  <kit>\\layout.json                 the same numbers for a program
  <kit>\\<world>\\land.png            the game's own land seen from above (its terrain LOD), cropped to the picture
  <kit>\\<world>\\markers.png         land.png with every map marker, dotted and named
  <kit>\\<world>\\markers.csv         the markers: name, type, where on the picture (0 to 1 from the top left)
  <kit>\\<world>\\fwmf-current.png    the FWMF pack's picture in use today, for comparison only (another author's art)

Every image is north up and covers exactly the square the paper covers.

  py -3 tools/paper-map/kit.py [--out DIR] [--size 2048]
"""
import argparse
import csv
import json
import math
import re
import struct
import zlib
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

import gamefiles

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
TABLE = REPO / 'src' / 'surfaces' / 'map' / 'PaperTable.h'
CELL = 4096
CHUNK = 32 * CELL
Image.MAX_IMAGE_PIXELS = None

# RE::MARKER_TYPE, as src/surfaces/map/MarkerArt.h names Lodestar's icons for them.
TYPES = {
    1: 'city', 2: 'town', 3: 'settlement', 4: 'cave', 5: 'camp', 6: 'fort', 7: 'nordic ruin', 8: 'dwarven ruin',
    9: 'shipwreck', 10: 'grove', 11: 'landmark', 12: 'dragon lair', 13: 'farm', 14: 'wood mill', 15: 'mine',
    16: 'imperial camp', 17: 'stormcloak camp', 18: 'standing stone', 19: 'wheat mill', 20: 'smelter', 21: 'stable',
    22: 'imperial tower', 23: 'clearing', 24: 'pass', 25: 'altar', 26: 'rock', 27: 'lighthouse', 28: 'orc stronghold',
    29: 'giant camp', 30: 'shack', 31: 'nordic tower', 32: 'nordic dwelling', 33: 'dock', 34: 'daedric shrine',
    53: 'miraak temple', 54: 'raven rock', 55: 'all-maker stone', 56: 'telvanni tower', 57: 'sea route',
    58: 'sea route', 59: 'castle karstaag',
}
for t in range(35, 53):
    TYPES[t] = 'hold capital palace' if (t - 35) % 2 == 0 else 'hold capital'
MAJOR = {1, 2} | set(range(35, 53)) | {54}  # labelled in bold on markers.png


# -- where the picture lies ------------------------------------------------------------------------------------------

def square(w):
    """The paper's square in world units: (west, south, east, north)."""
    cx, cy = w['chunk'][0] * CELL + w['paper']['x'], w['chunk'][1] * CELL + w['paper']['y']
    h = w['paper']['half']
    return cx - h, cy - h, cx + h, cy + h


def to_picture(w, x, y):
    """A world position as a place on the picture, 0 to 1 from its top left."""
    west, south, east, north = square(w)
    return (x - west) / (east - west), (north - y) / (north - south)


def cameras():
    rows = re.findall(r'\{ "(\w+)", "[^"]*", Camera\{ (-?\d+), (-?\d+), (-?\d+), (-?\d+), ([\d.]+)f, ([\d.]+)f', TABLE.read_text(encoding='utf-8'))
    return {r[0]: {'nw': (int(r[1]), int(r[2])), 'se': (int(r[3]), int(r[4])), 'min': float(r[5]), 'max': float(r[6])} for r in rows}


def suggested_size(w, camera, paper_height):
    """Pixels per side for the picture: as sharp as Tamriel's at 8192 when the camera is as close as it goes."""
    side = 2 * w['paper']['half']
    nearest = camera['min'] - paper_height
    tamriel = 8192 / ((2 * 262000) / (270000 - 180000))
    return min(8192, max(2048, 2 ** math.ceil(math.log2(tamriel * side / nearest))))


# -- the game's land ---------------------------------------------------------------------------------------------------

def land(w, size):
    """The game's LOD 32 land textures stitched and cropped to the paper's square; None if none were found."""
    west, south, east, north = square(w)
    ox, oy = w['chunk'][0] * CELL, w['chunk'][1] * CELL  # the LOD grid runs through the paper's own chunk
    out = Image.new('RGBA', (size, size), (0, 0, 0, 0))
    scale = size / (east - west)  # pixels per world unit
    found, src = 0, gamefiles.source_of(w['world'])
    for gx in range(math.floor((west - ox) / CHUNK), math.ceil((east - ox) / CHUNK)):
        for gy in range(math.floor((south - oy) / CHUNK), math.ceil((north - oy) / CHUNK)):
            cx, cy = w['chunk'][0] + 32 * gx, w['chunk'][1] + 32 * gy
            dds = gamefiles.find(f'textures\\terrain\\{w["folder"]}\\{w["folder"]}.32.{cx}.{cy}.dds', src=src)
            if dds is None:
                continue
            png = gamefiles.CACHE / 'land' / w['folder'] / f'{cx}.{cy}.png'
            if not png.exists():
                gamefiles.to_png(dds, png)
            tile = Image.open(png).convert('RGBA')
            px = math.ceil(CHUNK * scale)
            tile = tile.resize((px, px), Image.LANCZOS)
            # The tile's top left is the chunk's north-west corner.
            left = round((cx * CELL - west) * scale)
            top = round((north - (cy * CELL + CHUNK)) * scale)
            out.alpha_composite(tile, (max(left, 0), max(top, 0)), (max(-left, 0), max(-top, 0)))
            found += 1
    return out if found else None


# -- the map markers ---------------------------------------------------------------------------------------------------

def _strings(plugin_name, src=gamefiles.NORDIC):
    """A localized plugin's .STRINGS table: id -> text."""
    path = gamefiles.find(f'strings\\{Path(plugin_name).stem.lower()}_english.strings', src=src)
    if path is None:
        return {}
    b = path.read_bytes()
    count, _ = struct.unpack_from('<II', b, 0)
    base = 8 + count * 8
    table = {}
    for i in range(count):
        sid, off = struct.unpack_from('<II', b, 8 + i * 8)
        end = b.index(b'\0', base + off)
        table[sid] = b[base + off:end].decode('utf-8', errors='replace')
    return table


def _fields(data):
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


def markers(world_names, src=gamefiles.NORDIC):
    """Every map marker in the given worldspaces, the winning copy of each in src's load order:
    {world: [(name, type, x, y)]}."""
    wanted = {n.lower() for n in world_names}
    worlds = {}   # (plugin, local id) -> editor ID, for every worldspace record seen
    refs = {}     # (plugin, local id) -> (world key, name, type, x, y) or None when deleted
    for name, path in gamefiles.plugins(src):
        if path is None:
            continue
        with path.open('rb') as f:
            head = f.read(24)
            size, flags = struct.unpack_from('<II', head, 4)
            header = f.read(size)
            masters = [v.rstrip(b'\0').decode('latin1').lower() for k, v in _fields(header) if k == b'MAST']
            localized = bool(flags & 0x80)
            me = name.lower()

            def owner(form):
                i = form >> 24
                return (masters[i] if i < len(masters) else me), form & 0xFFFFFF

            while True:
                g = f.read(24)
                if len(g) < 24:
                    break
                gsize, label = struct.unpack_from('<I4s', g, 4)
                if label != b'WRLD':
                    f.seek(gsize - 24, 1)
                    continue
                block = f.read(gsize - 24)
                strings = None

                def walk(off, end, world):
                    nonlocal strings
                    while off < end:
                        kind = block[off:off + 4]
                        size = struct.unpack_from('<I', block, off + 4)[0]
                        if kind == b'GRUP':
                            glabel, gtype = struct.unpack_from('<II', block, off + 8)
                            walk(off + 24, off + size, owner(glabel) if gtype == 1 else world)
                            off += size
                            continue
                        rflags, form = struct.unpack_from('<II', block, off + 8)
                        data = block[off + 24:off + 24 + size]
                        off += 24 + size
                        if kind == b'WRLD':
                            if rflags & 0x40000:
                                data = zlib.decompress(data[4:])
                            edid = dict(_fields(data)).get(b'EDID', b'').rstrip(b'\0').decode('latin1')
                            worlds[owner(form)] = edid
                            continue
                        if kind != b'REFR' or world is None:
                            continue
                        if rflags & 0x40000:
                            data = zlib.decompress(data[4:])
                        key = owner(form)
                        if rflags & 0x20:
                            if key in refs:
                                refs[key] = None
                            continue
                        if b'XMRK' not in data:
                            if key in refs:  # an override that drops the marker
                                refs[key] = None
                            continue
                        fields = list(_fields(data))
                        d = dict(fields)
                        if b'XMRK' not in d or b'DATA' not in d:
                            continue
                        x, y = struct.unpack_from('<ff', d[b'DATA'], 0)
                        full = d.get(b'FULL', b'')
                        if localized and len(full) == 4:
                            if strings is None:
                                strings = _strings(name, src)
                            label_text = strings.get(struct.unpack('<I', full)[0], '')
                        else:
                            label_text = full.rstrip(b'\0').decode('utf-8', errors='replace')
                        kind_n = d[b'TNAM'][0] if b'TNAM' in d else 0
                        refs[key] = (world, label_text, kind_n, x, y)

                walk(0, len(block), None)
                break
    out = {}
    for value in refs.values():
        if value is None:
            continue
        world, label_text, kind_n, x, y = value
        edid = worlds.get(world, '')
        if edid.lower() in wanted:
            out.setdefault(edid.lower(), []).append((label_text, kind_n, x, y))
    return out


def draw_markers(w, base, found, size):
    img = base.copy() if base else Image.new('RGBA', (size, size), (60, 60, 60, 255))
    shade = Image.new('RGBA', img.size, (0, 0, 0, 90))
    img = Image.alpha_composite(img, shade)
    d = ImageDraw.Draw(img)
    try:
        small, bold = ImageFont.truetype('arial.ttf', max(10, size // 170)), ImageFont.truetype('arialbd.ttf', max(13, size // 110))
    except OSError:
        small = bold = ImageFont.load_default()
    for name, kind, x, y in sorted(found, key=lambda m: m[1] in MAJOR):
        u, v = to_picture(w, x, y)
        if not (0 <= u <= 1 and 0 <= v <= 1):
            continue
        px, py = u * size, v * size
        major = kind in MAJOR
        r = size // 300 + (3 if major else 1)
        d.ellipse((px - r, py - r, px + r, py + r), fill=(255, 210, 90) if major else (255, 255, 255), outline=(0, 0, 0))
        if name:
            d.text((px + r + 2, py - r - 2), name, font=bold if major else small, fill=(255, 230, 150) if major else (235, 235, 235),
                   stroke_width=2, stroke_fill=(0, 0, 0))
    return img


# -- the brief ---------------------------------------------------------------------------------------------------------

BRIEF = """# Lodestar paper maps: the brief

Lodestar shows the world map as a paper map lying flat, with the camera looking straight down on it. These are the
pictures for it, one per worldspace, plus the background beyond the paper's edge. This folder was written by
`tools/paper-map/kit.py` in the Lodestar repository; its numbers come from `tools/paper-map/layout.json`.

## What to deliver

For each worldspace below, in a folder named after it (the **folder** column):

- `paper.png`: the map. **Square**, the suggested size or larger (a power of two: 2048, 4096 or 8192), RGBA.
- Optionally `back.png`: what lies beyond the paper's edge (a tabletop, cloth, dark wood). One `back.png` at the
  top of the delivery serves every worldspace that has none of its own. Square, 4096 is plenty: it fills a square
  {back_note}.

`tools/paper-map/build.py --pictures <delivery folder>` turns them into the game's files (BC1 DDS with mipmaps).

## The rules a picture must keep

1. **North is up**, east is right. The picture's edges are exactly the square in `land.png`; nothing may be shifted
   or rescaled, or the markers will not sit on their places. Paint over `land.png` (or trace it): coasts, lakes,
   rivers and mountains are where the game has them.
2. **The markers are drawn by the game**, on top of the paper, where `markers.png` shows them. Do not paint marker
   icons. Painted place names are welcome and should sit beside the dot, not under it. `markers.csv` has each
   marker's place on the picture (u from the left, v from the top, 0 to 1).
3. **Transparency** is a cut, not a blend: the game shows a pixel when its alpha is above half, and the back shows
   through where it is not. Use it for torn or burnt edges. No soft shadows in alpha; paint them in colour.
4. **Light**: the paper is lit only by itself (a little darker than the picture: 78%) and the camera sees it from
   straight above, so paint it as it should look, with no lighting baked in from one side.
5. The camera can pan to the paper's edges and zooms from the **nearest** to the **farthest** height in the table
   (heights above the paper). At the nearest, about one picture pixel per screen pixel at the suggested size. Small
   text vanishes at the farthest.
6. The area the player can travel is roughly the camera's range (**cells**, NW and SE corners) in the table; the
   rest of the square can be sea, wilderness or decoration.

## What is in each worldspace's folder

- `land.png`: the game's land seen from above (its far-distance terrain), cropped to the picture's square, north up.
  Transparent where the game has no land there.
- `markers.png`: the same with every map marker. Gold dots are cities and towns.
- `markers.csv`: the markers as numbers.
- `fwmf-current.png` (where there is one): the picture Flat World Map Framework's map pack shows today. **Another author's art: for
  comparison only**, never to copy or trace.

## The worldspaces

| Worldspace | Folder | Square (world units, W S E N) | Paper side | Cells it spans | Camera range (cells) | Camera height above paper | Suggested size | Markers |
|---|---|---|---|---|---|---|---|---|
{rows}
"""


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--out', type=Path, default=REPO / 'build' / 'paper-map' / 'kit')
    ap.add_argument('--size', type=int, default=2048, help='pixels per side of the kit\'s images')
    args = ap.parse_args()

    layout = json.loads((HERE / 'layout.json').read_text(encoding='utf-8'))
    cams = cameras()
    print('reading map markers from the profile\'s plugins...')
    by_source = {}  # each worldspace's markers from the mod list that has it (gamefiles.source_of)
    for w in layout['worlds']:
        by_source.setdefault(gamefiles.source_of(w['world']), []).append(w['world'])
    all_markers = {}
    for src, names in by_source.items():
        all_markers.update(markers(names, src))
    args.out.mkdir(parents=True, exist_ok=True)
    (args.out / 'layout.json').write_text(json.dumps(layout, indent=2) + '\n', encoding='utf-8')

    rows, back_sizes = [], []
    for w in layout['worlds']:
        folder = args.out / w['folder']
        folder.mkdir(exist_ok=True)
        size = args.size
        base = land(w, size)
        if base:
            base.save(folder / 'land.png')
        found = all_markers.get(w['world'].lower(), [])
        draw_markers(w, base, found, size).convert('RGB').save(folder / 'markers.png')
        on_paper = 0
        with (folder / 'markers.csv').open('w', newline='', encoding='utf-8') as f:
            out = csv.writer(f)
            out.writerow(['name', 'type', 'u', 'v', 'world_x', 'world_y'])
            for name, kind, x, y in sorted(found, key=lambda m: (m[0] == '', m[0])):
                u, v = to_picture(w, x, y)
                if 0 <= u <= 1 and 0 <= v <= 1:
                    on_paper += 1
                    out.writerow([name, TYPES.get(kind, f'type {kind}'), f'{u:.5f}', f'{v:.5f}', round(x), round(y)])
        pack = gamefiles.MODS / w['pack'] / w['packPicture']
        if pack.exists():  # Nordic Souls' packs only: the packs only Lumina has are measured, never shown
            current = gamefiles.CACHE / 'current' / f'{w["folder"]}.png'
            if not current.exists():
                gamefiles.to_png(pack, current)
            Image.open(current).convert('RGB').resize((size, size), Image.LANCZOS).save(folder / 'fwmf-current.png')

        west, south, east, north = square(w)
        cam = cams.get(w['world'])
        side = 2 * w['paper']['half']
        back_sizes.append(2 * w['back']['half'] / side)
        rng = f'NW {cam["nw"][0]},{cam["nw"][1]} to SE {cam["se"][0]},{cam["se"][1]}' if cam else 'game\'s own'
        heights = f'{cam["min"] - layout["paperHeight"]:,.0f} to {cam["max"] - layout["paperHeight"]:,.0f}' if cam else 'game\'s own'
        suggested = suggested_size(w, cam, layout['paperHeight']) if cam else 4096
        cells = f'{west / CELL:.1f} to {east / CELL:.1f} (x), {south / CELL:.1f} to {north / CELL:.1f} (y)'
        rows.append(f'| {w["world"]} | `{w["folder"]}` | {west:,.0f} {south:,.0f} {east:,.0f} {north:,.0f} | {side:,.0f} '
                    f'({side / CELL:.1f} cells) | {cells} | {rng} | {heights} | {suggested} | {on_paper} |')
        print(f'{w["world"]:22} land {"yes" if base else "NONE"}  markers {on_paper:4} on the paper  suggested {suggested}')

    back_note = f'{min(back_sizes):.1f} to {max(back_sizes):.1f} times the paper\'s side, centred near the paper, ' \
                'so only its middle part is ever near the camera'
    (args.out / 'BRIEF.md').write_text(BRIEF.format(rows='\n'.join(rows), back_note=back_note), encoding='utf-8')
    print(f'-> {args.out}')


if __name__ == '__main__':
    main()
