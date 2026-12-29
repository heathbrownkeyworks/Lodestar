"""Draws the guide a paper map is painted over (docs/design/05-paper-map.md): the game's land in the kit's square,
with the water, the hold borders and the main names drawn plainly, so a painter (a person or an image model)
keeps every coast, lake and river where the game has it.

  py -3 tools/paper-map/guide.py [--size 4096]        -> build/paper-map/guide/tamriel/
      guide.png      the picture to paint over: relief, water, roads, hold borders, names
      plain.png      the land and water alone
      water.png      white where the game has water (sea, lakes, rivers)
      holds.png      each hold's land in its own grey (index * 25 + 25), black outside Skyrim
      roads.png      white along the game's roads

Tamriel only for now: it is the one worldspace with holds. The heights and water come from terrain.py (the base
game's plugins), the colours from the kit's land.png.
"""
import argparse
import csv
import json
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

import kit
import terrain

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
KIT = REPO / 'build' / 'paper-map' / 'kit'
CELL = 4096

# Each hold's name and where it is written (u, v on the picture), clear of its capital's name.
HOLD_NAMES = {
    'EastmarchHoldLocation': ('EASTMARCH', 0.79, 0.512), 'FalkreathHoldLocation': ('FALKREATH HOLD', 0.435, 0.625),
    'HaafingarHoldLocation': ('HAAFINGAR', 0.29, 0.272), 'HjaalmarchHoldLocation': ('HJAALMARCH', 0.395, 0.412),
    'PaleHoldLocation': ('THE PALE', 0.565, 0.385), 'ReachHoldLocation': ('THE REACH', 0.215, 0.462),
    'RiftHoldLocation': ('THE RIFT', 0.765, 0.652), 'WhiterunHoldLocation': ('WHITERUN HOLD', 0.50, 0.468),
    'WinterholdHoldLocation': ('WINTERHOLD', 0.70, 0.365),
}
# The five walled cities' markers are in their own worldspaces (WhiterunWorld and so on), which share Tamriel's
# positions; the other capitals come from the kit's markers.csv.
CITIES = {'Solitude': (-64943, 104648), 'Whiterun': (19855, -7423), 'Windhelm': (135137, 35265), 'Markarth': (-174024, 5255),
          'Riften': (173415, -96600)}
CAPITALS = ['Dawnstar', 'Falkreath', 'Morthal', 'Winterhold']
BEYOND = {'SEA OF GHOSTS': (0.47, 0.105), 'HIGH ROCK': (0.06, 0.40), 'HAMMERFELL': (0.13, 0.69), 'CYRODIIL': (0.52, 0.80),
          'MORROWIND': (0.945, 0.56)}  # (u, v) on the picture
FEATURES = {'Lake Ilinalta': (0.455, 0.588), 'Lake Honrich': (0.80, 0.70), 'Throat of the World': (0.665, 0.588)}


def blur(a, sigma):
    r = int(sigma * 3)
    k = np.exp(-0.5 * (np.arange(-r, r + 1) / sigma) ** 2)
    k /= k.sum()
    a = np.apply_along_axis(lambda v: np.convolve(np.pad(v, r, mode='edge'), k, mode='valid'), 0, a)
    return np.apply_along_axis(lambda v: np.convolve(np.pad(v, r, mode='edge'), k, mode='valid'), 1, a)


