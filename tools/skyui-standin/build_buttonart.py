"""Build data/Interface/skyui/buttonart.swf from scratch using Lodestar's Jost font outlines.

Third-party Scaleform menus built against SkyUI's SWF SDK (such as Screen Archer Menu,
The Dragonborn's Bestiary, SkyInteract, Biggie Traits' Homeowner Papers, Character Suggestor,
and Player Name Randomizer) declare an SWF ImportAssets2 dependency on `skyui/buttonart.swf`
exporting the `ButtonArt` MovieClip. When SkyUI is disabled in favor of Lodestar, Scaleform's
`BSScaleformManager::LoadMovieEx` fails to load those menus because `Interface/skyui/buttonart.swf`
is absent — for example, Screen Archer Menu calls `SKSE::stl::report_and_fail` ("SkyUI SE must
be installed") and terminates the game.

This script generates a 100% clean-room SWF v10 vector library with zero external imports,
exporting `ButtonArt` (323 frames, `stop()` on frame 1, standard DXScanCode / Mouse / Gamepad /
PS3 frame layout and labels) drawn in Lodestar's warm ink-and-parchment style with Jost 600
vector glyph outlines.
"""

from __future__ import annotations

import math
import struct
import zlib
from pathlib import Path

from fontTools.pens.basePen import BasePen
from fontTools.ttLib import TTFont

ROOT = Path(__file__).resolve().parents[2]
FONT_PATH = ROOT / "data" / "Magelight" / "Lodestar" / "shared" / "fonts" / "jost-latin-600-normal.woff"
OUT_SWF = ROOT / "data" / "Interface" / "skyui" / "buttonart.swf"

# Button dimensions in stage pixels (top-left origin (0, 0), fixed height 26.0 px).
CAP_H = 26.0
W_SQUARE = 26.0
W_MEDIUM = 35.8
W_WIDE = 41.8

# Lodestar ink-and-parchment palette (RGBA).
COL_BORDER = (0xD8, 0xCC, 0xB0, 0xEA)
COL_FILL = (0x18, 0x14, 0x10, 0xE6)
COL_GLYPH = (0xF2, 0xEA, 0xD8, 0xFF)
COL_ACCENT = (0xC9, 0xA8, 0x62, 0xFF)

TOTAL_FRAMES = 323

FRAME_LABELS: dict[int, str] = {
    1: "Keyboard",
    256: "Mouse",
    266: "Gamepad",
    282: "Reserved",
    290: "Unused",
    302: "PS3",
}


# ---- SWF v10 binary encoding primitives --------------------------------------------------------

class BitWriter:
    def __init__(self) -> None:
        self._buf = bytearray()
        self._cur = 0
        self._bits = 0

    def write(self, val: int, nbits: int) -> None:
        if nbits == 0:
            return
        if val < 0:
            val = (1 << nbits) + val
        for i in range(nbits - 1, -1, -1):
            self._cur = (self._cur << 1) | ((val >> i) & 1)
            self._bits += 1
            if self._bits == 8:
                self._buf.append(self._cur)
                self._cur = 0
                self._bits = 0

    def align(self) -> None:
        if self._bits:
            self._buf.append(self._cur << (8 - self._bits))
            self._cur = 0
            self._bits = 0

    def bytes(self) -> bytes:
        self.align()
        return bytes(self._buf)


def sbits_needed(values: list[int]) -> int:
    m = max((abs(v) for v in values), default=0)
    if m == 0:
        return 1
    bits = 2
    while not all(-(1 << (bits - 1)) <= v < (1 << (bits - 1)) for v in values):
        bits += 1
    return bits


def encode_rect(xmin_tw: int, xmax_tw: int, ymin_tw: int, ymax_tw: int) -> bytes:
    nb = sbits_needed([xmin_tw, xmax_tw, ymin_tw, ymax_tw])
    bw = BitWriter()
    bw.write(nb, 5)
    bw.write(xmin_tw, nb)
    bw.write(xmax_tw, nb)
    bw.write(ymin_tw, nb)
    bw.write(ymax_tw, nb)
    return bw.bytes()


