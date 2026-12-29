"""Cuts the map markers' icons for the game's map movie, which loads them in place of its own.

    python tools/icons/dds.py

For each icon of the map group in tools/icons/manifest.json, and the quest marker, a 128 px file is saved to
data/Interface/Lodestar/markers/<key>.dds, DXT5 with every mip level. Every map marker reads from the exact
same canonical master in assets/icons/masters/<key>.png that sizes.py cuts for the compass and finder UI, so
the world map and compass always show identical icons. Place markers sit compactly (~0.58 of the transparent
128 px canvas, matching the inner glyph size of the former solid disks without any circle behind them) with a
tight silhouette-hugging dark contour and subtle drop shadow so they read cleanly over snow, parchment, and
forest alike. The map movie (Data/Interface/map.swf) loads them by Lodestar/markers/<key>.dds
(src/surfaces/map/Map.cpp). Needs Pillow.
"""
import io
import json
import struct
import sys

from PIL import Image, ImageFilter

from sizes import MANIFEST, MASTERS, ROOT

OUT = ROOT / "data" / "Interface" / "Lodestar" / "markers"
SIDE = 128
SPECIAL_KEYS = {"quest-marker", "map-player", "map-custom"}


def marker(glyph, side=SIDE, fill_ratio=0.58, rim_color=(18, 22, 28), rim_px=0.044):
    """Packs a transparent forged-metal marker master into a 128x128 transparent square where the glyph occupies
    `fill_ratio` of the frame (same compact footprint as the old inner glyph, with transparent surroundings instead
    of a solid disk). Adds a tight silhouette-hugging dark contour and subtle drop shadow for snow/parchment pop.
    Drawn at four times the target size, then reduced with Lanczos.
    """
    im = glyph.convert("RGBA")
    bbox = im.getchannel("A").point(lambda a: 255 if a > 12 else 0).getbbox()
    if bbox:
        im = im.crop(bbox)
    big = side * 4
    scale = (big * fill_ratio) / max(im.size)
    resized = im.resize((max(1, round(im.width * scale)), max(1, round(im.height * scale))), Image.LANCZOS)
    canvas = Image.new("RGBA", (big, big), (0, 0, 0, 0))
    px = (big - resized.width) // 2
    py = (big - resized.height) // 2

    a_full = Image.new("L", (big, big), 0)
    a_full.paste(resized.getchannel("A"), (px, py))

    rad = max(3, round(big * rim_px))
    if rad % 2 == 0:
        rad += 1
    rim_alpha = a_full.filter(ImageFilter.MaxFilter(rad)).filter(ImageFilter.GaussianBlur(max(1.0, big * 0.005)))
    rim_alpha = rim_alpha.point(lambda p: min(255, int(p * 1.15)))

    shadow = Image.new("RGBA", (big, big), (8, 8, 10, 0))
    sh_a = Image.new("L", (big, big), 0)
    sh_a.paste(rim_alpha, (0, max(2, round(big * 0.016))))
    sh_a = sh_a.filter(ImageFilter.GaussianBlur(big * 0.022)).point(lambda a: int(a * 0.72))
    shadow.putalpha(sh_a)
    canvas.alpha_composite(shadow)

    rim = Image.new("RGBA", (big, big), rim_color + (0,))
    rim.putalpha(rim_alpha)
    canvas.alpha_composite(rim)
    canvas.alpha_composite(resized, (px, py))
    return canvas.resize((side, side), Image.LANCZOS)


def dxt5(image):
    """The DXT5 blocks of image, as Pillow writes them, without its DDS header."""
    buffer = io.BytesIO()
    image.save(buffer, format="DDS", pixel_format="DXT5")
    return buffer.getvalue()[128:]


def dds(image):
    """A DXT5 DDS of image (RGBA, square) with every mip level down to 1 by 1, the header saying how many.

    The game draws a marker at about a quarter of the file's size: with no smaller levels in the file it
    drew nothing at all.
    """
    side = image.width
    levels = [image]
    while levels[-1].width > 1:
        size = levels[-1].width // 2
        levels.append(image.resize((size, size), Image.LANCZOS))
    blocks = b"".join(dxt5(level) for level in levels)
    flags = 0x1 | 0x2 | 0x4 | 0x1000 | 0x20000 | 0x80000  # caps, height, width, pixel format, mip count, linear size
    linear = max(1, (side + 3) // 4) ** 2 * 16
    header = struct.pack("<7I", 124, flags, side, side, linear, 0, len(levels)) + bytes(44)
    header += struct.pack("<2I4s5I", 32, 0x4, b"DXT5", 0, 0, 0, 0, 0)  # four-cc pixel format
    header += struct.pack("<5I", 0x1000 | 0x400000 | 0x8, 0, 0, 0, 0)  # a texture, with mip levels
    return b"DDS " + header + blocks


def main():
    icons = [i for i in json.loads(MANIFEST.read_text(encoding="utf-8"))["icons"] if i["group"] == "map" or i["key"] == "quest-marker"]
    OUT.mkdir(parents=True, exist_ok=True)
    missing = []
    wanted = set()
    for icon in icons:
        key = icon["key"]
        master = MASTERS / f"{key}.png"
        if not master.exists():
            missing.append(key)
            continue
        fill = 0.72 if key in SPECIAL_KEYS else 0.58
        with Image.open(master) as image:
            square = marker(image, SIDE, fill_ratio=fill)
        (OUT / f"{key}.dds").write_bytes(dds(square))
        wanted.add(f"{key}.dds")
    for stray in OUT.iterdir():
        if stray.name not in wanted:
            stray.unlink()
    if missing:
        print("no master for: " + ", ".join(missing), file=sys.stderr)
        return 1
    print(f"{len(icons)} markers -> {OUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
