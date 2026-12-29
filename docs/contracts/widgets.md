# Widgets: message contract

Three things, from `docs/design/08-widget-skins.md`:

1. The view **`widgets`**, drawn by `web/packages/widgets`: SkyUI widgets that have a skin, drawn in Lodestar's style.
   Fullscreen and click-through on the HUD layer, like `effects`.
2. The **`layout`** message every HUD-layer page sends: the room its part takes, so widgets can be kept out of it.
3. The view **`widgetarrange`**, drawn by `web/packages/widgetarrange`: where the player drags Lodestar's HUD parts
   and widgets to new places. A menu-shell page (`src/core/MenuShell.h`) that takes the mouse, with the pad typed as
   keys.
4. **Parts**: the places the player gives Lodestar's own HUD parts there, which every HUD page is told with the theme.

Plugin: `src/surfaces/widgets/` (the host from `04-hud-widgets.md`, plus skins and places; `Arrange.cpp` is the
surface `arrange`, always on, which owns the view and the parts' places). Core keeps the `layout` messages and sends
the parts' shifts.
Stand-ins: `web/packages/harness/src/menus/widgets.js`, `.../widgetarrange.js`.

**Units.** Places and sizes are in full units of a 1080-line screen (`--uf`): the screen is 1080 units high and
`1080 x width / height` wide. `x` and `y` are a box's top left from the screen's top left.

Every message is text. A channel name goes one way only.

## Skins

`Data/SKSE/Plugins/Lodestar/Widgets/*.json`, one per widget movie, read once as the game starts:

| Field | Type | Meaning |
|---|---|---|
| `movie` | string | The widget's source as its script gives it (`GetWidgetSource`), compared without regard to case or slash direction. |
| `name` | string | The name the arrange view shows. |
| `kind` | string | The renderer. Only `"meter"` for now. |
| `calls` | object | The movie's function name to the part it sets. Parts of a meter: `fill` (a number; 0 to 1, or 0 to 100 when `percentScale` is 100), `color`, `color2` (numbers, `0xRRGGBB`), `colors` (up to three numbers: color, color2, flash colour, as SkyUI's `setColors`), `direction` (`left`, `right`, `both`; case ignored), `flash` (no value: the bar flashes once), `text` (a string), `icon` (a number). |
| `percentScale` | number | 1 (the default) or 100. |
| `icons` | object | Icon numbers to Lodestar icon names. Keys are a number or a range `"a-b"`. Numbers not named have no icon. |

A skin whose movie's `widget` clip lacks a function it names is not used for that widget, and the log says which.

## The view `widgets`

### `theme`

As every page.

### `widgets`

The skinned widgets to draw, as a JSON array, or an empty text when there are none (the view is then hidden).
Sent when any of them changes.

| Field | Type | Meaning |
|---|---|---|
| `key` | string | The widget's key: its script's name and its movie, `"<script>|<movie>"`. The same from one load to the next. |
| `kind` | string | `"meter"`. |
| `x`, `y` | number | Its place (top left) in units. The player's place if they gave one, else the place in the widget column the plugin gives it. |
| `w`, `h` | number | The size the plugin expects it to take (the column's width, and the meter's height). The page draws in that box. |
| `alpha` | number | 0 to 1: the mod's `Alpha`, and its fades as they run (the plugin steps them). |
| `shown` | boolean | False in a HUD mode the widget's `Modes` leave out, or while the HUD is hidden. |
| `fill` | number | 0 to 1. |
| `color`, `color2` | number | `0xRRGGBB`, or -1 when the mod has not set it. |
| `direction` | string | `left`, `right` (the default) or `both`: the way the bar fills, as SkyUI's meter: `right` grows from the left end toward the right, `left` from the right end, `both` from the middle. |
| `flash` | integer | Counts the mod's flashes; the page flashes the bar once each time it goes up. |
| `text` | string | The label, as the mod sent it. May be empty. |
| `icon` | string | A Lodestar icon name, or empty for none. |
| `name` | string | The skin's `name`. |
| `still` | boolean | Only while the player stands still (`core/Stillness.h`), and then `true`: the page fades the widget away slowly (1.6 s), and brings it back at once when a message comes without it. The rule of the compass and the crosshair ("Standing still", `docs/contracts/compass.md`). Never in the arrange view's `preview`. |

```json
[{"key":"_JSW_SUB_WidgetCycle|Fertility Mode/BeeingFemaleWid1.swf","kind":"meter","name":"Fertility","x":1560,"y":520,"w":320,"h":64,"alpha":1,"shown":true,"fill":0.42,"color":8912964,"color2":8912964,"direction":"right","flash":0,"text":"Ovulation","icon":"cycle"}]
```