def encode_matrix(sx: float = 1.0, sy: float = 1.0, tx_px: float = 0.0, ty_px: float = 0.0) -> bytes:
    bw = BitWriter()
    has_scale = (sx != 1.0) or (sy != 1.0)
    bw.write(1 if has_scale else 0, 1)
    if has_scale:
        fx = int(round(sx * 65536.0))
        fy = int(round(sy * 65536.0))
        nb = sbits_needed([fx, fy])
        bw.write(nb, 5)
        bw.write(fx, nb)
        bw.write(fy, nb)
    bw.write(0, 1)  # HasRotate = 0
    tx = int(round(tx_px * 20.0))
    ty = int(round(ty_px * 20.0))
    nb = sbits_needed([tx, ty]) if (tx or ty) else 0
    bw.write(nb, 5)
    if nb:
        bw.write(tx, nb)
        bw.write(ty, nb)
    return bw.bytes()


def make_tag(code: int, payload: bytes, force_long: bool = False) -> bytes:
    if not force_long and len(payload) < 0x3F:
        return struct.pack("<H", (code << 6) | len(payload)) + payload
    return struct.pack("<HI", (code << 6) | 0x3F, len(payload)) + payload


# A segment is either ("L", x1_tw, y1_tw) or ("Q", cx_tw, cy_tw, x1_tw, y1_tw).
# A contour is (start_x_tw, start_y_tw, [segments...]).
Contour = tuple[int, int, list[tuple]]


def reverse_contour(contour: Contour) -> Contour:
    """Reverse winding direction of a closed contour of line/quadratic segments."""
    x0, y0, segs = contour
    if not segs:
        return contour
    # Build explicit (start, seg) list
    cur = (x0, y0)
    rev_segs: list[tuple] = []
    for seg in segs:
        if seg[0] == "L":
            end = (seg[1], seg[2])
            rev_segs.append(("L", cur[0], cur[1]))
            cur = end
        else:
            cx, cy, ex, ey = seg[1], seg[2], seg[3], seg[4]
            rev_segs.append(("Q", cx, cy, cur[0], cur[1]))
            cur = (ex, ey)
    rev_segs.reverse()
    return (cur[0], cur[1], rev_segs)


def contour_bounds(contours: list[Contour]) -> tuple[int, int, int, int]:
    xs: list[int] = []
    ys: list[int] = []
    for x0, y0, segs in contours:
        xs.append(x0)
        ys.append(y0)
        for seg in segs:
            if seg[0] == "L":
                xs.append(seg[1])
                ys.append(seg[2])
            else:
                xs.extend((seg[1], seg[3]))
                ys.extend((seg[2], seg[4]))
    if not xs:
        return (0, 0, 0, 0)
    return (min(xs), max(xs), min(ys), max(ys))


def make_define_shape3_layered(
    char_id: int,
    layers: list[tuple[list[Contour], tuple[int, int, int, int]]],
) -> bytes:
    """Build a DefineShape3 tag with one or more solid-fill vector layers (FillStyle1 = right-hand fill)."""
    all_contours = [c for contours, _ in layers for c in contours]
    xmin, xmax, ymin, ymax = contour_bounds(all_contours)
    bounds = encode_rect(xmin, xmax, ymin, ymax)

    num_fills = len(layers)
    assert 1 <= num_fills <= 15
    fill_bits = max(1, num_fills.bit_length())

    styles = bytearray()
    styles.append(num_fills)
    for _, rgba in layers:
        styles.append(0x00)  # solid fill
        styles.extend(rgba)
    styles.append(0)  # LineStyleCount = 0
    styles.append((fill_bits << 4) | 0)  # NumFillBits, NumLineBits=0

    bw = BitWriter()
    for fill_idx, (contours, _) in enumerate(layers, start=1):
        for x0, y0, segs in contours:
            if not segs:
                continue
            move_bits = sbits_needed([x0, y0]) if (x0 or y0) else 0
            bw.write(0, 1)  # TypeFlag = 0 (StyleChangeRecord)
            bw.write(0, 1)  # StateNewStyles
            bw.write(0, 1)  # StateLineStyle
            bw.write(1, 1)  # StateFillStyle1
            bw.write(0, 1)  # StateFillStyle0
            bw.write(1, 1)  # StateMoveTo
            bw.write(move_bits, 5)
            if move_bits:
                bw.write(x0, move_bits)
                bw.write(y0, move_bits)
            bw.write(fill_idx, fill_bits)

            cx, cy = x0, y0
            for seg in segs:
                if seg[0] == "L":
                    ex, ey = seg[1], seg[2]
                    dx, dy = ex - cx, ey - cy
                    if dx == 0 and dy == 0:
                        continue
                    nb = max(2, sbits_needed([dx, dy]))
                    bw.write(1, 1)  # Edge
                    bw.write(1, 1)  # Straight
                    bw.write(nb - 2, 4)
                    if dx != 0 and dy != 0:
                        bw.write(1, 1)  # GeneralLine
                        bw.write(dx, nb)
                        bw.write(dy, nb)
                    elif dy == 0:
                        bw.write(0, 1)
                        bw.write(0, 1)  # Horizontal
                        bw.write(dx, nb)
                    else:
                        bw.write(0, 1)
                        bw.write(1, 1)  # Vertical
                        bw.write(dy, nb)
                    cx, cy = ex, ey
                else:
                    qx, qy, ex, ey = seg[1], seg[2], seg[3], seg[4]
                    cdx, cdy = qx - cx, qy - cy
                    adx, ady = ex - qx, ey - qy
                    if cdx == 0 and cdy == 0 and adx == 0 and ady == 0:
                        continue
                    nb = max(2, sbits_needed([cdx, cdy, adx, ady]))
                    bw.write(1, 1)  # Edge
                    bw.write(0, 1)  # Curved (quadratic Bezier)
                    bw.write(nb - 2, 4)
                    bw.write(cdx, nb)
                    bw.write(cdy, nb)
                    bw.write(adx, nb)
                    bw.write(ady, nb)
                    cx, cy = ex, ey

    bw.write(0, 6)  # EndShapeRecord
    payload = struct.pack("<H", char_id) + bounds + bytes(styles) + bw.bytes()
    return make_tag(32, payload)


