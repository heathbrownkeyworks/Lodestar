"""Build data/Interface/loadwaitspinner.swf — Lodestar Celestial Astrolabe loading spinner.

Replaces Skyrim SE's vanilla radial spinner (Data/Interface/loadwaitspinner.swf) with a crisp,
resolution-independent 60 fps Scaleform vector animation matching Lodestar's compass-star seal:
  - Slowly rotating graduated silver bezel with 8 antique-gold ticks and 4 sapphire finials (12.0 s CW)
  - Twin burnished-gold and glacial-sapphire orbital comet arcs (2.2 s CW)
  - Counter-rotating diagonal steel blades (9.0 s CCW)
  - Upright breathing 4-point Lodestar cross with a pulsing faceted sapphire crystal heart (2.2 s)

Matches vanilla loadwaitspinner.swf's exact Scaleform contract and size budget:
  - Stage: 1280 x 720, 60 fps (fadeIn 0.60 s, fadeOut 0.33 s — identical durations to vanilla's 30 fps)
  - Footprint: <= 32.8 x 32.8 stage units (strictly within vanilla's 33.3 x 33.3 stage units:
    ~49 px at 1080p, ~66 px at 1440p, ~98 px at 4K)
  - Contract: _root.InitExtensions(), _root.SetPlatform(), _root.Menu_mc.FadeInMenu(),
    _root.Menu_mc.FadeOutMenu(), and Menu_mc.LoadingIconHolder anchored to bottom-right safeRect.
"""

from __future__ import annotations

import math
import struct
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
OUT_SWF = ROOT / "data" / "Interface" / "loadwaitspinner.swf"

# Author spinner vector shapes at 10x scale (radius 165 px = 3300 twips) and place at 0.10x scale
# inside LoadingIconHolder so fine facets and bezel ticks stay razor-sharp even at 4K/8K with zero
# twip rounding wobble, while keeping the final on-stage footprint <= 32.8 x 32.8 stage units.
UNIT_SCALE = 10.0
MAX_RADIUS_STAGE = 16.40  # Vanilla radius is 16.65 (33.30 diameter)
FPS = 60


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
    if not values or all(v == 0 for v in values):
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


def encode_matrix(
    sx: float = 1.0,
    sy: float = 1.0,
    r0: float = 0.0,
    r1: float = 0.0,
    tx_px: float = 0.0,
    ty_px: float = 0.0,
) -> bytes:
    """Encode SWF MATRIX (screen space: x' = x*sx + y*r1 + tx, y' = x*r0 + y*sy + ty)."""
    bw = BitWriter()
    has_scale = (abs(sx - 1.0) > 1e-6) or (abs(sy - 1.0) > 1e-6)
    bw.write(1 if has_scale else 0, 1)
    if has_scale:
        fx = int(round(sx * 65536.0))
        fy = int(round(sy * 65536.0))
        nb = sbits_needed([fx, fy])
        bw.write(nb, 5)
        bw.write(fx, nb)
        bw.write(fy, nb)

    has_rot = (abs(r0) > 1e-6) or (abs(r1) > 1e-6)
    bw.write(1 if has_rot else 0, 1)
    if has_rot:
        fr0 = int(round(r0 * 65536.0))
        fr1 = int(round(r1 * 65536.0))
        nb = sbits_needed([fr0, fr1])
        bw.write(nb, 5)
        bw.write(fr0, nb)
        bw.write(fr1, nb)

    tx = int(round(tx_px * 20.0))
    ty = int(round(ty_px * 20.0))
    nb = sbits_needed([tx, ty]) if (tx or ty) else 0
    bw.write(nb, 5)
    if nb:
        bw.write(tx, nb)
        bw.write(ty, nb)
    return bw.bytes()


def encode_rot_scale_matrix(angle_rad: float = 0.0, scale: float = 1.0, tx_px: float = 0.0, ty_px: float = 0.0) -> bytes:
    """Encode clockwise rotation + uniform scale matrix around (0, 0) in screen coords (+Y down)."""
    c = math.cos(angle_rad) * scale
    s = math.sin(angle_rad) * scale
    return encode_matrix(sx=c, sy=c, r0=s, r1=-s, tx_px=tx_px, ty_px=ty_px)


def encode_cxform_alpha(alpha_0_to_1: float) -> bytes:
    """Encode SWF CXFORMWITHALPHA multiplying alpha by round(alpha * 256) with RGB unchanged."""
    a_mult = max(0, min(256, int(round(alpha_0_to_1 * 256.0))))
    bw = BitWriter()
    bw.write(0, 1)    # HasAddTerms = 0
    bw.write(1, 1)    # HasMultTerms = 1
    bw.write(10, 4)   # Nbits = 10 (signed -512..511 covers 0..256)
    bw.write(256, 10)  # RedMultTerm
    bw.write(256, 10)  # GreenMultTerm
    bw.write(256, 10)  # BlueMultTerm
    bw.write(a_mult, 10)
    return bw.bytes()


def make_tag(code: int, payload: bytes, force_long: bool = False) -> bytes:
    if not force_long and len(payload) < 0x3F:
        return struct.pack("<H", (code << 6) | len(payload)) + payload
    return struct.pack("<HI", (code << 6) | 0x3F, len(payload)) + payload


# ---- Fill style builders for DefineShape3 (Tag 32) ---------------------------------------------

def fill_solid(rgba: tuple[int, int, int, int]) -> bytes:
    return bytes([0x00, rgba[0], rgba[1], rgba[2], rgba[3]])


def fill_linear(
    p0_px: tuple[float, float],
    p1_px: tuple[float, float],
    stops: list[tuple[int, tuple[int, int, int, int]]],
) -> bytes:
    """Linear RGBA gradient from p0_px (ratio 0) to p1_px (ratio 255)."""
    mx = (p0_px[0] + p1_px[0]) * 0.5
    my = (p0_px[1] + p1_px[1]) * 0.5
    dx = p1_px[0] - p0_px[0]
    dy = p1_px[1] - p0_px[1]
    half_len = max(1e-3, math.hypot(dx, dy) * 0.5)
    angle = math.atan2(dy, dx)
    scale = (half_len * 20.0) / 16384.0
    mat = encode_rot_scale_matrix(angle_rad=angle, scale=scale, tx_px=mx, ty_px=my)
    grad = bytearray([len(stops)])  # SpreadMode=0 (Pad), Interp=0 (Normal RGB)
    for ratio, rgba in stops:
        grad.append(max(0, min(255, ratio)))
        grad.extend(rgba)
    return bytes([0x10]) + mat + bytes(grad)


