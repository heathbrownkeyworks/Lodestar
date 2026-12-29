"""A contact sheet of the icon masters, for judging the set by eye.

    python tools/icons/sheet.py [--only key,key] [--group name] [--out build/icon-sheet.png]

Each tile shows the master at 132 px and, beside it, the cut file at the size the pages draw it
(capped at 64), on the pages' charcoal, with its key under it. Icons with no master yet are left
out. Needs Pillow.
"""
import argparse
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[2]
MANIFEST = ROOT / "tools" / "icons" / "manifest.json"
MASTERS = ROOT / "assets" / "icons" / "masters"
CUTS = ROOT / "data" / "Magelight" / "Lodestar" / "shared" / "icons"
TILE_W, TILE_H, BIG, COLUMNS = 232, 184, 132, 8
GROUND, PLATE, INK, MUTE = (7, 8, 10), (14, 16, 19), (255, 255, 255), (174, 174, 174)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--only", default="")
    parser.add_argument("--group", default="")
    parser.add_argument("--out", default=str(ROOT / "build" / "icon-sheet.png"))
    args = parser.parse_args()
    only = {k.strip() for k in args.only.split(",") if k.strip()}
    icons = [
        i
        for i in json.loads(MANIFEST.read_text(encoding="utf-8"))["icons"]
        if (not only or i["key"] in only) and (not args.group or i["group"] == args.group) and (MASTERS / (i["key"] + ".png")).exists()
    ]
    if not icons:
        print("no masters to show", file=sys.stderr)
        return 1
    rows = -(-len(icons) // COLUMNS)
    sheet = Image.new("RGB", (COLUMNS * TILE_W + 16, rows * TILE_H + 16), GROUND)
    draw = ImageDraw.Draw(sheet)
    try:
        font = ImageFont.truetype("segoeui.ttf", 13)
    except OSError:
        font = ImageFont.load_default()
    for at, icon in enumerate(icons):
        x, y = 8 + (at % COLUMNS) * TILE_W, 8 + (at // COLUMNS) * TILE_H
        draw.rectangle((x + 3, y + 3, x + TILE_W - 4, y + TILE_H - 4), fill=PLATE)
        with Image.open(MASTERS / (icon["key"] + ".png")) as master:
            big = master.convert("RGBA").resize((BIG, BIG), Image.LANCZOS)
        sheet.paste(big, (x + 10, y + 10), big)
        cut_file = CUTS / (icon["key"] + ".png")
        if cut_file.exists():
            drawn = min(max(icon["sizes"]), 64)
            with Image.open(cut_file) as cut:
                small = cut.convert("RGBA").resize((drawn, drawn), Image.LANCZOS)
            sheet.paste(small, (x + BIG + 22 + (64 - drawn) // 2, y + 10 + (BIG - drawn) // 2), small)
        draw.text((x + 12, y + BIG + 14), icon["key"], fill=INK, font=font)
        draw.text((x + 12, y + BIG + 30), f'{icon["group"]} · {icon.get("gem", "turquoise")} · {max(icon["sizes"])}', fill=MUTE, font=font)
    out = Path(args.out)
    out.parent.mkdir(parents=True, exist_ok=True)
    sheet.save(out)
    print(f"{len(icons)} icons -> {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
