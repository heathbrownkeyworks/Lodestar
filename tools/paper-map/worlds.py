"""Paints the paper map of a worldspace other than Tamriel in the Skyrim map's style (the atlas), on the game's own
geography to the pixel (docs/design/05-paper-map.md). Each stage keeps its files in
build/paper-map/atlas/worlds2/<folder> and is skipped when they are there; delete a file to make it anew.

  py -3 tools/paper-map/worlds.py --world WyrmstoothWorld [--tries 2] [--until truth|land|tiles|paper]

  truth      water-<side>.png (white where the game has water: the sea and every lake and river, from the heights and
             water levels of the plugin that makes the world, terrain.py) and plain.png (the guide the model paints
             over: the kit's land.png lightened, its relief shaded, the water blue)
  land       land-try-<i>.png (the model's paintings over plain.png, with crops of the Skyrim map as the style), each
             fitted onto the truth: first as a whole (an affine fit of its water to the game's), then by a local
             drift field (atlas.drift), then held to it (enforce: wherever painting and truth still differ, painted sea
             or land is filled in, so every coast, lake and river follows the game's); the best is land.png
  tiles      land-<side>.png: land.png enlarged and redrawn sharp by the model in overlapping tiles (atlas.sharp),
             each tile fitted back onto its place before they are blended, then held to the truth at full size and
             given an ink coastline
  paper      paper.png: the title, the names beside their markers, the neatline and the compass rose drawn over it;
             previews and the coast check in build/paper-map/preview/<folder>; and, once the check passes,
             build/paper-map/delivery/<folder>/paper.png

OPENAI_API_KEY must be set. Only the guide, crops of Lodestar's own Skyrim map and the prompts are sent.

A world with no water (Soul Cairn, Sovngarde) has an all-land truth: the global fit is skipped (nothing to fit), and
the enforce step has nothing to do. A world with no LAND records (Apocrypha) has no truth to paint over: this tool
refuses it.
"""
import argparse
import csv
import json
import sys
from pathlib import Path

import cv2
import numpy as np
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import atlas  # noqa: E402
import kit  # noqa: E402
import lod  # noqa: E402
import terrain  # noqa: E402

REPO = HERE.parents[1]
BUILD = REPO / 'build' / 'paper-map'
KIT = BUILD / 'kit'
STYLE = BUILD / 'atlas' / 'tamriel-imperial-aqwm' / 'land-8192-clean.png'   # the Skyrim map's land, before its names
SHIPPED = BUILD / 'delivery' / 'tamriel' / 'paper.png'                        # the Skyrim map as it ships
CELL = 4096
G = 2048                 # the side the fitting works at
Image.MAX_IMAGE_PIXELS = None