# ---- Geometric shape builders (CW in Y-down screen space) --------------------------------------

def tw(px: float) -> int:
    return int(round(px * 20.0))


def rounded_rect_contour(x: float, y: float, w: float, h: float, r: float) -> Contour:
    """Clockwise rounded rectangle in Y-down screen space using quadratic corner arcs."""
    r = min(r, w * 0.5, h * 0.5)
    x0, y0 = x, y
    x1, y1 = x + w, y + h
    segs: list[tuple] = [
        ("L", tw(x1 - r), tw(y0)),
        ("Q", tw(x1), tw(y0), tw(x1), tw(y0 + r)),
        ("L", tw(x1), tw(y1 - r)),
        ("Q", tw(x1), tw(y1), tw(x1 - r), tw(y1)),
        ("L", tw(x0 + r), tw(y1)),
        ("Q", tw(x0), tw(y1), tw(x0), tw(y1 - r)),
        ("L", tw(x0), tw(y0 + r)),
        ("Q", tw(x0), tw(y0), tw(x0 + r), tw(y0)),
    ]
    return (tw(x0 + r), tw(y0), segs)


def circle_contour(cx: float, cy: float, r: float) -> Contour:
    """Clockwise 8-segment quadratic approximation of a circle in Y-down screen space."""
    # Exact 8-arc tangent factor: tan(pi/8) = sqrt(2) - 1
    k = math.tan(math.pi / 8.0) * r
    s = math.sin(math.pi / 4.0) * r
    # Angles 0, 45, 90, 135, 180, 225, 270, 315 degrees (clockwise in Y-down!)
    pts = [
        (cx + r, cy),
        (cx + s, cy + s),
        (cx, cy + r),
        (cx - s, cy + s),
        (cx - r, cy),
        (cx - s, cy - s),
        (cx, cy - r),
        (cx + s, cy - s),
    ]
    ctrls = [
        (cx + r, cy + k),
        (cx + k, cy + r),
        (cx - k, cy + r),
        (cx - r, cy + k),
        (cx - r, cy - k),
        (cx - k, cy - r),
        (cx + k, cy - r),
        (cx + r, cy - k),
    ]
    segs = [("Q", tw(ctrls[i][0]), tw(ctrls[i][1]), tw(pts[(i + 1) % 8][0]), tw(pts[(i + 1) % 8][1])) for i in range(8)]
    return (tw(pts[0][0]), tw(pts[0][1]), segs)


