# Inventory: message contract

The inventory is the view `inventory`, drawn by the page `web/packages/items`, which it shares with four
other menus. It stands in front of the engine's `InventoryMenu`: what the player carries, and what can be
done with it: use, put in a hand, drop, make a favorite. It is a menu-shell page with the pad given to the
page as actions. The game's own menu stays open behind the page, unseen, with the Tab menu behind that.

Most of the contract is the same for all five menus and is in [items-shared.md](items-shared.md): `theme`,
`show`, the list, a card, `items`, `select`, `use`, `favorite`, `close`, and how the page behaves. Only what
is the inventory's own is here.

Plugin: `src/surfaces/inventory/Inventory.cpp`, over `src/surfaces/items/ItemMenu.cpp`.
Stand-in: `web/packages/harness/src/menus/inventory.js`, over `shared/items.js`.
Fixture: `web/packages/harness/fixtures/inventory.json`.
Tests: `web/packages/harness/tests/inventory.spec.js`.

## Game to page

### `show`

`state` is the same every time but for `closeKeys`.

| Field | Type | Meaning |
|---|---|---|
| `menu` | string | `"inventory"`. |
| `title` | string | `"Inventory"`. |
| `drop` | boolean | True. |
| `hands` | boolean | True. |
| `favorite` | boolean | True. |
| `closeKeys` | array of strings | The keys bound to Quick Inventory, then those bound to the Tab menu, in the gameplay controls. |

```json
{"open":1,"keys":{"up":["KeyW"],"down":["KeyS"],"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"closeKeys":["KeyI","Tab"],"drop":true,"favorite":true,"hands":true,"menu":"inventory","title":"Inventory"}}
```

### `update`: the list

As in the shared contract. Every item has `mine` true. Gold is an item in the list like any other.

```json
{"items":[{"count":1,"enabled":true,"equipState":3,"favorite":true,"filter":3,"index":0,"mine":true,"text":"Skyforge Steel Sword","type":41,"value":70,"weight":12},{"count":1847,"enabled":true,"equipState":0,"favorite":false,"filter":512,"index":53,"mine":true,"text":"Gold","type":32,"value":1,"weight":0}]}
```

### `update`: a card

As in the shared contract: the game fills its own card for the item (`ItemCard::SetItem`), and every plain
value of it is sent.

```json
{"card":{"damage":11,"effects":"","name":"Skyforge Steel Sword","type":2,"value":70,"weight":12},"of":0}
```

## Page to game

`core` `ready`, and on `menu`: `painted`, `items`, `select`, `use`, `favorite` and `close`, as in the shared
contract. For this menu:

- `use|<index>|-1` calls the movie's `ItemSelect` with no argument; `use|<index>|0` and `use|<index>|1` call
  it with the hand.
- `favorite|<index>` works for a weapon, armor, ammunition, a torch, a potion or food, an ingredient and a
  scroll. For anything else nothing happens and no list is sent.
- `close` calls `CloseTweenMenu`, then `CloseMenu`: the Tab menu goes too.

### `menu`: `drop|<index>|<count>`

Sent on R, or the pad's X. For a stack of five or fewer the count is 1 and it is sent at once. For a larger
stack the page asks how many first, and sends the answer.

```text
drop|44|1
drop|5|10
```

The plugin tells the game the item is selected and calls the movie's `ItemDrop` with the count. A count of 0
or less is dropped, as is an index the list does not have. The game puts the items in the world and lists
its items again, or refuses (a quest item) and says so in a notification of its own: then no list comes, and
the page asks for it after 400 ms.

## Game events

Those of the shared contract. What they look like here:

| What happens in the game | What the plugin does |
|---|---|
| An item is added to the inventory or taken from it while the menu is open (a script, a quest). | Sends the list, once the game has listed its items again. |
| The player's gold changes. | The same: gold is an item of the list. Nothing else says so. |
| Something is equipped or taken off outside the page (a hotkey, a script). | The same: the items' `equipState` in the new list. |
| The player asks to use a poison. | The game asks in a message box. The page steps aside for it and comes back with a new `show` when it closes. |
| The player reads a book. | The game opens its book menu above. The page steps aside, and comes back when the book closes. |
| The player presses the Quick Inventory key or the Tab menu's. | The page sends `close` (the key is one of `closeKeys`). |

## Notes for phase 2

Besides the notes of the shared contract:

- **`closeKeys`** is `["KeyI","Tab"]` in the fixtures unless a scenario says otherwise: the game's default
  bindings, by memory.
- **A quest item** is refused by the stand-in with a note of the game's notification ("Quest items cannot be
  removed from your inventory.") and no new list. Whether the game calls `InvalidateListData` after it
  refuses is not known. If it does, the page gets a list a little sooner; nothing else changes.
- **A drop of more than the stack holds** is cut to the stack in the stand-in. The plugin passes the count to
  the game as it came.
- **Gold as an item** of the inventory's list: the stand-in lists it, as the game's own inventory does. The
  `goldChanged` event adds 250 to it.
- **The stand-in's events** besides the shared four: `goldChanged`, and `equipChanged` (the first item in
  use is no longer, or with none in use the first armor is).
- **Seen in the page**:
  - Tab is both the cancel key and one of `closeKeys`, so one press of it sends `close` twice.
  - While the page asks how many to drop, Tab takes the question back and then closes the menu: the
    question is gone by the time the page looks at `closeKeys`. Escape and the pad's B only take the
    question back.
  - On the pad there is no way to put an item in a hand: the hints for 1 and 2 are the keyboard's only.
