"""Build data/Interface/cursormenu.swf from Magelight's procedural arrowhead cursor.

Mirrors Magelight::CursorArt::Arrow (MagelightCursorArt.h) as crisp resolution-independent
SWF vector layers inside _root.mc_Cursor, scaled dynamically to Magelight's exact pixel height
(24 px at 1080p, 32 px at 1440p, 48 px at 4K) using Stage.visibleRect so the Map screen
(and any other native-cursor Skyrim menu) shows the exact same cursor as Lodestar's
Magelight views.
"""

from __future__ import annotations

import math
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT_SWF = ROOT / "data" / "Interface" / "cursormenu.swf"

# Exact geometry & default Palette from Magelight::CursorArt (MagelightCursorArt.h)
# Coordinates are in units of cursor height H (hotspot tip at (0, 0)).
H_UNITS = 100.0
K_ARROW = [
    (0.00, 0.00),
    (0.00, 0.74),
    (0.18, 0.60),
    (0.30, 0.88),
    (0.41, 0.83),
    (0.29, 0.56),
    (0.52, 0.56),
]
K_FACET_AXIS = (0.30, 0.72)  # tip -> tail; left (cross < 0) is lit, right is shaded

PAL_LIT = (0xD8, 0xCC, 0xB0, 0xFF)
PAL_SHADE = (0x7D, 0x6E, 0x52, 0xFF)
PAL_INK = (0x12, 0x0E, 0x0A, 0xFF)
OUTLINE_FRAC = 0.045


def _offset_polygon(pts: list[tuple[float, float]], delta: float) -> list[tuple[float, float]]:
    """Miter-offset a CCW polygon (in screen coords where +y is down: signed area < 0).

    Positive delta expands outward; negative delta insets inward.
    """
    n = len(pts)
    # Check orientation in screen space (+x right, +y down).
    area2 = sum(pts[i][0] * pts[(i + 1) % n][1] - pts[(i + 1) % n][0] * pts[i][1] for i in range(n))
    # For K_ARROW: P0(0,0)->P1(0,0.74)->P2(0.18,0.60)->... area2 < 0 (CCW in screen coords).
    # Outward normal for an edge (dx, dy) when area2 < 0 is (-dy, dx) / L.
    sign = 1.0 if area2 < 0 else -1.0

    lines: list[tuple[float, float, float, float]] = []
    for i in range(n):
        x1, y1 = pts[i]
        x2, y2 = pts[(i + 1) % n]
        dx, dy = x2 - x1, y2 - y1
        length = math.hypot(dx, dy)
        nx = sign * (-dy / length)
        ny = sign * (dx / length)
        lines.append((x1 + nx * delta, y1 + ny * delta, dx, dy))

    out: list[tuple[float, float]] = []
    for i in range(n):
        ax, ay, adx, ady = lines[(i - 1) % n]
        bx, by, bdx, bdy = lines[i]
        denom = adx * bdy - ady * bdx
        px, py = pts[i]
        if abs(denom) < 1e-9:
            out.append((bx, by))
            continue
        t = ((bx - ax) * bdy - (by - ay) * bdx) / denom
        mx, my = ax + t * adx, ay + t * ady
        # Bevel acute outward corners so drop-shadow shells wrap softly like the SDF instead of spiking.
        if delta > 0.0 and math.hypot(mx - px, my - py) > 1.25 * delta:
            la = math.hypot(adx, ady)
            lb = math.hypot(bdx, bdy)
            na = (sign * (-ady / la), sign * (adx / la))
            nb = (sign * (-bdy / lb), sign * (bdx / lb))
            out.append((px + na[0] * delta, py + na[1] * delta))
            out.append((px + nb[0] * delta, py + nb[1] * delta))
        else:
            out.append((mx, my))
    return out


