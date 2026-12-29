# Container: message contract

The container menu is the view `container`, drawn by the page `web/packages/items`, which it shares with four
other menus. It stands in front of the engine's `ContainerMenu`: what a chest, a corpse, a pocket or a
follower holds on one side and what the player carries on the other, and moving items between them. It is a
menu-shell page with the pad given to the page as actions. The game's own menu stays open behind the page,
unseen. The game opens it when the player activates something: it has no key of its own and no Tab menu
behind it.

Most of the contract is the same for all five menus and is in [items-shared.md](items-shared.md): `theme`,
`show`, the list, a card, `items`, `select`, `use`, `close`, and how the page behaves. Only what is the
container menu's own is here.

Plugin: `src/surfaces/container/Container.cpp`, over `src/surfaces/items/ItemMenu.cpp`.
Stand-in: `web/packages/harness/src/menus/container.js`, over `shared/items.js`.
Fixture: `web/packages/harness/fixtures/container.json`.
Tests: `web/packages/harness/tests/container.spec.js`.

## Game to page

### `show`

The game has set whose items these are, and how the player came to them, before it builds the menu.

| Field | Type | Meaning |
|---|---|---|
| `menu` | string | `"container"`. |
| `title` | string | The name of what or who was opened, as the game shows it. `"Container"` when it has none. |
| `hands` | boolean | True. |
| `transfer` | boolean | True. |
| `sides` | boolean | True. |
| `verbs` | array of two strings | `["Take","Give"]`. |
| `takeAll` | boolean | False when `mode` is 3, else true. |
| `weightless` | boolean | True. |
| `mode` | unsigned integer | 0 looting, 1 stealing, 2 picking a pocket, 3 trading with a follower (`ContainerMenu::ContainerMode`). |
| `closeKeys` | array of strings | Always empty. |

```json
{"open":1,"keys":{"up":["KeyW"],"down":["KeyS"],"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"closeKeys":[],"hands":true,"menu":"container","mode":0,"sides":true,"takeAll":true,"title":"Bandit Chief","transfer":true,"verbs":["Take","Give"],"weightless":true}}
```

### `update`: the list

As in the shared contract. Both sides are in the one list, as the game lists them: `mine` is false for what
the container holds and true for what the player carries.

```json
{"items":[{"count":1,"enabled":true,"equipState":0,"favorite":false,"filter":2048,"index":0,"mine":false,"text":"Orcish Battleaxe","type":41,"value":165,"weight":25},{"count":87,"enabled":true,"equipState":0,"favorite":false,"filter":524288,"index":8,"mine":false,"text":"Gold","type":32,"value":1,"weight":0},{"count":1,"enabled":true,"equipState":3,"favorite":true,"filter":3,"index":12,"mine":true,"text":"Skyforge Steel Sword","type":41,"value":70,"weight":12}]}
```

### `update`: a card

As in the shared contract, with one step more: the game fills its own card for the item
(`ItemCard::SetItem`), then the plugin calls the movie's `RequestItemCardInfo`, which has the game add what
only this menu knows, such as the chance of picking a pocket. Every plain value of the card is then sent.

```json
{"card":{"damage":5,"effects":"","name":"Steel Dagger","pickpocketChance":43,"type":2,"value":18,"weight":2.5},"of":5}
```

## Page to game

`core` `ready`, and on `menu`: `painted`, `items`, `select` and `close`, as in the shared contract. `close`
calls `CloseMenu` only. `favorite` does nothing in this menu, and the page does not send it.

### `menu`: `use|<index>|<hand>`

Sent on the 1 key with hand 1 (the left) and on the 2 key with hand 0 (the right), for an item on either
side. Accept does not send it in this menu: accept is `transfer`. The page never sends -1 here.

```text
use|0|1
```

The plugin tells the game the item is selected and calls the movie's `EquipItem`. For the player's own item
the one argument is the hand (-1 for the item's own way). For an item that is not the player's yet there are
two: the hand, and 1, how many to take first.

### `menu`: `transfer|<index>|<count>`

Sent on accept: the keyboard's, the pad's A, or a click on the row. `<count>` is 0 for a plain press. For a
stack of more than five the page asks how many first and sends the answer, but not for a stack on the
container's side that weighs 0: that is a plain press.

```text
transfer|8|0
transfer|4|3
```

The item goes to the player when it is the other side's, else to the other side. How many: `<count>` kept
between 1 and what the stack holds; but for a count of 0 on an item that is not the player's and weighs
nothing, all of the stack, as in the game's own menu. The plugin tells the game the item is selected and
calls the movie's `ItemTransfer` with the count and whether the item goes to the player. A count below 0 is
dropped. The game moves the items and lists both sides again.

### `menu`: `takeall`

Sent on R, or the pad's X, while the page shows the container's side and `takeAll` is true.

```text
takeall
```

The plugin calls the movie's `TakeAllItems`.

## Game events

Those of the shared contract. What they look like here:

| What happens in the game | What the plugin does |
|---|---|
| Something is put in the container or taken from it while the menu is open (a script, another actor). | Sends the list, once the game has listed its items again. |
| The player takes everything. | Whatever the game does after `TakeAllItems`: a new list, or the menu closes and the page goes. |
| The owner of a pocket notices the player. | The game closes the menu. The page goes. |
| An item is refused (a quest item given away, a follower who can carry no more). | Nothing. The game says so in a notification of its own, no list comes, and the page asks for it after 400 ms. |
| An item taken to be used is a poison, or a book. | The game opens a message box or its book menu above. The page steps aside and comes back with a new `show`. |

## Notes for phase 2

Besides the notes of the shared contract:

- **The other side's `filter` flags** are the player's moved ten bits up in the stand-in (a weapon is 2 on the
  player's side and 2048 on the container's). A guess; the page does not read `filter`.
- **Stolen.** In modes 1 and 2 the stand-in marks what is taken `stolen` on its card, and keeps it apart from
  the same thing honestly come by. The page is not told an item is stolen in its row, only on its card.
- **`pickpocketChance`** is on every card in mode 2 in the fixtures, the player's own items too (the chance
  of planting one). Which cards the game writes it on is a guess.
- **Being caught.** In the `pickpocket` scenario one item is marked as the one the owner notices: taking it
  closes the menu. In the game it is chance, and what the page is sent before the menu closes is not known.
- **Take all.** The stand-in moves everything to the player and then closes the menu, as the game's own menu
  seems to. In modes 2 and 3 it does nothing. The plugin sends `takeAll` true in mode 2, so the page offers
  it in a pocket: what the game's `TakeAllItems` does there should be looked at.
- **A follower's limit.** The `follower` scenario gives the follower a weight they can carry. Giving more is
  refused with a note of a notification ("Lydia cannot carry any more."), words from memory.
- **Giving a quest item away** is refused the same way.
- **Using an item that is not the player's** (the 1 and 2 keys on the container's side): the stand-in takes
  one, then uses it as the inventory would.
- **Gold** is an item on each side. Nothing else tells the page what either side has.
- **The stand-in's events** are the shared four, on the container's side: `itemAdded` puts something in it,
  `itemRemoved` takes something out.
- **Seen in the page**:
  - The page comes up on the container's side whatever it holds. In the `storing` scenario (an empty chest,
    everything on the player) it shows "Nothing here." until the player goes right.
  - The words are "Take" and "Give" in every mode: nothing on the page says the player is stealing or
    picking a pocket. `mode` is sent and not used.
  - A long name: the title wraps to three lines, and the side's tab to four, over the first rows of the
    list (the `stress` scenario).
  - On the pad there is no way to put an item in a hand.
