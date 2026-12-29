# The Dragonborn's Bestiary: message contract

The view `bestiary`, drawn by the page `web/packages/bestiary`. It stands in front of the Bestiary's own Scaleform
menu, `BestiaryMenu`, which keeps opening as it always has (its key, `Bestiary.Open()` from a script) and stays open
and unseen under the page (`docs/design/11-bestiary.md`). It is a menu-shell page (`src/core/MenuShell.h`) with the
pad as actions, as the Journal's is: the shoulders and the triggers come to the page.

Plugin: `src/surfaces/bestiary/` (`Bestiary.cpp`, and `Model.cpp`, which is unit tested in `tests/BestiaryTests.cpp`).
Stand-in: `web/packages/harness/src/menus/bestiary.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

### `show`

Sent by the menu shell each time the page comes up.

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | The menu keys: `up`, `down`, `left`, `right`, `accept`, `cancel`, each an array of key names. |
| `state` | object | The Bestiary (the book, below), or `{}` while the DLL has yet to hand its menu the creatures. The page usually comes up before it has: the book then comes in an `update`. |

The book:

| Field | Type | Meaning |
|---|---|---|
| `marks` | boolean | The DLL keeps unread entries (version 1.6 and later): its list carries a fifth field, and it takes `MarkEntryRead`. False for 1.5. |
| `hotkey` | string | The Bestiary's own key (`iKeycode` in `Dragonborns Bestiary.ini`, a DirectInput scan code) as a browser key name (`KeyK`); empty when the plugin has no name for it. It closes the menu, as in the Bestiary's own. |
| `categories` | array | `{ id, name }` in `categories.json`'s order (its object's order, not sorted). `id` is the key in lower case, which is the category's folder; `name` is its value, as written. A category the DLL's list names that the file does not comes last, named by its folder. |
| `creatures` | array | The unlocked creatures, in the DLL's order: `{ id, category, name, variants }`. `id` is the creature's folder in lower case (`bear`), `category` a category's `id`, `name` the `name` of `<category>/<creature>/<creature>.json` (often in capitals; empty when that file is missing). |
| `last` | object or null | The entry the Bestiary kept from its last close (`getLastEntry`): `{ category, creature, variant }`, the first two as the ids above, `variant` a place in `variants`. |

A variant, in the order the page shows them: the creature's own first (the variant whose id is its folder in
capitals), then by name.

| Field | Type | Meaning |
|---|---|---|
| `id` | string | The variant's name in the DLL's list, in capitals (`CAVE BEAR`): its `.json` file's name. |
| `name` | string | `name` of `<variant>.json`. |
| `description` | string | `description` of `<variant>.json`, with its `\n` line breaks. |
| `kills`, `summons`, `transforms` | integer | The DLL's counters. |
| `unread` | boolean | Version 1.6: not yet read. Always false for 1.5. |
| `loot` | array or null | `<variant>_LOOT.json`'s `loot`: `{ name, icon }` for each `[name, icon]`. null when the file is missing or will not read. |
| `resist`, `weak` | array or null | `<variant>_RESIST.json`'s `resistance` and `weakness`, the list for the resistance mod the DLL found (`vanilla`, `r&w`, `kye2` or `req`): `{ type, immune }` for each, `immune_fire` as `{ type: 'fire', immune: true }`, empty strings left out. null when the file is missing, will not read, or has no list for that mod. |
| `picture` | string | `<category>/<creature>/<variant id in lower case>`: where its `.dds` would be under `Interface\creatures`. Whether the game has it is found out when the page asks. |

The files are read as the Bestiary's movie reads them: a comma before a closing bracket is allowed. A file that
will not read even so counts as missing.

### `update`

| Field | Type | Meaning |
|---|---|---|
| `book` | object | The book, once the DLL has handed its menu the creatures, when the page came up before it had. Sent once. |
| `picture` | object | `{ key, url }` in answer to `picture|<key>`: `url` is a PNG data URL no larger than 384 pixels a side, or null when the picture is missing or will not decode. |

## Page to game

On the `menu` channel.

| Message | When | What the plugin does |
|---|---|---|
| `painted|<open>` | The first frame of a show is on screen (the shell's). | The shell's. |
| `picture|<key>` | The page needs a picture: the entry's, and each row's as it is drawn. Once for each key. | Reads `Interface\creatures\<key>.dds` through the game's files (loose or archived) and answers with an `update`. |
| `read|<variant id>` | A variant that was `unread` has been shown. Only when `marks` is true. | Calls the Bestiary's `MarkEntryRead` with the id. |
| `close|<entry>` | Escape, Tab, the pad's B or the Bestiary's key; once for each show (again only if the menu is still up a second later), and also while the book has yet to come. `<entry>` is the entry shown, in the Bestiary's own form: `CATEGORY,CREATURE NAME,CREATURE ID,variant place` (`BEASTS,BEAR,BEAR,1`), or empty with nothing shown. | Closes the menu as the Bestiary does. Version 1.6: its `CloseMenu` callback with the entry (the DLL keeps it as the last entry, hides the menu, takes its blur off and plays its sound). Version 1.5 has no such callback (its DLL closes the menu from its own key handler, which hears no key while the page has the keyboard): the plugin does what that handler does, hiding the menu, playing `UIJournalClose` and taking the blur off; the DLL's last entry stays as it was, so the page opens on the one it was closed on until the game quits. The shell takes the page down when the menu closes. |

## Keys

| Keys | Pad | Does |
|---|---|---|
| Up, down (the menu's) | d-pad, left stick | The creature: over the categories' headings. |
| Left, right (the menu's) | d-pad, left stick | The first creature of the previous or next category. |
| Q, R | LB, RB | The previous or next variant, round. |
| PageUp, PageDown | LT, RT | Scroll the entry's lore. |
| Space, then letters | | Filter the creatures by their names and their variants' names (`filter.svelte.js`). |
| Escape, Tab (cancel), the Bestiary's key | B | `close`. |