def _split_polygon_by_axis(
    pts: list[tuple[float, float]], axis: tuple[float, float]
) -> tuple[list[tuple[float, float]], list[tuple[float, float]]]:
    """Clip a polygon into left (x*ay - y*ax <= 0) and right (>= 0) halves along ray from (0,0)."""
    ax, ay = axis

    def side(p: tuple[float, float]) -> float:
        return p[0] * ay - p[1] * ax

    def clip(keep_left: bool) -> list[tuple[float, float]]:
        res: list[tuple[float, float]] = []
        n = len(pts)
        for i in range(n):
            a = pts[i]
            b = pts[(i + 1) % n]
            sa, sb = side(a), side(b)
            ia = (sa <= 1e-9) if keep_left else (sa >= -1e-9)
            ib = (sb <= 1e-9) if keep_left else (sb >= -1e-9)
            if ia:
                res.append(a)
            if ia != ib:
                t = sa / (sa - sb)
                res.append((a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1])))
        # Deduplicate consecutive near-identical vertices
        dedup: list[tuple[float, float]] = []
        for p in res:
            if not dedup or math.hypot(p[0] - dedup[-1][0], p[1] - dedup[-1][1]) > 1e-6:
                dedup.append(p)
        if len(dedup) > 1 and math.hypot(dedup[0][0] - dedup[-1][0], dedup[0][1] - dedup[-1][1]) <= 1e-6:
            dedup.pop()
        return dedup

    return clip(True), clip(False)


def build_layers() -> list[tuple[list[tuple[float, float]], tuple[int, int, int, int]]]:
    """Return ordered (polygon_in_stage_px, RGBA) layers from bottom (shadow) to top (facets)."""
    def scale(poly: list[tuple[float, float]]) -> list[tuple[float, float]]:
        return [(x * H_UNITS, y * H_UNITS) for x, y in poly]

    # Soft 3-shell drop shadow underneath the arrow (slightly shifted +0.015 down-right for grounding,
    # matching MagelightCursorArt::Under's 0.55 max alpha fading over ~0.07*h + 1.2 px).
    shadow_outer = _offset_polygon(K_ARROW, 0.095)
    shadow_mid = _offset_polygon(K_ARROW, 0.055)
    shadow_inner = _offset_polygon(K_ARROW, 0.022)

    inset = _offset_polygon(K_ARROW, -OUTLINE_FRAC)
    lit_poly, shade_poly = _split_polygon_by_axis(inset, K_FACET_AXIS)

    return [
        (scale(shadow_outer), (0, 0, 0, 26)),
        (scale(shadow_mid), (0, 0, 0, 48)),
        (scale(shadow_inner), (0, 0, 0, 72)),
        (scale(K_ARROW), PAL_INK),
        (scale(lit_poly), PAL_LIT),
        (scale(shade_poly), PAL_SHADE),
    ]


# ---- Minimal SWF v10 binary writer -------------------------------------------------------------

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
    # Signed representation needs sign bit + magnitude bits; check exact bounds.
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


def make_define_shape3(char_id: int, poly_px: list[tuple[float, float]], rgba: tuple[int, int, int, int]) -> bytes:
    pts_tw = [(int(round(x * 20.0)), int(round(y * 20.0))) for x, y in poly_px]
    # Ensure clockwise winding in screen space so fillStyle1 (right-hand side of edge) fills interior.
    area2 = sum(pts_tw[i][0] * pts_tw[(i + 1) % len(pts_tw)][1] - pts_tw[(i + 1) % len(pts_tw)][0] * pts_tw[i][1]
                for i in range(len(pts_tw)))
    if area2 < 0:
        pts_tw = list(reversed(pts_tw))

    xs = [p[0] for p in pts_tw]
    ys = [p[1] for p in pts_tw]
    bounds = encode_rect(min(xs), max(xs), min(ys), max(ys))

    # FillStyleArray (1 solid RGBA fill) + LineStyleArray (0 lines) + NumFillBits=1, NumLineBits=0
    styles = bytearray()
    styles.append(1)  # FillStyleCount
    styles.append(0x00)  # solid fill
    styles.extend(rgba)
    styles.append(0)  # LineStyleCount
    styles.append(0x10)  # NumFillBits=1 (high nibble), NumLineBits=0 (low nibble)

    bw = BitWriter()
    # StyleChangeRecord: MoveTo first point, FillStyle1 = 1
    x0, y0 = pts_tw[0]
    move_bits = sbits_needed([x0, y0])
    bw.write(0, 1)  # TypeFlag = 0 (non-edge)
    bw.write(0, 1)  # StateNewStyles
    bw.write(0, 1)  # StateLineStyle
    bw.write(1, 1)  # StateFillStyle1
    bw.write(0, 1)  # StateFillStyle0
    bw.write(1, 1)  # StateMoveTo
    bw.write(move_bits, 5)
    bw.write(x0, move_bits)
    bw.write(y0, move_bits)
    bw.write(1, 1)  # FillStyle1 = 1

    # StraightEdgeRecords closing the polygon
    n = len(pts_tw)
    for i in range(n):
        ax, ay = pts_tw[i]
        bx, by = pts_tw[(i + 1) % n]
        dx, dy = bx - ax, by - ay
        if dx == 0 and dy == 0:
            continue
        nb = max(2, sbits_needed([dx, dy]))
        bw.write(1, 1)  # TypeFlag = 1 (edge)
        bw.write(1, 1)  # StraightFlag = 1
        bw.write(nb - 2, 4)  # NumBits = nb - 2
        if dx != 0 and dy != 0:
            bw.write(1, 1)  # GeneralLineFlag = 1
            bw.write(dx, nb)
            bw.write(dy, nb)
        elif dy == 0:
            bw.write(0, 1)  # GeneralLineFlag = 0
            bw.write(0, 1)  # VertLineFlag = 0 (horizontal)
            bw.write(dx, nb)
        else:
            bw.write(0, 1)  # GeneralLineFlag = 0
            bw.write(1, 1)  # VertLineFlag = 1 (vertical)
            bw.write(dy, nb)

    # EndShapeRecord (6 zero bits)
    bw.write(0, 6)

    payload = struct.pack("<H", char_id) + bounds + bytes(styles) + bw.bytes()
    return make_tag(32, payload)


