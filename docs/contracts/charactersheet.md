# Skyrim Character Sheet: message contract

The view `charactersheet`, drawn by the page `web/packages/charactersheet`, and a second view of the same page,
`charactersheet-panel`. The first stands in front of the mod's two full-screen menus, `ShowStats` and
`ShowFactions`, which keep opening as they always have (the mod's key, its sinks) and stay open and unseen under
the page (`docs/design/12-character-sheet.md`). It is a menu-shell page (`src/core/MenuShell.h`) with the pad as
actions, as the Bestiary's is: the shoulders and the triggers come to the page. The second is a click-through view
that stands beside Lodestar's inventory and magic pages while the mod's `ShowStatsInventory` panel is open; it
takes no keys and sends nothing.

Plugin: `src/surfaces/charactersheet/` (`Model.cpp` has no game headers and is unit tested in
`tests/CharacterSheetTests.cpp`).
Stand-ins: `web/packages/harness/src/menus/charactersheet.js` (the sheet) and `charactersheetpanel.js` (the panel).
Fixtures: `web/packages/harness/fixtures/charactersheet.json` and `charactersheetpanel.json`.
Tests: `web/packages/harness/tests/charactersheet.spec.js`.

Every message is text. A channel name goes one way only.

## What the plugin holds

The plugin reads the mod's movie back (`docs/design/12-character-sheet.md`): every text field's `text` and every
list's `dataProvider`, each element `{ displayName, displayValue, iconKey }`. What is sent is that, in the mod's own
words: the mod has already translated its `$` keys and put the endings on its numbers, so a value is **text**
(`"85% (80%)"`, `"100 (150)"`, `"Vampire"`), never a number the page may format. A list the movie did not have is
sent empty. An element whose `displayName` and `displayValue` are both empty is left out.

## Game to page, the sheet

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

### `show`

Sent by the menu shell each time the page comes up.

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | The menu keys: `up`, `down`, `left`, `right`, `accept`, `cancel`, each an array of key names. |
| `state` | object | The sheet, below. |

`state`:

| Field | Type | Meaning |
|---|---|---|
| `serial` | unsigned integer | Changes with each `show` and `update`. The page sends it back with `screen`. |
| `screen` | string | `"stats"` (the mod's `ShowStats`) or `"factions"` (`ShowFactions`). |
| `closeKeys` | array of arrays of strings | The mod's open and close key combinations (`open_key_combination`, `close_key_combination` of `SkyrimCharacterSheet_Input.json`) as key names. A combination is the keys that are held together: `[["KeyU"]]`, `[["ControlLeft","KeyU"]]`. The page closes when every key of one is down, the last just pressed. A combination with a pad or mouse button in it is left out (the page has the pad's B). May be empty. |
| `facts` | array | Stats screen only, else `[]`: the six lines under the mod's columns, in the movie's order, `{ id, name, value }`. `id` is `name`, `level`, `race`, `perks`, `beast` or `xp`. `name` is the field's text (the mod's translated label, "Name"), `value` the value field's text. A fact whose label and value are both empty is left out. |
| `columns` | array | In the movie's order. Stats: `player`, `defence`, `attack`, `magic`, `warrior`, `thief`. Factions: `faction`, `thane`, `champion`. Each `{ id, title, rows }`. |

A column:

| Field | Type | Meaning |
|---|---|---|
| `id` | string | As above. |
| `title` | string | The movie's header text for the column; empty when the mod gives it none. |
| `rows` | array | The list's elements in order: `{ name, value, icon }`. |