# Per world: the title, its subtitle, and the markers named on the map (others are left to the game's own labels).
WORLDS = {
    'WyrmstoothWorld': {
        'title': 'WYRMSTOOTH', 'subtitle': 'SEA OF GHOSTS', 'what': 'the island of Wyrmstooth, out in the Sea of Ghosts',
        'major': ["Belonir's Borg"],
        'named': ['Imperial Docks', 'Fort Moonwatch', 'Fort Valus', 'Stonehollow', 'Kazmalgur', 'Wyrmstooth Barrow',
                  'Dimfrost', "Stendarr's Outpost", 'Oblivion Gate', 'Frostwind Folly', 'Dead Ship Point', 'Horker Isle',
                  'Thalmor Camp', 'Abandoned Lighthouse', 'Tomb of Vulom', "Herman's Holdout", 'Dark Brotherhood Sanctuary'],
    },
    'BSHeartland': {
        'title': 'CYRODIIL', 'subtitle': 'COUNTY BRUMA',
        'what': 'County Bruma in the snowy Jerall Mountains of northern Cyrodiil (the brighter middle band), with the '
                'Heartland of Cyrodiil, Lake Rumare, the Niben and their rivers spread out to the south and the far '
                'provinces all around (the paler outer country: paint it in the same manner but lighter and fainter, '
                'as distant land on the Skyrim map is; the plain parchment strip along the top edge stays plain parchment)',
        'lod': True, 'places': 'any', 'busy_title': True,
        'edges': 'Land runs to every edge of the square exactly as in the survey, with water only where the survey shows it',
        'major': ['Bruma'],
        'named': ['Cloud Ruler Temple', 'Applewatch', 'Fort Pale Pass', 'Snowstone Rest', 'Frostcrag Spire',
                  'Sedor', 'Camp of the Devout', 'Lakeside Retreat'],
    },
    'BSKHyorkerIsle': {
        'title': 'ICEMOTH', 'subtitle': 'SEA OF GHOSTS', 'what': 'the small icy isles of Icemoth, out in the Sea of Ghosts',
        'major': ['Fort Icemoth'],
        'named': ['Fjolgen', 'Winter-Shroud Sanctum', "Hjaalskar's Point", 'Frostcaller Cave', "Saervild's Trench",
                  'Rimewind Grotto', 'Ghoruun Hall', 'Freezewater Plunge', 'Abandoned Fishing Hut', "Eyndis' Folly",
                  'Wreck of The Northern Grace'],
    },
    'ECSSShiveringIsles': {
        'title': 'SHIVERING ISLES', 'subtitle': 'REALM OF SHEOGORATH', 'busy_title': True,
        'what': "a stretch of the coast of the Shivering Isles, Sheogorath's realm of madness: a hilly mainland along the "
                'east and north, a big island and a chain of small isles and marshy islets in a calm sea to the west and south '
                '(paint the grey-green land as strange lush forest and moor with small twisted trees, and the pale grey '
                'land in the east as bare rocky hills). The pale grey bands that wind across the islands and the mainland '
                'are roads and paths, not water: paint ordinary forest and moor over them, with no stream, river or path '
                'there; the only water is the flat blue of the survey',
        'edges': 'Land and water run to every edge of the square exactly as in the survey: the mainland reaches the top and '
                 'right edges, and the sea touches the edges only where the survey shows it',
        'major': ['Stopgap'],
        'named': ['The Asylum', 'Borogove', 'Tower of Xedex', 'Drowned Ruin', 'Glimmering Hollow',
                  'Doors of Denial', 'Root Canal', "Sees-the-Moon's Shack", 'The Near Corgi Shop'],
    },
    'DLC01SoulCairn': {
        'title': 'THE SOUL CAIRN', 'subtitle': 'REALM OF THE IDEAL MASTERS',
        'what': 'the Soul Cairn, a dead plane of Oblivion where the Ideal Masters keep trapped souls: a barren grey and '
                'violet wasteland of ash, bone and black stone, with no water anywhere. Paint it in the same ink and wash '
                'manner but in its own colours: ash grey, bone white, slate and dusky violet, never blue or green; the '
                'plain pale area around it is the violet-grey soul mist of the void, softly washed',
        'beyond': 'mist',
        'fit_edge': True,         # no water: the fit and the check lay the land's edge on the mist's
        'edges': 'The violet-grey soul mist runs to every edge of the square, with no sea and no water anywhere',
        'major': ['The Boneyard'],
        'named': ["Reaper's Lair", "Durnehviir's Perch", 'Soul Husk Merchant', 'The Barrier Wall', 'The Black Tower',
                  'The Black Minster', 'The Black Monastery', 'Tabernacle of the Ideal Masters', 'Volkihar Ruins',
                  'Soul Pool Fountain', 'The Obsidian Hall', 'The Shriveled Forest', 'Wandering Soul'],
    },
    'DLC2ApocryphaWorld': {
        'title': 'APOCRYPHA', 'subtitle': 'REALM OF HERMAEUS MORA',
        'what': "Apocrypha, Hermaeus Mora's realm of Oblivion: an endless dark sea of ink with floating islands of "
                'stacked books and crumbling stone',
        'objects': True,          # no LAND: the truth is the base game's object LOD (objects.py)
        'sea_below': 70,          # its sea is dark ink: water is what is darker than this
        'margin': 8,              # its islands keep their drawn edges within 8 px (at 2048) of the object outlines
        'busy_title': True,       # the title block gets the full (dark) glow
        'title_at': 'bottom',     # islands run across the top; the foot of the square has none
        'prompt': """The first image is an accurate survey of {what}, seen from straight above, north up. Repaint it as {style}, but in Apocrypha's own colours. The second image shows the manner to match: its ink linework, fine hatching and soft watercolour washes. Ignore the second image's geography and its colours.

Keep the geography of the first image exactly: every pale shape stays in the same place, at the same size and the same shape, and the shapes fill the square exactly as they do there. Do not move, rotate, crop, zoom, enlarge, shrink, tilt or simplify anything. The dark ground is Apocrypha's sea of black ink: paint all of it, and only it, as a very dark green-black ink sea with faint swirling currents and fine ripple lines in deep green around every shape. Each pale shape is a floating island of Hermaeus Mora's library seen from above: stacked old books, crumbling green-grey stone platforms, walkways, arches and towers, in bone, parchment and pale sickly green, with fine ink hatching. A few near-black tentacles may curl up out of the ink beside the islands. Add no islands, books or pale shapes anywhere the survey has only dark ink.

The dark ink sea runs to every edge of the square: no parchment margin, no border and no vignette around it.

No lettering of any kind, no title, no labels, no borders, no compass, no frame. The map fills the whole square from edge to edge, flat and evenly lit as if scanned: no perspective, no table, no curled corners, no shadow or light falling across it from one side.""",
        'major': [], 'named': [],
    },
    'OlenveldWS': {
        'title': 'OLENVELD', 'subtitle': 'THE FROZEN ISLE', 'what': 'the frozen island of Olenveld, far out in the Sea of Ghosts',
        'islands': True,
        'major': ['Olenveld'],
        'named': ['Olenveld Docks', 'Olenveld Mines', 'Star of the North', 'Fort Tamil', 'Forsaken Tower', 'Ghosts of the Sea',
                  'Frozen Glory', 'Lost Hope', 'Holder of Dawn', 'Heave-ho Port', 'Black Worm Fort', 'Fort Mordinus',
                  "Fisherman's Rest", 'Weeping Peak', 'The Great Masoleum', 'Immortal Sands', 'Profaned Tower', 'Pale Crossing'],
    },
    'zCHMolagWorld': {
        'title': 'COLDHARBOUR', 'subtitle': 'REALM OF MOLAG BAL',
        'what': "Coldharbour, Molag Bal's realm of Oblivion: a high plateau of dry ochre and rust-brown desert and ruined "
                'stone city in the middle (paint the brown land as scorched ochre, rust and umber wastes with dark rocky '
                'ridges, no forest and no snow there), ringed by a dark cold sea, beyond which lie ashen grey-white frozen '
                'hills and scattered snowy islets (paint the pale outer land as ash-grey snow and hachured hills)',
        'edges': 'Land and water run to every edge of the square exactly as in the survey: the ashen snowy hills reach the '
                 'left, right and bottom edges with no strip of sea along them, and the sea touches the edges only where '
                 'the survey shows it',
        'pad': 0.06,
        'busy_title': True,       # the title and subtitle stand over hachured mountains
        'major': ['Alessian Entrance Plaza', 'Waterfront District'],
        'named': ["Sard's Charnel", 'Mitta Village', 'Slums', "Ultar's Charnel", 'Battlefield of Weye', 'Tele Village',
                  'Adabal Inquisition Court', 'Curia Morimath', 'Arena', 'Old Temple of the Eight Divines', 'Prison Tower',
                  'Barrier Tower of Agea', 'Barrier Tower of Aran', 'Barrier Tower of Anyammis', 'Barrier Tower of Bala',
                  "Silorn's Priory", 'Campsite', "Varla's Gate"],
    },
    'DLC2SolstheimWorld': {
        'title': 'SOLSTHEIM', 'subtitle': 'ISLE OF THE SKAAL', 'places': 'any', 'calm': True,
        'what': 'the island of Solstheim in the Sea of Ghosts: snowy pine forest and glaciers in the north, grey ash wastes '
                'around the Red Mountain in the south (paint the grey southern half as pale ash-grey and dun wastes with sparse '
                'dead trees), and a stretch of the northern coast of Skyrim along the bottom edge',
        'major': ['Raven Rock', 'Skaal Village'],
        'named': ['Tel Mithryn', 'Fort Frostmoth', 'Castle Karstaag Ruins', 'Temple of Miraak', 'Thirsk Mead Hall', 'Nchardak',
                  'Kolbjorn Barrow', "Saering's Watch", "Hrothmund's Barrow", 'Fahlbtharz', 'Kagrumez', 'Mount Moesring',
                  'Lake Fjalding', 'Northshore Landing', 'Gyldenhul Barrow', 'Bloodskal Barrow', 'Highpoint Tower',
                  "Vahlok's Tomb", 'Frostmoon Crag', 'Glacial Cave'],
    },
    'DLC01FalmerValley': {
        'title': 'FORGOTTEN VALE', 'subtitle': 'BENEATH THE THRONEHOLD',
        'what': 'the Forgotten Vale, a hidden glacial valley high in the mountains of Skyrim: a frozen lake and icy rivers '
                'in deep snowy gorges, ringed on every side by snowbound peaks and glaciers. There is no sea: the blue is the '
                'lake and the rivers only, and the plain pale grey in the corners is drifting cloud and mist over far peaks',
        'beyond': 'mist', 'min_water': 300, 'calm': True, 'places': 'any', 'busy_title': True,
        'edges': 'Snowbound peaks, glaciers and soft drifting cloud run to every edge of the square, with no sea anywhere',
        'major': ['Falmer Temple'],
        'named': ['The Frozen Lake', "Auriel's Chapel and Wayshrine", 'Wayshrine of Learning', 'Wayshrine of Sight',
                  'Wayshrine of Radiance', 'Wayshrine of Resolution', 'Forgotten Vale', 'Forgotten Vale Cave', 'Darkfall Grotto',
                  'Snow Lake', 'Word Wall', 'Falmer Camp and Graveyard', 'Frost Troll Den', 'Ruby Paragon Portal',
                  'Emerald Paragon Portal', 'Forgotten Vale Overlook', 'North Glacial Crevice', 'Fledgling Nest'],
    },
    'Blackreach': {
        'title': 'BLACKREACH', 'subtitle': 'THE DWEMER DEEP', 'compass_at': (0.885, 0.885),
        'what': 'Blackreach, a vast underground cavern beneath Skyrim: a rocky cavern floor of ridges, chasms and Dwemer '
                'ruins, groves of giant mushrooms, and an underground lake. There is no sea and no sky: the blue is the '
                'underground water only, and the plain dark brown around the edges is the solid cavern rock, to be painted '
                'as a deep sepia wash with fine hatching. It is a cave, not open country: draw no pine trees, no forest, no '
                'grass and no snow anywhere; draw the grey floor as bare grey-brown cavern rock with hachured rock ridges, and '
                'where it is darkest small inked clusters of giant mushrooms with tall stems and broad round caps, '
                'washed pale amber. No frame or border line round the edge',
        'beyond': 'rock', 'pad': 0.06, 'unmirror': True, 'round_cuts': True, 'busy_title': True, 'places': 'any',
        'sharp_note': 'This is a cave: it has no trees and no snow. Where the blurry picture shows small dark pine trees, '
                      'draw bare hachured cavern rock there instead; keep the giant mushrooms as mushrooms.',
        'edges': 'Solid cavern rock, in a deep sepia wash with fine hatching, runs to every edge of the square, with no sea anywhere',
        'major': ['Silent City Catacombs'],
        'named': ['Great Lift of Alftand', 'Great Lift of Mzinchaleft', 'Great Lift of Raldbthar', 'Alftand Cathedral',
                  'Mzinchaleft Gatehouse', 'Raldbthar Deep Market', 'Tower of Mzark', 'Reeking Tower', 'Hall of Rumination',
                  "Vulthuryol's Gong", 'Debate Hall', 'Silent Ruin', 'War Quarters', 'Falmer Mining Camp',
                  "Sinderion's Field Laboratory", 'Derelict Pumphouse', 'Farm Overseer\'s House', 'Dwarven Shrine'],
    },
    'Sovngarde': {
        'title': 'SOVNGARDE', 'subtitle': 'HALL OF VALOR',
        'what': 'Sovngarde, the Nordic afterlife: a long green valley of golden-green meadows, pines and standing stones '
                'running north to the Hall of Valor, with a winding river of souls, all ringed by towering snowbound peaks '
                'drowned in thick white mist. There is no sea: the blue is the river and pools only, and the white is '
                'thick drifting mist and cloud over far peaks',
        'beyond': 'mist', 'unmirror': True, 'round_cuts': True, 'busy_title': True, 'warm_land': True,
        'edges': 'Snowbound peaks and thick drifting white mist run to every edge of the square, with no sea anywhere',
        'major': [], 'named': [],
    },
    # Lumina's worldspaces (2026-12-01): first entries, for the truth and guide; the painting refines them.
    'SkuldafnWorld': {
        'title': 'SKULDAFN', 'subtitle': 'TEMPLE OF THE DRAGON CULT',
        'what': 'Skuldafn, the ancient mountaintop of the dragon cult high in the Velothi Mountains: a lone summit plateau '
                'of bare grey rock, snowfields and patches of hardy tundra, with two cold mountain lakes, standing above a '
                'sea of cloud (the shaded grey shapes in the top right corner and on the right are far snowbound peaks '
                'rising out of the cloud: draw them as white hachured peaks half lost in mist). There is no sea: the blue '
                'is the lakes only, and the plain pale grey all around is thick drifting cloud and mist',
        'beyond': 'mist', 'min_water': 4000, 'unmirror': True, 'busy_title': True, 'places': 'any',
        'pad': 0.15,              # the model draws the summit about 1.25x too large: the shrunk painting needs drawing beyond
        'edges': 'Soft drifting cloud and mist over far snowbound peaks run to every edge of the square, with no sea anywhere',
        'major': ['Skuldafn'], 'named': [],
    },
    'DLC1HunterHQWorld': {
        'title': 'DAYSPRING CANYON', 'subtitle': 'STRONGHOLD OF THE DAWNGUARD',
        'what': 'Dayspring Canyon, a narrow canyon high in the snowy mountains of the eastern Rift: its floor (the pale '
                'tan band that winds from the small lake in the south-west up to the north-east) is snowy grass, rock and '
                'small pines along a winding stream, between steep grey rock walls (the darker grey: hachured cliffs and '
                "scree), climbing to the high ground where Fort Dawnguard, the vampire hunters' fortress, stands; all around "
                'it lie snowbound peaks and glaciers. There is no sea: the blue is the lake only, and the plain pale grey '
                'around the mountains is drifting cloud and mist over far peaks',
        'beyond': 'mist', 'pad': 0.15, 'unmirror': True, 'busy_title': True, 'places': 'any', 'compass_at': (0.885, 0.885),
        'warm_land': True,        # the canyon road the model drew as a blue stream: sepia, so only the lake is blue
        'holes': [(0.558, 0.686), (0.2017, 0.5237)],   # land with no texture in the kit: snow like the land round it
        'edges': 'Snowbound peaks, glaciers and soft drifting cloud run to every edge of the square, with no sea anywhere',
        'major': ['Fort Dawnguard'],
        'named': ['Dayspring Canyon Valley', 'Refugee Camp', 'Mossy Glen Cave West', 'Mossy Glen Cave East'],
    },
    'DeepwoodRedoubtWorld': {
        'title': 'DEEPWOOD VALE', 'subtitle': 'THE REACH',
        'what': 'Deepwood Vale, a hidden vale of the Reach behind Deepwood Redoubt: a deep valley of grey-brown rock, '
                'scrubby grass and small pines with three small lakes, walled in by steep craggy cliffs and white rocky '
                'heights (the white shapes inside the land are high bare crags and snow: draw them as white hachured '
                'rock). There is no sea: the blue is the lakes only, and the plain pale grey is thick drifting mist over '
                'the heights around the vale',
        'beyond': 'mist', 'round_cuts': True, 'unmirror': True, 'busy_title': True, 'places': 'any',
        'edges': 'Steep rocky heights and soft drifting mist run to every edge of the square, with no sea anywhere',
        'major': ["Hag's End"], 'named': ['Nimble Gains', 'Troll Loss'],
    },
    'ksws07World': {
        'title': 'THE FROZEN HEART', 'subtitle': 'THE LABYRINTHINE PASS',   # the mod's own name for the gorge
        'what': 'the Frozen Heart, a high frozen snowfield of glaciers and ice ridges, cut from west to east by the long, '
                'narrow, winding ice gorge of the Labyrinthine Pass',
        'beyond': 'mist',
        'fit_edge': True,         # no water: the fit and the check lay the land's edge on the mist's
        'stretch': (160, 202),    # the kit's land is pale grey-blue: its gorge outline darkened so the guide shows it
        'holes': [(0.66, 0.555)], # a cell with land but no LOD (blank in the kit): snowfield like round it
        'ragged': 22,             # whole cells, a straight-edged block: a natural edge fading into the cloud
        'places': 'any',
        'sharp_note': 'This is a frozen snowfield and ice gorge: it has no trees and no water. Where the blurry picture '
                      'shows small dark marks on the snow, draw ice ridges, crevasses and bare rock there, never pines.',
        'prompt': """The first image is an accurate survey of {what}, seen from straight above, north up. Repaint it as {style}. The second image shows the style to match exactly: its ink, paper, colours, and its white hand-hachured mountains with shaded relief and fine ink linework. Ignore the second image's geography, its sea and its forests.

Keep the geography of the first image exactly: the white snowfield stays in the same place, at the same size and the same shape, and fills the square exactly as it does there. Do not move, rotate, crop, zoom, enlarge, shrink, tilt or simplify anything. The white is a high snowfield of glaciers and snowbound ice ridges: draw all of it in fine ink, with white hachured ice ridges and small snowy crags, crevasse lines and wind-carved drifts, left as the warm white of the parchment and shaded softly in light grey and sepia washes, so no part of it is left blank. The winding channel with a grey outline that runs from west to east through the middle is a deep, narrow gorge of ice: paint it exactly along that outline, as a crevassed ice canyon with dark inked rocky walls and a pale frozen floor; the small grey square in its middle is a ruined walled courtyard of old grey stone. The snowfield's outer edge breaks up softly into the cloud with snowy crags and drifts, exactly along the survey's edge. The plain pale grey all around is soft drifting cloud and mist: paint it as a calm watercolour wash of warm parchment cream and soft warm grey, as the clouds on the second image's style of map are, with only faint soft cloud shapes, and no ink lines, peaks or land in it. The whole map is on warm aged parchment, never cold blue-grey.

Soft drifting cloud and mist run to every edge of the square, with no sea and no water anywhere: no parchment margin, no border and no vignette around it.

Terrain only: no lettering of any kind, no title, no labels, no borders, no roads, no trees, no water, no towns or buildings other than the ruined courtyard, no compass, no frame. The map fills the whole square from edge to edge, flat and evenly lit as if scanned: no perspective, no table, no curled corners, no shadow or light falling across it from one side.""",
        'major': [],
        'named': ['Frostskarn Vault', "Othriel's Cabin", "Siwe's Grave", 'Whispering Walls', 'Wisp Light Crevasse',
                  'Labyrinthian Tunnels'],
    },
}

INK, SEA_INK, PARCHMENT, GOLD = (52, 33, 22), (50, 78, 108), (238, 224, 192), (150, 112, 52)


def world(name):
    layout = json.loads((HERE / 'layout.json').read_text(encoding='utf-8'))
    return next(x for x in layout['worlds'] if x['world'].lower() == name.lower())


