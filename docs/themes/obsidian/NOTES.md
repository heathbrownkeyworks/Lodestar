# Obsidian

File: `data/Magelight/Lodestar/shared/themes/obsidian.css` (theme id `obsidian`). Written as Minimalist candidate A; ported onto the components' theme hooks on 2026-12-02 (see "The port" below).

## Idea

Black glass and white light, nothing else. Each plate is a sheet of translucent black with a full one-pixel hairline, a faint light falling from its top edge, and four short white L-ticks just inside its corners where the painted knots used to be. The painted icons are the only colour on the page, apart from the colours that carry meaning.

## Palette and type

- Ink is white and greys only. Ice, aurora and gold are restated as near-white (`--ls-ice-rgb 236,237,239`, `--ls-gold-rgb 226,226,228`, `--ls-gold` a white gradient). The aura is a dark vignette and the side mist is gone.
- Kept from the default: health, magicka and stamina; loss, gain and warm (stolen, worse, better); the Art stones' glows behind the painted icons; the blue of enchanted item names.
- Glass: `rgba(22,22,22,.62)` falling to `rgba(0,0,0,.6)`. The frame is a 4-side hairline at white .12, with a brighter .26 run across the top middle. The radius is 0 everywhere.
- Type: Jost throughout. Headings, plate titles, tabs, the main menu's entries, button labels and small labels are upper case, light (300) or regular (400), and widely tracked (.18em to .32em). Body text is unchanged.

## Marks and trim

- Corners: no `corner.png` (the knots are hidden). Instead, four 1px white L-ticks sit 5 units inside the corners of every Panel (16 units long) and 6 inside a Dialog's (20 long): the top two are the Panel's or Dialog's `.trim-crown`, the bottom two its `.trim-foot`, each a span across the plate whose four background layers are the two Ls. The character menu's sculpt viewport has the same ticks astride its frame, on `.mirror::before` and `::after`.
- Diamonds: every diamond Lodestar draws becomes a short horizontal dash. This covers the panel `.pip`, Rule's diamond, button `.pin`s, list and row marks and the MCM's remembered-mod seal (the `marker` and `markerDone` icons show their second form, a round stud, filled and pressed into a dash), tab separators, hint-bar dots, toasts, nameplates, the compass's foes, the hub's beads (the rose's diamond stones are hidden, its studs stay hidden), journal and levelup marks, training lessons, and the character menu's beads.
- Chosen row: a white wash fading to the right with a 2px white bar at its left. An equipped row gets a softer wash and a grey bar.
- Buttons: square, 1px outline at white .3, translucent black face, tracked capitals. When reached, the outline goes to .95 with a white glow, and dashes draw out at both sides.
- Meters: a square groove whose fill runs from dim to bright in its own tone, with a bright leading edge. Sliders are a 2px track with an upright white bar for the thumb. Toggles are square with a white knob.

## Motion

- A plate arriving: it rises as before (`ls-rise`), and its ticks then draw out: the crown's upright strokes grow down from the top edge while the strokes along it light, then the foot's grow up (`lsob-tick` on the crown and foot, transform-origin at their outer edge, staggered). The header's dash draws out under the title (`lsob-dash`).
- The chosen row: the light slides to the new row as before, and its left bar slides in from the left and grows to full height (`lsob-bar`). In Field rows the bar slides in by transition.
- Buttons keep Lodestar's sheen (`.sheen span`, `ls-sheen`), brightened for black. When a button is reached, the outline lights and the side dashes scale out.
- Tabs: the underline slides between tabs as in the default.
- Sliders and toggles: the thumb bar stretches on hover and when chosen; the knob slides.
- Character menu: a changed control's dash grows. In the levelup menu, the chosen attribute's dash widens.
- Entrance animations restart each time a menu is shown (`html[data-ls-down]` stops them while hidden).

## What a screenshot cannot show

- The ticks drawing out, the row bar sliding in, the button dashes scaling out, and the sheen sweep. The shots are taken after the animations finish.
- Hover and pressed states of buttons, sliders and toggles. Some are visible on the harness's `foundation.html` page.

## Risks, things I could not do, and what I would do next

- **The dash icons** are the `marker` and `markerDone` alt paths (circles) with `transform: scale(2.3, .3)` and `transform-box: fill-box; transform-origin: center`, filled. The RingGauge tip uses `transform-box: fill-box` too. Both draw right in Chromium and WebKit; in game they need a look. If transform-box fails, the dash is drawn off centre.
- Kept on purpose, and Heath may want them otherwise: the turquoise and other stone glows behind painted icons (they belong to `Art`, which the brief says not to restyle); the blue enchanted names; the snow, dimmed to .32 with white flakes.
- Next: check the ticks (crown and foot) and the SVG transforms in game. Dialogue, level-up, training, the bestiary and the sculpt viewport were looked at in the harness during the port; map chrome, barter and the loading screen still want a look in this theme.

## The port (2026-12-02)

- The ticks moved from the emptied corner `<img>`s and the plate's `::before`/`::after` onto the Panel's and the Dialog's `.trim-crown` and `.trim-foot`; the corner `<img>`s are `display: none`, and the Panel's `::before`/`::after` are free again. The sculpt viewport's knot `<img>`s are hidden the same way and its ticks drawn on `.mirror::before`/`::after`.
- The diamond marks are no longer found by their path's `d`: the icons' alt forms are shown and pressed flat (above). The MCM seal is the `markerDone` icon now, so it is a dash too. The hub rose's stones stay hidden; its studs are left hidden, as the old rose had no marks there.
- The `:not(#lsma)` id weight is gone from every rule: `html[data-theme="obsidian"]` and a class outweigh the components' scoped rules. A computed-style diff of every harness menu, with and without it, found one rule that lost: the training menu's Train button now keeps the size the page asks for (as in Regal).
- Generic selectors are scoped to their component (`.panel > .under > .pip`, `.panel > header h2`, `.button > .pin`, `.rule > .diamond`, `.tabs .strip > .mark`, `footer.bar > .line > .pip`, `.meter .bar > .stud`, `.stats .track > .fill::after`, ...). This fixes what the broad ones caught by accident: the bestiary's pips, the dialogue topics' glyph pip and the training lessons' pips no longer take the panel heading's dash, and the level-up's three attribute underlines keep their health, magicka and stamina colours. The level-up's and training menu's kicker stay grey by a rule of their own (`.reward > .kicker`, `.lesson > .kicker`).
- Left as it was: the `transform` diamonds-to-dashes on page parts (beads, gems, lamps, studs), all on elements the components draw for that purpose; no masks are used.

