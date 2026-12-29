# Cheat Menu (cheats): message contract

The Cheat Menu is the view `cheats`, drawn by the page `web/packages/cheats`. It stands in front of
`Lodestar Cheat Menu`, a menu of Lodestar's own with an empty movie (Magelight's `magelightfocus`; modal, pauses the game, set up as the game's InventoryMenu is so the item's 3D model shows: depth 0, item menu input, the world blurred), which the plugin
registers and opens with a UI message. It is AddItemMenu built into Lodestar
Mod Search, Item Search, the items of a plugin, and
adding them to the player. It is a menu-shell page (`src/core/MenuShell.h`) with the pad given to the page as
actions (`Pad::kActions`). If the page is not ready, the menu does not open and a line goes to the log: there is
no game menu to fall back to.

The menu opens from play with the cheat keys (Lodestar Settings, Cheats: `cheats.modKey`, `Shift+Digit5`, opens
Mod Search; `cheats.itemKey`, `Shift+Digit6`, opens Item Search) and from the Tab menu's two rows
(`docs/contracts/hub.md`). Nothing opens while Enable Cheats (`core.cheats`) is off. Off on VR.

Plugin: `src/surfaces/cheats/` (`Cheats.cpp` the menu and its messages, `Index.cpp` the items, `Keys.cpp` the
keys, `Model.cpp` the rules).
Stand-in: `web/packages/harness/src/menus/cheats.js`.

Every message is text. The game sends JSON on `show` and `update`. The page sends plain text on `menu`, its
parts separated by `|`; a text in a message is a JSON string after the `|`, and a list of form IDs a JSON array.
A message the plugin cannot read is logged and ignored, with no answer.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `show`

Sent by the menu shell each time the page comes up, with all it needs to draw from nothing.

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | The keyboard keys bound to each menu action: `up`, `down`, `left`, `right`, `accept`, `cancel`, each an array of key names as a page names them. An action with no usable key is left out. |
| `state` | object | Below. |

`state`:

| Field | Type | Meaning |
|---|---|---|
| `search` | string | The screen to begin on: `"mod"` (Mod Search) or `"item"` (Item Search), as the key or the Tab menu's row that opened the menu says. |
| `order` | string | The order Mod Search was last in this session (`order|`): `load`, `loadDesc`, `name` or `nameDesc`. `load` until the page has sent one. |
| `lastSearch` | string | The text last searched this session (`lastsearch|`), for Item Search's box. Empty until the page has sent one. |

`order` and `lastSearch` are kept in memory until the game quits, never in the save or the settings file.

```json
{"open":1,"keys":{"up":["KeyW","ArrowUp"],"down":["KeyS","ArrowDown"],"left":["KeyA","ArrowLeft"],"right":["KeyD","ArrowRight"],"accept":["KeyE","Enter"],"cancel":["Tab"]},"state":{"search":"mod","order":"load","lastSearch":"iron"}}
```

### An entry

A row of the mod list or of the search results (`Index::Entries`):

| Field | Type | Meaning |
|---|---|---|
| `id` | string | What the page sends back in `items|`: `"<plugin index>"` for all of a plugin's items, `"<plugin index>:<category id>"` for one category of a plugin listed by category. |
| `plugin` | string | The plugin's file name. |
| `category` | string | The category's id, only on a row of one category: `weapons`, `armor`, `ammo`, `potions`, `ingredients`, `scrolls`, `books`, `spelltomes`, `keys`, `lights`, `soulgems`, `ingots`, `misc`. |
| `light` | boolean | The plugin is a light one (ESL-flagged). |
| `count` | unsigned integer | How many items the row holds. Never 0. |

Six plugins are listed by category, one row for each category that has items, in the order above:
`Skyrim.esm`, `Dawnguard.esm`, `HearthFires.esm`, `Dragonborn.esm`, `BSAssets.esm`, `BSHeartlands.esm` (matched by
their exact file name). Every other plugin that holds an item is one row. A plugin with no item is not listed.

### An item

A row of an item list (`Index::Items`), the rows in name order (ignoring case):