def fill_radial(
    center_px: tuple[float, float],
    radius_px: float,
    stops: list[tuple[int, tuple[int, int, int, int]]],
) -> bytes:
    """Radial RGBA gradient centered at center_px with outer radius radius_px."""
    scale = (max(1e-3, radius_px) * 20.0) / 16384.0
    mat = encode_matrix(sx=scale, sy=scale, tx_px=center_px[0], ty_px=center_px[1])
    grad = bytearray([len(stops)])
    for ratio, rgba in stops:
        grad.append(max(0, min(255, ratio)))
        grad.extend(rgba)
    return bytes([0x12]) + mat + bytes(grad)


def _signed_area2(pts: list[tuple[int, int]]) -> int:
    n = len(pts)
    return sum(pts[i][0] * pts[(i + 1) % n][1] - pts[(i + 1) % n][0] * pts[i][1] for i in range(n))


def _dedup_tw(pts: list[tuple[int, int]]) -> list[tuple[int, int]]:
    out: list[tuple[int, int]] = []
    for p in pts:
        if not out or p != out[-1]:
            out.append(p)
    while len(out) > 1 and out[0] == out[-1]:
        out.pop()
    return out


def make_define_shape3(
    char_id: int,
    loops_px: list[tuple[list[tuple[float, float]], bool]],
    fill_bytes: bytes,
) -> bytes:
    """Create a DefineShape3 (Tag 32) from one or more closed polygon loops.

    Each item in loops_px is (points_in_px, is_hole).
    In SWF screen space (+X right, +Y down), FillStyle1 fills the right-hand side of every edge:
      - Solid outer contour -> CW (signed_area2 > 0)
      - Inner hole contour  -> CCW (signed_area2 < 0)
    """
    tw_loops: list[list[tuple[int, int]]] = []
    all_x: list[int] = []
    all_y: list[int] = []

    for pts_px, is_hole in loops_px:
        pts_tw = _dedup_tw([(int(round(x * 20.0)), int(round(y * 20.0))) for x, y in pts_px])
        if len(pts_tw) < 3:
            continue
        area2 = _signed_area2(pts_tw)
        if not is_hole and area2 < 0:
            pts_tw = list(reversed(pts_tw))
        elif is_hole and area2 > 0:
            pts_tw = list(reversed(pts_tw))
        tw_loops.append(pts_tw)
        for x, y in pts_tw:
            all_x.append(x)
            all_y.append(y)

    bounds = encode_rect(min(all_x), max(all_x), min(all_y), max(all_y))

    styles = bytearray()
    styles.append(1)           # FillStyleCount = 1
    styles.extend(fill_bytes)
    styles.append(0)           # LineStyleCount = 0
    styles.append(0x10)        # NumFillBits = 1, NumLineBits = 0

    bw = BitWriter()
    first = True
    for pts_tw in tw_loops:
        x0, y0 = pts_tw[0]
        move_bits = sbits_needed([x0, y0])
        bw.write(0, 1)  # TypeFlag = 0 (StyleChangeRecord)
        bw.write(0, 1)  # StateNewStyles
        bw.write(0, 1)  # StateLineStyle
        bw.write(1 if first else 0, 1)  # StateFillStyle1
        bw.write(0, 1)  # StateFillStyle0
        bw.write(1, 1)  # StateMoveTo
        bw.write(move_bits, 5)
        bw.write(x0, move_bits)
        bw.write(y0, move_bits)
        if first:
            bw.write(1, 1)  # FillStyle1 = 1
            first = False

        n = len(pts_tw)
        for i in range(n):
            ax, ay = pts_tw[i]
            bx, by = pts_tw[(i + 1) % n]
            dx, dy = bx - ax, by - ay
            if dx == 0 and dy == 0:
                continue
            nb = max(2, sbits_needed([dx, dy]))
            bw.write(1, 1)  # TypeFlag = 1 (Edge)
            bw.write(1, 1)  # StraightFlag = 1
            bw.write(nb - 2, 4)
            if dx != 0 and dy != 0:
                bw.write(1, 1)  # GeneralLineFlag = 1
                bw.write(dx, nb)
                bw.write(dy, nb)
            elif dy == 0:
                bw.write(0, 1)
                bw.write(0, 1)  # horizontal
                bw.write(dx, nb)
            else:
                bw.write(0, 1)
                bw.write(1, 1)  # vertical
                bw.write(dy, nb)

    bw.write(0, 6)  # EndShapeRecord
    payload = struct.pack("<H", char_id) + bounds + bytes(styles) + bw.bytes()
    return make_tag(32, payload)


def make_place_object2(
    depth: int,
    char_id: int | None = None,
    matrix: bytes | None = None,
    cxform: bytes | None = None,
    name: str | None = None,
    move: bool = False,
) -> bytes:
    flags = 0
    if move:
        flags |= 0x01
    if char_id is not None:
        flags |= 0x02
    if matrix is not None:
        flags |= 0x04
    if cxform is not None:
        flags |= 0x08
    if name is not None:
        flags |= 0x20
    pl = bytearray()
    pl.append(flags)
    pl.extend(struct.pack("<H", depth))
    if char_id is not None:
        pl.extend(struct.pack("<H", char_id))
    if matrix is not None:
        pl.extend(matrix)
    if cxform is not None:
        pl.extend(cxform)
    if name is not None:
        pl.extend(name.encode("ascii") + b"\x00")
    return make_tag(26, bytes(pl))


def make_define_sprite(char_id: int, frame_count: int, sub_tags: bytes) -> bytes:
    return make_tag(39, struct.pack("<HH", char_id, frame_count) + sub_tags + make_tag(0, b""))


def make_frame_label(label: str) -> bytes:
    return make_tag(43, label.encode("ascii") + b"\x00")


