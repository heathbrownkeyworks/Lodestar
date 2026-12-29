# Quick loot: message contract

Quick loot is the view `quickloot`, drawn by the page `web/packages/quickloot`. It is a fullscreen,
click-through view on the HUD layer (`Core::HudView`), shown while the crosshair is on something the player can
loot and hidden otherwise. The page never takes the keys or the mouse: the game keeps them, and the plugin
takes only what quick loot needs while the panel shows.

Plugin: `src/surfaces/quickloot/`. Settings section `quickloot`.
Stand-in: `web/packages/harness/src/menus/quickloot.js`.
Tests: `web/packages/harness/tests/quickloot.spec.js`.

Every message is text. The plugin sends JSON on `quickloot` and plain words on `lootkey`. The page sends plain
text on `lootselect`. A Magelight channel goes one way only, so the page never sends on `quickloot`.

## Game to page

### `quickloot`: the panel

The whole of what the panel shows, sent whenever any of it changes: a new target, the target's items, the
player's carry weight, the device, the keys or a setting. An empty text hides the panel (`HudView::Hide`).

| Field | Type | Meaning |
|---|---|---|
| `id` | unsigned integer | Counts the targets. A new number means a new target, and the page selects the top row. The same number with a new list means the same target changed. |
| `title` | string | The target's name. |
| `steal` | boolean | Taking from it is stealing: the target has an owner who is not the player. The keys read Steal and Steal All. |
| `empty` | boolean | It holds nothing. Sent only with `settings.whenEmpty` on; otherwise an empty target hides the panel. |
| `items` | array | What it holds, in the game's order, below. Empty when `empty`. |
| `carry` | object | `{ now, most }`: what the player carries and can carry, in the game's weight. |
| `device` | `"keys"` or `"pad"` | Which the key hints name: `"pad"` while a pad is in use. |
| `keys` | object | `{ take, takeAll, search }`, each an array of key names as a page names them (`KeyE`). `take` is the game's Activate; the other two are the settings' keys. |
| `pad` | object | `{ take: "A", takeAll: "X", search: "Back" }`. Fixed. |
| `settings` | object | The look settings of the `quickloot` section, below. |

An item:

