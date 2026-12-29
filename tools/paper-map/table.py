"""Writes src/surfaces/map/PaperTable.h: what Flat World Map Framework and its map packs set in the game's
records for a paper map, for Lodestar to set itself at run time (docs/design/05-paper-map.md).

  - for each worldspace: its map camera (MNAM) and its world map offset (ONAM), where they differ from the
    game's own; a map pack's numbers before FWMF's own, since each pack's were made for its own mesh
  - the world map's weather (WorldMapWeather, 000A6858) and FWMF's image space for it

Reads the plugins from D:\\Nordic Souls\\mods, as installed there, and the packs of the worldspaces only
D:\\Lumina\\mods has a pack for (LUMINA_PACKS), after Nordic Souls' packs and before FWMF's own.
  py -3 tools/paper-map/table.py
"""
import struct
import zlib
from pathlib import Path

MODS = Path(r'D:\Nordic Souls\mods')
DATA = Path(r'D:\Nordic Souls\Game Root\Data')
OUT = Path(__file__).resolve().parents[2] / 'src' / 'surfaces' / 'map' / 'PaperTable.h'

FWMF = MODS / 'Flat World Map Framework' / 'FWMF for Fantasy Paper Maps.esp'
VANILLA = [DATA / 'Skyrim.esm', MODS / 'Official DLC' / 'Dawnguard.esm', MODS / 'Official DLC' / 'Dragonborn.esm']
# The packs only Lumina has, each for a worldspace no pack in Nordic Souls covers, and only that worldspace's row is
# taken from each (The Frozen Heart's also sets its dungeons' worlds). Named one by one: Lumina's other packs (its own
# Skyrim, Solstheim and Vigilant maps, say) are not this table's, so those rows stay Nordic Souls'.
LUMINA_PACKS = {Path(r'D:\Lumina\mods') / mod / esp: world for mod, esp, world in (
    ('Skuldafn Paper Map for FWMF by Limon', 'Skuldafn Paper Map for FWMF by Limon.esp', 'SkuldafnWorld'),
    ('Dayspring Canyon Paper Map for FWMF', 'Dayspring Canyon Paper Map for FWMF.esp', 'DLC1HunterHQWorld'),
    ('Deepwood Vale Paper Map for FWMF', 'Deepwood Vale Paper Map for FWMF.esp', 'DeepwoodRedoubtWorld'),
    ('The Frozen Heart Paper Map for FWMF by Limon', 'Frozen Heart Paper Map for FWMF.esp', 'ksws07World'),
)}
WEATHER = 0x000A6858
IMAGE_SPACE = 'ISWorldMapWeatherFWMF'


def records(b, off, end):
    while off < end:
        kind = b[off:off + 4]
        size = struct.unpack_from('<I', b, off + 4)[0]
        if kind == b'GRUP':
            yield from records(b, off + 24, off + size)
            off += size
            continue
        flags, form = struct.unpack_from('<II', b, off + 8)
        data = b[off + 24:off + 24 + size]
        if flags & 0x40000:
            data = zlib.decompress(data[4:])
        yield kind.decode(), form, data
        off += 24 + size


def fields(data):
    off, big, out = 0, None, []
    while off < len(data):
        name = data[off:off + 4].decode('latin1')
        size = struct.unpack_from('<H', data, off + 4)[0]
        off += 6
        if name == 'XXXX':
            big = struct.unpack_from('<I', data, off)[0]
            off += size
            continue
        if big is not None:
            size, big = big, None
        out.append((name, data[off:off + size]))
        off += size
    return out


def plugin(path):
    b = path.read_bytes()
    return records(b, 24 + struct.unpack_from('<I', b, 4)[0], len(b))


def edid(subs):
    return dict(subs).get('EDID', b'').rstrip(b'\0').decode('latin1')


def packs():
    found = [p for p in MODS.glob('*/*.esp') if 'for FWMF' in p.name and p.parent.name != 'Flat World Map Framework']
    found += MODS.glob('*/NS_BSHeartland_RegionNameFix_PaperMap.esp')
    return sorted(found)


def floats(b):
    return ', '.join(f'{v!r}f' for v in struct.unpack(f'<{len(b) // 4}f', b))


def byte_list(b):
    rows = [', '.join(f'0x{x:02X}' for x in b[i:i + 16]) for i in range(0, len(b), 16)]
    return ',\n        '.join(rows)


def uses_parent_map(subs):
    if 'WNAM' not in subs or 'PNAM' not in subs or len(subs['PNAM']) < 2:
        return False
    return bool(struct.unpack_from('<H', subs['PNAM'], 0)[0] & 0x04)