# ---- Geometry helpers (in stage units, scaled by UNIT_SCALE when emitted) ----------------------

def circle_pts(radius: float, segments: int = 64, cx: float = 0.0, cy: float = 0.0) -> list[tuple[float, float]]:
    return [
        (cx + math.cos(i * math.tau / segments) * radius, cy + math.sin(i * math.tau / segments) * radius)
        for i in range(segments)
    ]


def rot_pts(pts: list[tuple[float, float]], angle_rad: float, tx: float = 0.0, ty: float = 0.0) -> list[tuple[float, float]]:
    c = math.cos(angle_rad)
    s = math.sin(angle_rad)
    return [(x * c - y * s + tx, x * s + y * c + ty) for x, y in pts]


def scale_pts(pts: list[tuple[float, float]], s: float = UNIT_SCALE) -> list[tuple[float, float]]:
    return [(x * s, y * s) for x, y in pts]


def diamond_pts(rx: float, ry: float) -> list[tuple[float, float]]:
    return [(0.0, -ry), (rx, 0.0), (0.0, ry), (-rx, 0.0)]


class SwfBuilder:
    def __init__(self) -> None:
        self._next_id = 1
        self._tags = bytearray()

    def alloc_id(self) -> int:
        cid = self._next_id
        self._next_id += 1
        return cid

    def add_tag(self, raw: bytes) -> None:
        self._tags += raw

    def add_poly_shape(self, pts_stage: list[tuple[float, float]], fill: bytes) -> int:
        cid = self.alloc_id()
        self._tags += make_define_shape3(cid, [(scale_pts(pts_stage), False)], fill)
        return cid

    def add_ring_shape(self, r_out: float, r_in: float, fill: bytes, segments: int = 64) -> int:
        cid = self.alloc_id()
        outer = scale_pts(circle_pts(r_out, segments))
        inner = scale_pts(circle_pts(r_in, segments))
        self._tags += make_define_shape3(cid, [(outer, False), (inner, True)], fill)
        return cid

    def add_static_sprite(self, shape_ids: list[int]) -> int:
        cid = self.alloc_id()
        sub = bytearray()
        for depth, sid in enumerate(shape_ids, start=1):
            sub += make_place_object2(depth=depth, char_id=sid, matrix=encode_matrix())
        sub += make_tag(1, b"")  # ShowFrame
        self._tags += make_define_sprite(cid, 1, bytes(sub))
        return cid

    def add_rotating_sprite(self, child_id: int, frames: int, direction: int = 1) -> int:
        """Wrap child_id in a looping sprite that completes 1 revolution in `frames` frames."""
        cid = self.alloc_id()
        sub = bytearray()
        for f in range(frames):
            angle = direction * (f / frames) * math.tau
            mat = encode_rot_scale_matrix(angle_rad=angle)
            if f == 0:
                sub += make_place_object2(depth=1, char_id=child_id, matrix=mat)
            else:
                sub += make_place_object2(depth=1, matrix=mat, move=True)
            sub += make_tag(1, b"")  # ShowFrame
        self._tags += make_define_sprite(cid, frames, bytes(sub))
        return cid

    def body_tags(self) -> bytes:
        return bytes(self._tags)


# ---- Celestial Astrolabe layer builders --------------------------------------------------------

def S(v: float) -> float:
    return v * UNIT_SCALE


def build_grounding_halo(b: SwfBuilder) -> int:
    """Soft dark grounding shadow strictly inside MAX_RADIUS_STAGE so the emblem pops over snow."""
    r = MAX_RADIUS_STAGE
    fill = fill_radial(
        (0.0, 0.0),
        S(r),
        [
            (0, (5, 8, 12, 152)),
            (185, (5, 8, 12, 68)),
            (255, (5, 8, 12, 0)),
        ],
    )
    return b.add_poly_shape(circle_pts(r, 48), fill)


def build_bezel_sprite(b: SwfBuilder) -> int:
    """Graduated frosted-silver astrolabe bezel, 8 antique-gold ticks, and 4 sapphire diamond finials.

    Outermost cardinal finial tip sits at radius 16.40 stage units (strictly <= vanilla 16.65).
    """
    shapes: list[int] = []
    outer_r = 14.55

    # Dark obsidian backing ring
    shapes.append(b.add_ring_shape(outer_r + 0.85, outer_r - 0.85, fill_solid((10, 14, 20, 215)), 64))

    # Brushed frosted-silver metallic ring
    rim_fill = fill_linear(
        (-S(outer_r), -S(outer_r)),
        (S(outer_r), S(outer_r)),
        [
            (0, (240, 246, 252, 255)),
            (95, (158, 171, 186, 255)),
            (175, (88, 102, 118, 255)),
            (255, (220, 230, 242, 255)),
        ],
    )
    shapes.append(b.add_ring_shape(outer_r + 0.56, outer_r - 0.56, rim_fill, 64))

    # Inner bright hairline bevel on the silver ring
    shapes.append(b.add_ring_shape(outer_r - 0.48, outer_r - 0.62, fill_solid((236, 244, 252, 115)), 64))

    # 8 antique-gold inward compass ticks (12 total divisions including the 4 cardinal finials)
    tick_hw = 0.25
    tick_r_in = outer_r - 2.10
    tick_r_out = outer_r - 0.45
    tick_outline_pad = 0.14
    for i in range(12):
        if i % 3 == 0:
            continue
        ang = (i / 12.0) * math.tau
        # Dark outline behind each tick
        out_rect = [
            (tick_r_in - tick_outline_pad, -(tick_hw + tick_outline_pad)),
            (tick_r_out, -(tick_hw + tick_outline_pad)),
            (tick_r_out, tick_hw + tick_outline_pad),
            (tick_r_in - tick_outline_pad, tick_hw + tick_outline_pad),
        ]
        shapes.append(b.add_poly_shape(rot_pts(out_rect, ang), fill_solid((10, 14, 20, 190))))
        # Antique-gold tapered tick
        gold_tick = [
            (tick_r_in, -tick_hw * 0.65),
            (tick_r_out, -tick_hw),
            (tick_r_out, tick_hw),
            (tick_r_in, tick_hw * 0.65),
        ]
        shapes.append(b.add_poly_shape(rot_pts(gold_tick, ang), fill_solid((236, 198, 116, 240))))

    # 4 cardinal diamond sapphire finials (outer tip = 14.55 + 1.85 = 16.40 <= 16.65!)
    for i in range(4):
        ang = i * (math.pi * 0.5)
        cy_fin = -outer_r

        # Obsidian contour diamond (outer tip at 14.55 + 1.85 = 16.40)
        d_out = rot_pts([(x, y + cy_fin) for x, y in diamond_pts(1.24, 1.85)], ang)
        shapes.append(b.add_poly_shape(d_out, fill_solid((10, 14, 20, 235))))

        # Left lit gold facet
        left_gold = [(0.0, -1.62 + cy_fin), (0.0, 1.62 + cy_fin), (-1.04, cy_fin)]
        shapes.append(b.add_poly_shape(rot_pts(left_gold, ang), fill_solid((246, 214, 138, 255))))

        # Right shaded gold facet
        right_gold = [(0.0, -1.62 + cy_fin), (1.04, cy_fin), (0.0, 1.62 + cy_fin)]
        shapes.append(b.add_poly_shape(rot_pts(right_gold, ang), fill_solid((182, 132, 48, 255))))

        # Sapphire crystal diamond inset
        sap_outer = rot_pts([(x, y + cy_fin) for x, y in diamond_pts(0.54, 0.88)], ang)
        shapes.append(b.add_poly_shape(sap_outer, fill_solid((44, 178, 246, 255))))

        sap_core = rot_pts([(x, y + cy_fin) for x, y in diamond_pts(0.28, 0.46)], ang)
        shapes.append(b.add_poly_shape(sap_core, fill_solid((195, 244, 255, 255))))

    return b.add_static_sprite(shapes)