def polygon_contour(pts: list[tuple[float, float]]) -> Contour:
    """Ensure clockwise winding in Y-down screen space."""
    pts_tw = [(tw(x), tw(y)) for x, y in pts]
    area2 = sum(
        pts_tw[i][0] * pts_tw[(i + 1) % len(pts_tw)][1] - pts_tw[(i + 1) % len(pts_tw)][0] * pts_tw[i][1]
        for i in range(len(pts_tw))
    )
    if area2 < 0:
        pts_tw = list(reversed(pts_tw))
    x0, y0 = pts_tw[0]
    segs = [("L", pts_tw[(i + 1) % len(pts_tw)][0], pts_tw[(i + 1) % len(pts_tw)][1]) for i in range(len(pts_tw))]
    return (x0, y0, segs)


def ring_contours(cx: float, cy: float, r_outer: float, r_inner: float) -> list[Contour]:
    return [circle_contour(cx, cy, r_outer), reverse_contour(circle_contour(cx, cy, r_inner))]


def rect_ring_contours(x: float, y: float, w: float, h: float, stroke: float, r: float = 0.0) -> list[Contour]:
    outer = rounded_rect_contour(x, y, w, h, r) if r > 0 else polygon_contour([(x, y), (x + w, y), (x + w, y + h), (x, y + h)])
    ix, iy, iw, ih = x + stroke, y + stroke, w - 2 * stroke, h - 2 * stroke
    inner_r = max(0.0, r - stroke)
    inner = rounded_rect_contour(ix, iy, iw, ih, inner_r) if inner_r > 0 else polygon_contour([(ix, iy), (ix + iw, iy), (ix + iw, iy + ih), (ix, iy + ih)])
    return [outer, reverse_contour(inner)]


def keycap_layers(kind: str) -> list[tuple[list[Contour], tuple[int, int, int, int]]]:
    """Build clean-room Lodestar keycap background layers (origin (0,0), height 26 px)."""
    border = 1.6
    if kind == "circle":
        outer = circle_contour(CAP_H * 0.5, CAP_H * 0.5, CAP_H * 0.5)
        inner = circle_contour(CAP_H * 0.5, CAP_H * 0.5, CAP_H * 0.5 - border)
        return [([outer, reverse_contour(inner)], COL_BORDER), ([inner], COL_FILL)]

    w = W_SQUARE if kind in ("square", "mouse_l", "mouse_r") else (W_MEDIUM if kind == "medium" else W_WIDE)
    r = 4.6
    outer = rounded_rect_contour(0.0, 0.0, w, CAP_H, r)
    inner = rounded_rect_contour(border, border, w - 2 * border, CAP_H - 2 * border, max(1.0, r - border))
    layers: list[tuple[list[Contour], tuple[int, int, int, int]]] = [
        ([outer, reverse_contour(inner)], COL_BORDER),
        ([inner], COL_FILL),
    ]
    if kind == "mouse_l":
        # Highlighted top-left accent bar indicating left mouse button
        bar = rounded_rect_contour(3.2, 3.0, (w - 7.4) * 0.5, 3.2, 1.2)
        layers.append(([bar], COL_ACCENT))
    elif kind == "mouse_r":
        # Highlighted top-right accent bar indicating right mouse button
        half = (w - 7.4) * 0.5
        bar = rounded_rect_contour(3.2 + half + 1.0, 3.0, half, 3.2, 1.2)
        layers.append(([bar], COL_ACCENT))
    return layers


# ---- TrueType WOFF outline extractor (fontTools -> SWF quadratic contours) ---------------------

class SwfQuadPen(BasePen):
    """Collect TrueType contours transformed to SWF twips (Y-flipped and reversed to FillStyle1 CW)."""

    def __init__(self, glyph_set, scale: float, ox: float, oy: float) -> None:
        super().__init__(glyph_set)
        self._scale = scale
        self._ox = ox
        self._oy = oy
        self.contours: list[Contour] = []
        self._start: tuple[int, int] | None = None
        self._segs: list[tuple] = []

    def _pt(self, pt: tuple[float, float]) -> tuple[int, int]:
        return (tw(self._ox + pt[0] * self._scale), tw(self._oy - pt[1] * self._scale))

    def _moveTo(self, p0: tuple[float, float]) -> None:
        self._start = self._pt(p0)
        self._segs = []

    def _lineTo(self, p1: tuple[float, float]) -> None:
        x1, y1 = self._pt(p1)
        self._segs.append(("L", x1, y1))

    def _qCurveToOne(self, p1: tuple[float, float], p2: tuple[float, float]) -> None:
        cx, cy = self._pt(p1)
        ex, ey = self._pt(p2)
        self._segs.append(("Q", cx, cy, ex, ey))

    def _curveToOne(self, p1, p2, p3) -> None:
        # Jost WOFF is TrueType quadratic, so cubic curves are not expected; fall back to line.
        self._lineTo(p3)

    def _closePath(self) -> None:
        if self._start is not None and self._segs:
            # Close back to start if needed
            last = self._segs[-1]
            lx, ly = (last[1], last[2]) if last[0] == "L" else (last[3], last[4])
            if (lx, ly) != self._start:
                self._segs.append(("L", self._start[0], self._start[1]))
            # Reverse because Y-flip turned TrueType CW outer / CCW hole into CCW outer / CW hole;
            # reversing restores CW outer / CCW hole for SWF FillStyle1.
            self.contours.append(reverse_contour((self._start[0], self._start[1], self._segs)))
        self._start = None
        self._segs = []

    def _endPath(self) -> None:
        self._closePath()


