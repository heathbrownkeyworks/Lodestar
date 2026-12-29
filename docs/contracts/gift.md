# Gift: message contract

The gift menu is the view `gift`, drawn by the page `web/packages/items`, which it shares with four other
menus. It stands in front of the engine's `GiftMenu`: what the giver has that may be given, and giving it.
Most often the player is the giver; a script can also have someone give to the player. It is a menu-shell
page with the pad given to the page as actions. The game's own menu stays open behind the page, unseen. A
script opens it: it has no key of its own and no Tab menu behind it.

Most of the contract is the same for all five menus and is in [items-shared.md](items-shared.md): `theme`,
`show`, the list, a card, `items`, `select`, `close`, and how the page behaves. Only what is the gift menu's
own is here.

Plugin: `src/surfaces/gift/Gift.cpp`, over `src/surfaces/items/ItemMenu.cpp`.
Stand-in: `web/packages/harness/src/menus/gift.js`, over `shared/items.js`.
Fixture: `web/packages/harness/fixtures/gift.json`.
Tests: `web/packages/harness/tests/gift.spec.js`.

## Game to page

### `show`

The game has set who gives and who receives before it builds the menu.

| Field | Type | Meaning |
|---|---|---|
| `menu` | string | `"gift"`. |
| `title` | string | The name of the other one: the receiver when the player gives, else the giver. `"Gift"` when there is no name. |
| `transfer` | boolean | True. |
| `verbs` | array of two strings | `["Take","Give"]`. |
| `closeKeys` | array of strings | Always empty. |

There is no `sides`: the menu lists one side only.

```json
{"open":1,"keys":{"up":["KeyW"],"down":["KeyS"],"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"closeKeys":[],"menu":"gift","title":"Lucia","transfer":true,"verbs":["Take","Give"]}}
```

### `update`: the list

As in the shared contract. The items are the giver's that may be given: every one has `mine` true when the
player gives, and false when the player is given to. The page takes its word for accept from that: "Give"
for an item that is the player's, "Take" for one that is not.

```json
{"items":[{"count":1,"enabled":true,"equipState":0,"favorite":false,"filter":512,"index":0,"mine":true,"text":"Child's Doll","type":32,"value":5,"weight":0.5},{"count":7,"enabled":true,"equipState":0,"favorite":false,"filter":32,"index":7,"mine":true,"text":"Red Apple","type":46,"value":3,"weight":0.10000000149011612}]}
```

### `update`: a card

As in the shared contract: the game fills its own card for the item (`ItemCard::SetItem`), the plugin calls
the movie's `RequestItemCardInfo`, and every plain value of the card is sent.

```json
{"card":{"effects":"Restore <font face='$EverywhereBoldFont' size='20' color='#FFFFFF'>2</font> points of Health.","name":"Red Apple","type":5,"value":3,"weight":0.10000000149011612},"of":7}
```

## Page to game

`core` `ready`, and on `menu`: `painted`, `items`, `select` and `close`, as in the shared contract. `close`
calls `CloseMenu` only. `favorite` does nothing in this menu. The page sends neither `favorite` nor `use`
here: accept is `transfer`, and R, F, Q, 1, 2, and the pad's X, Y and shoulders say nothing.

### `menu`: `transfer|<index>|<count>`

Sent on accept: the keyboard's, the pad's A, or a click on the row. `<count>` is 0 for a plain press. For a
stack of more than five the page asks how many first and sends the answer.

```text
transfer|0|0
transfer|7|3
```

How many: `<count>` kept between 1 and what the stack holds, so 0 is one. The plugin tells the game the item
is selected and calls the movie's `ItemSelect` with the count. A count below 0 is dropped. The game hands the
items over and lists what is left.

## Game events

Those of the shared contract. What they look like here:

| What happens in the game | What the plugin does |
|---|---|
| A gift is given or taken. | Sends the list, once the game has listed its items again. |
| The giver gets or loses something that may be given while the menu is open. | The same. |
| The script that opened the menu, or the game, closes it. | The page goes. |

## Notes for phase 2

Besides the notes of the shared contract:

- **Which items may be given** is the game's to say (the script that opens the menu names a list or a kind of
  item). The fixtures give a child sweets, toys, clothes and books, by guess.
- **After a gift the menu stays open** in the stand-in, with the gift gone from the list, and the player can
  give again. Whether the game closes the menu after one gift, in some uses of it or in all, is not known.
  If it does, the page simply goes.
- **Taking** (the `taking` scenario): the other one is the giver, the items have `mine` false, and the title
  is the giver's name. This is read from the plugin's `Page()`, which looks at who the gifter is; whether
  the game's list marks the owner that way is a guess.
- **`use`** is not taken over by the gift class, so `use|<index>|<hand>` would call `ItemSelect` with no
  argument or with the hand, where the gift menu's own movie sends a count: what the game would do is not
  known. The page does not send it. The stand-in only notes it.
- **The stand-in's events** are the shared four, on the giver's side.
- **Seen in the page**:
  - With nothing to give (the `empty` scenario) the hint for accept reads "Take", though the player would be
    the giver: with no item selected the page has no `mine` to go by, and nothing in `show` says which way
    the gift goes.
  - A long name of the other one: the title wraps to three lines and pushes the list down (the `stress`
    scenario).