def build_comets_sprite(b: SwfBuilder) -> int:
    """Subtle circular track + twin opposite tapered comet arcs (burnished gold & glacial sapphire)."""
    shapes: list[int] = []
    track_r = 11.85

    # Faint circular guide track
    shapes.append(b.add_ring_shape(track_r + 0.16, track_r - 0.16, fill_solid((214, 224, 236, 42)), 56))

    def add_comet(head_angle: float, rgb: tuple[int, int, int]) -> None:
        """Single continuous tapered crescent ribbon with a smooth linear RGBA gradient (zero seams)."""
        span = math.pi * 0.72
        steps = 28
        max_hw = 0.56
        tail_angle = head_angle - span

        outer_arc: list[tuple[float, float]] = []
        inner_arc: list[tuple[float, float]] = []
        for i in range(steps + 1):
            f = i / steps
            a = tail_angle + span * f
            # Smoothly taper from a sharp tail (0.08 * max_hw) to full width at the head
            hw = max_hw * (0.08 + 0.92 * (f ** 0.85))
            ca, sa = math.cos(a), math.sin(a)
            outer_arc.append((ca * (track_r + hw), sa * (track_r + hw)))
            inner_arc.append((ca * (track_r - hw), sa * (track_r - hw)))

        # Rounded tip cap at head_angle
        hx = math.cos(head_angle) * track_r
        hy = math.sin(head_angle) * track_r
        tx = -math.sin(head_angle)  # tangent pointing forward along CW sweep
        ty = math.cos(head_angle)
        nx = math.cos(head_angle)   # radial outward
        ny = math.sin(head_angle)
        cap_pts: list[tuple[float, float]] = []
        for k in range(1, 5):
            phi = (k / 5.0) * math.pi  # 0 = outward, pi/2 = forward tip, pi = inward
            cap_pts.append((
                hx + (nx * math.cos(phi) + tx * math.sin(phi)) * max_hw,
                hy + (ny * math.cos(phi) + ty * math.sin(phi)) * max_hw,
            ))

        ribbon_pts = outer_arc + cap_pts + list(reversed(inner_arc))
        # Linear gradient along the chord from tail tip to head tip
        p_tail = (math.cos(tail_angle) * track_r, math.sin(tail_angle) * track_r)
        p_head = (hx, hy)
        comet_fill = fill_linear(
            (S(p_tail[0]), S(p_tail[1])),
            (S(p_head[0]), S(p_head[1])),
            [
                (0, (rgb[0], rgb[1], rgb[2], 0)),
                (75, (rgb[0], rgb[1], rgb[2], 65)),
                (165, (rgb[0], rgb[1], rgb[2], 185)),
                (255, (rgb[0], rgb[1], rgb[2], 245)),
            ],
        )
        shapes.append(b.add_poly_shape(ribbon_pts, comet_fill))

        # Soft luminous radial tip spark at the comet head
        spark_r = 2.05
        spark_fill = fill_radial(
            (S(hx), S(hy)),
            S(spark_r),
            [
                (0, (255, 255, 255, 240)),
                (90, (rgb[0], rgb[1], rgb[2], 150)),
                (255, (rgb[0], rgb[1], rgb[2], 0)),
            ],
        )
        shapes.append(b.add_poly_shape(circle_pts(spark_r, 24, hx, hy), spark_fill))

    add_comet(-math.pi * 0.5, (242, 206, 128))       # Warm burnished gold arc
    add_comet(math.pi * 0.5, (92, 214, 255))         # Glacial sapphire arc
    return b.add_static_sprite(shapes)