def hold_cells(hold):
    """Every cell's hold: the hold of the nearest cell whose location names one, and whether the cell is in Skyrim
    at all (within 5 cells of such a cell). A scrap of one hold cut off inside another (a stray location) joins
    the hold around it."""
    ys, xs = np.nonzero(hold >= 0)
    gy, gx = np.mgrid[0:hold.shape[0], 0:hold.shape[1]]
    d = (gy[..., None] - ys) ** 2 + (gx[..., None] - xs) ** 2
    nearest = hold[ys, xs][d.argmin(-1)]
    inside = d.min(-1) <= 25
    inside[(gy < hold.shape[0] // 3) & (gx > hold.shape[1] // 8)] = True  # the islands of the Sea of Ghosts are Skyrim's
    seen = np.zeros(hold.shape, bool)
    for start in zip(*np.nonzero(inside)):
        if seen[start]:
            continue
        seen[start] = True
        patch, around, queue = [start], [], [start]
        while queue:
            y, x = queue.pop()
            for n in ((y - 1, x), (y + 1, x), (y, x - 1), (y, x + 1)):
                if not (0 <= n[0] < hold.shape[0] and 0 <= n[1] < hold.shape[1]) or not inside[n]:
                    continue
                if nearest[n] != nearest[start]:
                    around.append(nearest[n])
                elif not seen[n]:
                    seen[n] = True
                    patch.append(n)
                    queue.append(n)
        if len(patch) < 60 and around:
            nearest[tuple(np.array(patch).T)] = np.bincount(around).argmax()
    return nearest, inside


def tamriel():
    layout = json.loads((HERE / 'layout.json').read_text(encoding='utf-8'))
    return next(x for x in layout['worlds'] if x['world'] == 'Tamriel')


def survey(S):
    """The game's Tamriel on the picture's square at S pixels a side: `height`, `wet` (any water), `sea`, `known`
    (False past the game's land) and `holds` (each pixel's hold as an index into `names`; -1 for the sea and for
    the land beyond Skyrim), with `roads` (world x, y of each piece)."""
    w = tamriel()
    west, south, east, north = kit.square(w)
    t = terrain.load('Tamriel')
    h, x0, y0 = t['height'], int(t['x0']), int(t['y0'])
    top = (y0 + h.shape[0] // 32) * CELL  # the grid's north edge in world units

    # Each picture pixel's sample in the height grid (128 units apart; the picture's pixels are 128 at 4096).
    xs = west + (np.arange(S) + 0.5) * (east - west) / S
    ys = north - (np.arange(S) + 0.5) * (north - south) / S
    col, row = np.floor((xs - x0 * CELL) / 128).astype(int), np.floor((top - ys) / 128).astype(int)
    okc, okr = (col >= 0) & (col < h.shape[1]), (row >= 0) & (row < h.shape[0])
    cc, rr = np.clip(col, 0, h.shape[1] - 1), np.clip(row, 0, h.shape[0] - 1)
    known = okr[:, None] & okc[None, :]
    height = h[np.ix_(rr, cc)]                # beyond the game's land, its edge goes on
    level = t['water'][np.ix_(rr // 32, cc // 32)]
    wet = height < level
    wet |= (row < 0)[:, None] & np.ones(S, bool)[None, :]  # north of the game's land there is only sea

    nearest, inside = hold_cells(t['hold'])
    # Smoothed at 8 samples a cell, so a border is a curve and not the cells' steps.
    best, label = np.zeros((hold8 := (nearest.shape[0] * 8, nearest.shape[1] * 8)), np.float32), np.full(hold8, -1, np.int8)
    for i in range(len(t['holds'])):
        f = blur(np.kron((nearest == i).astype(np.float32), np.ones((8, 8), np.float32)), 20)
        label[f > best] = i
        best = np.maximum(best, f)
    label[blur(np.kron(inside.astype(np.float32), np.ones((8, 8), np.float32)), 10) < 0.5] = -1
    holds = np.where(known, label[np.ix_(rr // 4, cc // 4)], -1)
    sea = wet & (level <= -13900)
    holds[sea] = -1  # the sea belongs to no hold
    return {'height': height, 'wet': wet, 'sea': sea, 'known': known, 'holds': holds, 'names': [str(n) for n in t['holds']],
            'roads': t['roads']}


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--size', type=int, default=4096)
    args = ap.parse_args()
    S = args.size
    w = tamriel()
    v = survey(S)
    height, wet, sea, known, holds = v['height'], v['wet'], v['sea'], v['known'], v['holds']

    # The roads: a dot for each placed piece of road, which run together into lines.
    roads = Image.new('L', (S, S), 0)
    rd = ImageDraw.Draw(roads)
    r = S / 700
    for x, y in v['roads']:
        px, py = (c * S for c in kit.to_picture(w, float(x), float(y)))
        rd.ellipse((px - r, py - r, px + r, py + r), fill=255)

    # The land's colours from the kit, lightened, with the relief shaded so the mountains read. The kit's land shows
    # the roads as pale threads; they are taken out (the land around stands in), so a painter draws none of its own
    # and the map's roads are the ones drawn on it exactly.
    land = np.asarray(Image.open(KIT / 'tamriel' / 'land.png').convert('RGB').resize((S, S), Image.LANCZOS))
    road = np.asarray(roads.filter(ImageFilter.MaxFilter(S // 1024 * 2 + 1))) > 0
    base, left, far = land.copy(), road.copy(), S // 160
    for dy, dx in ((0, 1), (1, 0), (0, -1), (-1, 0), (1, 1), (-1, -1), (1, -1), (-1, 1), (0, 2), (2, 0), (0, -2), (-2, 0)):
        take = left & ~np.roll(road, (dy * far, dx * far), (0, 1))  # the land a little way off, where that is not road too
        base[take] = np.roll(land, (dy * far, dx * far), (0, 1))[take]
        left &= ~take
    base = base.astype(np.float32)
    grey = base.mean(-1, keepdims=True)
    base = np.clip((base * 0.75 + grey * 0.25) * 1.25 + 55, 0, 255)
    gr, gc = np.gradient(np.nan_to_num(height))
    shade = np.clip(1 + (gc + gr) / 900, 0.55, 1.35)[..., None]
    img = np.clip(base * shade, 0, 255)
    beyond = (holds < 0)[..., None]           # the provinces beyond Skyrim: washed out, and flat past the game's land
    img = np.where(beyond, img * 0.3 + np.array((205, 196, 176), np.float32) * 0.7, img)
    img[~known] = (205, 196, 176)
    img[wet] = (96, 140, 190)
    plain = Image.fromarray(img.astype(np.uint8))

    out = REPO / 'build' / 'paper-map' / 'guide' / 'tamriel'
    out.mkdir(parents=True, exist_ok=True)
    plain.save(out / 'plain.png')
    Image.fromarray((wet * 255).astype(np.uint8)).save(out / 'water.png')
    Image.fromarray(((holds + 1) * 25).astype(np.uint8)).save(out / 'holds.png')
    roads.save(out / 'roads.png')

    # The borders: between two holds, and around Skyrim.
    edge = np.zeros((S, S), bool)
    edge[:, :-1] |= holds[:, :-1] != holds[:, 1:]
    edge[:-1, :] |= holds[:-1, :] != holds[1:, :]
    edge &= ~sea
    coast = np.asarray(Image.fromarray((sea * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(9))) > 0
    edge &= ~coast                            # a border that only follows the sea's shore is not drawn
    line = Image.fromarray((edge * 255).astype(np.uint8)).filter(ImageFilter.MaxFilter(S // 512 * 2 + 3))
    guide = plain.copy()
    guide.paste((122, 62, 20), mask=roads)
    guide.paste((190, 20, 20), mask=line)

    d = ImageDraw.Draw(guide)
    big, mid, small = (ImageFont.truetype(f, S * s // 4096) for f, s in (('georgiab.ttf', 96), ('georgiab.ttf', 64), ('georgiai.ttf', 84)))

    def text(u, v, s, font, fill, anchor='mm'):
        d.text((u * S, v * S), s, font=font, fill=fill, anchor=anchor, stroke_width=S // 500, stroke_fill=(250, 244, 228))

    for name, u, v in HOLD_NAMES.values():
        text(u, v, name, big, (120, 10, 10))
    places = dict(CITIES)
    with (KIT / 'tamriel' / 'markers.csv').open(encoding='utf-8') as f:
        for m in csv.DictReader(f):
            if m['name'] in CAPITALS and m['type'] == 'hold capital':
                places[m['name']] = (float(m['world_x']), float(m['world_y']))
    for name, (x, y) in places.items():
        u, v = kit.to_picture(w, x, y)
        r = S // 340
        d.ellipse((u * S - r, v * S - r, u * S + r, v * S + r), fill=(20, 20, 20), outline=(250, 244, 228), width=S // 1000)
        text(u + 0.006, v, name, mid, (20, 20, 20), 'lm')
    tiny = ImageFont.truetype('georgiai.ttf', S * 50 // 4096)
    for name, (u, v) in FEATURES.items():
        text(u, v, name, tiny, (40, 60, 110) if 'Lake' in name else (60, 50, 40))
    for name, (u, v) in BEYOND.items():
        text(u, v, name, small, (40, 60, 110) if 'SEA' in name else (90, 80, 60))
    guide.save(out / 'guide.png')
    print(f'-> {out}')


if __name__ == '__main__':
    main()