| Field | Type | Meaning |
|---|---|---|
| `formId` | unsigned integer | The item's form ID, as the page sends it back in `add|`, `addall|` and `copy|`. |
| `name` | string | The item's name. May be empty: the page shows "Unnamed" with the form ID. |
| `category` | string | Its category's id (as above), for the tabs. |
| `plugin` | string | The file name of the plugin that defines it. Only in the answer to `named|`. |
| `weight` | number | Its weight. |
| `value` | integer | Its value in gold. |
| `damage` | number | A weapon's or an ammo's damage. Only for those. |
| `armor` | number | An armor's rating. Only for armor. |
| `text` | string | Its name again, under the name an inventory row has it (since 2026-11-29). |
| `type` | unsigned integer | Its form type, as the game numbers them (`RE::FormType`): 41 a weapon, 26 armor, 46 a potion or food, and so on. |
| `art` | string | Only when the plugin can name one: the icon of what it is (`HudArt::ObjectArt`). |
| `armorClass` | string | Armor only: `Heavy armor`, `Light armor` or `Clothing` (`HudArt::ArmorClassLabel`). |
| `tint` | string | `"enchanted"` or `"consumable"`, the colour its name is drawn in (`HudArt::Tint`, read from the form alone). Left out for the rest. |
| `filter` | unsigned integer | The game's inventory category flag it would be listed under: weapons and ammo 0x2, armor 0x4, potions and poisons 0x8, scrolls 0x10, food 0x20, ingredients 0x40, books 0x80, keys 0x100, and lights, soul gems, ingots and misc 0x200. One flag, read from the form (`Model::FilterOf`): never favorites. |

`text`, `type`, `art`, `armorClass`, `tint` and `filter` mean what they mean in an inventory row
([items-shared.md](items-shared.md), "`update`: the list"), so the page draws a cheat item as the inventory draws a
held one. There is no `index`, `count`, `equipState`, `favorite`, `enabled`, `mine` or `stolen`: nothing in the list
is held.

### `update`: `{ "mods": [...] }`

The answer to `mods|<order>`: every entry of Mod Search, in that order.

```json
{"mods":[{"id":"0:weapons","plugin":"Skyrim.esm","category":"weapons","light":false,"count":1204},{"id":"0:armor","plugin":"Skyrim.esm","category":"armor","light":false,"count":1890},{"id":"57","plugin":"MyMod.esp","light":false,"count":37}]}
```

### `update`: `{ "search": {...} }`

The answer to `search|<text>`.

| Field | Type | Meaning |
|---|---|---|
| `text` | string | The text searched, as sent. |
| `plugins` | array | The entries of the plugins whose file name holds the text (ignoring case), in the order in `show`'s `order` or the last `order|`. May be empty. |
| `named` | unsigned integer | How many items, of every plugin, have a name that holds the text (ignoring case). |

When `plugins` is empty the page goes straight to the items named so (`named|`); when `named` is 0 as well it says
"Nothing found for …". The plugin does neither.

```json
{"search":{"text":"iron","plugins":[{"id":"112","plugin":"IronWorks.esp","light":false,"count":41}],"named":96}}
```

### `update`: `{ "items": {...} }`

The answer to `items|<entry id>` and to `named|<text>`.

| Field | Type | Meaning |
|---|---|---|
| `entry` | string | The entry id asked for, or `"named"` for `named|`. |
| `text` | string | The text searched. Only for `named`. |
| `list` | array | The items. For `named` each has its `plugin`. |

```json
{"items":{"entry":"0:weapons","list":[{"formId":77751,"name":"Iron Sword","text":"Iron Sword","category":"weapons","type":41,"art":"sword","filter":2,"weight":9.0,"value":25,"damage":7.0}]}}
```

```json
{"items":{"entry":"named","text":"iron","list":[{"formId":77751,"name":"Iron Sword","text":"Iron Sword","category":"weapons","plugin":"Skyrim.esm","type":41,"art":"sword","filter":2,"weight":9.0,"value":25,"damage":7.0}]}}
```

### `update`: `{ "card": {...} }`

The answer to `card|<formId>`: the game's own card for one of the item, as the inventory's card is
([items-shared.md](items-shared.md), "`update`: a card"), so damage and armor come with the player's skills and
perks, and enchantments with their magnitudes, in the game's words.

