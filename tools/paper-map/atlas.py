"""Paints Tamriel's paper map in the chosen style (Jarl's Atlas) at full size, on the game's own geography
(docs/design/05-paper-map.md). Each stage keeps its file in build/paper-map/atlas/tamriel and is skipped when the
file is there; delete a file to make it anew.

  py -3 tools/paper-map/atlas.py [--tries 1] [--until land|tiles|paper]

  land.png        the whole map's land painted by the image model over the guide's plain.png (tools/paper-map/guide.py,
                  run first), then pulled onto the game's coast; of several tries, the one left closest to it
  land-8192.png   that painting enlarged and redrawn sharp in overlapping tiles
  paper.png       the holds' washes, the roads, the hold borders, the names and the title drawn over it, exactly where
                  the game has them: build/paper-map/delivery/tamriel/paper.png, as tools/paper-map/build.py takes it

OPENAI_API_KEY must be set. Only the guide's pictures and the prompts below are sent.
"""
import argparse
import base64
import io
import json
import os
import urllib.request
import uuid
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image, ImageFilter

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
GUIDE = REPO / 'build' / 'paper-map' / 'guide' / 'tamriel'
WORK = REPO / 'build' / 'paper-map' / 'atlas' / 'tamriel'
SAMPLE = REPO / 'build' / 'paper-map' / 'samples' / 'tamriel' / 'jarls-atlas.png'
MODEL = 'gpt-image-2.6-sunburst'
Image.MAX_IMAGE_PIXELS = None

STYLE = ("a master cartographer's hand-inked antique atlas map: fine sepia and iron-gall ink linework on warm aged "
         "parchment, mountain ranges drawn as hand-hachured peaks in side profile, forests as clusters of tiny inked "
         "pines, delicate ripple lines along every shore, and soft transparent watercolour washes")

LAND = f"""The first image is an accurate survey of the province of Skyrim seen from straight above, north up. Repaint it as {STYLE}. The second image shows the style to match (its ink, paper, colours and the way it draws mountains, trees and water); ignore its lettering, its borders and its geography.

Keep the geography of the first image exactly: every coastline, island, lake and river stays in the same place and at the same scale, and the landmass fills the square frame exactly as it does there. Do not move, rotate, crop, zoom, tilt or simplify it. In the survey, blue is water: the sea across the north, and the lakes and rivers inland. Paint all water in a clear soft blue wash, and nothing else in blue. White is snow and high mountain, and the shaded relief shows where the mountain ranges run: draw mountains only there, leave the snowfields as pale bare parchment, and leave the plains open. The grey-green land is tundra plain and pine forest: a faint green wash, with small pines where it is darkest. The brown-orange land in the south-east is autumn birch forest: a warm ochre wash with small round trees. The washed-out land around Skyrim is the neighbouring provinces: paint it fainter and with less detail.

Terrain only: no lettering of any kind, no title, no labels, no borders or boundary lines, no roads, tracks or paths, no towns or buildings, no compass, no frame, no ships and no sea monsters. The map fills the whole square from edge to edge, flat and evenly lit as if scanned: no perspective, no table, no curled corners, no shadow or light falling across it from one side."""


def edit(prompt, images, size='2048x2048', quality='high'):
    """The image model's picture for a prompt and its reference pictures (PIL images), as a PIL image; RGBA when the
    model left its background clear."""
    boundary = uuid.uuid4().hex
    parts = []
    for name, value in (('model', MODEL), ('prompt', prompt), ('size', size), ('quality', quality), ('output_format', 'png')):
        parts.append(f'--{boundary}\r\nContent-Disposition: form-data; name="{name}"\r\n\r\n{value}\r\n'.encode())
    for i, image in enumerate(images):
        png = io.BytesIO()
        image.convert('RGB').save(png, 'PNG')
        parts.append(f'--{boundary}\r\nContent-Disposition: form-data; name="image[]"; filename="{i}.png"\r\nContent-Type: image/png\r\n\r\n'.encode()
                     + png.getvalue() + b'\r\n')
    parts.append(f'--{boundary}--\r\n'.encode())
    req = urllib.request.Request('https://api.openai.com/v1/images/edits', data=b''.join(parts), headers={
        'Authorization': f'Bearer {os.environ["OPENAI_API_KEY"]}', 'Content-Type': f'multipart/form-data; boundary={boundary}'})
    try:
        with urllib.request.urlopen(req, timeout=600) as res:
            reply = json.load(res)
    except urllib.error.HTTPError as e:
        raise RuntimeError(json.loads(e.read()).get('error', {}).get('message', str(e))) from None
    return Image.open(io.BytesIO(base64.b64decode(reply['data'][0]['b64_json'])))