def build_diagonal_blades_sprite(b: SwfBuilder) -> int:
    """4 diagonal secondary silver-steel blades that counter-rotate gently behind the main star."""
    shapes: list[int] = []
    blade_len = 7.45
    blade_w = 2.15
    inner_y = -1.30

    for i in range(4):
        ang = math.pi * 0.25 + i * (math.pi * 0.5)

        # Dark obsidian silhouette
        out_pts = [
            (0.0, -(blade_len + 0.36)),
            (blade_w + 0.28, -blade_w * 0.52),
            (0.0, 0.0),
            (-(blade_w + 0.28), -blade_w * 0.52),
        ]
        shapes.append(b.add_poly_shape(rot_pts(out_pts, ang), fill_solid((10, 14, 20, 225))))

        # Lit frosted silver-ice left facet
        left_pts = rot_pts([(0.0, -blade_len), (0.0, inner_y), (-blade_w, -blade_w * 0.58)], ang)
        p0 = rot_pts([(0.0, -blade_len)], ang)[0]
        p1 = rot_pts([(-blade_w, -blade_w * 0.55)], ang)[0]
        left_fill = fill_linear(
            (S(p0[0]), S(p0[1])),
            (S(p1[0]), S(p1[1])),
            [
                (0, (244, 248, 252, 255)),
                (140, (186, 206, 226, 255)),
                (255, (120, 168, 206, 255)),
            ],
        )
        shapes.append(b.add_poly_shape(left_pts, left_fill))

        # Shaded steel right facet
        right_pts = rot_pts([(0.0, -blade_len), (blade_w, -blade_w * 0.58), (0.0, inner_y)], ang)
        p2 = rot_pts([(blade_w, -blade_w * 0.55)], ang)[0]
        right_fill = fill_linear(
            (S(p0[0]), S(p0[1])),
            (S(p2[0]), S(p2[1])),
            [
                (0, (206, 218, 232, 255)),
                (155, (118, 134, 152, 255)),
                (255, (64, 76, 92, 255)),
            ],
        )
        shapes.append(b.add_poly_shape(right_pts, right_fill))

    return b.add_static_sprite(shapes)


def build_cardinal_star_sprite(b: SwfBuilder) -> int:
    """Upright 4-point Lodestar cross with gold spine ridges, gold bezel, and sapphire gem."""
    shapes: list[int] = []
    star_r = 10.65
    wing_w = 2.55
    gold_w = 0.92

    for i in range(4):
        ang = i * (math.pi * 0.5)

        # Dark obsidian silhouette contour
        out_pts = [
            (0.0, -(star_r + 0.42)),
            (wing_w + 0.30, -2.70),
            (0.0, 0.0),
            (-(wing_w + 0.30), -2.70),
        ]
        shapes.append(b.add_poly_shape(rot_pts(out_pts, ang), fill_solid((10, 14, 20, 240))))

        # Left frosted-silver wing facet
        left_pts = rot_pts([(0.0, -star_r), (0.0, -2.05), (-wing_w, -2.80)], ang)
        p_tip = rot_pts([(0.0, -star_r)], ang)[0]
        p_lw = rot_pts([(-wing_w, -2.60)], ang)[0]
        left_fill = fill_linear(
            (S(p_tip[0]), S(p_tip[1])),
            (S(p_lw[0]), S(p_lw[1])),
            [
                (0, (255, 255, 255, 255)),
                (120, (218, 230, 244, 255)),
                (255, (132, 184, 224, 255)),
            ],
        )
        shapes.append(b.add_poly_shape(left_pts, left_fill))

        # Right brushed-steel wing facet
        right_pts = rot_pts([(0.0, -star_r), (wing_w, -2.80), (0.0, -2.05)], ang)
        p_rw = rot_pts([(wing_w, -2.60)], ang)[0]
        right_fill = fill_linear(
            (S(p_tip[0]), S(p_tip[1])),
            (S(p_rw[0]), S(p_rw[1])),
            [
                (0, (224, 234, 245, 255)),
                (135, (138, 154, 172, 255)),
                (255, (74, 88, 106, 255)),
            ],
        )
        shapes.append(b.add_poly_shape(right_pts, right_fill))

        # Signature burnished antique-gold central spine ridge (split lit/shaded)
        gold_l = rot_pts([(0.0, -star_r * 0.94), (0.0, -1.75), (-gold_w, -2.65)], ang)
        shapes.append(b.add_poly_shape(gold_l, fill_solid((246, 218, 144, 255))))

        gold_r = rot_pts([(0.0, -star_r * 0.94), (gold_w, -2.65), (0.0, -1.75)], ang)
        shapes.append(b.add_poly_shape(gold_r, fill_solid((186, 134, 48, 255))))

    # Central beveled gold bezel + faceted sapphire crystal
    gem_r = 2.95
    bezel_r = gem_r * 1.26

    # Obsidian bezel rim
    shapes.append(b.add_poly_shape(circle_pts(bezel_r + 0.30, 36), fill_solid((10, 14, 20, 235))))

    # Antique-gold circular bezel
    bz_fill = fill_linear(
        (-S(bezel_r), -S(bezel_r)),
        (S(bezel_r), S(bezel_r)),
        [
            (0, (252, 228, 164, 255)),
            (128, (198, 146, 56, 255)),
            (255, (108, 72, 22, 255)),
        ],
    )
    shapes.append(b.add_poly_shape(circle_pts(bezel_r, 36), bz_fill))

    # Radiant sapphire gem body
    gem_fill = fill_radial(
        (-S(gem_r * 0.14), -S(gem_r * 0.14)),
        S(gem_r * 1.05),
        [
            (0, (255, 255, 255, 255)),
            (72, (144, 236, 255, 255)),
            (175, (36, 150, 232, 255)),
            (255, (11, 60, 130, 255)),
        ],
    )
    shapes.append(b.add_poly_shape(circle_pts(gem_r, 32), gem_fill))

    # Crisp octagonal inner facet highlight ring
    oct_out = rot_pts(circle_pts(gem_r * 0.68, 8), math.pi / 8.0)
    oct_in = rot_pts(circle_pts(gem_r * 0.56, 8), math.pi / 8.0)
    cid_oct = b.alloc_id()
    b.add_tag(
        make_define_shape3(
            cid_oct,
            [(scale_pts(oct_out), False), (scale_pts(oct_in), True)],
            fill_solid((225, 248, 255, 165)),
        )
    )
    shapes.append(cid_oct)

    # 4 cardinal antique-gold bezel clasps
    for i in range(4):
        ang = i * (math.pi * 0.5)
        clasp_out = rot_pts([(0.0, -gem_r * 1.54), (gem_r * 0.28, -gem_r * 1.15), (0.0, -gem_r * 0.84), (-gem_r * 0.28, -gem_r * 1.15)], ang)
        shapes.append(b.add_poly_shape(clasp_out, fill_solid((12, 16, 22, 215))))
        clasp_in = rot_pts([(0.0, -gem_r * 1.44), (gem_r * 0.20, -gem_r * 1.15), (0.0, -gem_r * 0.92), (-gem_r * 0.20, -gem_r * 1.15)], ang)
        shapes.append(b.add_poly_shape(clasp_in, fill_solid((246, 216, 142, 255))))

    return b.add_static_sprite(shapes)