| Field | Type | Meaning |
|---|---|---|
| `of` | unsigned integer | The form ID asked for. The page drops a card that is not of its selection. |
| `card` | object | Every plain value (text, number, yes or no) of the object the game fills for its card (`RE::ItemCard::SetItem` on a one-item entry the player does not hold). `{}` when there is no HUD movie to make the card on (logged once). |
| `equipped` | object or null | What the player has equipped where the item would go, for the Currently Equipped card: built as an inventory's is (`items/Equipped.h`, items-shared.md's `equipped`): `text`, `type`, `art`, `tint`, `stolen`, `value`, `weight` and its own `card`. Null for anything but a weapon or a piece of armor, when that place is empty, and when there is no card to fill. |

```json
{"card":{"of":77751,"card":{"damage":9,"effects":"","name":"Iron Sword","type":2,"value":25,"weight":9},"equipped":{"text":"Steel Sword","type":41,"art":"sword","value":45,"weight":10,"stolen":false,"card":{"damage":11,"effects":"","name":"Steel Sword","type":2,"value":45,"weight":10}}}}
```

### `update`: `{ "added": {...} }`

The answer to `add|`: `{ formId, count }` when the items are in the player's inventory, `{ formId, failed: true }`
when they are not (a count outside 1 to 9,999, a form that is not an item the player can hold, no player).

```json
{"added":{"formId":77751,"count":5}}
```

```json
{"added":{"formId":77751,"failed":true}}
```

### `update`: `{ "addedAll": {...} }`

The answer to `addall|`, once the last form is in: `count` is how many of the forms were added (a form that is not
an item is passed over). 0 when the count was outside 1 to 9,999. Not sent when the menu closed first.

```json
{"addedAll":{"count":1904}}
```

### `update`: `{ "clipboard": "..." }`

The answer to `paste`: the clipboard's text, UTF-8. Empty when it holds no text.

```json
{"clipboard":"Daedric Sword"}
```

An update is dropped when the page is not up.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the shell with `show` if the menu is open.

### `menu`: `painted|<open>`

Sent two frames after each `show`, with the `open` of that show. The shell then lets the page be seen.

```text
painted|1
```

### `menu`: `close`

The player stepped back from the first screen (Escape, the pad's B). The plugin closes the menu.

### `menu`: `mods|<order>`

Mod Search's list in `<order>`: `load` (full plugins in load order, then light ones), `loadDesc`, `name` (file
name A to Z, ignoring case) or `nameDesc`. Answered with `{ "mods": [...] }`. Any other order is ignored.

```text
mods|load
```

### `menu`: `search|<text>`

Item Search: `<text>` is a JSON string. Answered with `{ "search": {...} }`.

```text
search|"iron"
```

### `menu`: `items|<entry id>`

The items of one entry, as its `id` was sent. Answered with `{ "items": {...} }`. An id the plugin did not send
(no such plugin, no such category) is ignored.

```text
items|0:weapons
```

### `menu`: `named|<text>`

Every item whose name holds `<text>`, a JSON string: Item Search's "Items named …". Answered with
`{ "items": { "entry": "named", ... } }`.

```text
named|"iron"
```

### `menu`: `add|<formId>|<count>`

Puts `<count>` (1 to 9,999) of the item in the player's inventory, both in decimal, with its pick-up sound and the
game's "added" line (`Iron Sword (5) added`). Answered with `{ "added": {...} }`.

```text
add|77751|5
```

### `menu`: `addall|<count>|<form IDs>`

Add all: `<count>` of each form in `<form IDs>`, a JSON array of form IDs (the list as filtered now). The plugin adds
them 250 forms a frame and answers `{ "addedAll": {...} }` once all are in, with one pick-up sound and one
"<n> items added" line. While one runs, another `addall|` is refused (logged, no answer). Closing the menu, or a
load screen, ends it where it is, unanswered.

```text
addall|1|[77751,77752,77753]
```

### `menu`: `copy|<formId>`

Puts the item's name on the clipboard, with the line "<name> copied". No answer. A form with no name is not copied.

```text
copy|77751
```

### `menu`: `card|<formId>`