def main():
    vanilla = {}
    for path in VANILLA:
        for kind, _, data in plugin(path):
            if kind == 'WRLD':
                subs = dict(fields(data))
                vanilla[edid(fields(data))] = subs

    fwmf_worlds = {}
    for kind, _, data in plugin(FWMF):
        if kind == 'WRLD':
            subs = dict(fields(data))
            fwmf_worlds[edid(fields(data))] = subs

    rows = {}  # editor ID -> (plugin, MNAM or None, ONAM or None, detach_map, parent_onam or None)
    for path in packs() + list(LUMINA_PACKS) + [FWMF]:
        for kind, _, data in plugin(path):
            if kind != 'WRLD':
                continue
            subs = dict(fields(data))
            name = edid(fields(data))
            if name in rows or LUMINA_PACKS.get(path, name) != name:
                continue  # a pack's numbers stand before FWMF's
            base = vanilla.get(name, {})
            mnam = subs.get('MNAM') if subs.get('MNAM') not in (None, base.get('MNAM')) else None
            onam = subs.get('ONAM') if subs.get('ONAM') not in (None, base.get('ONAM')) else None
            detach = path != FWMF and uses_parent_map(base) and not uses_parent_map(subs)
            parent_onam = None
            if detach:
                fwmf_onam = fwmf_worlds.get(name, {}).get('ONAM')
                if fwmf_onam not in (None, base.get('ONAM')):
                    parent_onam = fwmf_onam
            if mnam or onam or detach:
                rows[name] = (path.name, mnam, onam, detach, parent_onam)

    weather = dict(fields(next(d for k, f, d in plugin(FWMF) if k == 'WTHR' and f == WEATHER)))
    image = dict(next(fields(d) for k, _, d in plugin(FWMF) if k == 'IMGS' and edid(fields(d)) == IMAGE_SPACE))
    dalc = [v for n, v in fields(next(d for k, f, d in plugin(FWMF) if k == 'WTHR' and f == WEATHER)) if n == 'DALC']

    lines = [
        '#pragma once',
        '',
        '// Written by tools/paper-map/table.py from Flat World Map Framework and its map packs as installed. Do not edit:',
        '// run the tool again.',
        '',
        '#include <array>',
        '#include <cstdint>',
        '#include <optional>',
        '',
        'namespace Lodestar::Map::PaperTable',
        '{',
        '    struct Camera  // MNAM',
        '    {',
        '        std::int16_t nwX, nwY, seX, seY;',
        '        float        minHeight, maxHeight, pitch;',
        '    };',
        '',
        '    struct Offset  // ONAM',
        '    {',
        '        float scale, x, y, z;',
        '    };',
        '',
        '    struct Row',
        '    {',
        '        const char*           world;        // its editor ID',
        '        const char*           plugin;       // where the numbers come from',
        '        std::optional<Camera> camera;       // MNAM for a standalone paper map',
        '        std::optional<Offset> offset;       // ONAM for the pack or FWMF row',
        '        bool                  detachMap;    // pack clears ParentUseFlag::kUseMapData',
        '        std::optional<Offset> parentOffset; // FWMF ONAM when kept attached to its parent\'s paper map',
        '    };',
        '',
        '    inline const Row kRows[] = {',
    ]
    for name, (source, mnam, onam, detach, parent_onam) in sorted(rows.items(), key=lambda r: r[0].lower()):
        camera = 'std::nullopt'
        if mnam:
            _, _, nx, ny, sx, sy, lo, hi, pitch = struct.unpack('<IIhhhhfff', mnam)
            camera = f'Camera{{ {nx}, {ny}, {sx}, {sy}, {lo!r}f, {hi!r}f, {pitch!r}f }}'
        offset = f'Offset{{ {floats(onam)} }}' if onam else 'std::nullopt'
        parent_offset = f'Offset{{ {floats(parent_onam)} }}' if parent_onam else 'std::nullopt'
        detach_str = 'true' if detach else 'false'
        lines.append(f'        {{ "{name}", "{source}", {camera}, {offset}, {detach_str}, {parent_offset} }},')
    lines += [
        '    };',
        '',
        '    // WorldMapWeather (000A6858) as FWMF has it: in the order and size the game keeps them in TESWeather.',
        f'    inline constexpr std::array<std::uint8_t, {len(weather["PNAM"])}> kCloudColors{{ // PNAM',
        f'        {byte_list(weather["PNAM"])} }};',
        f'    inline constexpr std::array<std::uint8_t, {len(weather["JNAM"])}> kCloudAlphas{{ // JNAM',
        f'        {byte_list(weather["JNAM"])} }};',
        f'    inline constexpr std::uint32_t kCloudsOff = 0x{struct.unpack("<I", weather["NAM1"])[0]:08X};  // NAM1: the cloud layers switched off',
        f'    inline constexpr std::array<std::uint8_t, {len(weather["NAM0"])}> kColors{{ // NAM0',
        f'        {byte_list(weather["NAM0"])} }};',
        f'    inline constexpr std::array<std::uint8_t, {len(weather["FNAM"])}> kFog{{ // FNAM',
        f'        {byte_list(weather["FNAM"])} }};',
        f'    inline constexpr std::array<std::uint8_t, {len(dalc[0]) * len(dalc)}> kAmbient{{ // DALC, one for each time of day',
        f'        {byte_list(b"".join(dalc))} }};',
        '',
        f'    // {IMAGE_SPACE}: HNAM, CNAM, TNAM and DNAM, in the order the game keeps them in TESImageSpace.',
        f'    inline constexpr std::array<std::uint8_t, {sum(len(image[n]) for n in ("HNAM", "CNAM", "TNAM", "DNAM"))}> kImageSpace{{',
        f'        {byte_list(b"".join(image[n] for n in ("HNAM", "CNAM", "TNAM", "DNAM")))} }};',
        '}',
        '',
    ]
    OUT.write_text('\n'.join(lines), encoding='utf-8', newline='\n')
    print(f'{OUT}: {len(rows)} worldspaces')


if __name__ == '__main__':
    main()