def together(jobs, workers=5):
    """Runs the jobs (functions of no arguments) a few at a time; their results in order."""
    with ThreadPoolExecutor(workers) as pool:
        return [f.result() for f in [pool.submit(j) for j in jobs]]


# -- pulling a painting onto the game's coast ----------------------------------------------------------------------------

def water_of(painting):
    """Where a painting is water: bluer than it is red (the parchment and its inks are all warmer)."""
    a = np.asarray(painting.convert('RGB'), np.int16)
    return a[..., 2] > a[..., 0]


def drift(painted, truth, block=192, step=96, reach=48):
    """How far a painting's water lies from the game's, as a smooth field: (dx, dy) float arrays the masks' size, to
    read the painting at (x + dx, y + dy) for the picture's (x, y); and the middle drift in pixels. The masks are
    square boolean arrays of one size."""
    size = painted.shape[0]
    soft = lambda m: np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(2)), np.float32) / 255
    a, g = np.pad(soft(painted), reach, mode='edge'), soft(truth)
    n = (size - block) // step + 1
    dx, dy, wt = np.zeros((n, n), np.float32), np.zeros((n, n), np.float32), np.zeros((n, n), np.float32)
    for j in range(n):
        for i in range(n):
            y, x = j * step, i * step
            gb = g[y:y + block, x:x + block]
            if not 0.02 < gb.mean() < 0.98:
                continue  # all land or all water: nothing to hold on to
            gp = np.zeros((block + 2 * reach,) * 2, np.float32)
            gp[:block, :block] = gb - gb.mean()
            c = np.fft.irfft2(np.fft.rfft2(a[y:y + block + 2 * reach, x:x + block + 2 * reach]) * np.conj(np.fft.rfft2(gp)), gp.shape)
            c = c[:2 * reach + 1, :2 * reach + 1]
            sy, sx = np.unravel_index(c.argmax(), c.shape)
            if 0 < sy < 2 * reach and 0 < sx < 2 * reach:  # a peak at the window's edge is no match
                dx[j, i], dy[j, i], wt[j, i] = sx - reach, sy - reach, gb.var()
    found = wt > 0
    mid = (float(np.median(dx[found])), float(np.median(dy[found])))
    k = np.exp(-0.5 * (np.arange(-4, 5) / 1.2) ** 2)
    k /= k.sum()
    along = lambda f, axis: np.apply_along_axis(lambda v: np.convolve(np.pad(v, 4, mode='edge'), k, mode='valid'), axis, f)
    blur = lambda f: along(along(f, 0), 1).astype(np.float32)
    fields = []
    for d, m in ((dx, mid[0]), (dy, mid[1])):
        f = (blur(d * wt) + 1e-4 * m) / (blur(wt) + 1e-4)   # far from any water, the middle drift
        f = Image.fromarray(f).resize((n * step, n * step), Image.BICUBIC)
        full = Image.new('F', (size, size))
        full.paste(Image.fromarray(np.pad(np.asarray(f), ((block - step) // 2,) * 2, mode='edge')).resize((size, size), Image.BILINEAR))
        fields.append(np.asarray(full, np.float32))
    return fields[0], fields[1], float(np.hypot(dx[found], dy[found]).mean())


def pull(painting, dx, dy):
    """The painting read at (x + dx, y + dy): dx and dy in the painting's own pixels."""
    a = np.asarray(painting.convert('RGB'), np.float32)
    h, w = a.shape[:2]
    ys, xs = np.mgrid[0:h, 0:w].astype(np.float32)
    mirror = lambda c, n: np.clip(n - 1.001 - np.abs(n - 1.001 - np.abs(c)), 0, n - 1.001)  # past an edge, the picture mirrored
    x, y = mirror(xs + dx, w), mirror(ys + dy, h)
    x0, y0 = x.astype(np.int32), y.astype(np.int32)
    fx, fy = (x - x0)[..., None], (y - y0)[..., None]
    out = (a[y0, x0] * (1 - fx) + a[y0, x0 + 1] * fx) * (1 - fy) + (a[y0 + 1, x0] * (1 - fx) + a[y0 + 1, x0 + 1] * fx) * fy
    return Image.fromarray(out.round().astype(np.uint8))


def onto_coast(painting, rounds=3):
    """The painting with its water moved onto the game's (the guide's water.png); also how far off it was, and how far
    off it is left, in parts of the picture's side."""
    side = painting.width
    truth = np.asarray(Image.open(GUIDE / 'water.png').resize((2048, 2048), Image.LANCZOS)) > 127
    first = None
    for _ in range(rounds):
        dx, dy, off = drift(water_of(painting.resize((2048, 2048), Image.LANCZOS)), truth)
        first = off if first is None else first
        scale = side / 2048
        big = lambda f: np.asarray(Image.fromarray(f * scale).resize((side, side), Image.BILINEAR), np.float32)
        painting = pull(painting, big(dx), big(dy))
    left = drift(water_of(painting.resize((2048, 2048), Image.LANCZOS)), truth)[2]
    return painting, first / 2048, left / 2048


# -- stage 1: the whole map's land -------------------------------------------------------------------------------------

def land(tries):
    """Stage 1: land.png, the whole map's land on the game's coast."""
    out = WORK / 'land.png'
    if out.exists():
        return Image.open(out)
    plain, sample = Image.open(GUIDE / 'plain.png').resize((2048, 2048), Image.LANCZOS), Image.open(SAMPLE)
    WORK.mkdir(parents=True, exist_ok=True)

    def one(i):
        path = WORK / f'land-try-{i}.png'
        if not path.exists():
            edit(LAND, [plain, sample], '2880x2880').save(path)
        painting, was, left = onto_coast(Image.open(path))
        print(f'{path.name}: its water lay {was:.2%} of the side from the game\'s, {left:.2%} once pulled')
        return left, painting
    best = min(together([lambda i=i: one(i) for i in range(tries)]), key=lambda r: r[0])[1]
    best.save(out)
    return best


# -- stage 2: the painting at full size --------------------------------------------------------------------------------

SIDE, TILE, STEP = 8192, 2048, 1536

SHARP = """This is an enlarged, blurry part of a hand-inked antique atlas map on parchment: sepia ink, hachured mountains in side profile, tiny inked pines, soft watercolour washes, ripple lines along the shores. Redraw it at full sharpness, as the original pen-and-wash drawing looks up close: crisp fine ink lines, fine hatching, and the grain of the paper. Keep everything exactly where it is: every shore, river, mountain, tree and patch of colour in the same place, at the same size and in the same colours, from edge to edge. Add no new features, no lettering, no borders and no frame."""


def sharp(painting):
    """Stage 2: land-8192.png, the painting enlarged and redrawn sharp tile by tile. A tile keeps the enlargement's
    own broad colours (the model's drift in colour would show as squares), and tiles fade into each other over
    their shared quarter."""
    out = WORK / 'land-8192.png'
    if out.exists():
        return Image.open(out)
    big = painting.resize((SIDE, SIDE), Image.LANCZOS)
    (WORK / 'tiles').mkdir(exist_ok=True)
    starts = range(0, SIDE - TILE + 1, STEP)

    def one(x, y):
        path = WORK / 'tiles' / f'{x}-{y}.png'
        if not path.exists():
            for attempt in range(3):
                try:
                    edit(SHARP, [big.crop((x, y, x + TILE, y + TILE))]).save(path)
                    break
                except Exception as e:
                    print(f'tile {x},{y}: {e}')
                    if attempt == 2:
                        raise
            print(f'tile {x},{y} drawn')
        return x, y, path
    tiles = together([lambda x=x, y=y: one(x, y) for y in starts for x in starts])

    total = np.zeros((SIDE, SIDE, 3), np.float32)
    weight = np.zeros((SIDE, SIDE, 1), np.float32)
    ramp = np.minimum(np.arange(TILE) + 1, TILE - np.arange(TILE)).clip(max=TILE - STEP) / (TILE - STEP)
    soft = lambda im: np.asarray(im.filter(ImageFilter.GaussianBlur(24)), np.float32)
    for x, y, path in tiles:
        src, tile = big.crop((x, y, x + TILE, y + TILE)), Image.open(path).convert('RGB').resize((TILE, TILE), Image.LANCZOS)
        a = np.asarray(tile, np.float32) + soft(src) - soft(tile)
        fade = (ramp[:, None] * ramp[None, :])[..., None].astype(np.float32)
        total[y:y + TILE, x:x + TILE] += a * fade
        weight[y:y + TILE, x:x + TILE] += fade
    result = Image.fromarray((total / weight).clip(0, 255).round().astype(np.uint8))
    result.save(out)
    return result


# -- stage 3: what is drawn over the painting ---------------------------------------------------------------------------

INK, FAINT, SEA_INK, CRIMSON, ROAD = (62, 40, 24), (112, 90, 62), (56, 82, 110), (158, 32, 28), (104, 60, 34)
PARCHMENT = (238, 224, 192)
# Each hold's wash along the inside of its border, as on a hand-coloured atlas: no two neighbours alike.
WASH = {'HaafingarHoldLocation': (188, 96, 78), 'HjaalmarchHoldLocation': (150, 110, 168), 'PaleHoldLocation': (222, 140, 128),
        'WinterholdHoldLocation': (92, 136, 190), 'ReachHoldLocation': (112, 150, 84), 'WhiterunHoldLocation': (226, 190, 70),
        'EastmarchHoldLocation': (70, 150, 150), 'FalkreathHoldLocation': (200, 100, 130), 'RiftHoldLocation': (226, 130, 50)}
TOWNS = ['Riverwood', 'Rorikstead', 'Ivarstead', 'Dragon Bridge', 'Helgen', 'Karthwasten', "Shor's Stone", 'Kynesgrove']
# Names written where there is no marker to stand beside: (u, v) of the middle of the text.
WATERS = {'Lake Ilinalta': (0.468, 0.601), 'Lake Honrich': (0.80, 0.722), 'Lake Yorgrim': (0.672, 0.409)}
PEAKS = {'Throat of the World': (0.607, 0.611)}
LANDS = {'HIGH': (0.058, 0.385), 'ROCK': (0.058, 0.412), 'HAMMERFELL': (0.15, 0.70), 'CYRODIIL': (0.52, 0.835), 'MORROWIND': (0.928, 0.47)}

COMPASS = """Draw only a compass rose, as the pen drawing on this hand-inked antique map: a finely engraved sixteen-point compass rose in dark sepia ink lines and hatching on parchment, with a fleur-de-lis at north, seen flat from straight above. It stands alone and centred with nothing behind it, and fills most of the frame. No glow, no gold, no letters, no map, no shadow."""


def border_paths(labels):
    """The lines between unlike labels as smooth paths in the labels' pixels: [(points (n, 2) x y, outer)], where
    outer is True for Skyrim's own edge. A label of -2 (the sea) has no border, -1 is the land beyond."""
    links, outer = {}, {}

    def add(a, b, is_outer):
        links.setdefault(a, []).append(b)
        links.setdefault(b, []).append(a)
        outer[frozenset((a, b))] = is_outer
    a, b = labels[:, :-1], labels[:, 1:]
    for y, x in zip(*np.nonzero((a != b) & (a != -2) & (b != -2))):
        add((x + 1, y), (x + 1, y + 1), a[y, x] == -1 or b[y, x] == -1)
    a, b = labels[:-1], labels[1:]
    for y, x in zip(*np.nonzero((a != b) & (a != -2) & (b != -2))):
        add((x, y + 1), (x + 1, y + 1), a[y, x] == -1 or b[y, x] == -1)

    used, paths = set(), []

    def walk(start, nxt):
        path = [start, nxt]
        used.add(frozenset((start, nxt)))
        while len(links[path[-1]]) == 2 and path[-1] != start:
            ahead = [n for n in links[path[-1]] if frozenset((path[-1], n)) not in used]
            if not ahead:
                break
            used.add(frozenset((path[-1], ahead[0])))
            path.append(ahead[0])
        return path
    for node in [n for n, l in links.items() if len(l) != 2] + list(links):  # from the meeting points first, then the rings
        for nxt in links[node]:
            if frozenset((node, nxt)) not in used:
                paths.append(walk(node, nxt))

    k = np.ones(11) / 11
    out = []
    for path in paths:
        loose = len(links[path[0]]) == 1 or len(links[path[-1]]) == 1 or path[0] == path[-1]
        if len(path) < 40 and loose:
            continue  # a scrap of border on an islet
        p = np.array(path, np.float32)
        for _ in range(2):
            p = np.stack([np.convolve(np.pad(p[:, i], 5, mode='edge'), k, mode='valid') for i in (0, 1)], 1)
        p[0], p[-1] = path[0], path[-1]
        out.append((p, outer[frozenset((path[0], path[1]))]))
    return out


def dashes(draw, points, dash, gap, width, fill):
    """A dashed line along the points."""
    seg = np.hypot(*np.diff(points, axis=0).T)
    along = np.concatenate([[0], np.cumsum(seg)])
    at = lambda s: tuple(np.array([np.interp(s, along, points[:, 0]), np.interp(s, along, points[:, 1])]).T.reshape(-1, 2).ravel())
    s = 0.0
    while s < along[-1]:
        e = min(s + dash, along[-1])
        inner = along[(along > s) & (along < e)]
        xy = at(np.concatenate([[s], inner, [e]]))
        draw.line(xy, fill=fill, width=width, joint='curve')
        for x, y in (xy[:2], xy[-2:]):
            draw.ellipse((x - width / 2, y - width / 2, x + width / 2, y + width / 2), fill=fill)
        s = e + gap


def write(draw, text, u, v, font, fill, tracking=0.0, anchor='m'):
    """Text with its middle (or, anchor 'l', its left end) at (u, v) of the picture, letters spaced by `tracking`
    of the font's size."""
    space = font.size * tracking
    widths = [font.getlength(c) for c in text]
    x = u * SIDE - (sum(widths) + space * (len(text) - 1)) / 2 * (anchor == 'm')
    top, bottom = font.getbbox('H')[1], font.getbbox('H')[3]
    y = v * SIDE - (top + bottom) / 2
    for c, wd in zip(text, widths):
        draw.text((x, y), c, font=font, fill=fill)
        x += wd + space


def paper(art):
    """Stage 3: the delivery's paper.png."""
    import csv
    import guide
    import kit
    from PIL import ImageChops, ImageDraw, ImageFont
    w = guide.tamriel()
    v = guide.survey(1024)

    # The holds' washes, made small and enlarged: soft bands need no more.
    wash = np.ones((1024, 1024, 3), np.float32)
    for i, name in enumerate(v['names']):
        inside = Image.fromarray((((v['holds'] == i) | v['sea']) * 255).astype(np.uint8))  # a wash along borders, not shores
        deep = np.asarray(inside.filter(ImageFilter.GaussianBlur(9)), np.float32) / 255
        band = (v['holds'] == i) * (1 - np.clip((deep - 0.5) / 0.45, 0, 1)) ** 1.5
        wash *= 1 - 0.6 * band[..., None] * (1 - np.array(WASH[name], np.float32) / 255)
    art = ImageChops.multiply(art.convert('RGB'), Image.fromarray((wash * 255).astype(np.uint8)).resize((SIDE, SIDE), Image.BICUBIC))

    # The roads and the borders, in ink.
    ink = Image.new('RGBA', (SIDE, SIDE), (0, 0, 0, 0))
    d = ImageDraw.Draw(ink)
    pieces = np.array([kit.to_picture(w, float(x), float(y)) for x, y in v['roads']], np.float32) * SIDE
    near = np.hypot(pieces[:, None, 0] - pieces[None, :, 0], pieces[:, None, 1] - pieces[None, :, 1]) < 1800 * SIDE / 524000
    for i, j in zip(*np.nonzero(np.triu(near, 1))):  # the road's pieces lie at most that far apart: joined, they are its line
        d.line((*pieces[i], *pieces[j]), fill=ROAD + (225,), width=8)
    for px, py in pieces:
        d.ellipse((px - 4, py - 4, px + 4, py + 4), fill=ROAD + (225,))
    labels = v['holds'].astype(np.int16)
    labels[v['sea']] = -2
    for points, is_outer in border_paths(labels):
        dashes(d, points * (SIDE / 1024), 46, 26, 13 if is_outer else 9, CRIMSON + (240,))
    art.paste(ink.filter(ImageFilter.GaussianBlur(0.8)), mask=ink.filter(ImageFilter.GaussianBlur(0.8)).getchannel('A'))

    # The names. Each is written twice: on `shape`, whose spread lightens the paper under it so it reads over
    # mountains and trees, and in ink.
    names = Image.new('RGBA', (SIDE, SIDE), (0, 0, 0, 0))
    shape = Image.new('L', (SIDE, SIDE), 0)
    dn, ds = ImageDraw.Draw(names), ImageDraw.Draw(shape)
    font = lambda file, size: ImageFont.truetype(file, size)

    def name(text, u, v_, f, fill, tracking=0.0, anchor='m'):
        write(dn, text, u, v_, f, fill + (255,), tracking, anchor)
        write(ds, text, u, v_, f, 255, tracking, anchor)

    name('SKYRIM', 0.5, 0.052, font('palabi.ttf', 520), INK, 0.22)
    for x0, x1 in ((0.36, 0.488), (0.512, 0.64)):
        dn.line((x0 * SIDE, 0.094 * SIDE, x1 * SIDE, 0.094 * SIDE), fill=INK + (255,), width=6)
    cx, cy, r = 0.5 * SIDE, 0.094 * SIDE, 34
    dn.polygon(((cx - r, cy), (cx, cy - r), (cx + r, cy), (cx, cy + r)), fill=INK + (255,))
    name('SEA OF GHOSTS', 0.5, 0.150, font('palai.ttf', 210), SEA_INK, 0.38)
    for text, (u, v_) in LANDS.items():
        name(text, u, v_, font('palai.ttf', 124), FAINT, 0.14)
    for text, u, v_ in guide.HOLD_NAMES.values():
        name(text, u, v_, font('palabi.ttf', 200), INK, 0.06)
    for text, (u, v_) in WATERS.items():
        name(text, u, v_, font('palai.ttf', 80), SEA_INK, 0.02)
    for text, (u, v_) in PEAKS.items():
        name(text, u, v_, font('palai.ttf', 80), INK, 0.02)
    places = {n: kit.to_picture(w, *xy) for n, xy in guide.CITIES.items()}
    towns = {}
    with (guide.KIT / 'tamriel' / 'markers.csv').open(encoding='utf-8') as f:
        for m in csv.DictReader(f):
            if m['name'] in guide.CAPITALS and m['type'] == 'hold capital':
                places[m['name']] = (float(m['u']), float(m['v']))
            elif m['name'] in TOWNS and m['type'] == 'town':
                towns[m['name']] = (float(m['u']), float(m['v']))
    # A marker's name stands to its right, clear of the icon the game draws on the place itself.
    for text, (u, v_) in places.items():
        name(text, u + 0.0125, v_, font('palabi.ttf', 118), INK, 0.01, 'l')
    for text, (u, v_) in towns.items():
        name(text, u + 0.0105, v_, font('palai.ttf', 86), INK, 0.01, 'l')
    glow = shape.filter(ImageFilter.MaxFilter(21)).filter(ImageFilter.GaussianBlur(16)).point(lambda p: int(p * 0.62))
    art.paste(Image.new('RGB', (SIDE, SIDE), PARCHMENT), mask=glow)
    art.paste(names, mask=names.getchannel('A'))

    # The neatline, and the compass rose (drawn once by the image model), laid on as ink.
    d = ImageDraw.Draw(art)
    d.rectangle((44, 44, SIDE - 45, SIDE - 45), outline=INK, width=7)
    d.rectangle((66, 66, SIDE - 67, SIDE - 67), outline=INK, width=2)
    rose = WORK / 'compass.png'
    if not rose.exists():
        edit(COMPASS, [Image.open(SAMPLE)], '2048x2048').save(rose)
    rose = Image.open(rose).convert('RGBA').resize((1500, 1500), Image.LANCZOS)
    flat = Image.new('RGBA', rose.size, (255, 255, 255, 255))
    flat.alpha_composite(rose)                # the model leaves its background clear, or paints parchment there
    ink = np.asarray(flat.convert('RGB'), np.float32)
    ink = np.clip(ink / np.median(ink[:40, :40], axis=(0, 1)), 0, 1)  # either way, the background made white
    ys, xs = np.mgrid[-1:1:1500j, -1:1:1500j]
    ink = 1 - np.clip((1.0 - np.hypot(xs, ys)) / 0.06, 0, 1)[..., None] * (1 - ink)  # and its square's corners left out
    box = (int(0.115 * SIDE) - 750, int(0.875 * SIDE) - 750)
    under = art.crop(box + (box[0] + 1500, box[1] + 1500))
    art.paste(ImageChops.multiply(under, Image.fromarray((ink * 255).astype(np.uint8))), box)

    out = REPO / 'build' / 'paper-map' / 'delivery' / 'tamriel'
    out.mkdir(parents=True, exist_ok=True)
    art.convert('RGBA').save(out / 'paper.png')
    art.resize((2048, 2048), Image.LANCZOS).save(WORK / 'paper-2048.png')
    print(f'-> {out / "paper.png"}')


if __name__ == '__main__':
    ap = argparse.ArgumentParser()
    ap.add_argument('--tries', type=int, default=1, help='paintings of the whole map to choose from')
    ap.add_argument('--until', choices=['land', 'tiles', 'paper'], default='paper')
    args = ap.parse_args()
    import sys
    sys.path.insert(0, str(HERE))
    painting = land(args.tries)
    if args.until != 'land':
        painting = sharp(painting)
    if args.until == 'paper':
        paper(painting)
