"""Cuts the pages' icon files from the 1024 masters. Copied from Romantasy's tools/view-icons.

    python tools/icons/sizes.py [--only key,key]

For each icon in tools/icons/manifest.json: open assets/icons/masters/<key>.png, crop it to the
bounding box of its alpha (pixels above 8), pad it to a square of 1.12 times its longer side,
resize with Lanczos and save an optimised PNG as data/Magelight/Lodestar/shared/icons/<key>.png.
The side is 512 for an icon drawn larger than 128 units, 256 for one drawn larger than 48, and
128 for the rest: a unit is 1.33 px on a 1440-line screen and 2 px on a 2160-line one. Then writes
web/packages/ui/src/art.js: the names of the icons there is a file for, by group, and the stone of
each that is not set with turquoise. Needs Pillow.
"""
import argparse
import json
import sys
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "tools" / "icons" / "manifest.json"
MASTERS = ROOT / "assets" / "icons" / "masters"
OUT = ROOT / "data" / "Magelight" / "Lodestar" / "shared" / "icons"
NAMES = ROOT / "web" / "packages" / "ui" / "src" / "art.js"


def side_of(icon):
    drawn = max(icon["sizes"])
    return 512 if drawn > 128 else 256 if drawn > 48 else 128


def cut(master, size):
    image = master.convert("RGBA")
    box = image.getchannel("A").point(lambda a: 255 if a > 8 else 0).getbbox()
    if box:
        image = image.crop(box)
    side = round(max(image.size) * 1.12)
    square = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    square.paste(image, ((side - image.width) // 2, (side - image.height) // 2))
    return square.resize((size, size), Image.LANCZOS)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--only", default="", help="comma-separated keys")
    args = parser.parse_args()
    icons = json.loads(MANIFEST.read_text(encoding="utf-8"))["icons"]
    OUT.mkdir(parents=True, exist_ok=True)
    only = {k.strip() for k in args.only.split(",") if k.strip()}
    missing = sorted(k for k in only if not any(i["key"] == k for i in icons))
    if missing:
        print("no such key: " + ", ".join(missing), file=sys.stderr)
        return 2
    skipped = 0
    for icon in icons:
        if only and icon["key"] not in only:
            continue
        master = MASTERS / (icon["key"] + ".png")
        if not master.exists():
            skipped += 1
            continue
        with Image.open(master) as image:
            cut(image, side_of(icon)).save(OUT / master.name, optimize=True)
    if skipped:
        print(f"{skipped} icon(s) have no master yet", file=sys.stderr)
    groups = {}
    for icon in icons:
        if (OUT / (icon["key"] + ".png")).exists():
            groups.setdefault(icon["group"], []).append(icon["key"])
    lines = [f"  {json.dumps(group)}: {json.dumps(keys)}," for group, keys in groups.items()]
    head = [
        "// Lodestar's painted icons by group: every one there is a file for in the mod's shared/icons folder.",
        "// Written by tools/icons/sizes.py from tools/icons/manifest.json. Not edited by hand.",
        "export const art = {",
    ]
    stones = {
        i["key"]: i["gem"]
        for i in icons
        if i.get("gem", "turquoise") != "turquoise" and (OUT / (i["key"] + ".png")).exists()
    }
    tail = [
        "};",
        "",
        "// The stone each is set with, for the light behind it. One that is not here is set with turquoise.",
        "export const stones = " + json.dumps(stones) + ";",
    ]
    NAMES.write_bytes(("\n".join(head + lines + tail) + "\n").encode("utf-8"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
