"""Paints the glow the world map lays round a place the player found with the location search.

    python tools/icons/glow.py

Three 256 px files to data/Interface/Lodestar/map/, DXT5 with every mip level (dds.py), which the plugin loads
into the found marker's clip under its icon and animates (src/surfaces/map/Glow.cpp):

    found-halo.dds  a soft silver light, over a faint dark haze so that it still reads on a paper map
    found-ring.dds  a thin silver ring with a dark contour, sent outward from the place as a ripple
    found-star.dds  an eight-pointed star, the lodestar, that turns slowly behind the icon

The colours are the theme's silver (--ls-gold-rgb 214, 224, 236 and --ls-gold-lit #eef3f9) and the markers'
dark rim (18, 22, 28). Not in markers/: dds.py deletes every file there it did not cut. Needs Pillow and numpy.
"""
import sys

import numpy as np
from PIL import Image

from dds import dds
from sizes import ROOT

OUT = ROOT / "data" / "Interface" / "Lodestar" / "map"
SIDE = 256
BIG = SIDE * 4  # drawn at four times the size, then reduced

SILVER = np.array([214, 224, 236], dtype=np.float64)
LIT = np.array([238, 243, 249], dtype=np.float64)
DARK = np.array([18, 22, 28], dtype=np.float64)


def grid():
    """Each pixel's offset from the centre, in halves of the canvas (-1 to 1)."""
    axis = (np.arange(BIG) + 0.5) / BIG * 2.0 - 1.0
    x, y = np.meshgrid(axis, axis)
    return x, y


def over(top_rgb, top_a, under_rgb, under_a):
    """top over under, straight alpha, each alpha 0 to 1."""
    a = top_a + under_a * (1.0 - top_a)
    safe = np.where(a > 0, a, 1.0)
    rgb = (top_rgb * top_a[..., None] + under_rgb * (under_a * (1.0 - top_a))[..., None]) / safe[..., None]
    return rgb, a


def image(rgb, a):
    pixels = np.dstack([np.clip(rgb, 0, 255), np.clip(a, 0, 1) * 255.0]).round().astype(np.uint8)
    return Image.fromarray(pixels, "RGBA").resize((SIDE, SIDE), Image.LANCZOS)


def flat(colour):
    return np.broadcast_to(colour, (BIG, BIG, 3)).astype(np.float64)


def halo():
    x, y = grid()
    r = np.hypot(x, y)
    # The light: bright at the heart, a long soft fall, nothing at the edge.
    light = np.exp(-(r / 0.36) ** 2) * 0.95 + np.exp(-(r / 0.62) ** 2) * 0.35
    light *= np.clip((1.0 - r) / 0.12, 0, 1)
    colour = SILVER + (LIT - SILVER) * np.clip(1.0 - r / 0.5, 0, 1)[..., None]
    colour = colour + (255.0 - colour) * np.exp(-(r / 0.18) ** 2)[..., None] * 0.6
    # The haze under it: a faint dark band round the light, which a pale paper map needs to show the light at all.
    haze = np.exp(-((r - 0.58) / 0.2) ** 2) * 0.22 * np.clip((1.0 - r) / 0.15, 0, 1)
    return image(*over(colour, np.clip(light, 0, 1), flat(DARK), haze))


def ring():
    x, y = grid()
    r = np.hypot(x, y)
    radius = 0.86
    line = np.exp(-((r - radius) / 0.018) ** 2)
    glow = np.exp(-((r - radius) / 0.07) ** 2) * 0.35
    contour = np.exp(-((r - radius) / 0.04) ** 2) * 0.55
    rgb, a = over(flat(LIT), np.clip(line + glow, 0, 1), flat(DARK), contour)
    return image(rgb, a)


def star():
    x, y = grid()
    r = np.hypot(x, y)
    angle = np.arctan2(y, x)
    light = np.zeros_like(r)
    contour = np.zeros_like(r)
    # Four long points on the axes and four short ones between, each a ray narrowing to its tip.
    for k in range(8):
        long = k % 2 == 0
        reach = 0.98 if long else 0.6
        width = 0.075 if long else 0.055
        theta = k * np.pi / 4.0
        along = x * np.cos(theta) + y * np.sin(theta)
        across = np.abs(-x * np.sin(theta) + y * np.cos(theta))
        t = np.clip(along / reach, 0, 1)
        half = width * (1.0 - t) ** 1.6 + 0.002
        inside = (along > 0) & (along < reach)
        ray = np.where(inside, np.exp(-(across / half) ** 2), 0.0)
        edge = np.where(inside, np.exp(-(across / (half * 2.2 + 0.01)) ** 2), 0.0)
        light = np.maximum(light, ray * (1.0 if long else 0.85))
        contour = np.maximum(contour, edge * 0.5)
    light *= np.clip((1.0 - r) / 0.08, 0, 1)
    contour *= np.clip((1.0 - r) / 0.08, 0, 1)
    colour = SILVER + (255.0 - SILVER) * np.exp(-(r / 0.25) ** 2)[..., None]
    return image(*over(colour, np.clip(light, 0, 1), flat(DARK), contour))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for name, paint in (("found-halo", halo), ("found-ring", ring), ("found-star", star)):
        (OUT / f"{name}.dds").write_bytes(dds(paint()))
    print(f"3 files -> {OUT.relative_to(ROOT)}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