def make_place_object2(
    depth: int,
    char_id: int,
    sx: float = 1.0,
    sy: float = 1.0,
    tx_px: float = 0.0,
    ty_px: float = 0.0,
    name: str | None = None,
) -> bytes:
    flags = 0x02 | 0x04  # HasCharacter | HasMatrix
    if name is not None:
        flags |= 0x20  # HasName
    pl = bytearray()
    pl.append(flags)
    pl.extend(struct.pack("<HH", depth, char_id))
    pl.extend(encode_matrix(sx, sy, tx_px, ty_px))
    if name is not None:
        pl.extend(name.encode("ascii") + b"\x00")
    return make_tag(26, bytes(pl))


# ---- AS2 bytecode builder for cursormenu.swf ---------------------------------------------------

def build_as2_doaction() -> bytes:
    """Emit ActionScript 2 bytecode matching vanilla cursormenu.swf plus Stage.visibleRect scaling:

        var syncScale = function() {
            var r = Stage.visibleRect;
            var vh = r.bottom - r.top;
            if (vh > 0) {
                var pct = vh * 24.0 / 1080.0;
                _root.mc_Cursor._xscale = pct;
                _root.mc_Cursor._yscale = pct;
            }
        };
        var mouseListener = new Object();
        mouseListener.onMouseMove = function() {
            _root.mc_Cursor._x = _xmouse;
            _root.mc_Cursor._y = _ymouse;
        };
        mouseListener.onResize = syncScale;
        Mouse.addListener(mouseListener);
        Stage.addListener(mouseListener);
        syncScale();
    """
    pool = [
        "syncScale",      # 0
        "Stage",          # 1
        "visibleRect",    # 2
        "r",              # 3
        "bottom",         # 4
        "top",            # 5
        "vh",             # 6
        "pct",            # 7
        "_root",          # 8
        "mc_Cursor",      # 9
        "_xscale",        # 10
        "_yscale",        # 11
        "mouseListener",  # 12
        "Object",         # 13
        "onMouseMove",    # 14
        "_x",             # 15
        "_y",             # 16
        "onResize",       # 17
        "Mouse",          # 18
        "addListener",    # 19
        "_global",        # 20
        "gfxExtensions",  # 21
    ]

    def act(code: int, payload: bytes = b"") -> bytes:
        if code < 0x80:
            return bytes([code])
        return struct.pack("<BH", code, len(payload)) + payload

    def push_pool(idx: int) -> bytes:
        return act(0x96, bytes([8, idx]))

    def push_str(s: str) -> bytes:
        return act(0x96, b"\x00" + s.encode("ascii") + b"\x00")

    def push_double(v: float) -> bytes:
        # SWF ActionPush type 6 (double): IEEE 754 with high 32-bit word first, then low 32-bit word!
        b = struct.pack("<d", v)
        return act(0x96, bytes([6]) + b[4:8] + b[0:4])

    def push_int(v: int) -> bytes:
        return act(0x96, bytes([7]) + struct.pack("<i", v))

    def push_bool(v: bool) -> bytes:
        return act(0x96, bytes([5, 1 if v else 0]))

    # ConstantPool (0x88)
    cp_payload = struct.pack("<H", len(pool)) + b"".join(s.encode("ascii") + b"\x00" for s in pool)
    out = bytearray(act(0x88, cp_payload))

    # _global.gfxExtensions = true; (enables Stage.visibleRect in Scaleform GFx)
    out += push_pool(20) + act(0x1C)  # _global
    out += push_pool(21)              # "gfxExtensions"
    out += push_bool(True)
    out += act(0x4F)                  # SetMember

    # Function body: syncScale()
    # var r = Stage.visibleRect;
    # var vh = r.bottom - r.top;
    # if (vh > 0) { var pct = vh * 24.0 / 1080.0; _root.mc_Cursor._xscale = pct; _root.mc_Cursor._yscale = pct; }
    if_body = bytearray()
    if_body += push_pool(7)             # "pct"
    if_body += push_pool(6) + act(0x1C) # GetVariable("vh")
    if_body += push_double(24.0 / 1080.0)
    if_body += act(0x0C)                # Multiply
    if_body += act(0x3C)                # DefineLocal
    # _root.mc_Cursor._xscale = pct
    if_body += push_pool(8) + act(0x1C) # _root
    if_body += push_pool(9) + act(0x4E) # GetMember("mc_Cursor")
    if_body += push_pool(10)            # "_xscale"
    if_body += push_pool(7) + act(0x1C) # GetVariable("pct")
    if_body += act(0x4F)                # SetMember
    # _root.mc_Cursor._yscale = pct
    if_body += push_pool(8) + act(0x1C) # _root
    if_body += push_pool(9) + act(0x4E) # GetMember("mc_Cursor")
    if_body += push_pool(11)            # "_yscale"
    if_body += push_pool(7) + act(0x1C) # GetVariable("pct")
    if_body += act(0x4F)                # SetMember

    fn_sync = bytearray()
    # var r = Stage.visibleRect
    fn_sync += push_pool(3)             # "r"
    fn_sync += push_pool(1) + act(0x1C) # Stage
    fn_sync += push_pool(2) + act(0x4E) # visibleRect
    fn_sync += act(0x3C)                # DefineLocal
    # var vh = r.bottom - r.top
    fn_sync += push_pool(6)             # "vh"
    fn_sync += push_pool(3) + act(0x1C) # r
    fn_sync += push_pool(4) + act(0x4E) # bottom
    fn_sync += push_pool(3) + act(0x1C) # r
    fn_sync += push_pool(5) + act(0x4E) # top
    fn_sync += act(0x0B)                # Subtract
    fn_sync += act(0x3C)                # DefineLocal
    # if (vh > 0) -> ActionGreater (0x67): pops arg1 (0), arg2 (vh), pushes arg2 > arg1; Not (0x12); If (0x9D)
    fn_sync += push_pool(6) + act(0x1C) # vh
    fn_sync += push_int(0)              # 0
    fn_sync += act(0x67)                # Greater (vh > 0)
    fn_sync += act(0x12)                # Not
    fn_sync += act(0x9D, struct.pack("<h", len(if_body)))  # If skip if_body
    fn_sync += if_body

    # var syncScale = function() { ... }
    out += push_pool(0)
    out += act(0x9B, b"\x00" + struct.pack("<HH", 0, len(fn_sync)))
    out += fn_sync
    out += act(0x3C)  # DefineLocal

    # var mouseListener = new Object();
    out += push_pool(12)               # "mouseListener"
    out += push_int(0)                 # 0 args
    out += push_pool(13)               # "Object"
    out += act(0x40)                   # NewObject
    out += act(0x3C)                   # DefineLocal

    # mouseListener.onMouseMove = function() {
    #   _root.mc_Cursor._x = getProperty("", 20);
    #   _root.mc_Cursor._y = getProperty("", 21);
    # };
    fn_move = bytearray()
    fn_move += push_pool(8) + act(0x1C)  # _root
    fn_move += push_pool(9) + act(0x4E)  # mc_Cursor
    fn_move += push_pool(15)             # "_x"
    fn_move += push_str("") + push_int(20) + act(0x22)  # GetProperty("", 20) = _xmouse
    fn_move += act(0x4F)                 # SetMember
    fn_move += push_pool(8) + act(0x1C)  # _root
    fn_move += push_pool(9) + act(0x4E)  # mc_Cursor
    fn_move += push_pool(16)             # "_y"
    fn_move += push_str("") + push_int(21) + act(0x22)  # GetProperty("", 21) = _ymouse
    fn_move += act(0x4F)                 # SetMember

    out += push_pool(12) + act(0x1C)     # mouseListener
    out += push_pool(14)                 # "onMouseMove"
    out += act(0x9B, b"\x00" + struct.pack("<HH", 0, len(fn_move)))
    out += fn_move
    out += act(0x4F)                     # SetMember

    # mouseListener.onResize = syncScale;
    out += push_pool(12) + act(0x1C)     # mouseListener
    out += push_pool(17)                 # "onResize"
    out += push_pool(0) + act(0x1C)      # syncScale
    out += act(0x4F)                     # SetMember

    # Mouse.addListener(mouseListener);
    out += push_pool(12) + act(0x1C)     # arg0: mouseListener
    out += push_int(1)                   # numArgs = 1
    out += push_pool(18) + act(0x1C)     # Mouse
    out += push_pool(19)                 # "addListener"
    out += act(0x52)                     # CallMethod
    out += act(0x17)                     # Pop

    # Stage.addListener(mouseListener);
    out += push_pool(12) + act(0x1C)     # arg0: mouseListener
    out += push_int(1)                   # numArgs = 1
    out += push_pool(1) + act(0x1C)      # Stage
    out += push_pool(19)                 # "addListener"
    out += act(0x52)                     # CallMethod
    out += act(0x17)                     # Pop

    # syncScale();
    out += push_int(0)                   # numArgs = 0
    out += push_pool(0)                  # "syncScale"
    out += act(0x3D)                     # CallFunction
    out += act(0x17)                     # Pop

    out.append(0x00)  # End actions
    return make_tag(12, bytes(out))