class TextOutliner:
    def __init__(self, font_path: Path) -> None:
        self.font = TTFont(str(font_path))
        self.cmap = self.font.getBestCmap()
        self.glyph_set = self.font.getGlyphSet()
        self.upm = float(self.font["head"].unitsPerEm)
        self.hmtx = self.font["hmtx"]
        self.cap_height = float(self.font["OS/2"].sCapHeight or 700)

    def text_contours(self, text: str, box_w: float, box_h: float, pad_x: float = 4.0) -> list[Contour]:
        # Choose font size that fits comfortably inside box_w - 2*pad_x and 54% of box_h.
        glyph_names = [self.cmap[ord(ch)] for ch in text if ord(ch) in self.cmap]
        if not glyph_names:
            return []

        raw_adv = sum(self.hmtx[gn][0] for gn in glyph_names)
        if raw_adv <= 0:
            return []

        max_h_px = box_h * (0.50 if len(text) == 1 else (0.43 if len(text) <= 2 else 0.37))
        scale_h = max_h_px / self.cap_height
        scale_w = (box_w - 2.0 * pad_x) / raw_adv
        scale = min(scale_h, scale_w)

        # First pass at (0, 0) to measure tight visual ink bbox for optical centering
        raw_contours: list[Contour] = []
        pen_x = 0.0
        for gn in glyph_names:
            pen = SwfQuadPen(self.glyph_set, scale, pen_x, 0.0)
            self.glyph_set[gn].draw(pen)
            raw_contours.extend(pen.contours)
            pen_x += self.hmtx[gn][0] * scale

        if not raw_contours:
            return []

        xmin, xmax, ymin, ymax = contour_bounds(raw_contours)
        ink_cx = (xmin + xmax) * 0.5 / 20.0
        ink_cy = (ymin + ymax) * 0.5 / 20.0
        dx = tw(box_w * 0.5 - ink_cx)
        dy = tw(box_h * 0.5 - ink_cy)

        shifted: list[Contour] = []
        for x0, y0, segs in raw_contours:
            new_segs = []
            for seg in segs:
                if seg[0] == "L":
                    new_segs.append(("L", seg[1] + dx, seg[2] + dy))
                else:
                    new_segs.append(("Q", seg[1] + dx, seg[2] + dy, seg[3] + dx, seg[4] + dy))
            shifted.append((x0 + dx, y0 + dy, new_segs))
        return shifted


# ---- Custom vector icon builders (arrows & PlayStation symbols) --------------------------------

def arrow_contours(direction: str, box_w: float, box_h: float) -> list[Contour]:
    """Clean directional arrow centered inside box_w x box_h."""
    cx, cy = box_w * 0.5, box_h * 0.5
    # Base arrow pointing UP, centered at (0, 0)
    pts = [
        (0.0, -6.2),
        (5.6, 0.4),
        (2.1, 0.4),
        (2.1, 5.8),
        (-2.1, 5.8),
        (-2.1, 0.4),
        (-5.6, 0.4),
    ]
    ang = {"up": 0.0, "right": math.pi * 0.5, "down": math.pi, "left": -math.pi * 0.5}[direction]
    ca, sa = math.cos(ang), math.sin(ang)
    rot = [(cx + x * ca - y * sa, cy + x * sa + y * ca) for x, y in pts]
    return [polygon_contour(rot)]