The widget column: above the vitals' room (the `hud` page's `Vitals` box, from `layout`, below),
left-aligned to its left edge, widgets stacked upward in the order they registered, 8 units apart. A widget that
would overlap a part's room or a placed widget goes up past it. Skinned meters are 304 x 64 units, so from the
vitals' left edge they end short of the subtitles' room (with the follower frame on, see below, they do not). With no vitals box the column starts 56 units in from the
bottom left corner.

Beside the follower frame: the frame stands at the left edge where the column stood, so while the
frame's surface is on and the `hud` page has sent a `Follower frame` box, the column's left edge is 16 units past that
box's right edge instead of the vitals' left edge. It still stacks upward from the vitals' top, and the frame's room is
an obstacle like the others. With the frame off (or no such box) the column is back at the vitals' left edge.

## `layout`, from every HUD-layer page

Sent by `hud`, `effects`, `tracker`, `compass`, `notifications`, `banners` and `subtitles` on the channel `layout`,
once they have drawn after `ready`, and again whenever the room changes (UI scale, theme, screen size). A shared
helper in `@lodestar/ui` does it.

```text
[{"name":"Active effects","x":1500,"y":40,"w":380,"h":460}]
```

A JSON array of the boxes the page's parts may take, in units, each named for the arrange view. The box is the
room a part takes **at its largest** (six effects, two quests, the longest notification line), not what it shows
now. A page with nothing that can draw sends `[]`.

Core keeps the last `layout` of each view. The plugin's widgets surface reads them. A page sends where **it** puts
its parts, never where the player moved them: the plugin moves the boxes itself (Parts, below).

## Parts

The player can move every part a `layout` names, except the crosshair (`hud`'s `Crosshair`,
where the game aims), in the arrange view. FastLoot is not a HUD-layer page and is not among them.

**Kept places.** In `Lodestar.json`, section `arrange`, field `places`: an object from the part's name (as its
`layout` names it: `Vitals`, `Prompt`, `Target`, `Follower frame`, `Active effects`, `Quest tracker`, `Compass`,
`Notifications`, `Banners`, `Subtitles`) to `{ "corner", "dx", "dy" }`, as a widget's place. Its default is the shipped
layout, arranged in game on 2026-11-29 (`DefaultParts` in `Arrange.cpp`): every part but the banners, which stand
where their page puts them. Likewise `widgets.places` ships the default place for Fertility Mode's meter
(`DefaultPlaces` in `Widgets.cpp`). Place keys are compared without regard to case: Papyrus may spell a widget's
script name in another casing from one game to the next.

**Where a part stands.** The plugin puts the part's box (its page's size) at its place, kept on the screen
(`Moved` in `Places.cpp`). The widget column and placed widgets keep out of the parts where they stand.

**`shift`, with the theme.** Core's `theme` message to every page carries `"shift"`: an object from part name to
`[dx, dy]`, how far the part stands from where its page puts it, in full units, for every placed part. It is sent
again whenever it changes (a place kept, a `layout` that changed a part's size, the screen's width). A page moves
each part's outermost element by its shift (`shiftOf(name)` in `@lodestar/ui`, the CSS `translate` property in
pixels). The compass's view is the middle of the screen, not the whole of it, so its page does not move: the plugin
moves the view by the shift (`SetViewBounds`).

```json
{"theme":"skyrim","scale":0.8,"shift":{"Quest tracker":[-960,8],"Vitals":[64,-16]}}
```

## The view `widgetarrange`

Opened from the Lodestar Settings page's General page, the entry Arrange HUD and widgets under the theme
(`docs/contracts/journal.md`: `system|lodestar|arrange`, which closes the Journal and opens this view). It opens
whether the `widgets` surface is on or not: with it off only the parts are arranged. The game is paused under it.

### `show`

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | As every menu-shell page; sent back in `painted`. |
| `keys` | object | As in the message box contract. |
| `state.screen` | object | `{ "w", "h" }`, the screen in units. |
| `state.zones` | array | Lodestar's parts from every `layout`, where they stand with this view's places: `{ "name", "x", "y", "w", "h", "placed", "fixed" }`. `placed` is true when the player has given it a place; `fixed` is true for the crosshair, which cannot be moved. |
| `state.widgets` | array | Every widget registered now, skinned or not, while the `widgets` surface is on (else empty): `{ "key", "name", "skinned", "x", "y", "w", "h", "placed" }`. A skinned widget's box is the one `widgets` draws in; a Flash widget's is its movie's bounds on the screen. `name` is the skin's name, else the widget's script name. `placed` is true when the player has given it a place. |
| `state.preview` | array | The `widgets` array as it is now, so the page can draw skinned widgets as they look. |