def size_of(w):
    """The picture's side: BRIEF.md's suggested size for the world."""
    import re
    for line in (KIT / 'BRIEF.md').read_text(encoding='utf-8').splitlines():
        if f'| `{w["folder"]}` |' in line:
            return int(re.findall(r'\| (\d{4}) \|', line)[-1])
    return 8192


def mask_png(m):
    return Image.fromarray((m * 255).astype(np.uint8))


def load_mask(path, side=None):
    im = Image.open(path)
    if side and im.width != side:
        im = im.resize((side, side), Image.BOX)
    return np.asarray(im) > 127


# -- stage 1: the truth -------------------------------------------------------------------------------------------------

def heights_on(w, t, S):
    """The game's heights and water levels on the picture's S x S pixels (bilinear between the samples, 128 world
    units apart); outside the land the game has, -1e5 (the sea floor). The water level is the cell's; NaN where the
    cell has no water."""
    west, south, east, north = kit.square(w)
    h, x0, y0 = t['height'], int(t['x0']), int(t['y0'])
    top = (y0 + h.shape[0] // 32) * CELL
    xs = west + (np.arange(S) + 0.5) * (east - west) / S
    ys = north - (np.arange(S) + 0.5) * (north - south) / S
    col = ((xs - x0 * CELL) / 128).astype(np.float32)          # sample c lies at x0 * CELL + 128 c
    row = ((top - ys) / 128 - 1).astype(np.float32)             # sample r lies at top - 128 (r + 1)
    grid = np.where(np.isfinite(h), h, -1e5).astype(np.float32)
    mx, my = np.meshgrid(col, row)
    height = cv2.remap(grid, mx, my, cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT, borderValue=-1e5)
    cx = np.floor((xs - x0 * CELL) / CELL).astype(int)
    cy = np.floor((ys - y0 * CELL) / CELL).astype(int)          # cell rows counted from the south
    wl = t['water']
    ny, nx = wl.shape
    inside = (cy[:, None] >= 0) & (cy[:, None] < ny) & (cx[None, :] >= 0) & (cx[None, :] < nx)
    level = wl[np.ix_(ny - 1 - np.clip(cy, 0, ny - 1), np.clip(cx, 0, nx - 1))]
    sea = float(np.nanmax(wl)) if np.isfinite(wl).any() else np.nan
    level = np.where(inside, level, sea)                        # beyond the cells the game has: its sea
    return height, level


def round_cuts(w, wet, height, level):
    """wet with its dead-straight shores (water stopping on a cell edge: the game's water plane ends with the cell)
    given shores along the terrain: within a third of a cell of such a cut the water keeps only where it is deeper
    than a depth that grows toward the cut (a multiple of the water's own depth nearby), so the new shore follows the
    terrain's depth contours; the change is smoothed and faded out, and elsewhere the water is left as it was."""
    side = wet.shape[0]
    west, south, east, north = kit.square(w)
    cellpx = side * CELL / (east - west)
    gx = (np.arange(np.ceil(west / CELL), np.floor(east / CELL) + 1) * CELL - west) / (east - west) * side
    gy = (north - np.arange(np.ceil(south / CELL), np.floor(north / CELL) + 1) * CELL) / (north - south) * side
    on = np.zeros(wet.shape, bool)
    idx = np.arange(side) + 0.5
    on |= (np.abs(idx[None, :, None] - gx[None, None, :]).min(-1) < 2.0)
    on |= (np.abs(idx[:, None, None] - gy[None, None, :]).min(-1) < 2.0)
    k = np.ones((3, 3), np.uint8)
    rim = wet & ~cv2.erode(wet.astype(np.uint8), k).astype(bool)
    cut = rim & on
    if cut.sum() < cellpx * 0.25:
        return wet
    D = 0.35 * cellpx
    d = cv2.distanceTransform((~cut).astype(np.uint8), cv2.DIST_L2, 5)
    depth = np.where(wet, np.maximum(level - height, 0), 0).astype(np.float32)
    local = cv2.GaussianBlur(depth, (0, 0), D) / np.maximum(cv2.GaussianBlur(wet.astype(np.float32), (0, 0), D), 1e-3)
    ramp = np.clip(1 - d / D, 0, 1) ** 2
    # Where the bed is flat its contours run parallel to the cut, so a slow wobble (fixed seed) bends them as a shore.
    wob = cv2.GaussianBlur(np.random.default_rng(7).standard_normal(wet.shape).astype(np.float32), (0, 0), 0.08 * cellpx)
    wob = wob / (wob.std() + 1e-6)
    keep = wet & (depth > 1.5 * local * ramp * np.exp(0.6 * wob)) & (d > 0.06 * cellpx * np.exp(0.5 * wob))
    keep = cv2.GaussianBlur(keep.astype(np.float32), (0, 0), max(2.0, 0.05 * cellpx))
    a = np.clip((1.5 * D - d) / (0.5 * D), 0, 1)                # the rounded shore near a cut, fading out beyond D
    out = (keep * a + wet * (1 - a)) > 0.5
    out &= wet
    n, lab, st, _ = cv2.connectedComponentsWithStats(out.astype(np.uint8), connectivity=8)
    out = np.isin(lab, np.nonzero(st[:, 4] >= 60)[0][1:])
    print(f'  round_cuts: {int(cut.sum())} px of straight shore on cell edges; water {wet.mean():.3%} -> {out.mean():.3%}')
    return out

def ragged(m, amp, seed=11):
    """m (the mist beyond the land, at G) with a natural edge (WORLDS 'ragged': amp px at G): the corners rounded and
    the straight cell edges wobbled by about amp px, so land that is a block of whole cells (ksws07World) reads as a
    snowfield fading into cloud. Only the mist joined to the picture's edge is kept, and no specks of land in it."""
    d = (cv2.distanceTransform(m.astype(np.uint8), cv2.DIST_L2, 5)
         - cv2.distanceTransform((~m).astype(np.uint8), cv2.DIST_L2, 5)).astype(np.float32)   # positive in the mist
    d = cv2.GaussianBlur(d, (0, 0), amp)
    rng = np.random.default_rng(seed)
    noise = np.zeros(m.shape, np.float32)
    for s, wgt in ((2.5 * amp, 1.0), (0.9 * amp, 0.55), (0.3 * amp, 0.25)):
        n = cv2.GaussianBlur(rng.standard_normal(m.shape).astype(np.float32), (0, 0), s)
        noise += wgt * n / (n.std() + 1e-6)
    out = (d + amp * noise / noise.std()) > 0
    _, lab, st, _ = cv2.connectedComponentsWithStats(out.astype(np.uint8), connectivity=4)
    edge = np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))
    out = np.isin(lab, edge[edge > 0])
    _, lab, st, _ = cv2.connectedComponentsWithStats((~out).astype(np.uint8), connectivity=8)
    return ~np.isin(lab, np.nonzero(st[:, 4] >= 400)[0][1:])  # land specks under 400 px go to the mist


def truth(w, side, work):
    """Stage 1: water-<side>.png and plain.png."""
    wfile, plain_file = work / f'water-{side}.png', work / 'plain.png'
    if wfile.exists() and plain_file.exists():
        return load_mask(wfile)
    if WORLDS.get(w['world'], {}).get('objects'):               # no LAND at all (Apocrypha): its ground is objects
        return objects_truth(w, side, work)
    try:
        t = terrain.load(w['world'])
    except ValueError:                                          # terrain.read finds no LAND record at all
        raise SystemExit(f'{w["world"]} has no land records: nothing to paint over') from None
    if not np.isfinite(t['height']).any():
        raise SystemExit(f'{w["world"]} has no land records: nothing to paint over')
    height, level = heights_on(w, t, side)
    use_lod = WORLDS.get(w['world'], {}).get('lod')             # LAND for only part of the square (BSHeartland): the
    if use_lod:                                                 # rest from the terrain LOD (opt-in, WORLDS 'lod'; lod.py)
        height, level, known = lod.over(w, t, side, heights_on)
    wet = np.isfinite(level) & (height < np.nan_to_num(level, nan=-1e9))
    if use_lod:
        wet = lod.clean(wet, CELL * side / (kit.square(w)[2] - kit.square(w)[0]), known)
    if np.isfinite(t['water']).any():                           # a cell with no land and no water flag (Olenveld has
        wet |= height < -5e4                                    # 891) shows nothing in game: the sea on the map,
        wet |= ~np.isfinite(level) & (height < np.nanmax(t['water']) - 1000)   # and so is its blend into a wet cell
    beyond = WORLDS.get(w['world'], {}).get('beyond')            # an inland world (Forgotten Vale, Blackreach): beyond
    mist = beyond in ('mist', 'rock')                           # its land lie peaks and cloud (or cavern rock), not sea
    if mist:                                                    # lie peaks and cloud, not sea (opt-in, WORLDS 'beyond'):
        wet &= height > -5e4                                    # no water beyond the land, nor any reaching the edge
        n, lab = cv2.connectedComponents(wet.astype(np.uint8), connectivity=4)
        edge = np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))
        wet &= ~np.isin(lab, edge[edge > 0])
        del lab
    least = WORLDS.get(w['world'], {}).get('min_water', 0)      # px at full size (opt-in): slivers a few px wide along
    if least:                                                   # cell edges, and specks, are no water a map can show
        wet = cv2.morphologyEx(wet.astype(np.uint8), cv2.MORPH_OPEN, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (5, 5)))
        n, lab, st, _ = cv2.connectedComponentsWithStats(wet, connectivity=8)
        wet = np.isin(lab, np.nonzero(st[:, 4] >= least)[0][1:])
        del lab
    if WORLDS.get(w['world'], {}).get('round_cuts'):            # (opt-in) water a cell edge cuts off dead straight
        work.mkdir(parents=True, exist_ok=True)                # gets a shore along the terrain instead; the
        mask_png(wet).save(work / f'water-{side}-guide.png')    # paintings are fitted on the water as the guide had it
        wet = round_cuts(w, wet, height, level)
    work.mkdir(parents=True, exist_ok=True)
    mask_png(wet).save(wfile)

    # The plain guide at G: the kit's land lightened, the relief shaded, the water flat blue.
    h2, _ = heights_on(w, t, G)
    if use_lod:
        h2, _, known2 = lod.over(w, t, G, heights_on)
    wet2 = load_mask(wfile, G)
    land = np.asarray(Image.open(KIT / w['folder'] / 'land.png').convert('RGB').resize((G, G), Image.LANCZOS), np.float32)
    grey = land.mean(-1, keepdims=True)
    base = np.clip((land * 0.75 + grey * 0.25) * 1.25 + 55, 0, 255)
    stretch = WORLDS.get(w['world'], {}).get('stretch')         # (opt-in, WORLDS 'stretch': (lo, hi) kit greys) pale
    if stretch:                                                 # land whose detail the lightening washes out white
        lo, hi = stretch                                        # (ksws07World's gorge): lo to 130, hi to 250, cool grey
        west, south, east, north = kit.square(w)                # the kit's faint seams along cell edges (its LOD's
        cx = (np.arange(np.ceil(west / CELL), np.floor(east / CELL) + 1) * CELL - west) / (east - west) * G   # edge),
        cy = (north - np.arange(np.ceil(south / CELL), np.floor(north / CELL) + 1) * CELL) / (north - south) * G
        idx = np.arange(G) + 0.5                                # which stretching would show, closed over
        near_v = np.abs(idx[:, None] - cx[None, :]).min(-1) < 6
        near_h = np.abs(idx[:, None] - cy[None, :]).min(-1) < 6
        g = grey[..., 0]
        g = np.where(near_h[:, None], cv2.morphologyEx(g, cv2.MORPH_CLOSE, np.ones((9, 1), np.uint8)), g)
        g = np.where(near_v[None, :], cv2.morphologyEx(g, cv2.MORPH_CLOSE, np.ones((1, 9), np.uint8)), g)
        base = np.clip(130 + (g[..., None] - lo) / (hi - lo) * 120, 0, 255) * np.array((0.965, 0.985, 1.0), np.float32)
    hh = np.where(h2 > -9e4, h2, np.nan)
    hh = np.where(np.isfinite(hh), hh, np.nanmin(hh) if np.isfinite(hh).any() else 0)
    gr, gc = np.gradient(hh)
    scale = 128 / ((kit.square(w)[2] - kit.square(w)[0]) / G)   # the slope per 128 units, as guide.py shades Tamriel
    shade = np.clip(1 + (gc + gr) * scale / 900, 0.55, 1.35)[..., None]
    if stretch:                                                 # the kit carries the drawing; the heights are flat cells
        shade = np.ones_like(shade)                             # stepped at their edges, which would shade as lines
    holes = WORLDS.get(w['world'], {}).get('holes')             # (opt-in, WORLDS 'holes': (u, v) spots) land the kit
    if holes:                                                   # shows blank (its background colour, enclosed): the
        bg = np.median(np.concatenate([land[0], land[-1], land[:, 0], land[:, -1]]), 0)   # land's colours around it
        blank = cv2.morphologyEx((np.abs(land - bg).sum(-1) < 24).astype(np.uint8), cv2.MORPH_OPEN, np.ones((9, 9), np.uint8))
        _, lab = cv2.connectedComponents(blank, connectivity=4)  # carried in, the relief still shaded over them
        ids = [lab[min(int(v * G), G - 1), min(int(u * G), G - 1)] for u, v in holes]
        hole = cv2.dilate(np.isin(lab, [i for i in ids if i > 0]).astype(np.uint8), np.ones((21, 21), np.uint8)).astype(bool)
        base = np.where(hole[..., None], fill_from(base, ~hole), base)
        flat = soft(hole, 6)[..., None]                         # its terraced heights shaded faintly, as plain snow
        shade = shade * (1 - flat) + (1 + (shade - 1) * 0.25) * flat
    img = np.clip(base * shade, 0, 255)
    img[wet2] = (96, 140, 190)
    if mist:                                                    # beyond the land: pale cloud, softly edged (where the
        bg = np.median(np.concatenate([land[0], land[-1], land[:, 0], land[:, -1]]), 0)  # kit shows no land, from the edge)
        none = (np.abs(land - bg).sum(-1) < 24).astype(np.uint8)
        none = cv2.morphologyEx(none, cv2.MORPH_OPEN, np.ones((9, 9), np.uint8))
        _, lab = cv2.connectedComponents(none, connectivity=4)
        edge = np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))
        out_m = ((h2 <= -9e4) | np.isin(lab, edge[edge > 0])) & ~wet2
        if WORLDS.get(w['world'], {}).get('ragged'):            # (opt-in) a block of whole cells given a natural edge
            beyond_kit = cv2.dilate(out_m.astype(np.uint8), np.ones((15, 15), np.uint8)).astype(bool)
            out_m = ragged(out_m, WORLDS[w['world']]['ragged']) & ~wet2
            _, lab_d = cv2.connectedComponents((grey[..., 0] < 155).astype(np.uint8), connectivity=8)
            dark = np.isin(lab_d, np.setdiff1d(lab_d[beyond_kit], [0])).astype(np.uint8)   # the kit's dark edge beyond the land
            blank = cv2.dilate(none | dark, np.ones((7, 7), np.uint8)).astype(bool) | out_m   # land the kit shows blank, and
            img = np.where(blank[..., None], fill_from(img, ~blank), img)                # under the mist, the land's colours
            rim = np.exp(-cv2.distanceTransform((~out_m).astype(np.uint8), cv2.DIST_L2, 5) / 14)[..., None]
            img = img * (1 - 0.55 * rim) + np.array((178, 192, 212), np.float32) * 0.55 * rim  # pale land shows on the mist
            for m in markers(w):
                d = cv2.distanceTransform((~out_m).astype(np.uint8), cv2.DIST_L2, 5)[min(int(m['v'] * G), G - 1), min(int(m['u'] * G), G - 1)]
                print(f'  ragged: {m["name"]} {d:.0f} px (at {G}) from the mist')
        a = soft(out_m, 12)[..., None]
        img = img * (1 - a) + np.array((228, 228, 226) if beyond == 'mist' else (120, 108, 94), np.float32) * a
    if use_lod:                                                 # the LOD-only country paler, no land at all paper
        img = lod.faint(img, known2 | wet2, h2)
    Image.fromarray(img.astype(np.uint8)).save(plain_file)
    return wet