def ps_symbol_contours(sym: str, box_w: float, box_h: float) -> list[Contour]:
    cx, cy = box_w * 0.5, box_h * 0.5
    if sym == "circle":
        return ring_contours(cx, cy, 6.2, 4.2)
    if sym == "square":
        return rect_ring_contours(cx - 5.4, cy - 5.4, 10.8, 10.8, 2.0, 0.6)
    if sym == "triangle":
        outer = polygon_contour([(cx, cy - 6.2), (cx + 6.4, cy + 4.8), (cx - 6.4, cy + 4.8)])
        inner = polygon_contour([(cx, cy - 2.4), (cx + 3.1, cy + 2.9), (cx - 3.1, cy + 2.9)])
        return [outer, reverse_contour(inner)]
    if sym == "cross":
        # Single 12-vertex non-self-intersecting X polygon (avoids even-odd center knockout in Flash/Scaleform)
        arm = 4.6
        t = 1.65  # half-width along axes at 45 degrees (stroke width ~2.3 px)
        pts = [
            (cx, cy - t),
            (cx + arm - t, cy - arm),
            (cx + arm, cy - arm + t),
            (cx + t, cy),
            (cx + arm, cy + arm - t),
            (cx + arm - t, cy + arm),
            (cx, cy + t),
            (cx - arm + t, cy + arm),
            (cx - arm, cy + arm - t),
            (cx - t, cy),
            (cx - arm, cy - arm + t),
            (cx - arm + t, cy - arm),
        ]
        return [polygon_contour(pts)]
    raise ValueError(f"Unknown PS symbol: {sym}")


# ---- Skyrim DXScanCode / Mouse / Gamepad / PS3 frame specification -----------------------------
# Each entry maps frame_number (1..323) -> (cap_kind, label_or_icon)
# label_or_icon is either ("text", "...") or ("arrow", "up"|"down"|"left"|"right") or ("ps", "...")