def build_swf() -> bytes:
    layers = build_layers()

    tags = bytearray()
    # FileAttributes (tag 69): ActionScript 2, no metadata/network needed
    tags += make_tag(69, struct.pack("<I", 0x00000000))
    # SetBackgroundColor (tag 9): white
    tags += make_tag(9, bytes([0xFF, 0xFF, 0xFF]))

    # DefineShape3 for each layer (char_id 1..len(layers))
    for i, (poly, rgba) in enumerate(layers, start=1):
        tags += make_define_shape3(i, poly, rgba)

    # DefineSprite (tag 39) containing all 6 stacked shapes (char_id = len(layers) + 1)
    sprite_cid = len(layers) + 1
    sub = bytearray()
    for i in range(1, len(layers) + 1):
        sub += make_place_object2(depth=i, char_id=i)
    sub += make_tag(1, b"")  # ShowFrame
    sub += make_tag(0, b"")  # End
    tags += make_tag(39, struct.pack("<HH", sprite_cid, 1) + bytes(sub))

    # Place mc_Cursor on root at (320, 240) with fallback scale 0.27 (overridden immediately by syncScale)
    tags += make_place_object2(depth=1, char_id=sprite_cid, sx=0.27, sy=0.27, tx_px=320.0, ty_px=240.0, name="mc_Cursor")

    # DoAction (tag 12) — placed AFTER PlaceObject2 so _root.mc_Cursor already exists when syncScale() runs!
    tags += build_as2_doaction()

    # ShowFrame + End
    tags += make_tag(1, b"")
    tags += make_tag(0, b"")

    # Stage 640x480 (12800x9600 twips), 24 fps, 1 frame — identical to vanilla cursormenu.swf
    body = encode_rect(0, 640 * 20, 0, 480 * 20) + struct.pack("<HH", 24 << 8, 1) + bytes(tags)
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