A row: `name` is `displayName` and `value` is `displayValue`, both text. `icon` is `iconKey` (`av_health`, `default_misc`,
`av_resist_fire`) or `""` (the factions' rows have none). The page maps an `iconKey` to one of its painted icons.

```json
{"serial":1,"screen":"stats","closeKeys":[["KeyU"]],"facts":[{"id":"name","name":"Name","value":"Dovahkiin"},{"id":"level","name":"Level","value":"34"},{"id":"race","name":"Race","value":"Nord"},{"id":"perks","name":"Open Perks","value":"3"},{"id":"beast","name":"Beast","value":"Vampire"},{"id":"xp","name":"XP","value":"412 / 760"}],"columns":[{"id":"defence","title":"Defence","rows":[{"name":"Armor","value":"412","icon":"av_armor"},{"name":"Health","value":"380 (300)","icon":"av_health"}]}]}
```

`columns` leaves out a column with no rows and no title.

### `update`

The same fields as `state`, whole, with a new `serial`: sent when the other screen has been read in answer to
`screen`. The page keeps the chosen column and row when the screen is the same, and starts on the first column
otherwise. An update is dropped when the page is not up.

## Game to page, the panel

### `panel`

On the view `charactersheet-panel`. The plugin sends it whenever what it reads of `ShowStatsInventory` differs from
what it sent last, and shows the view; an empty text hides the view (the menu closed).

| Field | Type | Meaning |
|---|---|---|
| `columns` | array | `equip`, `armor`, `weapon`, `effect` in the movie's order, as above: `{ id, title, rows: [{ name, value, icon }] }`. `equip`'s rows are the equipment slots: `name` the slot, `value` the item. |

```json
{"columns":[{"id":"equip","title":"Equipment","rows":[{"name":"Head","value":"Steel Helmet","icon":""}]},{"id":"armor","title":"Armor","rows":[{"name":"Armor","value":"412","icon":"av_armor"}]}]}
```

## Page to game, the sheet

On the `menu` channel, and `core` `ready`.

| Message | When | What the plugin does |
|---|---|---|
| `painted|<open>` | The first frame of a show is on screen (the shell's). | The shell's. |
| `close` | Escape, Tab, the pad's B, or one of `closeKeys`. | The shell calls the surface's `Close`: the movie's `CloseMenu` on whichever sheet menu is open, and Lodestar's own menu closes with it. |
| `screen|<serial>|<target>` | The player asks for the other screen: a tab, Q or E, LB or RB, or left at the first column or right at the last. `<target>` is `stats` or `factions`. | Ignored when `<serial>` is not the latest or the target is the screen already shown. From `stats` it calls the movie's `NextMenu`; from `factions` `PrevMenu`. The mod closes one menu and opens the other, and the plugin sends an `update` once it has read the new one. The page stays as it is, dimmed, until then. |

Nothing else goes to the mod: the sheet is read-only.

### `__escapecapture`: `1`

To the host. The page holds Escape from its first show: Escape and the pad's B come to it as `back`, and it sends
`close`.

## Page to game, the panel

Nothing but `core` `ready`.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The player presses the open key and `ShowStats` opens (the mod's sink), the surface is on and the page is ready. | The movie is hidden as it is built; two frames on, once it is open, the plugin reads it, opens its own menu, and the shell sends `show`. |
| The player asks for the factions (`screen`), or the mod's own button is used. | `NextMenu` or `PrevMenu`; the plugin reads the menu that opens and sends `update`. |
| The sheet menu closes (the mod's key, a load screen, a script). | Lodestar's own menu closes after a second with no sheet menu open; the page goes. |
| The page cannot come up, or nothing was read in three seconds. | The movie comes into view and the mod's own sheet answers for itself. |
| The surface is switched off with a sheet up. | The page goes and the movie comes into view. |
| `ShowStatsInventory` opens (auto-show, with the inventory or magic menu). | Its movie is hidden, it is read two frames on, and `panel` is sent. |
| The player equips or removes something with the panel up. | The mod refreshes its lists; the next read (a quarter of a second) differs and `panel` is sent again. |
| `ShowStatsInventory` closes. | An empty `panel`: the view hides. |

## Notes for phase 2

- **Keys the mod hears.** While a Lodestar page holds the keyboard the mod's sinks and hooks do not hear keys
  (`docs/design/12-character-sheet.md`): its open key from the Tab menu, its inventory-panel key and its page keys
  do nothing there. The page has its own keys (below).
- **Scan codes to names.** `closeKeys` come from the mod's DirectInput scan codes through `Core::KeyName`. Codes
  from 256 up are the mouse and from 266 the pad, which the mod numbers after the keyboard.
- **The mod's translations** are done by the mod before the movie sees them. A `$` key it could not translate is in
  the movie as the key, and the page draws it as it is.

## Keys

| Keys | Pad | Does |
|---|---|---|
| Up, down (the menu's) | d-pad, left stick | The row in the chosen column. |
| Left, right (the menu's) | d-pad, left stick | The column beside it; left from the first and right from the last go to the other screen. |
| PageUp, PageDown | LT, RT | A window of rows up or down in the column. |
| Q, E (the menu's tab keys), a click on a tab | LB, RB | The other screen. |
| Escape, Tab (cancel), `closeKeys` | B | `close`. |