def build_frame_spec() -> dict[int, tuple[str, tuple[str, str]]]:
    spec: dict[int, tuple[str, tuple[str, str]]] = {}

    # Standard DirectInput keyboard scan codes (1..211)
    kb_text: dict[int, tuple[str, str]] = {
        1: ("medium", "ESC"),
        2: ("square", "1"), 3: ("square", "2"), 4: ("square", "3"), 5: ("square", "4"),
        6: ("square", "5"), 7: ("square", "6"), 8: ("square", "7"), 9: ("square", "8"),
        10: ("square", "9"), 11: ("square", "0"),
        12: ("square", "-"), 13: ("square", "="),
        14: ("wide", "BKSP"), 15: ("medium", "TAB"),
        16: ("square", "Q"), 17: ("square", "W"), 18: ("square", "E"), 19: ("square", "R"),
        20: ("square", "T"), 21: ("square", "Y"), 22: ("square", "U"), 23: ("square", "I"),
        24: ("square", "O"), 25: ("square", "P"),
        26: ("square", "["), 27: ("square", "]"),
        28: ("wide", "ENTER"), 29: ("medium", "CTRL"),
        30: ("square", "A"), 31: ("square", "S"), 32: ("square", "D"), 33: ("square", "F"),
        34: ("square", "G"), 35: ("square", "H"), 36: ("square", "J"), 37: ("square", "K"),
        38: ("square", "L"),
        39: ("square", ";"), 40: ("square", "'"), 41: ("square", "`"),
        42: ("wide", "SHIFT"), 43: ("square", "\\"),
        44: ("square", "Z"), 45: ("square", "X"), 46: ("square", "C"), 47: ("square", "V"),
        48: ("square", "B"), 49: ("square", "N"), 50: ("square", "M"),
        51: ("square", ","), 52: ("square", "."), 53: ("square", "/"),
        54: ("wide", "RSHFT"), 55: ("medium", "NUM*"), 56: ("medium", "ALT"),
        57: ("wide", "SPACE"), 58: ("wide", "CAPS"),
        59: ("square", "F1"), 60: ("square", "F2"), 61: ("square", "F3"), 62: ("square", "F4"),
        63: ("square", "F5"), 64: ("square", "F6"), 65: ("square", "F7"), 66: ("square", "F8"),
        67: ("square", "F9"), 68: ("square", "F10"),
        69: ("medium", "NUMLK"), 70: ("medium", "SCRLK"),
        71: ("medium", "NUM7"), 72: ("medium", "NUM8"), 73: ("medium", "NUM9"), 74: ("medium", "NUM-"),
        75: ("medium", "NUM4"), 76: ("medium", "NUM5"), 77: ("medium", "NUM6"), 78: ("medium", "NUM+"),
        79: ("medium", "NUM1"), 80: ("medium", "NUM2"), 81: ("medium", "NUM3"), 82: ("medium", "NUM0"),
        83: ("medium", "NUM."),
        87: ("square", "F11"), 88: ("square", "F12"),
        156: ("medium", "NENT"), 157: ("medium", "RCTRL"),
        181: ("medium", "NUM/"), 183: ("medium", "PRSC"), 184: ("medium", "RALT"),
        197: ("wide", "PAUSE"), 199: ("wide", "HOME"),
        201: ("medium", "PGUP"), 207: ("medium", "END"),
        209: ("medium", "PGDN"), 210: ("medium", "INS"), 211: ("medium", "DEL"),
    }
    for fnum, (cap, text) in kb_text.items():
        spec[fnum] = (cap, ("text", text))

    # Arrow keys
    spec[200] = ("square", ("arrow", "up"))
    spec[203] = ("square", ("arrow", "left"))
    spec[205] = ("square", ("arrow", "right"))
    spec[208] = ("square", ("arrow", "down"))

    # Mouse (256..265)
    spec[256] = ("mouse_l", ("text", "M1"))
    spec[257] = ("mouse_r", ("text", "M2"))
    spec[258] = ("square", ("text", "M3"))
    spec[259] = ("square", ("text", "M4"))
    spec[260] = ("square", ("text", "M5"))
    spec[261] = ("square", ("text", "M6"))
    spec[262] = ("square", ("text", "M7"))
    spec[263] = ("square", ("text", "M8"))
    spec[264] = ("wide", ("text", "MWU"))
    spec[265] = ("wide", ("text", "MWD"))

    # Xbox / XInput Gamepad (266..281)
    spec[266] = ("square", ("arrow", "up"))
    spec[267] = ("square", ("arrow", "down"))
    spec[268] = ("square", ("arrow", "left"))
    spec[269] = ("square", ("arrow", "right"))
    spec[270] = ("medium", ("text", "START"))
    spec[271] = ("medium", ("text", "BACK"))
    spec[272] = ("circle", ("text", "LS"))
    spec[273] = ("circle", ("text", "RS"))
    spec[274] = ("square", ("text", "LB"))
    spec[275] = ("square", ("text", "RB"))
    spec[276] = ("circle", ("text", "A"))
    spec[277] = ("circle", ("text", "B"))
    spec[278] = ("circle", ("text", "X"))
    spec[279] = ("circle", ("text", "Y"))
    spec[280] = ("square", ("text", "LT"))
    spec[281] = ("square", ("text", "RT"))

    # Reserved / Unused (282..301)
    spec[282] = ("medium", ("text", "---"))
    for fnum in range(283, 290):
        spec[fnum] = ("medium", ("text", "???"))
    spec[290] = ("medium", ("text", "---"))
    for fnum in range(291, 302):
        spec[fnum] = ("medium", ("text", "???"))

    # PlayStation (PS3 block starting at 302)
    spec[302] = ("medium", ("text", "SEL"))
    spec[303] = ("circle", ("text", "L3"))
    spec[304] = ("circle", ("text", "R3"))
    spec[305] = ("square", ("text", "L1"))
    spec[306] = ("square", ("text", "R1"))
    spec[307] = ("circle", ("ps", "cross"))
    spec[308] = ("circle", ("ps", "circle"))
    spec[309] = ("circle", ("ps", "square"))
    spec[310] = ("circle", ("ps", "triangle"))
    spec[311] = ("square", ("text", "L2"))
    spec[312] = ("square", ("text", "R2"))

    # Fallback for any unmapped frame in 1..TOTAL_FRAMES
    for fnum in range(1, TOTAL_FRAMES + 1):
        if fnum not in spec:
            spec[fnum] = ("medium", ("text", "???"))

    return spec


def make_place_object2(depth: int, char_id: int) -> bytes:
    # HasCharacter (0x02) | HasMatrix (0x04) with identity matrix
    return make_tag(26, bytes([0x06]) + struct.pack("<HH", depth, char_id) + encode_matrix())