def objects_truth(w, side, work):
    """Stage 1 for a world with no LAND records whose ground is placed objects (WORLDS 'objects'; objects.py): the
    land is where the base game's object LOD stands, seen from above; everything else is its sea. The guide: the sea
    in dark ink, the objects pale, lighter the higher they stand, with a dark rim so the small ones read."""
    import objects

    def solid(m):
        """The objects closed over gaps of a few px at 2048 (a ring of pillars, a walkway's posts) and their enclosed
        holes filled, so each group reads as one island."""
        r = max(1, round(4 * m.shape[0] / G))
        m = cv2.morphologyEx(m.astype(np.uint8), cv2.MORPH_CLOSE, cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r + 1,) * 2))
        n, lab = cv2.connectedComponents(1 - m, connectivity=4)
        edge = np.unique(np.concatenate([lab[0], lab[-1], lab[:, 0], lab[:, -1]]))
        return m.astype(bool) | ~np.isin(lab, edge)
    mask, _ = objects.raster(w, side)
    mask = solid(mask)
    wet = ~mask
    work.mkdir(parents=True, exist_ok=True)
    mask_png(wet).save(work / f'water-{side}.png')
    m2, top = objects.raster(w, G)
    m2 = solid(m2)
    lo, hi = (np.nanpercentile(top, 5), np.nanpercentile(top, 95)) if m2.any() else (0, 1)
    lift = np.clip((np.nan_to_num(top, nan=lo) - lo) / max(hi - lo, 1), 0, 1)[..., None]
    img = np.empty((G, G, 3), np.float32)
    img[:] = (22, 34, 28)
    pale = np.array((150, 138, 112), np.float32) + lift * np.array((80, 78, 70), np.float32)
    img = np.where(m2[..., None], pale, img)
    rim = cv2.dilate(m2.astype(np.uint8), np.ones((3, 3), np.uint8)).astype(bool) & ~m2
    img[rim] = (8, 12, 10)
    Image.fromarray(img.astype(np.uint8)).save(work / 'plain.png')
    return wet


# -- fitting a painting onto the truth ----------------------------------------------------------------------------------

SEA_BELOW = 0   # set by main from WORLDS 'sea_below' for a world whose sea is dark ink, not blue


def water_of(painting):
    """Where a painting is water: clearly bluer than red (the parchment, snow and inks are all warmer or grey). At
    full size (past 2880 a side) the blueness is median-filtered over 5 px first, so the sea's own fine ink (its
    ripple lines and grain, 1 to 3 px wide) is not taken for specks of land."""
    a = np.asarray(painting.convert('RGB'), np.int16)
    if SEA_BELOW:                                               # a dark ink sea (Apocrypha, WORLDS 'sea_below'): water
        lum = cv2.GaussianBlur(a.mean(-1).astype(np.float32), (0, 0), 1.0 if a.shape[0] <= 2880 else 2.0)
        return lum < SEA_BELOW                                  # is what is darker than that, its ink lines blurred in
    blue = a[..., 2] - a[..., 0]
    if a.shape[0] > 2880:
        blue = cv2.medianBlur(np.clip(blue + 128, 0, 255).astype(np.uint8), 5).astype(np.int16) - 128
    return blue > 14


def soft(m, sigma):
    return cv2.GaussianBlur(m.astype(np.float32), (0, 0), sigma)


def warp(img, A, side, interp=cv2.INTER_LINEAR):
    """img (any size) read through the affine A, which takes a picture pixel (x, y, 1) at `side` to img's pixel."""
    s = img.shape[0] / side
    M = (np.asarray(A, np.float64) * s).astype(np.float32)
    return cv2.warpAffine(img, M, (side, side), flags=interp | cv2.WARP_INVERSE_MAP, borderMode=cv2.BORDER_REFLECT)