The game's card for the item, and the Currently Equipped one, as the selection moves. `<formId>` in decimal.
Answered with `{ "card": {...} }`. The item's 3D model is also shown in the middle of the screen from the next
frame, as the inventory shows it, in place of the one shown before. Not a form ID, or a form that is not an item the
player can hold: logged and ignored, with no answer, and the model shown stays.

```text
card|77751
```

### `menu`: `nomodel`

The page has left the items screen: the 3D model is hidden from the next frame. It is not unloaded: it stays loaded,
not drawn, until another item's `card|` replaces it (the same item's shows it again) or the menu closes, so an unload
never comes just before the scene ends. No answer. Sent again with no model shown, it does nothing.

### `menu`: `paste`

Asks for the clipboard's text, for Item Search's box. Answered with `{ "clipboard": "..." }`.

### `menu`: `order|<order>`

Mod Search's order changed. Kept for the next `show` and for `search|`'s plugins. No answer. Any other order is
ignored.

```text
order|name
```

### `menu`: `lastsearch|<text>`

The text searched, a JSON string. Kept for the next `show`. No answer.

```text
lastsearch|"iron"
```

### `__escapecapture`: `1` or `0`

To the host, not the plugin. `1` on every screen but the first: Escape and the pad's B then come to the page as
`back`, and step back one screen. `0` on the first screen: Escape and B end the menu in the host, and the plugin
closes it.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| A cheat key is pressed in play, or a Tab menu row is picked, with Enable Cheats on. | Opens the menu and sends `show` with `search` for that key or row. If the page is not ready, nothing opens (logged). |
| The menu is open without its page in front of it: it opened before the page was ready, or the host refused the page the keyboard (at once or later). | Closes it on the next frame (logged): its movie is empty. |
| Enable Cheats is switched off with the menu open. | Closes the menu, ends an Add all that runs, and gives the cheat keys back to the game. |
| Enable Cheats is switched on. | The cheat keys are heard again. |
| The Cheats keys change (Lodestar Settings or the file). | The new keys are heard from then on. A key setting that is not a key or a combination leaves that search with no key (logged). |
| A load screen comes with the menu open. | The host ends the page; the plugin closes the menu and ends an Add all that runs. |
| The menu is shown. | Begins the game's inventory 3D scene (`Inventory3DManager::Begin3D`, the inventory's light), with no model in it until `card|`. The menu draws the scene every frame under the page. |
| The menu closes, by any way it closes (Escape or B on the first screen, Enable Cheats off, a load screen, the page refused, or the game closing it). | Ends the 3D scene, once (`End3D`, with no unload just before it: `End3D` lets go of the model itself). Ends an Add all that runs, unanswered. The page draws nothing until its next `show`. |
| The theme changes. | Core sends `theme` to every page. |

Nothing is sent to the page unasked but `show` and `theme`.

## Notes for phase 2

- **The item index is built the first time the page asks** for the mod list, a search or items in a session, on
  the game thread, and kept until the game quits. The first answer waits for it; the log has its timing.
- **The order of a search's plugins** is the order the page last sent (`order|`), or `show`'s, so the results are
  in the order Mod Search is in.
- **The "copied" line** is Lodestar's (`<name> copied`): AddItemMenu's text (`$AIM_COPYNAME`) was in a translation
  file that is not installed, so its words are not known.
- **Form IDs are decimal** in `add|`, `copy|` and `card|`, as JSON numbers are in `addall|`.
- **The 3D model is loaded as the menu draws**, not when `card|` comes: the plugin keeps the item asked for, and the
  menu's next frame unloads the model loaded and loads that one, then draws the scene. Loading, unloading and drawing
  then come one after another in the menu's own frame, never while the scene is being drawn. A model is unloaded
  only when another replaces it; `End3D` lets go of the last one when the menu closes.
- **No rotation or zoom** of the model: Magelight holds the mouse, and the inventory page offers neither.
- **To check in game.** None of the 3D model can be tested outside the game. The model shows where the page leaves
  room for it, lit as the inventory's; the vanilla inventory still shows its own models after the cheat menu has
  closed; moving fast through a list, then closing at once (Escape, or a load screen from the console) does not
  crash; the world draws again after every way of closing (a scene left standing stops it).
- **Very large lists.** `items|` for a plugin of ten thousand items, and `named|` for a common word, come in one
  `update`; the page draws only the rows in its window.