def build_sapphire_flare_sprite(b: SwfBuilder) -> int:
    """Pulsing radial sapphire aura + crisp 4-ray white-cyan specular starlight gleam."""
    shapes: list[int] = []

    # Soft radial sapphire bloom
    bloom_r = 6.2
    bloom_fill = fill_radial(
        (0.0, 0.0),
        S(bloom_r),
        [
            (0, (165, 240, 255, 135)),
            (110, (56, 178, 248, 56)),
            (255, (20, 90, 180, 0)),
        ],
    )
    shapes.append(b.add_poly_shape(circle_pts(bloom_r, 32), bloom_fill))

    # Crisp 4-ray white specular star inside the gem
    gl_r = 2.65
    gl_w = 0.36
    shapes.append(b.add_poly_shape(diamond_pts(gl_w, gl_r), fill_solid((255, 255, 255, 235))))
    shapes.append(b.add_poly_shape(diamond_pts(gl_r, gl_w), fill_solid((255, 255, 255, 235))))

    return b.add_static_sprite(shapes)


def build_breathing_core_anim(b: SwfBuilder, star_id: int, flare_id: int, frames: int) -> int:
    """Breathing upright cardinal star (depth 1) + pulsing sapphire flare (depth 2)."""
    cid = b.alloc_id()
    sub = bytearray()
    for f in range(frames):
        phase = (f / frames) * math.tau
        s_star = 1.0 + 0.032 * math.sin(phase)
        pulse = 0.5 + 0.5 * math.sin(phase)
        s_flare = 0.86 + 0.32 * pulse
        a_flare = 0.62 + 0.38 * pulse

        m_star = encode_matrix(sx=s_star, sy=s_star)
        m_flare = encode_matrix(sx=s_flare, sy=s_flare)
        cx_flare = encode_cxform_alpha(a_flare)

        if f == 0:
            sub += make_place_object2(depth=1, char_id=star_id, matrix=m_star)
            sub += make_place_object2(depth=2, char_id=flare_id, matrix=m_flare, cxform=cx_flare)
        else:
            sub += make_place_object2(depth=1, matrix=m_star, move=True)
            sub += make_place_object2(depth=2, matrix=m_flare, cxform=cx_flare, move=True)
        sub += make_tag(1, b"")  # ShowFrame
    b.add_tag(make_define_sprite(cid, frames, bytes(sub)))
    return cid


# ---- AS2 bytecode for Skyrim SE LoadWaitSpinner contract ---------------------------------------