def global_fit(painted, truth_m):
    """The affine (2 x 3, picture pixel -> painting pixel, both at the masks' side) that lays the painting's water
    best over the truth's: moments for a start, then ECC on blurred masks, coarse to fine."""
    side = truth_m.shape[0]
    if truth_m.mean() < 0.002 or truth_m.mean() > 0.998:
        return np.array([[1, 0, 0], [0, 1, 0]], np.float64)

    # A start: of the scales 0.6 to 1.6 about the middle, the one whose best shift (FFT cross-correlation of the
    # blurred land at 256) lays the truth's land most like the painting's.
    R = 256
    small = lambda m: soft(cv2.resize((~m).astype(np.float32), (R, R), interpolation=cv2.INTER_AREA), 2)
    t0, p0 = small(truth_m), small(painted)
    pz = np.zeros((2 * R, 2 * R), np.float32)
    pz[:R, :R] = p0 - p0.mean()
    fp = np.fft.rfft2(pz)
    c = (R - 1) / 2
    best = (-np.inf, 1.0, 0.0, 0.0)
    for s in np.geomspace(0.6, 1.6, 41):
        S = np.float32([[1 / s, 0, c - c / s], [0, 1 / s, c - c / s]])   # Ts(y) = truth(c + (y - c) / s)
        ts = cv2.warpAffine(t0, S, (R, R), flags=cv2.INTER_LINEAR, borderMode=cv2.BORDER_CONSTANT, borderValue=0)
        tz = np.zeros((2 * R, 2 * R), np.float32)
        tz[:R, :R] = ts - ts.mean()
        corr = np.fft.irfft2(fp * np.conj(np.fft.rfft2(tz)), tz.shape)
        score = corr / (np.linalg.norm(tz) + 1e-6)
        dy, dx = np.unravel_index(score.argmax(), score.shape)
        if score[dy, dx] > best[0]:
            best = (score[dy, dx], s, (dx + R) % (2 * R) - R, (dy + R) % (2 * R) - R)
    _, s, dx, dy = best
    f = side / R
    # painting(c + s (x - c) + d) ~ truth(x), in pixels at `side`
    cs = (side - 1) / 2
    A = np.array([[s, 0, cs * (1 - s) + dx * f], [0, s, cs * (1 - s) + dy * f]], np.float64)

    # Then ECC on the blurred masks, coarse to fine, counting only the truth's land and the sea near it.
    near = cv2.dilate((~truth_m).astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (side // 12 * 2 + 1,) * 2))
    for res, sigma in ((256, 3), (512, 3), (1024, 2.5), (2048, 2)):
        f = res / side
        t = soft(cv2.resize((~truth_m).astype(np.float32), (res, res), interpolation=cv2.INTER_AREA), sigma)
        p = soft(cv2.resize((~painted).astype(np.float32), (res, res), interpolation=cv2.INTER_AREA), sigma)
        m = cv2.resize(near, (res, res), interpolation=cv2.INTER_NEAREST)
        M = A.copy().astype(np.float32)
        M[:, 2] *= f
        try:
            _, M = cv2.findTransformECC(t, p, M, cv2.MOTION_AFFINE,
                                        (cv2.TERM_CRITERIA_EPS | cv2.TERM_CRITERIA_COUNT, 300, 1e-7), m, 3)
        except cv2.error as e:
            print(f'  ECC at {res}: {str(e).splitlines()[-1][:120]}')
            continue
        A = M.astype(np.float64)
        A[:, 2] /= f
    return A


def disagreement(painted, truth_m, near_only=True):
    """The fraction of pixels whose water and land differ, and the mean distance (pixels) from each painted coast
    pixel to the truth's coast; with near_only, only within a twelfth of the side of the truth's land (a painted
    frame or a stain far out at sea is no misplaced coast, and enforce paints it over anyway)."""
    side = truth_m.shape[0]
    near = np.ones_like(truth_m) if not near_only else cv2.dilate(
        (~truth_m).astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (side // 12 * 2 + 1,) * 2)).astype(bool)
    diff = float((painted != truth_m)[near].mean())
    edge = lambda m: (m ^ cv2.erode(m.astype(np.uint8), np.ones((3, 3), np.uint8)).astype(bool))
    tc = edge(truth_m) | edge(~truth_m)
    pc = (edge(painted) | edge(~painted)) & near
    if not tc.any() or not pc.any():
        return diff, 0.0
    dist = cv2.distanceTransform((~tc).astype(np.uint8), cv2.DIST_L2, 5)
    return diff, float(dist[pc].mean())


def fill_from(img, keep, sigma_list=(1, 2, 4, 8, 16, 32, 64, 128)):
    """img with the pixels outside `keep` filled from the kept pixels nearby (a push-pull of blurs), as float."""
    img = img.astype(np.float32)
    k = keep.astype(np.float32)
    out = img * k[..., None]
    have = k.copy()
    for s in sigma_list:
        num = cv2.GaussianBlur(img * k[..., None], (0, 0), s)
        den = cv2.GaussianBlur(k, (0, 0), s)[..., None]
        take = (have < 0.5)[..., None] & (den > 1e-3)
        out = np.where(take, num / np.maximum(den, 1e-6), out)
        have = np.where(take[..., 0], 1, have)
    if (have < 0.5).any() and keep.any():                      # beyond every blur's reach: the kept pixels' mean
        out[have < 0.5] = img[keep].mean(0)
    return out


def enforce(img, truth_m, feather=1.5, calm=False):
    """The painting (H x W x 3 uint8) with its water and land made the truth's: wherever its water_of disagrees,
    painted sea (or land) is filled in from nearby, carrying the fine grain of the painting's own sea (or land) so
    the fill is not flat; feathered by `feather` px. With calm (WORLDS 'calm': True, at full size), painted sea is
    filled from sea without its dark ink (the ripple lines round a misplaced coast), so no chopped ripples are carried in."""
    painted = water_of(Image.fromarray(img))
    wrong_sea = truth_m & ~painted       # should be water, painted as land
    wrong_land = ~truth_m & painted      # should be land, painted as water
    if not (wrong_sea.any() or wrong_land.any()):
        return img
    # Grow the wrong areas by a pixel or two, so the painted ink of the misplaced coast goes with them.
    grow = lambda m, r: cv2.dilate(m.astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r + 1,) * 2)).astype(bool)
    r = max(1, img.shape[0] // 2048)
    sea_bad = grow(wrong_sea, 2 * r) & truth_m
    land_bad = grow(wrong_land, 2 * r) & ~truth_m
    sea_ok = truth_m & painted & ~grow(~painted, 3 * r)          # sea well clear of any painted coast
    land_ok = ~truth_m & ~painted & ~grow(painted, 3 * r)
    out = img.astype(np.float32)
    for bad, ok in ((sea_bad, sea_ok), (land_bad, land_ok)):
        if not bad.any() or not ok.any():
            continue
        ys, xs = np.nonzero(bad)
        pad = 160 * r
        y0, y1, x0, x1 = max(ys.min() - pad, 0), min(ys.max() + pad + 1, img.shape[0]), max(xs.min() - pad, 0), min(xs.max() + pad + 1, img.shape[1])
        sub, keep, b = out[y0:y1, x0:x1], ok[y0:y1, x0:x1], bad[y0:y1, x0:x1]
        if calm and ok is sea_ok:
            lum = sub.mean(-1)
            inked = cv2.dilate((lum < cv2.GaussianBlur(lum, (0, 0), 6 * r) - 10).astype(np.uint8), np.ones((3, 3), np.uint8))
            src = keep & ~inked.astype(bool)
            src = src if src.any() else keep
        else:
            src = keep
        base = fill_from(sub, keep)
        # Grain: the kept pixels' detail (minus their local mean), shifted in from a little way off.
        detail = sub - cv2.GaussianBlur(sub, (0, 0), 3 * r)
        grain = np.zeros_like(sub)
        got = np.zeros(b.shape, bool)
        for d in (6, 12, 24, 48, 96, 192, 384):
            for dy, dx in ((0, d), (d, 0), (0, -d), (-d, 0), (d, d), (-d, -d), (d, -d), (-d, d)):
                src_ok = np.roll(src, (dy * r, dx * r), (0, 1))
                take = b & ~got & src_ok
                grain[take] = np.roll(detail, (dy * r, dx * r), (0, 1))[take]
                got |= take
        if src is not keep and got.any():                         # calm grain: no ink, so no brighter on average
            grain[got] -= grain[got].mean(0)
        fill = np.clip(base + grain, 0, 255)
        a = soft(b, feather)[..., None]
        a = np.maximum(a, b[..., None].astype(np.float32))       # wrong pixels are all fill; feathered outward
        out[y0:y1, x0:x1] = sub * (1 - a) + fill * a
    return out.round().clip(0, 255).astype(np.uint8)


def move_islands(img, truth_m, reach=G // 8):
    """Small islands far out at sea that the model painted off their place (the fit lays the big land; the drift does
    not reach that far): each painted islet, with its ring of ripples, is lifted to the truth's islet near it, and its
    old place is covered with open sea from close by. Opt-in per world (WORLDS 'islands': True)."""
    arr = np.asarray(img.convert('RGB'))
    out = arr.astype(np.float32).copy()
    pw = water_of(img)
    tl, pl = (~truth_m).astype(np.uint8), (~pw).astype(np.uint8)
    nt, lt, st, ct = cv2.connectedComponentsWithStats(tl, connectivity=8)
    npc, lp, sp, cp = cv2.connectedComponentsWithStats(pl, connectivity=8)
    total = max(int(tl.sum()), 1)
    clear = lambda m, r: ~cv2.dilate(m.astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r + 1,) * 2)).astype(bool)
    used, moves = set(), []
    for i in range(1, nt):
        area = st[i, 4]
        if area < 12 or area > 0.02 * total:
            continue
        tm = lt == i
        hits = lp[tm]
        if hits.any() and np.bincount(hits[hits > 0]).max() > 0.6 * area:   # already in place
            continue
        best = None
        for j in range(1, npc):
            if j in used or not (0.25 * area <= sp[j, 4] <= 4 * area):
                continue
            d = float(np.hypot(*(cp[j] - ct[i])))
            on = lt[lp == j]
            if d > reach or ((on > 0) & (on != i)).mean() > 0.2:          # lying on other land: not this islet
                continue
            score = d * (1 + abs(np.log(sp[j, 4] / area)))
            if best is None or score < best[0]:
                best = (score, j)
        if best:
            used.add(best[1])
            moves.append((best[1], *np.round(ct[i] - cp[best[1]]).astype(int)))
    if not moves:
        return img
    sea_ok = truth_m & pw & clear(~truth_m | ~pw, 24)
    for j, dx, dy in moves:
        pad = int(np.clip(np.sqrt(sp[j, 4]) * 1.2, 16, 64))
        x0, y0 = max(sp[j, 0] - pad, 0), max(sp[j, 1] - pad, 0)
        x1, y1 = min(sp[j, 0] + sp[j, 2] + pad, G), min(sp[j, 1] + sp[j, 3] + pad, G)
        dist = cv2.distanceTransform((lp[y0:y1, x0:x1] != j).astype(np.uint8), cv2.DIST_L2, 5)
        a = np.clip(1 - (dist - pad * 0.55) / (pad * 0.45), 0, 1)[..., None]
        h, wd = y1 - y0, x1 - x0
        # The old place: open sea from the nearest spot that is all clear sea.
        for r in (1.2, 1.6, 2.2, 3.0, 4.0):
            for ox, oy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (-1, -1), (1, -1), (-1, 1)):
                sx, sy = x0 + int(ox * r * wd), y0 + int(oy * r * h)
                if 0 <= sx and sx + wd <= G and 0 <= sy and sy + h <= G and sea_ok[sy:sy + h, sx:sx + wd].all():
                    out[y0:y1, x0:x1] = out[y0:y1, x0:x1] * (1 - a) + arr[sy:sy + h, sx:sx + wd] * a
                    break
            else:
                continue
            break
    for j, dx, dy in moves:                                     # then the islets, from the painting as it was
        pad = int(np.clip(np.sqrt(sp[j, 4]) * 1.2, 16, 64))
        x0, y0 = max(sp[j, 0] - pad, 0), max(sp[j, 1] - pad, 0)
        x1, y1 = min(sp[j, 0] + sp[j, 2] + pad, G), min(sp[j, 1] + sp[j, 3] + pad, G)
        tx0, ty0, tx1, ty1 = x0 + dx, y0 + dy, x1 + dx, y1 + dy
        if tx0 < 0 or ty0 < 0 or tx1 > G or ty1 > G:
            continue
        dist = cv2.distanceTransform((lp[y0:y1, x0:x1] != j).astype(np.uint8), cv2.DIST_L2, 5)
        a = np.clip(1 - (dist - pad * 0.55) / (pad * 0.45), 0, 1)[..., None]
        out[ty0:ty1, tx0:tx1] = out[ty0:ty1, tx0:tx1] * (1 - a) + arr[y0:y1, x0:x1] * a
        print(f'  islet moved by {dx}, {dy} px to {tx0 + (x1 - x0) // 2}, {ty0 + (y1 - y0) // 2}')
    return Image.fromarray(out.round().clip(0, 255).astype(np.uint8))


def unmirrored(img, A, lo=0.0, hi=G - 1.0):
    """img (G x G, warped through A) with the bands A read from beyond the painting (BORDER_REFLECT's mirror image)
    redrawn as enforce fills: the colours nearby carried in, with the fine grain of the painting shifted in from close
    by, so no mirrored or copied shapes. The painting spans lo to hi in A's pixels (beyond 0 to G - 1 when it was
    painted over a padded guide)."""
    ys, xs = np.mgrid[0:G, 0:G].astype(np.float32)
    sx, sy = A[0, 0] * xs + A[0, 1] * ys + A[0, 2], A[1, 0] * xs + A[1, 1] * ys + A[1, 2]
    band = (sx < lo) | (sx > hi) | (sy < lo) | (sy > hi)
    if not band.any():
        return img
    out = img.astype(np.float32)
    base = fill_from(out, ~band)
    detail = out - cv2.GaussianBlur(out, (0, 0), 3)
    grain, got = np.zeros_like(out), np.zeros(band.shape, bool)
    for d in (8, 16, 32, 64, 128, 256):
        for dy, dx in ((0, d), (d, 0), (0, -d), (-d, 0), (d, d), (-d, -d), (d, -d), (-d, d)):
            take = band & ~got & np.roll(~band, (dy, dx), (0, 1))
            grain[take] = np.roll(detail, (dy, dx), (0, 1))[take]
            got |= take
    a = np.maximum(soft(band, 3), band)[..., None]
    out = out * (1 - a) + np.clip(base + grain, 0, 255) * a
    return out.round().clip(0, 255).astype(np.uint8)


MARGIN = 0   # set by main from WORLDS 'margin': px at G round the truth's land where the painting's own land may stand


def loosen(img, truth_m):
    """The truth enforce holds a painting to: the truth itself, or (MARGIN, for a world of small islands drawn as
    pictures, Apocrypha) the truth with the painting's own land kept within MARGIN of the truth's land, so an island
    keeps its drawn edge (a tower, a plinth) instead of being cut to the object LOD's bare outline. Land anywhere
    else is still painted over, and every pixel of the truth's land is still land."""
    if not MARGIN:
        return truth_m
    painted = water_of(img if isinstance(img, Image.Image) else Image.fromarray(img))
    r = max(1, round(MARGIN * truth_m.shape[0] / G))
    near = cv2.dilate((~truth_m).astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r + 1,) * 2)).astype(bool)
    return truth_m & ~(near & ~painted)


