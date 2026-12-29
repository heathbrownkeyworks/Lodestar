# Lodestar's painted icons

Every icon the pages draw as art is a PNG in `data/Magelight/Lodestar/shared/icons/`, forged in cool steel and
frosted silver with plain, chunky forms that read at 24 pixels, and generated once with the OpenAI Images API
(`gpt-image-2.6-sunburst`). The pipeline is a copy of Romantasy's `tools/view-icons`, with one addition: a
stone for each icon.

The compass and map markers (the `map` group and `quest-marker`) are the exception: flat silver-white glyphs,
one colour with cut-out details, which read best at the size a marker is drawn. The manifest's `styles` names
them, with the glyph's own prompt template.

On the world map a place is not that glyph but a disk: a dark disk whose colour says what kind of place it is,
with a far simpler light glyph inside. `disks.json` holds the simple glyphs' prompt template, the kinds with
their two colours, and each place's kind and subject (in `gen.mjs`'s shape, so it paints them); the glyphs'
masters are in `assets/icons/markers/`. A jarl's palace is its city's glyph in gold. The compass and the pages
still draw the silver glyphs, and the quest marker, the player and the player's own marker have no disk.

```bash
node tools/icons/gen.mjs tools/icons/disks.json assets/icons/markers --only map-cave --force
python tools/icons/dds.py
```

| File | Role |
| --- | --- |
| `manifest.json` | The one source: the house prompt template, the small-mark hint, the `styles` that paint some groups or keys with a template of their own, the stones (`gems`), and every icon with its `key`, `group`, `subject` clause, `gem` (turquoise when it names none) and the sizes the pages draw it at, in screen units. |
| `gen.mjs` | Generates a 1024x1024 transparent PNG for each icon into `assets/icons/masters/`. |
| `sizes.py` | Cuts `shared/icons/<key>.png` from each master and writes `web/packages/ui/src/art.js`: the names by group, and each icon's stone. |
| `disks.json` | The world map's disk markers: the simple glyphs' template, the kinds (a disk colour and a glyph colour each), every place's kind and subject, and which city's glyph each palace takes. |
| `dds.py` | Draws the map markers (the `map` group and `quest-marker`) at 128 pixels into `data/Interface/Lodestar/markers/` as DXT5 `.dds` with every mip level, which the game's map movie loads in place of its own icons: a place as its disk from `disks.json`, the three that are not places cut from their master with a soft dark edge. Run it after painting a marker's glyph anew. |
| `sheet.py` | A contact sheet of the masters with each cut file at its drawn size: `build/icon-sheet.png`. |

`web/packages/harness/tests/art.spec.js` holds them together: the manifest's shape, a square cut file for
each icon, no stray PNG, and `art.js` matching the manifest.

## The stones

The metal is the same on every icon, so the stone carries the meaning:

| Stone | Stands for |
| --- | --- |
| turquoise | Lodestar itself, and anything with no meaning of its own: painted as a pale ice-blue stone |
| ruby | health, the warrior's skills, fire, harm, crime against you |
| sapphire | magicka, the mage, enchanting, shouts |
| emerald | stamina, the thief's skills, poison, growing things, what went well |
| amethyst | conjuration, shock, souls |
| amber | gold and trade, the sun, restoration, dragons, food and drink |
| moonstone | frost, the moons, sleep, illusion, bone |
| onyx | the Daedra, the Dark Brotherhood, crime |

A row lights its icon from behind in the stone's colour (`Art.svelte`, `glow`): the colours are the
`--ls-stone-*` tokens in `shared/tokens.css`.

The `ornament` group is not icons but pieces of a frame: `corner` is the bracket `Panel.svelte` hangs on a
plate's top left corner and, turned half round, on its bottom right.

## The masters are the art

Generation is not repeatable: the same prompt gives a different picture every time. The masters in
`assets/icons/masters/` are therefore the art, and the pages' files are always cut from them. Regenerate one
only to replace it.

## Regenerating one icon

```bash
node tools/icons/gen.mjs tools/icons/manifest.json assets/icons/masters --only sword --force
python tools/icons/sizes.py --only sword
python tools/icons/sheet.py --only sword          # look at build/icon-sheet.png
```

`OPENAI_API_KEY` must be set. Without `--force` an existing master is kept. `--dry-run` prints the composed
prompts and generates nothing. Only the template, the stone's words and the subject clause are sent.

## Adding an icon

Add it to `manifest.json` (a new key, its group, a subject clause in the voice of its neighbours, its stone,
the sizes it is drawn at), generate it, cut it, look at the sheet, and draw it with `Art.svelte`
(`<Art name="sword" size={32} />`) or through a component's `art` property. A long thin thing is laid
diagonally so it fills its square. An icon drawn at 36 units or under gets the small-mark hint in its prompt.

## Cutting

`sizes.py` crops the master to the bounding box of its alpha, pads it to a square 1.12 times its longer
side, and resizes with Lanczos: to 512 for an icon drawn larger than 128 units, 256 for one drawn larger
than 48, and 128 for the rest.