### Page to game

| Message (channel `menu`) | Meaning | Plugin does |
|---|---|---|
| `painted|<open>` | As every menu-shell page. | |
| `place|<key>|<x>|<y>` | The player put a widget (`key`, its key) or a part (`key`, its name) down at `x`, `y` (top left, units). The page has already moved it onto the grid (8 units) and clear of what it must keep clear of: a widget, every part and every other widget; a part, the widgets and the crosshair. A part may stand over another part (each part's room is its largest, and the parts' own places already overlap). Where the screen has no such place, it is where it was dropped. | Keeps the place for this session of the view (not yet saved) and answers `show`-style `state` again, as `update`. A part that is not one (or the crosshair) is ignored. |
| `reset|<key>` | Back to its shipped place, or, with none, to the column (skinned), the mod's own place (Flash) or where its page puts it (a part). | Puts back the shipped place, or forgets the unsaved place; `update`. One at its shipped place has `placed` false. |
| `resetall` | Every widget and part back so. | Every place back to the shipped ones; `update`. |
| `done` | Save and close. | Writes every place to `Lodestar.json` (the widgets' while the `widgets` surface is on, and the parts'), applies them, and closes the view (the Journal does not come back). |
| `cancel` | Close without saving. | Drops the unsaved places and closes. Escape and the pad's B send it (`__escapecapture`). |

### Kept places

In `Lodestar.json`, section `widgets`, field `places`: an object from widget key to
`{ "corner": "tl"|"tr"|"bl"|"br", "dx", "dy" }`, the box's nearest corner to the matching screen corner, in units.
The plugin turns it back into `x`, `y` for the screen it is on, and keeps the box on the screen.

A placed Flash widget: the plugin sets its holder's `_x` and `_y` in the HUD movie to the place, and from then on
ignores the mod's `setPositionX`/`setPositionY`/`tweenTo` for position (alpha still passes).

## Page side (2026-11-26)

Notes on how the pages keep this contract; no message differs from the above.

- **`layout`**: `sendLayout` in `@lodestar/ui` (`web/packages/ui/src/layout.js`). Each page works its boxes out
  from its own CSS (where a part stands in full units, what is drawn at the UI scale) rather than measuring what
  is drawn, since a hidden view's frames and timers may be held. It sends at once and again on a resize, a
  scale or theme change (`<html>`'s attributes), and, for `notifications`, when its `maxRows` setting changes;
  only changes are sent. Largest boxes as built: six effect rows; two quests of three objectives of two lines
  each, with their "+ N more" lines; six notifications of two lines; a banner of 340 units at the UI scale; a
  subtitle of 250; the prompt at 460 by 220; `hud` sends four boxes (Vitals, Prompt, Target, Crosshair).
- **`compass`** is not a fullscreen view, and nothing tells its page the screen's width: it reads
  `window.screen` (16:9 when that is empty) to put its box in the screen's middle. Unchecked in Ultralight.
- **`widgets`**: an icon name with no painting yet is drawn with a stand-in (`iconStandIns` in
  `web/packages/ui/src/widget.js`): `cycle` the moons, `pregnant` the child, `other` the hand holding light.
  A colour too dark to read (lightness under 0.4, the wheel's test) is lifted until it reads, keeping its hue.
- **`widgetarrange`**: the view gets the pad as actions (`Pad::kActions`): the arrows move, A puts down (and, on
  one already down, chooses the next), the shoulders choose, X resets, LT resets every one, Y is done and B cancels.
  On the keyboard Tab (the menu's cancel key) chooses the next, R resets, T resets every one, F is done. The widgets
  come first, then the parts; the crosshair is drawn dashed and dim, and is never chosen. One is kept 8 units clear
  of what it must keep clear of; a part over another part lights that part in amber while it moves (a warning), a
  widget over anything lights it in red (a place it may not stay). `place` is sent only for one whose place
  changed.

## Notes for phase 2

- Fixtures: Fertility Mode's meter through its states (cycle, pregnant, other; fill 0, 0.5, 1; flashing), a second
  skinned meter (a Frostfall-style one, for two in the column), a Flash widget with no skin (B612's announcement,
  320 x 80 units), every HUD-layer zone at 1080p 16:9, and an ultrawide screen.