MIST = None   # set by main for a world fitted on its land's edge against the mist (WORLDS 'fit_edge'): mist at G


def mist_from_guide(plain):
    """Where the plain guide shows the mist beyond the land (worlds with 'beyond': 'mist'): the pale even colour it was
    given there, cleaned of specks; True is mist."""
    a = np.asarray(plain.convert('RGB').resize((G, G), Image.LANCZOS), np.float32)
    m = (np.abs(a - np.array((228, 228, 226), np.float32)).sum(-1) < 14).astype(np.uint8)
    m = cv2.morphologyEx(m, cv2.MORPH_OPEN, np.ones((5, 5), np.uint8))
    return cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((5, 5), np.uint8)).astype(bool)


def mist_of(painting):
    """Where a painting is the mist beyond the land: smooth wash with no ink drawing in it. The land is all fine ink
    (hachures, trees, rocks), so its local contrast is several times the mist's (about 22 against 5 grey levels over
    15 px on the Soul Cairn); the contrast is smoothed so a quiet patch inside the land does not read as mist."""
    g = np.asarray(painting.convert('L').resize((G, G), Image.LANCZOS), np.float32)
    mu = cv2.blur(g, (15, 15))
    sd = np.sqrt(np.maximum(cv2.blur(g * g, (15, 15)) - mu * mu, 0))
    m = (cv2.GaussianBlur(sd, (0, 0), 6) < 10).astype(np.uint8)
    m = cv2.morphologyEx(m, cv2.MORPH_OPEN, np.ones((9, 9), np.uint8))
    return cv2.morphologyEx(m, cv2.MORPH_CLOSE, np.ones((9, 9), np.uint8)).astype(bool)