def make_remove_object2(depth: int) -> bytes:
    return make_tag(28, struct.pack("<H", depth))


def build_swf() -> bytes:
    outliner = TextOutliner(FONT_PATH)
    spec = build_frame_spec()

    tags = bytearray()
    # FileAttributes (tag 69): ActionScript 2
    tags += make_tag(69, struct.pack("<I", 0x00000000))
    # SetBackgroundColor (tag 9): dark ink
    tags += make_tag(9, bytes([0x18, 0x14, 0x10]))

    next_cid = 1
    cap_cids: dict[str, int] = {}
    for kind in ("square", "medium", "wide", "circle", "mouse_l", "mouse_r"):
        cap_cids[kind] = next_cid
        tags += make_define_shape3_layered(next_cid, keycap_layers(kind))
        next_cid += 1

    # Deduplicate foreground icon shapes by (cap_width, glyph_key)
    fg_cids: dict[tuple[float, tuple[str, str]], int] = {}

    def width_for(kind: str) -> float:
        if kind in ("square", "circle", "mouse_l", "mouse_r"):
            return W_SQUARE
        if kind == "medium":
            return W_MEDIUM
        return W_WIDE

    for fnum in range(1, TOTAL_FRAMES + 1):
        cap_kind, fg_key = spec[fnum]
        w = width_for(cap_kind)
        cache_key = (w, fg_key)
        if cache_key in fg_cids:
            continue
        kind, val = fg_key
        if kind == "text":
            contours = outliner.text_contours(val, w, CAP_H)
        elif kind == "arrow":
            contours = arrow_contours(val, w, CAP_H)
        elif kind == "ps":
            contours = ps_symbol_contours(val, w, CAP_H)
        else:
            raise ValueError(f"Unknown foreground kind: {kind}")
        fg_cids[cache_key] = next_cid
        tags += make_define_shape3_layered(next_cid, [(contours, COL_GLYPH)])
        next_cid += 1

    # Build DefineSprite for ButtonArt (TOTAL_FRAMES frames, ActionStop on frame 1)
    sprite_cid = next_cid
    sub = bytearray()
    # Frame 1: stop() so the timeline holds on whichever frame gotoAndStop selects
    sub += make_tag(12, bytes([0x07, 0x00]))

    cur_bg: int | None = None
    cur_fg: int | None = None
    for fnum in range(1, TOTAL_FRAMES + 1):
        if fnum in FRAME_LABELS:
            sub += make_tag(43, FRAME_LABELS[fnum].encode("ascii") + b"\x00")
        cap_kind, fg_key = spec[fnum]
        bg_cid = cap_cids[cap_kind]
        fg_cid = fg_cids[(width_for(cap_kind), fg_key)]
        if bg_cid != cur_bg:
            if cur_bg is not None:
                sub += make_remove_object2(1)
            sub += make_place_object2(1, bg_cid)
            cur_bg = bg_cid
        if fg_cid != cur_fg:
            if cur_fg is not None:
                sub += make_remove_object2(2)
            sub += make_place_object2(2, fg_cid)
            cur_fg = fg_cid
        sub += make_tag(1, b"")  # ShowFrame
    sub += make_tag(0, b"")  # End of sprite

    tags += make_tag(39, struct.pack("<HH", sprite_cid, TOTAL_FRAMES) + bytes(sub), force_long=True)

    # ExportAssets (tag 56): export ButtonArt
    export_payload = struct.pack("<HH", 1, sprite_cid) + b"ButtonArt\x00"
    tags += make_tag(56, export_payload)

    # Root ShowFrame + End
    tags += make_tag(1, b"")
    tags += make_tag(0, b"")

    # Stage 550x400 (11000x8000 twips), 30 fps, 1 root frame
    body = encode_rect(0, 550 * 20, 0, 400 * 20) + struct.pack("<HH", 30 << 8, 1) + bytes(tags)
    uncompressed_len = 8 + len(body)
    compressed = zlib.compress(body, level=9)
    return b"CWS" + bytes([10]) + struct.pack("<I", uncompressed_len) + compressed


def main() -> None:
    swf = build_swf()
    OUT_SWF.parent.mkdir(parents=True, exist_ok=True)
    OUT_SWF.write_bytes(swf)
    print(f"Wrote {OUT_SWF} ({len(swf)} bytes)")


if __name__ == "__main__":
    main()
