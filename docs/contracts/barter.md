# Barter: message contract

The barter menu is the view `barter`, drawn by the page `web/packages/items`, which it shares with four other
menus. It stands in front of the engine's `BarterMenu`: what a merchant sells on one side and what the player
carries on the other, each item at the price it changes hands for, and each side's gold. It is a menu-shell
page with the pad given to the page as actions. The game's own menu stays open behind the page, unseen. The
game opens it from a conversation: it has no key of its own and no Tab menu behind it.

Most of the contract is the same for all five menus and is in [items-shared.md](items-shared.md): `theme`,
`show`, the list, a card, `items`, `select`, `close`, and how the page behaves. Only what is the barter
menu's own is here.

Plugin: `src/surfaces/barter/Barter.cpp`, over `src/surfaces/items/ItemMenu.cpp`.
Stand-in: `web/packages/harness/src/menus/barter.js`, over `shared/items.js`.
Fixture: `web/packages/harness/fixtures/barter.json`.
Tests: `web/packages/harness/tests/barter.spec.js`.

## Game to page

### `show`

The game has set who the merchant is before it builds the menu.

| Field | Type | Meaning |
|---|---|---|
| `menu` | string | `"barter"`. |
| `title` | string | The merchant's name, as the game shows it. `"Merchant"` when there is none. |
| `transfer` | boolean | True. |
| `sides` | boolean | True. |
| `verbs` | array of two strings | `["Buy","Sell"]`. |
| `closeKeys` | array of strings | Always empty. |

```json
{"open":1,"keys":{"up":["KeyW"],"down":["KeyS"],"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"closeKeys":[],"menu":"barter","sides":true,"title":"Belethor","transfer":true,"verbs":["Buy","Sell"]}}
```

### `update`: the list

As in the shared contract, with two fields more and one that means something else.

| Field | Type | Meaning |
|---|---|---|
| `items` | array of objects | Both sides in the one list, as the game lists them: `mine` is false for the merchant's and true for the player's. |
| `gold` | integer | The player's gold (`BarterMenu`'s `playerGold`). |
| `theirGold` | integer | The merchant's gold (`merchantGold`). |

An item's `value` is the price of one, not its worth. The game hands its movie two multipliers for this
merchant when the menu opens, and the plugin reads them from the movie (`_buyMult` and `_sellMult` in SkyUI's
movie and those made from it, `fBuyMult` and `fSellMult` in the game's own) and prices each item as the movie
does:

- an item of the merchant's: its worth times the buy multiplier, but 1 at least;
- an item of the player's: its worth times the sell multiplier;
- then to the nearest whole number, a half going up.

When the movie has neither pair, or one of them is not above 0, `value` stays the item's worth, a warning
goes in the log, and nothing can be bought or sold.

```json
{"gold":1847,"items":[{"count":1,"enabled":true,"equipState":0,"favorite":false,"filter":2048,"index":0,"mine":false,"text":"Iron Sword","type":41,"value":48,"weight":9},{"count":1,"enabled":true,"equipState":0,"favorite":false,"filter":512,"index":89,"mine":true,"text":"Garnet","type":32,"value":36,"weight":0.10000000149011612}],"theirGold":750}
```

Here the Iron Sword is worth 25 and the merchant asks 48 for it (1.9 times); the Garnet is worth 100 and the
merchant gives 36 (0.36 times).

### `update`: a card

As in the shared contract: the game fills its own card for the item (`ItemCard::SetItem`), the plugin calls
the movie's `RequestItemCardInfo`, and every plain value of the card is sent, but with the card's `value`
priced as the row's is, when the multipliers are known and the card has a number there.

```json
{"card":{"damage":7,"effects":"","name":"Iron Sword","type":2,"value":48,"weight":9},"of":0}
```

## Page to game

`core` `ready`, and on `menu`: `painted`, `items`, `select` and `close`, as in the shared contract. `close`
calls `CloseMenu` only. `favorite` does nothing in this menu. The page sends neither `favorite` nor `use`
here: accept is `transfer`, and R, F, 1, 2 and the pad's X and Y say nothing.

### `menu`: `transfer|<index>|<count>`

Sent on accept: the keyboard's, the pad's A, or a click on the row. `<count>` is 0 for a plain press. For a
stack of more than five the page asks how many first and sends the answer.

Before it sends a sale, the page looks at the merchant's gold: when the price of what is sold (`value` times
the count, or times 1 for a plain press) is more than `theirGold`, it asks "<title> has only <theirGold>
gold. Sell <item> for that?" and sends the `transfer` only on a yes.