def fit_edge(painting, label='', whole=None):
    """fit() for a world with no water (Soul Cairn): the same global affine and drift, laid on the land's edge against
    the mist (mist_of the painting onto MIST, the guide's) instead of on a coast. Nothing is enforced: the land fades
    into the mist in the game, so there is no hard shore to hold it to."""
    p = painting.convert('RGB')
    arr = np.asarray(p)
    before = disagreement(mist_of(p), MIST)
    A = global_fit(mist_of(p), MIST)
    M = A.copy()
    M[:, :2] *= arr.shape[0] / G
    M[:, 2] *= arr.shape[0] / G
    big = arr
    if whole is not None:
        big = np.asarray(whole.convert('RGB'))
        M[:, 2] += (whole.width - painting.width) / 2
    warp_ = lambda a, mode: cv2.warpAffine(a, M.astype(np.float32), (G, G), flags=cv2.INTER_AREA | cv2.WARP_INVERSE_MAP,
                                           borderMode=mode, borderValue=0)
    # Where the warp reads beyond the painting (a painting drawn larger than the guide is shrunk onto it), the mist
    # carries on: the painting with its land filled over from the mist round it, mirrored out, so no land is mirrored.
    mist = mist_of(Image.fromarray(big))
    mist = cv2.resize(mist.astype(np.uint8), (big.shape[1], big.shape[0]), interpolation=cv2.INTER_NEAREST).astype(bool)
    mist = cv2.erode(mist.astype(np.uint8), np.ones((15, 15), np.uint8)).astype(bool)
    small = max(1, big.shape[0] // 720)
    only_mist = fill_from(big[::small, ::small], mist[::small, ::small], (2, 4, 8, 16, 32, 64))
    only_mist = cv2.resize(only_mist, (big.shape[1], big.shape[0]), interpolation=cv2.INTER_LINEAR)
    only_mist = np.where(mist[..., None], big, only_mist).astype(np.uint8)
    inside = warp_(np.full(big.shape[:2], 255, np.uint8), cv2.BORDER_CONSTANT).astype(np.float32) / 255
    inside = soft(cv2.erode((inside > 0.99).astype(np.uint8), np.ones((9, 9), np.uint8)), 4)[..., None]
    img = warp_(big, cv2.BORDER_REFLECT) * inside + warp_(only_mist, cv2.BORDER_REFLECT) * (1 - inside)
    img = Image.fromarray(img.round().clip(0, 255).astype(np.uint8))
    after_global = disagreement(mist_of(img), MIST)
    drifted = img
    for _ in range(3):
        dx, dy, _off = atlas.drift(mist_of(drifted), MIST)
        drifted = atlas.pull(drifted, dx, dy)
    after = disagreement(mist_of(drifted), MIST)
    if after[1] < after_global[1]:                              # the drift only where it brings the edges closer
        img = drifted
    else:
        after = after_global
    nums = {'scale': float(np.sqrt(abs(np.linalg.det(A[:, :2])))), 'shift': [float(A[0, 2]), float(A[1, 2])],
            'raw': before, 'global': after_global, 'drift': after, 'held': after}
    print(f'{label}: affine scale {nums["scale"]:.3f}; land edge against the mist, differing pixels / mean edge distance '
          f'(px at {G}): raw {before[0]:.2%}/{before[1]:.1f}, global {after_global[0]:.2%}/{after_global[1]:.1f}, '
          f'drift {after[0]:.2%}/{after[1]:.1f}')
    return img, img, nums


def fit(painting, truth_m, label='', islands=False, whole=None, unmirror=False):
    """A painting (PIL) laid onto the truth at G: global affine, then the local drift field, then enforced.
    `whole`: the painting of a padded guide (WORLDS 'pad'), of which `painting` is the middle; the warp reads from it,
    so a painting the model drew a little enlarged still covers the picture's edges with its own drawing.
    `unmirror` (WORLDS 'unmirror'): where the warp reads beyond the painting's edge, a copy of the painting shifted in
    from further inside instead of its mirror image (a mirrored band shows on cloud or rock, not on open sea).
    Returns (fitted PIL at G, numbers)."""
    if MIST is not None:                                        # no water: fitted on the land's edge (WORLDS 'fit_edge')
        return fit_edge(painting, label, whole)
    p = painting.convert('RGB')
    arr = np.asarray(p)
    pw = water_of(p.resize((G, G), Image.LANCZOS))
    before = disagreement(pw, truth_m)
    A = global_fit(pw, truth_m)
    big = arr                                                   # warp the full painting straight to G
    side_scale = arr.shape[0] / G
    M = A.copy()
    M[:, :2] *= side_scale
    M[:, 2] *= side_scale
    if whole is not None:
        big = np.asarray(whole.convert('RGB'))
        M[:, 2] += (whole.width - painting.width) / 2
    fitted = cv2.warpAffine(big, M.astype(np.float32), (G, G), flags=cv2.INTER_AREA | cv2.WARP_INVERSE_MAP, borderMode=cv2.BORDER_REFLECT)
    if unmirror:
        e = 0 if whole is None else (whole.width - painting.width) / 2 / side_scale
        fitted = unmirrored(fitted, A, -e, G - 1 + e)
    after_global = disagreement(water_of(Image.fromarray(fitted)), truth_m)
    img = Image.fromarray(fitted)
    for _ in range(3 if 0.002 < truth_m.mean() < 0.998 else 0):    # no coast (Soul Cairn): nothing to drift onto
        dx, dy, _off = atlas.drift(water_of(img), truth_m)
        img = atlas.pull(img, dx, dy)
    if islands:
        img = move_islands(img, truth_m)
    after_drift = disagreement(water_of(img), truth_m)
    held = Image.fromarray(enforce(np.asarray(img), loosen(img, truth_m)))
    after = disagreement(water_of(held), truth_m)
    nums = {'scale': float(np.sqrt(abs(np.linalg.det(A[:, :2])))), 'shift': [float(A[0, 2]), float(A[1, 2])],
            'raw': before, 'global': after_global, 'drift': after_drift, 'held': after}
    print(f'{label}: affine scale {nums["scale"]:.3f}; differing pixels / mean coast distance (px at {G}): '
          f'raw {before[0]:.2%}/{before[1]:.1f}, global {after_global[0]:.2%}/{after_global[1]:.1f}, '
          f'drift {after_drift[0]:.2%}/{after_drift[1]:.1f}, held {after[0]:.2%}/{after[1]:.1f}')
    return img, held, nums


# -- stage 2: the land ----------------------------------------------------------------------------------------------------

LAND = """The first image is an accurate survey of {what}, seen from straight above, north up. Repaint it as {style}. The second image shows the style to match exactly: its ink, paper, colours, its textured blue sea wash with fine ripple lines around every shore, its white hand-hachured mountains with shaded relief, its small inked pines and its green and ochre washes. Ignore the second image's geography.

Keep the geography of the first image exactly: every coastline, island, islet, lake and river stays in the same place, at the same size and the same shape, and the land fills the square exactly as it does there. Do not move, rotate, crop, zoom, enlarge, shrink, tilt or simplify it. In the survey, blue is water: paint all of it, and only it, in the clear soft blue sea wash. White is snow and high mountain: draw white hachured mountains there, following the shaded relief. The grey and grey-green land is tundra, rock and pine forest: a faint green or ochre wash with small pines where it is darkest.

The sea runs to every edge of the square: no parchment margin, no border and no vignette around it.

Terrain only: no lettering of any kind, no title, no labels, no borders, no roads, no towns or buildings, no compass, no frame, no ships and no sea monsters. The map fills the whole square from edge to edge, flat and evenly lit as if scanned: no perspective, no table, no curled corners, no shadow or light falling across it from one side."""


def style_crop():
    """A crop of the Skyrim map's land (no names): the north-east coast, with islands, mountains, forest and sea."""
    im = Image.open(STYLE)
    return im.crop((4300, 900, 7300, 3900)).resize((1536, 1536), Image.LANCZOS)


def land(w, side, work, tries):
    out = work / 'land.png'
    truth_m = load_mask(work / f'water-{side}.png', G)
    if out.exists():
        return Image.open(out)
    guide_m = work / f'water-{side}-guide.png'                 # (round_cuts) the water the guide showed
    fit_m = load_mask(guide_m, G) if guide_m.exists() else truth_m
    plain = Image.open(work / 'plain.png').convert('RGB')     # loaded now: the tries share it across threads
    prompt = WORLDS[w['world']].get('prompt', LAND).format(what=WORLDS[w['world']]['what'], style=atlas.STYLE)
    if 'edges' in WORLDS[w['world']]:                           # a world with no sea round it says what is there instead
        prompt = prompt.replace('The sea runs to every edge of the square: no parchment margin',
                                WORLDS[w['world']]['edges'] + ': no parchment margin')
    ref = style_crop()
    pad = round(WORLDS[w['world']].get('pad', 0) * G)          # land to the edges: the guide mirrored out by `pad`
    if pad:
        plain = Image.fromarray(cv2.copyMakeBorder(np.asarray(plain), pad, pad, pad, pad, cv2.BORDER_REFLECT))

    def one(i):
        path = work / f'land-try-{i}.png'
        if not path.exists():
            atlas.edit(prompt, [plain, ref], '2880x2880').save(path)
        raw, whole = Image.open(path), None
        if pad:
            k = round(raw.width * pad / (G + 2 * pad))
            raw, whole = raw.crop((k, k, raw.width - k, raw.height - k)), raw
        drifted, held, nums = fit(raw, fit_m, path.name, WORLDS[w['world']].get('islands', False), whole,
                                  WORLDS[w['world']].get('unmirror', False))
        if fit_m is not truth_m:                                # fitted on the guide's water, held to the truth's
            held = Image.fromarray(enforce(np.asarray(drifted), truth_m))
            nums['held'] = disagreement(water_of(held), truth_m)
        drifted.save(work / f'land-try-{i}-fitted.png')
        held.save(work / f'land-try-{i}-held.png')
        return nums['drift'][1], held, nums
    results = atlas.together([lambda i=i: one(i) for i in range(tries)])
    best = min(range(len(results)), key=lambda i: results[i][0])
    print(f'best: land-try-{best}')
    results[best][1].save(out)
    (work / 'land.json').write_text(json.dumps({'best': best, 'tries': [r[2] for r in results]}, indent=1))
    return results[best][1]


# -- stage 3: full size ---------------------------------------------------------------------------------------------------

TILE = 2048


def starts(side):
    """Tile starts that cover the side from 0 to the end, with at least a quarter of a tile shared."""
    if side <= TILE:
        return [0]
    n = int(np.ceil((side - TILE) / (TILE * 3 / 4))) + 1
    return [int(round(v)) for v in np.linspace(0, side - TILE, n)]


def tile_shift(src, tile):
    """How far the model moved a tile's content (phase correlation of their luminance at 512): (dx, dy) in pixels at
    TILE, to read the tile at (x + dx, y + dy)."""
    g = lambda im: cv2.GaussianBlur(np.asarray(im.convert('L').resize((512, 512), Image.LANCZOS), np.float32), (0, 0), 1.5)
    a, b = g(src), g(tile)
    win = cv2.createHanningWindow((512, 512), cv2.CV_32F)
    (dx, dy), resp = cv2.phaseCorrelate(a, b, win)
    k = TILE / 512
    return (dx * k, dy * k) if resp > 0.05 and abs(dx) < 24 and abs(dy) < 24 else (0.0, 0.0)


def sharp(painting, side, work, truth_full):
    out = work / f'land-{side}.png'
    if out.exists():
        return Image.open(out)
    w_name = next((n for n in WORLDS if n.lower() == work.name), None)   # the folder is the world's name, lower case
    sharp_prompt = atlas.SHARP + (' ' + WORLDS[w_name]['sharp_note'] if 'sharp_note' in WORLDS.get(w_name, {}) else '')
    big = painting.resize((side, side), Image.LANCZOS)
    (work / 'tiles').mkdir(exist_ok=True)
    ss = starts(side)

    def one(x, y):
        path = work / 'tiles' / f'{x}-{y}.png'
        if not path.exists():
            for attempt in range(3):
                try:
                    atlas.edit(sharp_prompt, [big.crop((x, y, x + TILE, y + TILE))]).save(path)
                    break
                except Exception as e:
                    print(f'tile {x},{y}: {e}')
                    if attempt == 2:
                        raise
            print(f'tile {x},{y} drawn')
        return x, y, path
    tiles = atlas.together([lambda x=x, y=y: one(x, y) for y in ss for x in ss])

    total = np.zeros((side, side, 3), np.float32)
    weight = np.zeros((side, side, 1), np.float32)
    over = TILE - (ss[1] - ss[0]) if len(ss) > 1 else TILE // 4
    ramp = (np.minimum(np.arange(TILE) + 1, TILE - np.arange(TILE)).clip(max=over) / over).astype(np.float32)
    fade = (ramp[:, None] * ramp[None, :])[..., None]
    softb = lambda a: cv2.GaussianBlur(a, (0, 0), 24)
    moved = []
    for x, y, path in tiles:
        src = big.crop((x, y, x + TILE, y + TILE))
        tile = Image.open(path).convert('RGB').resize((TILE, TILE), Image.LANCZOS)
        dx, dy = tile_shift(src, tile)
        moved.append((x, y, round(dx, 1), round(dy, 1)))
        t = np.asarray(tile, np.float32)
        if dx or dy:
            M = np.float32([[1, 0, dx], [0, 1, dy]])
            t = cv2.warpAffine(t, M, (TILE, TILE), flags=cv2.INTER_LINEAR | cv2.WARP_INVERSE_MAP, borderMode=cv2.BORDER_REFLECT)
        s = np.asarray(src, np.float32)
        a = t + softb(s) - softb(t)          # the enlargement's broad colours, the tile's fine drawing
        total[y:y + TILE, x:x + TILE] += a * fade
        weight[y:y + TILE, x:x + TILE] += fade
    print('tile shifts (x, y, dx, dy):', [m for m in moved if m[2] or m[3]])
    result = (total / weight).clip(0, 255).round().astype(np.uint8)
    del total, weight
    if MIST is not None:                                        # the tiles draw land into open mist (they see a blur
        calm_m = cv2.erode(mist_of(painting).astype(np.uint8), np.ones((13, 13), np.uint8))   # and invent hills): the
        a = cv2.resize(soft(calm_m, 4), (side, side), interpolation=cv2.INTER_LINEAR)[..., None]  # mist stays the
        result = (result * (1 - a) + np.asarray(big, np.float32) * a).round().clip(0, 255).astype(np.uint8)  # painting's
    held_to = loosen(result, truth_full)                      # the truth, or with MARGIN the islands' drawn edges
    result = enforce(result, held_to, feather=2.5, calm=WORLDS.get(w_name, {}).get('calm', False))
    if WORLDS.get(w_name, {}).get('warm_land'):                # (opt-in) blue the model drew on land (Sovngarde's paths
        lv = ~cv2.dilate(held_to.astype(np.uint8), np.ones((7, 7), np.uint8)).astype(bool)   # read as streams) inked
        f = result.astype(np.float32)                           # sepia, so only the game's water is blue
        blu = (np.clip((f[..., 2] - f[..., 0]) / 30, 0, 1) * lv)[..., None]
        sep = f.mean(-1, keepdims=True) * np.array((1.04, 0.97, 0.84), np.float32)
        result = (f * (1 - blu) + sep * blu).round().clip(0, 255).astype(np.uint8)
    result = coastline(result, held_to)
    img = Image.fromarray(result)
    img.save(out)
    return img


def coastline(img, truth_m):
    """A thin ink line along the truth's every shore (sea, lakes and rivers), drawn just on the land's side, with a
    faint pale rim of sand inside it, as the Skyrim map has them."""
    side = truth_m.shape[0]
    k = side / 8192
    land_m = (~truth_m).astype(np.uint8)
    # Signed distance to the shore, in pixels: positive on land.
    d_land = cv2.distanceTransform(land_m, cv2.DIST_L2, 5)
    d_sea = cv2.distanceTransform(1 - land_m, cv2.DIST_L2, 5)
    sd = cv2.GaussianBlur(d_land - d_sea, (0, 0), 0.8)
    line_w = 2.6 * k
    ink = np.clip(1 - np.abs(sd - line_w * 0.5) / (line_w * 0.75), 0, 1)        # the line, centred just inside
    out = img.astype(np.float32)
    out = out * (1 - 0.82 * ink[..., None]) + np.array((58, 44, 30), np.float32) * 0.82 * ink[..., None]
    shade = np.clip(1 - (-sd) / (14 * k), 0, 1) * (sd < 0)                        # the sea a touch deeper at the shore
    out = out * (1 - 0.10 * shade[..., None])
    return out.round().clip(0, 255).astype(np.uint8)


# -- stage 4: the paper ---------------------------------------------------------------------------------------------------

def compass_ink(work_root):
    """The Skyrim map's compass rose lifted off its parchment, as a multiply layer (1 = no ink), 2400 px a side."""
    path = work_root / 'compass-ink.png'
    if path.exists():
        return Image.open(path)
    shipped = Image.open(SHIPPED).convert('RGB')
    cx, cy, R = 940, 7168, 1200
    crop = np.asarray(shipped.crop((cx - R, cy - R, cx + R, cy + R)), np.float32)
    yy, xx = np.mgrid[-R:R, -R:R]
    r = np.hypot(xx, yy)
    disc = r < 0.68 * R                       # the rose and its shadow; the neatline stays out (it is 870 px off)
    # The paper under the rose: the parchment around it, carried in.
    under = fill_from(crop, ~disc, (8, 16, 32, 64, 128, 256))
    under = cv2.GaussianBlur(under, (0, 0), 40)
    ratio = np.clip(crop / np.maximum(under, 1), 0, 1.15)
    ratio = ratio / np.median(ratio[(r > 0.62 * R) & (r < 0.68 * R)], axis=0)
    # The parchment's own grain out: small wobbles about the smooth shadow are paper, not ink.
    smooth = cv2.GaussianBlur(ratio, (0, 0), 6)
    ratio = np.where(np.abs(ratio - smooth).max(-1, keepdims=True) < 0.06, smooth, ratio)
    fade = np.clip((0.66 * R - r) / (0.08 * R), 0, 1)[..., None]
    ratio = 1 + (ratio - 1) * fade
    img = Image.fromarray((np.clip(ratio, 0, 1) * 255).round().astype(np.uint8))
    img.save(path)
    return img


def write(draw, text, x, y, font, fill, tracking=0.0, anchor='m'):
    """Text at pixel (x, y): its middle there (anchor 'm') or its left end (anchor 'l'), letters spaced by
    `tracking` of the font's size; vertically centred on the capital height."""
    space = font.size * tracking
    widths = [font.getlength(c) for c in text]
    total = sum(widths) + space * (len(text) - 1)
    x = x - total / 2 * (anchor == 'm')
    top, bottom = font.getbbox('H')[1], font.getbbox('H')[3]
    y = y - (top + bottom) / 2
    for c, wd in zip(text, widths):
        draw.text((x, y), c, font=font, fill=fill)
        x += wd + space
    return total


def markers(w):
    with (KIT / w['folder'] / 'markers.csv').open(encoding='utf-8') as f:
        return [dict(m, u=float(m['u']), v=float(m['v'])) for m in csv.DictReader(f)]


def place_labels(w, side, sizes):
    """Each named marker's label: the text and where it starts, to the right of the dot, never over another
    marker's dot or label; a name with no room there is left out (the game still labels the marker)."""
    ms = markers(w)
    spec = WORLDS[w['world']]
    dots = [(m['u'] * side, m['v'] * side) for m in ms]
    gap, r_dot = 0.011 * side, 0.006 * side
    placed, boxes = [], []
    order = [(n, True) for n in spec['major']] + [(n, False) for n in spec['named']]
    for name, major in order:
        m = next((m for m in ms if m['name'] == name), None)
        if m is None:
            print(f'  no marker named {name}')
            continue
        font = sizes['major'] if major else sizes['minor']
        wd = sum(font.getlength(c) for c in name) + font.size * 0.01 * (len(name) - 1)
        hgt = font.size * 0.75
        x, y = m['u'] * side, m['v'] * side
        # Where the label may go: right of the dot; with WORLDS 'places': 'any' (a crowded world, Solstheim), then left
        # of it, under it, over it, and right or left a line lower or higher.
        spots = [(x + gap, y)]
        if spec.get('places') == 'any':
            line = hgt * 1.5                                    # ... nearest first, up to two lines off and three gaps out
            more = [(x + k * gap, y + j * line) for k in (1, 2, 3) for j in (0, 1, -1, 2, -2)]
            more += [(x - k * gap - wd, y + j * line) for k in (1, 2, 3) for j in (0, 1, -1, 2, -2)]
            more += [(x - wd / 2, y + j * line) for j in (1, -1, 2, -2)]
            spots += sorted(more[1:], key=lambda s: np.hypot(s[0] + wd / 2 - x, s[1] - y))
        for x0, y0 in spots:
            box = (x0 - 8, y0 - hgt * 0.7, x0 + wd + 8, y0 + hgt * 0.7)
            off = box[2] > 0.97 * side or (box[0] < 0.03 * side and len(spots) > 1)
            hits_dot = any(box[0] - r_dot < dx < box[2] + r_dot and box[1] - r_dot < dy < box[3] + r_dot for dx, dy in dots)
            hits_box = any(not (box[2] < b[0] or box[0] > b[2] or box[3] < b[1] or box[1] > b[3]) for b in boxes)
            if not (off or hits_dot or hits_box):
                break
        else:
            print(f'  no room for {name} beside its marker: left unnamed')
            continue
        placed.append((name, x0, y0, font))
        boxes.append(box)
    return placed


def paper(w, art, side, work):
    art = art.convert('RGB')
    spec = WORLDS[w['world']]
    k = side / 8192
    names = Image.new('RGBA', (side, side), (0, 0, 0, 0))
    shape = Image.new('L', (side, side), 0)
    dn, ds = ImageDraw.Draw(names), ImageDraw.Draw(shape)
    font = lambda f, s: ImageFont.truetype(f, max(8, int(round(s * k))))

    def name(text, x, y, f, fill, tracking=0.0, anchor='m'):
        write(dn, text, x, y, f, fill + (255,), tracking, anchor)
        write(ds, text, x, y, f, 255, tracking, anchor)

    # Over a dark ink sea (SEA_BELOW) the lettering is pale and its glow dark, the other way round.
    INK_, SEA_INK_, GLOW = ((226, 212, 172), (176, 196, 160), (10, 16, 13)) if SEA_BELOW else (INK, SEA_INK, PARCHMENT)

    # The title and subtitle at the top, as on the Skyrim map. Over busy drawing (WORLDS 'busy_title': mountains or
    # cloud under the title) the rules stand clear of the diamond, they and the diamond get the glow too, the
    # subtitle is inked darker, and the title block's glow is fuller.
    busy = spec.get('busy_title', False)
    ty = 0.83 * (spec.get('title_at') == 'bottom')               # the title block at the foot (WORLDS 'title_at')
    name(spec['title'], 0.5 * side, (0.052 + ty) * side, font('palab.ttf', 440), INK_, 0.22)
    for x0, x1 in (((0.36, 0.478), (0.522, 0.64)) if busy else ((0.36, 0.488), (0.512, 0.64))):
        dn.line((x0 * side, (0.094 + ty) * side, x1 * side, (0.094 + ty) * side), fill=GOLD + (255,), width=max(2, int(6 * k)))
        if busy:
            ds.line((x0 * side, (0.094 + ty) * side, x1 * side, (0.094 + ty) * side), fill=255, width=max(2, int(6 * k)))
    cx, cy, r = 0.5 * side, (0.094 + ty) * side, 30 * k
    dn.polygon(((cx - r, cy), (cx, cy - r), (cx + r, cy), (cx, cy + r)), fill=INK_ + (255,))
    if busy:
        ds.polygon(((cx - r, cy), (cx, cy - r), (cx + r, cy), (cx, cy + r)), fill=255)
    name(spec['subtitle'], 0.5 * side, (0.128 + ty) * side, font('palai.ttf', 190), (30, 48, 72) if busy and not SEA_BELOW else SEA_INK_, 0.38)
    if busy:
        top = shape.copy()

    sizes = {'major': font('palab.ttf', 150), 'minor': font('palab.ttf', 92)}
    for text, x0, y, f in place_labels(w, side, sizes):
        name(text, x0, y, f, INK_, 0.01, 'l')

    glow = shape.filter(ImageFilter.MaxFilter(max(3, int(17 * k) | 1))).filter(ImageFilter.GaussianBlur(14 * k)).point(lambda p: int(p * 0.70))
    if busy:
        full = top.filter(ImageFilter.MaxFilter(max(3, int(41 * k) | 1))).filter(ImageFilter.GaussianBlur(26 * k)).point(lambda p: int(p * 0.88))
        glow = ImageChops.lighter(glow, full)
    art.paste(Image.new('RGB', (side, side), GLOW), mask=glow)
    art.paste(names, mask=names.getchannel('A'))

    # The neatline: a heavy ink line and a fine gold one inside it.
    d = ImageDraw.Draw(art)
    a, b = int(44 * k), int(66 * k)
    d.rectangle((a, a, side - 1 - a, side - 1 - a), outline=INK, width=max(2, int(7 * k)))
    d.rectangle((b, b, side - 1 - b, side - 1 - b), outline=GOLD, width=max(1, int(2 * k)))

    # The compass rose, bottom left, where the sea is open enough.
    rose = compass_ink(work.parent)
    n = int(2400 * k)
    rose = rose.resize((n, n), Image.LANCZOS)
    cu, cv = spec.get('compass_at', (0.115, 0.875))              # bottom left unless the world says (WORLDS 'compass_at')
    cxr, cyr = int(cu * side), int(cv * side)
    box = (cxr - n // 2, cyr - n // 2)
    # Over the sea it stands on a soft round of parchment, as the title does, so its ink reads as on the paper.
    yy, xx = np.mgrid[0:n, 0:n] - (n - 1) / 2
    rr = np.hypot(xx, yy) / n
    disc = Image.fromarray((np.clip((0.235 - rr) / 0.05, 0, 1) * 0.78 * 255).astype(np.uint8))
    if SEA_BELOW:                                               # a dark sea: no bright disc; the sea calmed under the
        art.paste(Image.new('RGB', (n, n), GLOW), box, mask=disc.point(lambda p: int(p * 0.6)))   # rose, which is
        under = np.asarray(art.crop(box + (box[0] + n, box[1] + n)), np.float32)                 # drawn in pale ink
        ink = 1 - np.asarray(rose.convert('RGB'), np.float32).mean(-1, keepdims=True) / 255
        out = under * (1 - ink) + np.array(INK_, np.float32) * ink
        art.paste(Image.fromarray(out.round().clip(0, 255).astype(np.uint8)), box)
        return art
    art.paste(Image.new('RGB', (n, n), PARCHMENT), box, mask=disc)
    under = art.crop(box + (box[0] + n, box[1] + n))
    art.paste(ImageChops.multiply(under, rose), box)
    return art


# -- the check and the previews ---------------------------------------------------------------------------------------------

def check(w, land_img, truth_full, side, nums):
    """The finished land's water against the truth at full size, and the marker preview."""
    lw = water_of(land_img)
    diff, dist = disagreement(lw, truth_full, near_only=False)
    edge = lambda m: (m ^ cv2.erode(m.astype(np.uint8), np.ones((3, 3), np.uint8)).astype(bool))
    tc = edge(truth_full) | edge(~truth_full)
    pc = edge(lw) | edge(~lw)
    dist_t = cv2.distanceTransform((~pc).astype(np.uint8), cv2.DIST_L2, 5)[tc]   # truth coast to painted coast
    if not dist_t.size:                                         # no water at all (Soul Cairn): no coast to measure
        dist_t = np.zeros(1, np.float32)
    # The sea's dense ripple lines are dark ink the classifier cannot call water; leave ink out for a second count.
    ink = cv2.dilate((np.asarray(land_img.convert('L')) < 110).astype(np.uint8), np.ones((5, 5), np.uint8)).astype(bool)
    diff_ink = float(((lw != truth_full) & ~ink).mean())
    lines = [f'{w["world"]} ({w["folder"]}) at {side} x {side}',
             f'land.png fit (at {G}): affine scale {nums.get("scale", 1):.3f}, shift {nums.get("shift")}',
             f'  differing pixels / mean coast distance (px at {G}): raw {nums["raw"][0]:.2%}/{nums["raw"][1]:.2f}, '
             f'after global fit {nums["global"][0]:.2%}/{nums["global"][1]:.2f}, after drift {nums["drift"][0]:.2%}/{nums["drift"][1]:.2f}, '
             f'held {nums["held"][0]:.2%}/{nums["held"][1]:.2f}',
             f'final land at {side}: pixels whose water/land differs from the truth: {diff:.4%} ({int(diff * side * side)} px); '
             f'{diff_ink:.4%} leaving out ink (within 2 px of a pixel darker than 110)',
             f'  mean distance painted coast -> truth coast: {dist:.2f} px; truth coast -> painted coast: mean {dist_t.mean():.2f} px, '
             f'95th percentile {np.percentile(dist_t, 95):.2f} px, max {dist_t.max():.1f} px']
    return diff, dist, lines


def preview(w, final, side, folder_prev):
    folder_prev.mkdir(parents=True, exist_ok=True)
    small = final.resize((2048, 2048), Image.LANCZOS)
    small.save(folder_prev / 'paper-2048.png')
    dotted = small.copy()
    d = ImageDraw.Draw(dotted)
    for m in markers(w):
        x, y = m['u'] * 2048, m['v'] * 2048
        d.ellipse((x - 5, y - 5, x + 5, y + 5), fill=(220, 20, 20), outline=(0, 0, 0), width=2)
    dotted.save(folder_prev / 'markers-2048.png')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--world', required=True)
    ap.add_argument('--tries', type=int, default=2, help='paintings of the whole map to choose from')
    ap.add_argument('--until', choices=['truth', 'land', 'tiles', 'paper'], default='paper')
    ap.add_argument('--pass-diff', type=float, default=0.002, help='the most differing pixels the check passes')
    ap.add_argument('--pass-dist', type=float, default=3.0, help='the most mean coast distance (px at full size) it passes')
    args = ap.parse_args()
    w = world(args.world)
    if w['world'] not in WORLDS:
        raise SystemExit(f'add {w["world"]} to WORLDS in {Path(__file__).name} (title, subtitle, what, names)')
    side = size_of(w)
    work = BUILD / 'atlas' / 'worlds2' / w['folder']
    global SEA_BELOW, MARGIN
    SEA_BELOW = WORLDS[w['world']].get('sea_below', 0)
    MARGIN = WORLDS[w['world']].get('margin', 0)
    truth_full = truth(w, side, work)
    global MIST
    if WORLDS[w['world']].get('fit_edge'):
        MIST = mist_from_guide(Image.open(work / 'plain.png'))
    print(f'{w["world"]}: {side} a side; water in {truth_full.mean():.1%} of the square')
    if args.until == 'truth':
        return
    painting = land(w, side, work, args.tries)
    if args.until == 'land':
        return
    art = sharp(painting, side, work, truth_full)
    if args.until == 'tiles':
        return
    nums = json.loads((work / 'land.json').read_text())
    nums = nums['tries'][nums['best']]
    diff, dist, lines = check(w, art, truth_full, side, nums)
    final = paper(w, art, side, work)
    final.save(work / 'paper.png')
    prev = BUILD / 'preview' / w['folder']
    preview(w, final, side, prev)
    ok = diff <= args.pass_diff and dist <= args.pass_dist
    if MARGIN:                                                  # islands drawn wider than their outline on purpose:
        lw, land_t = water_of(art), ~truth_full                 # every bit of the truth's land painted as land, and
        r = round(MARGIN * side / G)                            # no painted land beyond the margin round it
        near = cv2.dilate(land_t.astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (2 * r + 1,) * 2)).astype(bool)
        cover, stray = float((~lw)[land_t].mean()), float((~lw & ~near).mean())
        lines.append(f'islands (margin {MARGIN} px at {G}): truth land painted as land {cover:.2%}; painted land beyond '
                     f'the margin {stray:.4%} of the square')
        ok = cover >= 0.98 and stray <= 0.0005
    if MIST is not None:                                        # no water, no coast: the land's edge against the mist
        e_diff, e_dist = disagreement(mist_of(art), MIST)
        lines.append(f'land edge against the mist (at {G}, within a twelfth of the side of the land): {e_diff:.2%} of '
                     f'pixels differ, mean edge distance {e_dist:.2f} px')
        ok = diff <= args.pass_diff and e_dist <= args.pass_dist
    lines.append(f'check: {"PASSED" if ok else "FAILED"} (at most {args.pass_diff:.2%} differing, {args.pass_dist} px mean distance)')
    (prev / 'check.txt').write_text('\n'.join(lines) + '\n', encoding='utf-8')
    print('\n'.join(lines))
    if ok:
        out = BUILD / 'delivery' / w['folder']
        out.mkdir(parents=True, exist_ok=True)
        final.convert('RGBA').save(out / 'paper.png')
        print(f'-> {out / "paper.png"}')
    else:
        print(f'kept in {work / "paper.png"}; not delivered')


if __name__ == '__main__':
    main()