| Field | Type | Meaning |
|---|---|---|
| `index` | unsigned integer | What the page names it by in `select`. Fixed for the item as long as the target's `id` is the same, and never given to another item under that `id`: after a Take the others keep theirs, and an item added gets a new one. The page follows the selected item by it. |
| `text` | string | Its name. |
| `count` | unsigned integer | How many. |
| `type` | unsigned integer | Its form type (`RE::FormType`), as in docs/contracts/items-shared.md. |
| `value` | integer | What one is worth. |
| `weight` | number | What one weighs. Absent when the plugin could not read it. |
| `art` | string | The icon of what it is, as items-shared.md names them. Absent when the plugin can name none. |
| `stolen` | boolean | It is stolen, or taking it would be stealing. |
| `enchanted` | 0, 1 or 2 | Not enchanted, enchanted with an enchantment the player does not know, enchanted with one the player knows. |
| `book` | `""`, `"read"` or `"unread"` | A book, and whether the player has read it. |
| `stat` | number | A weapon's damage or a piece of armor's rating, as the player would have it (skill, perks, the item's tempering; `PlayerCharacter::GetDamage` and `GetArmorValue`), rounded. Left out for anything else. |
| `vs` | object | What the player has equipped where the item would go (`items/Equipped.h`): `text`, `art` and `tint` as an item has them, `stat` as above, `weight` and `value`. Left out when that place is empty, and for anything but a weapon or armor. The page draws a Currently Equipped line under the list for the selected item, with what taking it and putting it on changes, green when better and red when worse. |
| `tint` | string | `"enchanted"` (an enchanted weapon or piece of armor: its name is blue) or `"consumable"` (a potion or a poison, a scroll, or a book that teaches a skill or a spell: green), from `HudArt::Tint`. Left out for the rest. |
| `quest` | boolean | A quest item. |
| `gold` | boolean | Gold. |

`settings`:

| Field | Type | Meaning |
|---|---|---|
| `anchor` | string | `topLeft`, `top`, `topRight`, `left`, `center`, `right`, `bottomLeft`, `bottom` or `bottomRight`: the point of the screen the panel's same point sits on. |
| `offsetX`, `offsetY` | number | Moves the panel from its anchor, in units of a 1080-line screen; y grows downward. |
| `scale` | number | The panel's size, 0.5 to 2, on top of the UI scale. |
| `opacity` | number | 0 to 100: the panel with items. |
| `emptyOpacity` | number | 0 to 100: the panel of an empty target. |
| `minRows`, `maxRows` | integer | The rows the list takes at least, and at most before it scrolls. |
| `columns` | string | `vwr` (Value, Weight, V/W), `vrw` (Value, V/W, Weight), `vw` (Value, Weight) or `none`. |
| `sort` | string | `default` (gold, then quest items, then most valuable), `value`, `ratio` (value per weight; weightless first), `weight` (lightest first) or `name`. Ties by name, then by `index`. |

```json
{"id":1,"title":"Thief Cache","steal":false,"empty":false,"items":[{"index":0,"text":"Iron Arrow","count":10,"type":42,"value":1,"weight":0,"art":"arrow","stolen":false,"enchanted":0,"book":"","quest":false,"gold":false}],"carry":{"now":132,"most":1387},"device":"keys","keys":{"take":["KeyE"],"takeAll":["KeyR"],"search":["KeyQ"]},"pad":{"take":"A","takeAll":"X","search":"Back"},"settings":{"anchor":"center","offsetX":370,"offsetY":-35,"scale":1,"opacity":100,"emptyOpacity":30,"minRows":0,"maxRows":7,"columns":"vwr","sort":"default"}}
```

### `lootkey`: the selection moves

`up` or `down`: the player turned the wheel or pressed up or down while the panel shows items. The plugin has
taken the press from the game. The page moves the selection one row and does not wrap at the ends.

## Page to game

### `lootselect`: `select|<index>`

The `index` of the selected item. Sent each time the selection changes, and after every list the page is sent
(even when the selection did not change), so the plugin always knows what Take takes. Nothing is sent for an
empty panel.

Example, on `lootselect`: `select|4`

## What the plugin does on its own

- **When the panel shows.** All of these hold: the section is switched on (`enabled`); the crosshair is on a
  container or a dead body the player can open; it is not locked; a body is allowed by `bodies` (people),
  `animals` (animals and creatures) or `dragons`; the player is not in combat unless `inCombat`, not in third
  person unless `thirdPerson`, not mounted unless `mounted`; and it holds something, or `whenEmpty` is on.
  Never on a living actor.
- **Take** (the game's Activate) takes the whole stack of the item the page last selected. If that item is no longer there, Take takes nothing and waits for the page's next `select`. **Take All** (`keyTakeAll`, pad X)
  takes everything. **Search** (`keySearch`, pad Back) opens the container menu as activating it would, and the
  panel hides. Taking uses the game's own transfer, so stealing is a crime a witness sees and the item is
  marked stolen.
- **The keys are taken from the game** while the panel shows items, in combat too when `inCombat` is on: R does
  not draw the weapon and Q does not open Favorites. On an empty panel the plugin takes nothing, and Activate
  opens the container menu as normal.
- **The prompt** (docs/contracts/hud.md, `rollover`) is sent with no keys while the panel shows items.

## Game side

- The keys are taken as QuickLoot IE takes them (`src/surfaces/quickloot/Input.cpp`): while the panel shows items,
  a control group bit of Lodestar's own is set on every gameplay mapping of Activate's key, the two settings' keys,
  the arrows up and down, the wheel and the pad's A, X, Back and D-pad up and down, and
  `ControlMap::ToggleControls` turns that group off. A `BSTEventSink<InputEvent*>` reads the presses. When the panel
  hides or goes empty the group is turned on and the bit taken off every mapping again. Nothing in the game is
  patched.
- Activate takes on its release; held past `fZKeyDelay:Controls` it grabs, as the game does, and the release then
  takes nothing.
- Item `index` numbers go on counting from one target to the next, so a `select` the page sent for the last
  target names nothing of a new one.
- The target is the crosshair's, as the prompt reads it (`src/surfaces/hud/Prompt.cpp`); an ash pile stands for the
  body it was.
- The list is sent when it changes, never every frame; the target is read again at most every 250 ms and after
  every take.
- QuickLoot IE must stay disabled: both would take Activate.
