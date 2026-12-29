# Frost, one of Lodestar's themes

File: `data/Magelight/Lodestar/shared/themes/frost.css` (theme id `frost`).

## The idea

Airy black glass with a breath of cold in it, held by an open frame rather than a box: a hairline along each
plate's top, lit white at the left and fading into ice and then nothing toward the right, and a hairline down its
left side that fades as it falls. There are no right or bottom lines and no corners. White ink everywhere, and
Lodestar's ice (`--ls-ice`) as the only accent, kept for what is chosen. Where Lodestar sets a diamond, Frost
stands a slim upright bar.

## Palette and type

- Glass: `--ls-plate-fall` runs from rgba(16,21,28,.74) to rgba(6,8,11,.68). It is the lightest of the three
  candidates, with a faint cool tint and a little ice mist in the plate's upper left, where the frame is lit.
  Deep plates and dialogs are a little denser.
- Ink: white and Lodestar's greys. Accent: ice #a9d4f5 for the chosen row's bar and wash, the tab underline,
  the chosen button's rim, slider fills, switch light and tracked counts.
- Steel is repainted as frost (`--ls-gold*`), so key caps, steps and rims become pale hairlines. There are no
  gold tints. The worn/equipped row loses its gold wash and gets a silver wash with a short white bar, so it
  still reads apart from the chosen row's ice.
- Gone: the aurora green and blue in the screen's corners (`--ls-aura` is now a pale cold light high on the
  left plus a dark vignette), the aurora fleck in the snow, and the stone-coloured bands behind plate headings.
- Kept: health/magicka/stamina, loss/gain, enchanted/consumable/stolen names, Meter tones, and all painted icons
  with their stones and glows.
- Type: Jost. Panel headings, dialog titles, menu titles, buttons, tabs and hint labels are medium weight (500),
  upper case and tracked (.14–.26em). Body text stays regular. Menu titles are 42u, 500, tracked .26em, in place
  of Lodestar's 60u light title.

## Marks and trim

- Upright bar, 2u wide, white running into ice, with a soft ice glow. It replaces the panel heading's pip, the
  title rule's pip, Rule's diamond (its studs become 1px uprights), the foot bar's centre mark, Button's two pins,
  Choice's and Pips' values, Meter's studs, the Scrollbar thumb's mark (now a slim ice bar), the Slider thumb
  (a 4u upright), and the tab separators and hint-bar dots (1px uprights).
- The diamond icons ('marker': a tracked quest, a stat with no picture; 'markerDone': a remembered mod's MCM
  seal) show their second form (Icon.svelte's `.alt`, a round stud) in place of the diamond, filled and stretched
  into a slim upright about the icon's middle (`translate(3px, -21px) scale(.75, 2.75)` with `transform-origin:
  0 0`, written out so it needs no `transform-box`).
- Diamonds that pages draw for themselves (hub History/Statistics, journal About/Controls/Stats/Lodestar
  Settings, racemenu beads and sculpt studs, levelup pins, sleep, subtitles, tracker, cheats, dialogue,
  compass, crosshair, nameplate, target, toast, item card traits, prompt, widget meter, wheel menu, widget
  arrange) keep their box and colour, turned straight and squeezed to an upright by `transform: scale(.28, 1.7)`
  (a third of their width, taller; the beads and pins stand up from `scale(.28, 0)`). Each is scoped by its
  page's own class. The training menu's lessons and the skills tree's ranks are resized to uprights. The Daedric
  princes' cut-stone seals become rings, and the hub rose's four stones are hidden (its studs stay hidden too).
- No corner knots: Panel, Dialog and the sculpt viewport hide `corner.png`.
- The open frame is drawn on the hooks: a Panel's top hairline is its `.trim-crown` (1px, sweeping in from the
  left), its left hairline is `.panel.plate::before` / `.panel.deep::before`; the foot stays hidden. A Dialog's top
  hairline is its own lit `.top`, its left one `.veil > .dialog::before`, its travelling light
  `.veil > .dialog::after`; its crown and foot stay hidden. The plates' backgrounds leave out `--ls-frame` and
  `--ls-sides` so the moving lines are not doubled by still ones.
- Buttons: a pane of glass in a 1px hairline, capitals. On hover the hairline brightens. When chosen, the rim is
  ice, a pale ice wash fades to the right, and an ice upright stands at each side. Danger buttons have a loss-red
  hairline.
- Chosen row: a 2u ice bar at the left edge and an ice wash fading to the right, with no top or bottom lines.
- Tabs: the chosen tab's niche is a soft ice glow rising from the line, and the underline is solid ice.

## Motion

- When a plate arrives, its top hairline (the crown) sweeps in from the left (`lsfr-sweep-x`, .9s) and its left
  hairline falls from the top (`lsfr-sweep-y`, 1.1s). The heading's rule then sweeps in and the heading's upright stands
  up. Dialogs do the same. A menu title slides in from the left as its rule draws out.
- A slow light travels along the top edge of the plate that holds the keys: `lsfr-glint`, a 7s loop with a 1.2s
  delay that runs about 4s and rests about 3s, using opacity and transform only. It runs on every list plate
  (a Panel with a flush body) and on dialogs. On the Character Sheet it runs only on the focused column.
- The chosen row's light still slides from row to row (the List's own transform, eased .18s). The tab underline
  still slides and now draws in ice.
- Buttons keep Lodestar's sheen (`.sheen span`, `ls-sheen`) unchanged. The top edge sweeps in from the left on
  hover and when chosen, the side uprights stand up (scaleY), and pressing sinks the button 1px and scales it
  to .985.
- Slider thumbs stretch when hovered or chosen. Choice's lit value and Pips' lit pips stand taller. Racemenu's
  "changed" uprights and levelup's card pins stand up. A switch's bead runs to the right as its track fills with
  ice.
- The foot bar's centre upright stands up as the bar arrives. Snow keeps falling, in white only.

## What a screenshot cannot show

- Every entrance sweep, the travelling glint (checked with Playwright: it peaks as a moving brightening of the
  top hairline), the button sheen, the slide of the chosen bar and the tab underline, and all hover, press and
  chosen states.
- In the harness the tab underline sits at scaleX(0), in the default theme too: the TabBar measures its label
  before the stage is laid out. It shows in game.

## Couldn't do / would do next

- The MCM ◆ glyph is gone: the seal of a remembered mod is the `markerDone` icon, so the icon rule covers it.
- The glint can't tell which plate actually holds the keys, because pages say so only through the List's
  `quiet` flag and Ultralight has no `:has()`. It runs on list plates (`.panel > .body.flush::before`, which the
  panel places on its top edge), dialogs and the Character Sheet's focused column. A `data-keys` attribute on the
  active Panel would make it exact.
- Specificity: no `:not(#id)` is left. Svelte adds its scope class once per selector
  (`.slider.svelte-x:hover .thumb:where(.svelte-x)`), so `html[data-theme="frost"]` with the same classes wins.
  The paint layers' beads are scoped `.rows .layer`, since the harness's screen has a `.layer` of its own.
- Possible Ultralight risks left: a CSS `transform` on an SVG `<path>` (the marker icon's upright; if it fails, a
  small round stud shows), and the page diamonds' non-uniform `scale()` of boxes with glows (the glow is squeezed
  with them). No masks are used.
- Next steps: look at the off-list pages (sleep, levelup, training, subtitles, HUD widgets) in the harness;
  every page's diamond was checked gone in all harness menus' first scenarios by computed transform, but not by
  eye. Tune the glass density over very bright backdrops (main menu snow) once seen in game.