def build_root_doaction() -> bytes:
    """Emit ActionScript 2 bytecode implementing Skyrim SE's RE::LoadWaitSpinner contract:

        _global.gfxExtensions = true;

        function SetPlatform(aPlatform) {}

        function InitExtensions() {
            _root.Menu_mc.InitExtensions();
        }

        _root.Menu_mc.bFadedIn = false;

        _root.Menu_mc.InitExtensions = function() {
            var vr = Stage.visibleRect;
            var sr = Stage.safeRect;
            if (vr != undefined) {
                var sx = (sr != undefined) ? sr.x : 0;
                var sy = (sr != undefined) ? sr.y : 0;
                var pt = new Object();
                pt.x = vr.x + vr.width - sx;
                pt.y = vr.y + vr.height - sy;
                this.globalToLocal(pt);
                this.LoadingIconHolder._x = pt.x;
                this.LoadingIconHolder._y = pt.y;
            }
        };

        _root.Menu_mc.FadeInMenu = function() {
            if (!this.bFadedIn) {
                this._parent.gotoAndPlay("fadeIn");
                this.bFadedIn = true;
            }
        };

        _root.Menu_mc.FadeOutMenu = function() {
            if (this.bFadedIn) {
                this._parent.gotoAndPlay("fadeOut");
                this.bFadedIn = false;
            }
        };

        stop();
    """
    pool = [
        "_global",            # 0
        "gfxExtensions",      # 1
        "_root",              # 2
        "Menu_mc",            # 3
        "InitExtensions",     # 4
        "bFadedIn",           # 5
        "Stage",              # 6
        "visibleRect",        # 7
        "safeRect",           # 8
        "vr",                 # 9
        "sr",                 # 10
        "sx",                 # 11
        "sy",                 # 12
        "pt",                 # 13
        "Object",             # 14
        "x",                  # 15
        "y",                  # 16
        "width",              # 17
        "height",             # 18
        "this",               # 19
        "globalToLocal",      # 20
        "LoadingIconHolder",  # 21
        "_x",                 # 22
        "_y",                 # 23
        "FadeInMenu",         # 24
        "FadeOutMenu",        # 25
        "_parent",            # 26
        "gotoAndPlay",        # 27
        "fadeIn",             # 28
        "fadeOut",            # 29
    ]

    def act(code: int, payload: bytes = b"") -> bytes:
        if code < 0x80:
            return bytes([code])
        return struct.pack("<BH", code, len(payload)) + payload

    def push_p(idx: int) -> bytes:
        return act(0x96, bytes([8, idx]))

    def push_int(v: int) -> bytes:
        return act(0x96, bytes([7]) + struct.pack("<i", v))

    def push_bool(v: bool) -> bytes:
        return act(0x96, bytes([5, 1 if v else 0]))

    def push_undef() -> bytes:
        return act(0x96, bytes([3]))

    def get_var(idx: int) -> bytes:
        return push_p(idx) + act(0x1C)

    def get_mem(idx: int) -> bytes:
        return push_p(idx) + act(0x4E)

    # ConstantPool (0x88)
    cp = struct.pack("<H", len(pool)) + b"".join(s.encode("ascii") + b"\x00" for s in pool)
    out = bytearray(act(0x88, cp))

    # _global.gfxExtensions = true;
    out += get_var(0) + push_p(1) + push_bool(True) + act(0x4F)

    # function SetPlatform(aPlatform) {}
    out += act(0x9B, b"SetPlatform\x00" + struct.pack("<H", 1) + b"aPlatform\x00" + struct.pack("<H", 0))

    # function InitExtensions() { _root.Menu_mc.InitExtensions(); }
    fn_root_init = bytearray()
    fn_root_init += push_int(0)
    fn_root_init += get_var(2) + get_mem(3)
    fn_root_init += push_p(4) + act(0x52) + act(0x17)
    out += act(0x9B, b"InitExtensions\x00" + struct.pack("<HH", 0, len(fn_root_init))) + fn_root_init

    # _root.Menu_mc.bFadedIn = false;
    out += get_var(2) + get_mem(3) + push_p(5) + push_bool(False) + act(0x4F)

    # _root.Menu_mc.InitExtensions = function() { ... }
    # Build inner if (vr != undefined) body first
    #   var sx = 0; var sy = 0;
    #   if (sr != undefined) { sx = sr.x; sy = sr.y; }
    #   var pt = new Object();
    #   pt.x = vr.x + vr.width - sx;
    #   pt.y = vr.y + vr.height - sy;
    #   this.globalToLocal(pt);
    #   this.LoadingIconHolder._x = pt.x;
    #   this.LoadingIconHolder._y = pt.y;
    sr_body = bytearray()
    sr_body += push_p(11) + get_var(10) + get_mem(15) + act(0x1D)  # sx = sr.x
    sr_body += push_p(12) + get_var(10) + get_mem(16) + act(0x1D)  # sy = sr.y

    vr_body = bytearray()
    vr_body += push_p(11) + push_int(0) + act(0x3C)                # var sx = 0
    vr_body += push_p(12) + push_int(0) + act(0x3C)                # var sy = 0
    # if (sr != undefined): Equals2(sr, undefined) -> If skip sr_body
    vr_body += get_var(10) + push_undef() + act(0x49)
    vr_body += act(0x9D, struct.pack("<h", len(sr_body)))
    vr_body += sr_body
    # var pt = new Object();
    vr_body += push_p(13) + push_int(0) + push_p(14) + act(0x40) + act(0x3C)
    # pt.x = (vr.x + vr.width) - sx
    vr_body += get_var(13) + push_p(15)
    vr_body += get_var(9) + get_mem(15) + get_var(9) + get_mem(17) + act(0x47)
    vr_body += get_var(11) + act(0x0B) + act(0x4F)
    # pt.y = (vr.y + vr.height) - sy
    vr_body += get_var(13) + push_p(16)
    vr_body += get_var(9) + get_mem(16) + get_var(9) + get_mem(18) + act(0x47)
    vr_body += get_var(12) + act(0x0B) + act(0x4F)
    # this.globalToLocal(pt);
    vr_body += get_var(13) + push_int(1) + get_var(19) + push_p(20) + act(0x52) + act(0x17)
    # this.LoadingIconHolder._x = pt.x;
    vr_body += get_var(19) + get_mem(21) + push_p(22) + get_var(13) + get_mem(15) + act(0x4F)
    # this.LoadingIconHolder._y = pt.y;
    vr_body += get_var(19) + get_mem(21) + push_p(23) + get_var(13) + get_mem(16) + act(0x4F)

    fn_menu_init = bytearray()
    fn_menu_init += push_p(9) + get_var(6) + get_mem(7) + act(0x3C)   # var vr = Stage.visibleRect
    fn_menu_init += push_p(10) + get_var(6) + get_mem(8) + act(0x3C)  # var sr = Stage.safeRect
    # if (vr != undefined): Equals2(vr, undefined) -> If skip vr_body
    fn_menu_init += get_var(9) + push_undef() + act(0x49)
    fn_menu_init += act(0x9D, struct.pack("<h", len(vr_body)))
    fn_menu_init += vr_body

    out += get_var(2) + get_mem(3) + push_p(4)
    out += act(0x9B, b"\x00" + struct.pack("<HH", 0, len(fn_menu_init))) + fn_menu_init
    out += act(0x4F)

    # _root.Menu_mc.FadeInMenu = function() {
    #   if (!this.bFadedIn) { this._parent.gotoAndPlay("fadeIn"); this.bFadedIn = true; }
    # };
    fi_body = bytearray()
    fi_body += push_p(28) + push_int(1) + get_var(19) + get_mem(26) + push_p(27) + act(0x52) + act(0x17)
    fi_body += get_var(19) + push_p(5) + push_bool(True) + act(0x4F)

    fn_fade_in = bytearray()
    # Skip fi_body if this.bFadedIn is truthy
    fn_fade_in += get_var(19) + get_mem(5) + act(0x9D, struct.pack("<h", len(fi_body))) + fi_body

    out += get_var(2) + get_mem(3) + push_p(24)
    out += act(0x9B, b"\x00" + struct.pack("<HH", 0, len(fn_fade_in))) + fn_fade_in
    out += act(0x4F)

    # _root.Menu_mc.FadeOutMenu = function() {
    #   if (this.bFadedIn) { this._parent.gotoAndPlay("fadeOut"); this.bFadedIn = false; }
    # };
    fo_body = bytearray()
    fo_body += push_p(29) + push_int(1) + get_var(19) + get_mem(26) + push_p(27) + act(0x52) + act(0x17)
    fo_body += get_var(19) + push_p(5) + push_bool(False) + act(0x4F)

    fn_fade_out = bytearray()
    # Skip fo_body if !this.bFadedIn
    fn_fade_out += get_var(19) + get_mem(5) + act(0x12) + act(0x9D, struct.pack("<h", len(fo_body))) + fo_body

    out += get_var(2) + get_mem(3) + push_p(25)
    out += act(0x9B, b"\x00" + struct.pack("<HH", 0, len(fn_fade_out))) + fn_fade_out
    out += act(0x4F)

    # stop();
    out += act(0x07)
    out.append(0x00)  # End actions
    return make_tag(12, bytes(out))


def build_stop_action() -> bytes:
    return make_tag(12, bytes([0x07, 0x00]))