```text
transfer|0|0
transfer|62|4
```

The item is bought when it is the merchant's, else sold. How many: `<count>` kept between 1 and what the
stack holds, so 0 is one. The plugin has the game fill the item's card, prices the worth it finds there (or
the item's own worth, when the card has none) as above, tells the game the item is selected and calls the
movie's `ItemSelect` with the count, the price of one, and whether the item goes to the player, as the game's
movie tells it. A count below 0 is dropped. Nothing is done when the multipliers are not known. The game
moves the items and the gold and lists both sides again, and the new list carries the new `gold` and
`theirGold`.

## Game events

Those of the shared contract. What they look like here:

| What happens in the game | What the plugin does |
|---|---|
| Something is bought or sold. | Sends the list with both sides' gold, once the game has listed its items again. |
| Either side's gold changes otherwise. | Nothing by itself: `gold` and `theirGold` go only with a list. |
| The merchant's stock changes while the menu is open. | Sends the list, once the game has listed its items again. |
| The game refuses (the player has too little gold). | Nothing. The game says so itself, no list comes, and the page asks for it after 400 ms. |
| The game's movie does not say the multipliers. | A warning in the log with each list. Items keep their worth as `value`, and `transfer` does nothing. |

## Notes for phase 2

Besides the notes of the shared contract:

- **Too little gold to buy.** Neither the page nor the plugin looks at the player's gold before a purchase:
  the page sends `transfer`, and the plugin calls `ItemSelect`. The stand-in refuses the purchase with a
  note of a notification ("You don't have enough gold.", words from memory) and no new list, taking the game
  to refuse. What the game does should be looked at: if it does not refuse, the page needs to.
- **A sale for more than the merchant has.** The stand-in pays what the merchant has and no more, as the
  game's own menu does after its own question. The question is the page's (above); the game's own menu asks
  it in its movie.
- **The multipliers** are 1.9 and 0.36 in most scenarios, about what a middling Speech skill gives. The
  `noPrices` scenario has none, for the warning's case.
- **Gold is not an item** of either side in the fixtures, as in the game's own barter menu: `gold` and
  `theirGold` are the only word of it.
- **What a bought item sells for**: the stand-in moves the item to the other side and prices it there by the
  other multiplier, so an Iron Sword bought at 48 sells back at 9.
- **`use`** is not taken over by the barter class, so `use|<index>|<hand>` would call `ItemSelect` with no
  argument or with the hand, which is not what the game's barter movie sends: what the game would do is not
  known. The page does not send it. The stand-in only notes it.
- **The stand-in's events** besides the shared four (on the merchant's side): `goldChanged` (the player
  gains 100) and `theirGoldChanged` (the merchant gains 500), each sent as a new list, since nothing else
  carries the gold.
- **Seen in the page**:
  - While the page asks whether to sell for less, Escape and the pad's B end the whole menu in the host:
    the page does not hold Escape for that question as it does for "how many", though the hint beside
    "Keep" shows the pad's B. Tab and a click on Keep take the question back as they should. The test of
    this is marked as failing on purpose (`test.fail`) in `barter.spec.js`.
  - Gold is drawn as plain digits (`2147483647 gold`), with no separators.
  - A long merchant's name: the title wraps to three lines, and the side's tab to three, over the first row
    of the list (the `stress` scenario).