# ---- Full SWF assembly -------------------------------------------------------------------------

def build_swf() -> bytes:
    b = SwfBuilder()

    # FileAttributes (Tag 69): AS2, no metadata/network
    b.add_tag(make_tag(69, struct.pack("<I", 0x00000000)))
    # SetBackgroundColor (Tag 9): black (ignored by Skyrim Scaleform alpha-blended overlay)
    b.add_tag(make_tag(9, bytes([0x00, 0x00, 0x00])))

    # 1. Build Celestial Astrolabe layers
    halo_id = build_grounding_halo(b)
    bezel_static = build_bezel_sprite(b)
    comets_static = build_comets_sprite(b)
    diag_static = build_diagonal_blades_sprite(b)
    cardinal_static = build_cardinal_star_sprite(b)
    flare_static = build_sapphire_flare_sprite(b)

    # 2. Wrap animated layers in independent 60 fps looping sprites
    bezel_anim = b.add_rotating_sprite(bezel_static, frames=720, direction=1)    # 12.0 s CW
    comets_anim = b.add_rotating_sprite(comets_static, frames=132, direction=1)  #  2.2 s CW
    diag_anim = b.add_rotating_sprite(diag_static, frames=540, direction=-1)     #  9.0 s CCW
    core_anim = build_breathing_core_anim(b, cardinal_static, flare_static, frames=132)  # 2.2 s pulse

    # 3. Compose SpinnerSprite (centered at 0,0 in 10x vector space -> scaled 0.10x inside holder)
    spinner_id = b.alloc_id()
    sp_sub = bytearray()
    for depth, cid in enumerate([halo_id, bezel_anim, comets_anim, diag_anim, core_anim], start=1):
        sp_sub += make_place_object2(depth=depth, char_id=cid, matrix=encode_matrix())
    sp_sub += make_tag(1, b"")  # ShowFrame
    b.add_tag(make_define_sprite(spinner_id, 1, bytes(sp_sub)))

    # 4. LoadingIconHolder sprite: places SpinnerSprite at (-16.5, -16.5) with scale 1/UNIT_SCALE
    #    Matches vanilla's exact (-33.15..+0.15) footprint anchored to bottom-right (0, 0).
    holder_id = b.alloc_id()
    inv = 1.0 / UNIT_SCALE
    holder_sub = make_place_object2(
        depth=1,
        char_id=spinner_id,
        matrix=encode_matrix(sx=inv, sy=inv, tx_px=-16.5, ty_px=-16.5),
    ) + make_tag(1, b"")
    b.add_tag(make_define_sprite(holder_id, 1, holder_sub))

    # 5. Menu_mc sprite (contains LoadingIconHolder at 0,0)
    menu_id = b.alloc_id()
    menu_sub = make_place_object2(
        depth=1,
        char_id=holder_id,
        matrix=encode_matrix(),
        name="LoadingIconHolder",
    ) + make_tag(1, b"")
    b.add_tag(make_define_sprite(menu_id, 1, menu_sub))

    # 6. Root timeline (59 frames @ 60 fps):
    #    Frame 1 ("begin"): alpha 0, DoAction hooks contract, stop()
    #    Frames 2..38 ("fadeIn"): 36-frame smooth fade 0 -> 1 (0.60 s), stop() on frame 38
    #    Frames 39..59 ("fadeOut" .. "end"): 20-frame smooth fade 1 -> 0 (0.33 s), stop() on frame 59
    fade_in_frames = 36
    fade_out_frames = 20
    total_frames = 1 + fade_in_frames + 1 + fade_out_frames + 1  # 59

    # Frame 1: begin
    b.add_tag(make_frame_label("begin"))
    b.add_tag(
        make_place_object2(
            depth=1,
            char_id=menu_id,
            matrix=encode_matrix(tx_px=1280.0, ty_px=720.0),
            cxform=encode_cxform_alpha(0.0),
            name="Menu_mc",
        )
    )
    b.add_tag(build_root_doaction())
    b.add_tag(make_tag(1, b""))  # ShowFrame 1

    # Frames 2..37: fadeIn ramp
    for i in range(1, fade_in_frames + 1):
        if i == 1:
            b.add_tag(make_frame_label("fadeIn"))
        alpha = i / (fade_in_frames + 1)
        b.add_tag(make_place_object2(depth=1, cxform=encode_cxform_alpha(alpha), move=True))
        b.add_tag(make_tag(1, b""))

    # Frame 38: full opacity hold + stop()
    b.add_tag(make_place_object2(depth=1, cxform=encode_cxform_alpha(1.0), move=True))
    b.add_tag(build_stop_action())
    b.add_tag(make_tag(1, b""))

    # Frames 39..58: fadeOut ramp
    for i in range(1, fade_out_frames + 1):
        if i == 1:
            b.add_tag(make_frame_label("fadeOut"))
        alpha = 1.0 - (i / (fade_out_frames + 1))
        b.add_tag(make_place_object2(depth=1, cxform=encode_cxform_alpha(alpha), move=True))
        b.add_tag(make_tag(1, b""))

    # Frame 59: end (alpha 0) + stop()
    b.add_tag(make_frame_label("end"))
    b.add_tag(make_place_object2(depth=1, cxform=encode_cxform_alpha(0.0), move=True))
    b.add_tag(build_stop_action())
    b.add_tag(make_tag(1, b""))

    # End tag
    b.add_tag(make_tag(0, b""))

    # Stage 1280 x 720 (25600 x 14400 twips), 60 fps
    body = encode_rect(0, 1280 * 20, 0, 720 * 20) + struct.pack("<HH", FPS << 8, total_frames) + b.body_tags()
    uncompressed_len = 8 + len(body)
    compressed = zlib.compress(body, level=9)
    return b"CWS" + bytes([10]) + struct.pack("<I", uncompressed_len) + compressed


def main() -> None:
    swf = build_swf()
    OUT_SWF.parent.mkdir(parents=True, exist_ok=True)
    OUT_SWF.write_bytes(swf)
    print(f"Wrote {OUT_SWF} ({len(swf):,} bytes)")


if __name__ == "__main__":
    main()
