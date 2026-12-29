# Item menus: the shared message contract

Five of the game's menus are drawn by one page, `web/packages/items`: the inventory, the magic menu, the
container menu, the barter menu and the gift menu. Each is a view of its own (`inventory`, `magic`,
`container`, `barter`, `gift`) showing that page, and each has a short contract of its own:
[inventory.md](inventory.md), [magic.md](magic.md), [container.md](container.md), [barter.md](barter.md),
[gift.md](gift.md). What the five share is here.

Each is a menu-shell page (`src/core/MenuShell.h`) with the pad given to the page as actions
(`Pad::kActions`): the page needs the buttons no key stands for. The game's own menu stays open behind the
page, unseen, and the plugin drives it through the callbacks its movie would call. Until the page has
mounted, the game's own menu opens. The surfaces are not switched on in VR.

Plugin: `src/surfaces/items/ItemMenu.cpp` and `ItemMenu.h`, with one class for each menu in
`src/surfaces/inventory`, `magic`, `container`, `barter` and `gift`.
Stand-in: `web/packages/harness/src/menus/shared/items.js`, with one file for each menu beside
`web/packages/harness/src/menus/index.js`.
Fixtures: `web/packages/harness/fixtures/<menu>.json`, all written by
`web/packages/harness/fixtures/build/items.mjs`.
Tests: `web/packages/harness/tests/<menu>.spec.js`.

Every message is text. The game sends JSON on `show` and `update`. The page sends plain text on `menu`, its
parts separated by `|`. The plugin's JSON has the fields of every object in order of name.

## An index

The game acts on "the selected item", which it finds by asking its movie's list for `selectedIndex`. The
plugin makes that list answer with the page's selection. So the page names an item by its **index**: its
place in the game's own list.

An index does not outlast the game listing its items again. After anything that changes the list the page is
sent the list anew, and until it has said what is selected in the new list, the game is told nothing is. The
page sends nothing more about an item between a change and the new list.

Places in the game's list can be empty. An empty place is not sent, and no item has its index: the indexes
of a list can have gaps.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `show`

Sent by the menu shell each time the page comes up: as the menu opens, and again after a menu of the game's
that the page stepped aside for (a message box, a book) has closed.

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | The keyboard keys bound to each menu action: `up`, `down`, `left`, `right`, `accept`, `cancel`, each an array of key names. An action with no usable key is left out. |
| `state` | object | What the menu is and can do, below. |

`state` has two fields that every menu sends, and the fields of the menu's own `Page()`. A field a menu does
not send is read by the page as false.

| Field | Type | Sent by | Meaning |
|---|---|---|---|
| `menu` | string | all | The view's name: `inventory`, `magic`, `container`, `barter` or `gift`. |
| `closeKeys` | array of strings | all | The keys that close the menu as the game's own does: those bound to the control that opens it, then those bound to the Tab menu, both in the gameplay controls. Empty for a menu the game opens another way. The page sends `close` when one is pressed. |
| `title` | string | all | What the menu is called: its name, or the name of the one whose items these are. |
| `drop` | boolean | inventory | Items can be dropped. |
| `hands` | boolean | inventory, magic, container | An item can be put in the left or the right hand. |
| `favorite` | boolean | inventory, magic | An item can be made a favorite. |
| `transfer` | boolean | container, barter, gift | Items change hands between the player and someone or something else: accept sends `transfer`, not `use`. |
| `verbs` | array of two strings | container, barter, gift | What changing hands is called for an item that is not the player's, then for one that is. |
| `sides` | boolean | container, barter | The list holds both sides' items, told apart by each item's `mine`. The page shows one side at a time. |
| `takeAll` | boolean | container | Everything can be taken at once. |
| `weightless` | boolean | container | A plain press takes every one of an item that weighs nothing, without asking how many. |
| `mode` | unsigned integer | container | How the player came to the container. See [container.md](container.md). |

```json
{"open":1,"keys":{"up":["KeyW"],"down":["KeyS"],"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"closeKeys":["KeyI","Tab"],"drop":true,"favorite":true,"hands":true,"menu":"inventory","title":"Inventory"}}
```

The page draws nothing of the list from `show`. It asks for the list with `items`.

### `update`: the list

Sent in answer to `items`, and unasked whenever the game has listed its items again: the game calls its
movie's `InvalidateListData` after something was used, dropped, picked up, bought or sold, and the plugin
sends the new list on the game thread's next task. Dropped when the page is not up.

| Field | Type | Meaning |
|---|---|---|
| `items` | array of objects | The items as the game listed them for its own movie, in the game's order. Empty places are left out. |
| `gold` | integer | Barter only: the player's gold. |
| `theirGold` | integer | Barter only: the merchant's gold. |

Each item, in every menu but the magic menu (which has fewer fields: see [magic.md](magic.md)):

| Field | Type | Meaning |
|---|---|---|
| `index` | unsigned integer | Its place in the game's list. What the page names it by. |
| `text` | string | Its name. Empty when the game has none. |
| `count` | unsigned integer | How many. |
| `equipState` | unsigned integer | 0 not in use, 1 worn or in use, 2 in the left hand, 3 in the right hand, 4 in both hands. |
| `favorite` | boolean | It is a favorite. |
| `enabled` | boolean | The game lets the player use it. |
| `filter` | unsigned integer | The game's flags for the categories it is listed under. |
| `type` | unsigned integer | Its form type, as the game numbers them (`RE::FormType`): 41 a weapon, 26 armor, 46 a potion or food, and so on. 0 when the item has no form. |
| `value` | integer | What it is worth. In the barter menu, the price it changes hands for. |
| `weight` | number | What it weighs. A float in the game, so 0.1 reads as 0.10000000149011612. |
| `mine` | boolean | The player has it. False for what someone or something else has, in a menu that lists that. |
| `art` | string | Only when the plugin can name one: the icon of what it is (`HudArt::ObjectArt`). A weapon's kind (`sword`, `greatsword`, `war-axe`, `battleaxe`, `mace`, `warhammer`, `dagger`, `bow`, `crossbow`, `staff`), a worn thing's (`shield`, `ring`, `amulet`, `circlet`, `armor-<heavy, light or clothing>-<body, head, hands, feet, shoulders or misc>`), `arrow`, `torch`, `soul-gem`, `poison`, `food-meat`, `drink`, `potion-health`, `gold`, `lockpick`. |
| `armorClass` | string | Armor only: `Heavy armor`, `Light armor` or `Clothing`. |
| `consumableClass` | string | Alchemy items (`type` 46) only: `Alcohol`, `Drink`, `Food`, `Poison` or `Potion` (`HudArt::ConsumableClassLabel`, using Object Categorization Framework keywords when present and falling back to name classification). |
| `stolen` | boolean | It belongs to someone other than the player: its owner, on the item itself, is not the player or a faction of theirs (`HudArt::Stolen`), as the game's card says stolen. The page marks it after its name and draws the name in the theme's red, over `tint`. |
| `tint` | string | `"enchanted"` (an enchanted weapon or piece of armor: its name is blue) or `"consumable"` (a potion or a poison, a scroll, or a book that teaches a skill or a spell: green), from `HudArt::Tint`. Left out for the rest. |

```json
{"items":[{"count":1,"enabled":true,"equipState":3,"favorite":true,"filter":3,"index":0,"mine":true,"text":"Skyforge Steel Sword","type":41,"value":70,"weight":12},{"count":2,"enabled":true,"equipState":0,"favorite":false,"filter":8,"index":20,"mine":true,"text":"Potion of Healing","type":46,"value":36,"weight":0.5},{"count":1847,"enabled":true,"equipState":0,"favorite":false,"filter":512,"index":53,"mine":true,"text":"Gold","type":32,"value":1,"weight":0}]}
```

The page answers every list with `select`, since the game has been told nothing is selected.

### `update`: a card

Sent in answer to `select|<index>` when the menu has an item at that index. Not sent for `select|-1` or for
an index the list does not have.

| Field | Type | Meaning |
|---|---|---|
| `card` | object | What the game puts on its own card for the item: every plain value (text, number, yes or no) of the object the game fills for its movie. `{}` when the game has no card for it. |
| `of` | integer | The index the card is of. The page drops a card that is not of its selection. |
| `equipped` | object or null | Sent since 2026-11-28, not yet seen in the game. What the player has equipped where the item would go, for the Currently Equipped card over the item's own (`items/Equipped.h`): for a weapon the weapon in the right hand, else the left; for armor what is worn in the first of its slots that has something. Null for anything else, when that place is empty, and for what the player has on already. Its fields: `text`, `type`, `art`, `tint` and `stolen` as a row has them, `value` and `weight` the item's own (in barter the card's value is a price), and `card`, the game's card for it, filled as for the item (the menu's card is then filled for the selected item, as before). Inventory, container, barter and gift only. |

The page draws the Currently Equipped card from `equipped` with what swapping changes beside each figure:
damage, armor, weight and value, each the selected item's less the equipped one's, green when better (more
damage, armor or value, less weight) and red when worse, with + or −. Weight and value are the items' own on
both sides.

The card's fields are the game's, not the plugin's: the plugin sends whatever plain values the game wrote,
under the game's names. Which fields there are depends on what the item is. Numbers are floating point.
Texts can hold the game's markup (`<font ...>`).

```json
{"card":{"damage":11,"effects":"","name":"Skyforge Steel Sword","type":2,"value":70,"weight":12},"of":0}
```

```json
{"card":{"effects":"Restore <font face='$EverywhereBoldFont' size='20' color='#FFFFFF'>50</font> points of Health.","name":"Potion of Healing","type":6,"value":36,"weight":0.5},"of":20}
```

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the shell with `show` if the menu is open.

### `menu`: `painted|<open>`

Sent two frames after each `show`, with the `open` of that show. The shell then lets the page be seen.

### How the plugin reads the rest

A message on `menu` that is not the shell's is read as a name, then at most two whole numbers, parted by
`|`. A part that does not begin with a number ends the reading: the whole message is dropped. A third number
is never read. Nothing is done when the game's menu is not open, or when its movie's list would not answer
with the page's selection.

The plugin then takes the first of these that fits:

1. `items`, whatever follows it.
2. `select` with one number.
3. Any name with no number: the menu's own (`takeall`).
4. A first number below 0: dropped.
5. `use` with two numbers.
6. `favorite` with one number.
7. Anything else, when the menu has an item at the first number: the menu's own (`drop`, `transfer`).

### `menu`: `items`

Sent each time the page comes up (on every `show`), and again 400 ms after a change the game has not
answered with a new list. The plugin sends the list.

```text
items
```

### `menu`: `select|<index>`

Sent as the page's selection moves, by key, pad, pointer or wheel, and after every list. `<index>` is -1 when
nothing is selected (an empty list, or an empty side).

```text
select|20
```

The plugin has the game's list answer with that index from then on. Where the game shows a 3D model of the
selected item (every menu but magic) it shows this one's, or none for -1. For an item the menu has, the
plugin sends its card.

### `menu`: `use|<index>|<hand>`

`<hand>` is -1 for the item's own way, 0 for the right hand, 1 for the left.

Sent with -1 on accept (keyboard or the pad's A) in a menu without `transfer`, for an item that is `enabled`.
Sent with 1 on the 1 key and with 0 on the 2 key in a menu with `hands`.

A click on a row, in a menu with `hands` and without `transfer`, is as in the game's own menus. For a weapon
(`type` 41), a scroll (23) or a spell (22) that is not a power:

- the left button sends 0 (the right hand), or 1 (the left) when the item is in the right hand already
  (`equipState` 3): a second sword, or the same spell in both hands;
- the right button sends 1 (the left hand).

A two-handed weapon or a master spell takes both hands either way. For anything else either button sends -1.
In other menus a left click is accept, and the right button does nothing.

```text
use|0|-1
use|0|1
```

The plugin tells the game the item is selected and calls the movie's `ItemSelect`: with no argument for -1,
which has the game equip, eat, read or cast the item as its own menu does on a plain press, or with the hand.
The container menu calls `EquipItem` instead: see [container.md](container.md). The game then lists its
items again when anything changed, and the page gets the list.

### `menu`: `favorite|<index>`

Sent on F, or the pad's Y, in a menu with `favorite`.

```text
favorite|0
```

The game's own menus do this in their key handling and have no callback for it, so the plugin changes the
player's favorites as that handling does, and has the game list its items again. Nothing happens, and no
list is sent, for an item the game lets nobody favorite.

### `menu`: `close`

Sent on the cancel key (Tab unless rebound) and on any of `closeKeys`.

```text
close
```

The plugin calls the movie's `CloseMenu`, and before it `CloseTweenMenu` for a menu that has the Tab menu
behind it (inventory and magic).

The page holds Escape only while it asks how many. Otherwise Escape and the pad's B end the menu in the
host, and the plugin closes the game's menu just the same.

### The menus' own

| Message | Menus | Where |
|---|---|---|
| `drop|<index>|<count>` | inventory | [inventory.md](inventory.md) |
| `transfer|<index>|<count>` | container, barter, gift | [container.md](container.md), [barter.md](barter.md), [gift.md](gift.md) |
| `takeall` | container | [container.md](container.md) |

## What the page does on its own

None of this is the plugin's, but a plugin change has to keep it working.

- **Columns, and the order of the list.** Every menu but magic lists its items under four headings: Name,
  Type, Weight and Value (Heath's, 2026-11-26; `web/packages/items/src/columns.js`, `Heads.svelte`). Name is
  the icon, the name (an item with none is "Unnamed"), its count and whether it is worn or in hand; Type is
  the most the page can say of what it is, from `type`, `art`, `armorClass`, `consumableClass` and `filter`: Sword, War Axe,
  Bow, Shield, Ring, Heavy Armor, Light Armor, Clothing, Potion, Poison, Food, Drink, Alcohol, Ingredient, Book, Scroll, Soul
  Gem, Key, Torch, Ammunition, Gold, Lockpick, Misc; Weight and Value are `weight` and `value` (in the barter
  menu, the price). A list opens sorted by name, A to Z. A click on a heading sorts by its column; a second
  click turns it about, and so on. Name and Type start A to Z, Weight and Value from the most. C sorts by the
  next column (Name, Type, Weight, Value, round and round) and V turns the column about; on the pad, the left
  and right stick buttons. Items alike in the column sorted by are by name, A to Z, then by `index`. The
  selected item stays selected as the list is sorted, and the filter and the categories narrow the sorted
  list. Each menu (inventory, container, barter, gift) keeps its sort until the game quits. Weight and Value
  are written short (Wt, Val) where the whole word does not fit beside the heading's arrow: the columns are as
  wide at any UI scale, and their words grow with it. The magic menu has no columns, and is by name.
- **Sides.** In a menu with `sides` the page shows the items with `mine` false first, and those with `mine`
  true after Q, a shoulder of the pad or a click on the side's tab. It starts on the other side the first time
  it comes up for a `title`, and on the side it was left on when it comes up again for the same one.
- **Categories.** The page shows the list a category at a time: "All", then each category of the game's that
  has something in it on the side in view, read from `filter` (`web/packages/items/src/kinds.js`; the flags
  are those under "Notes for phase 2"). Left and right step through them, round and round, and a click picks
  one. The page starts on "All" the first time it comes up for a `title` and each time it turns to the other
  side, comes back up on the category it was left on, and goes back to "All" when a new list leaves the
  category in view empty. An item no flag of which the page knows is
  under "All" only. The magic menu's "All" is the game's own: every category but the active effects
  (`magic.md`).
- **Where it was left.** Until the game quits, the page keeps for each menu and `title` the side and the
  category it was on, and for each side and category the item selected and how far the list was scrolled
  (`web/packages/ui/src/memory.js`). The page's view is made once and kept while the menu is closed, so this
  is the page's own memory: nothing is sent and nothing saved. An item is found again by its `type` and
  `text`, since its `index` does not outlast a new list; one that is gone is found by where it stood. The
  `select` that answers the first list is of that item.
- **The filter.** Space (or / when Space is bound to a menu action), or a click on the field over the list,
  starts typing: the list narrows to the items whose name holds every word typed, over every category and
  both sides, and the letters that matched are lit. Letters and digits are the field's while it is typed
  in, so R, F, Q, 1, 2 and the close keys do nothing; the arrows and PageUp and PageDown still move the
  list, and Tab still closes. Enter ends the typing and leaves the filter on. Escape and the pad's B clear
  it; the page holds Escape while a filter is on, so a second Escape does what it did before. The selected
  item stays selected while its name still matches; otherwise the first that does is. Each `show` clears
  it. Nothing of it is sent: the plugin sees only `select`.
- **What kind of thing an item is**, for its icon (and in the magic menu the word under its name), is read from `type`: a weapon,
  ammunition, apparel, a potion, a scroll, a book, an ingredient, a light, a key, a soul gem, a spell, a
  shout, an active effect. `filter` tells food from a potion, and a spell's school or that it is a power.
  Any other `type` is drawn as a miscellaneous item.
- **How many.** Before a `drop` or a `transfer` of a stack of more than five the page asks how many, starting
  from all of it, and sends nothing until the answer. A new list takes the question down. In a menu with `weightless`,
  a stack that is not the player's and weighs 0 is not asked about: the page sends a count of 0.
- **One change at a time.** After `use`, `favorite`, `drop`, `transfer` or `takeall` the page sends no other
  of these until a list has come in. If none has after 400 ms it sends `items`.
- **The pad.** A is accept, B cancel, X the second action (drop, or take all), Y favorite, and the triggers
  page the list as PageUp and PageDown do. Up and down go round the ends of the list; paging stops at them.
  Left and right step the categories, and either shoulder turns to the other side. The left stick button
  sorts by the next column and the right turns it about. The pad has no button for a hand.
- **The keys that are these menus' alone** are fixed in the page: R, F, Q, 1, 2, C and V.
- **Numbers** are drawn with their thousands apart, and a weight to two places.
- **An item with no name** is drawn as "Unnamed".

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The menu opens. | Sends `show`. If the page has not mounted, the game's own menu opens instead. |
| The game lists its items again: something was used, dropped, added, taken, bought, sold, equipped by a hotkey or a script. | Tells the game nothing is selected, and sends `update` with the list on the next task. |
| The game opens a menu above this one (a message box asking about a poison, a book the player reads). | The page steps aside. When that menu closes the page comes back with a new `show`, and asks for the list again. |
| The player's selection is asked for by the game. | The movie's list answers with the page's last `select`. Nothing is sent. |
| The game closes the menu itself. | The page goes. |
| A load screen takes the keyboard. | The menu is closed as on `close`. |
| The surface is switched off with the menu open. | The page goes and the game's own menu comes into view. |
| The game's movie has no `InvalidateListData` near its list (a replaced movie). | A warning in the log. No list is sent unasked: the page's own `items`, 400 ms after each change, is all there is. |

Nothing is sent to the page unasked but `theme`, `show` and the list.

## Notes for phase 2

What the stand-in could not take from the plugin's source, because the game decides it. One capture of each
menu's `show`, list and a few cards settles most of it.

- **Every card field is guessed.** The plugin sends whatever the game wrote on its card. The fixtures use the
  names the game's movies are known to read: `name`, `value`, `weight`, `type` (the kind of card: 1 armor,
  2 weapon, 3 misc, 4 book, 5 food, 6 potion, 7 spell, 8 ingredient, 9 key, 10 shout, 11 active effect,
  12 soul gem, 13 power), `damage`, `armor`, `effects`, `skillText`, `charge`, `usedCharge`, `poisoned`,
  `stolen`, `description`, `soulLVL`, `pickpocketChance`, and for magic `magicSchoolName`, `castLevel`,
  `spellCost`, `castTime`, `timeRemaining`, `word0` to `word2`, `dragonWord0` to `dragonWord2`, `unlocked0`
  to `unlocked2`. Which of them the game writes for which item, and the markup in `effects`, is from memory
  of the game, not from a capture.
- **How the card reads a weapon's charge is a guess**: `charge` as all it can hold and `usedCharge` as what
  it holds now. If the game means them the other way round, the bar is drawn backwards. An armor rating,
  a cast time or a time left of zero is taken as not said, and shows nothing.
- **The `filter` flags are guessed**: for the inventory 1 favorites, 2 weapons, 4 armor, 8 potions,
  16 scrolls, 32 food, 64 ingredients, 128 books, 256 keys, 512 misc; and in a menu with two sides the same
  flags moved ten bits up for the other side's items. That a favorite gains the favorites flag is a guess
  too. The page's categories are these flags: a wrong guess shows as items under the wrong category, or
  under "All" only. The magic menu's are SkyUI's, and checked against a game's log in part (`magic.md`).
- **What the game does on `ItemSelect` is imitated from play, not read from code**: a weapon goes to the right
  hand, or out of use when it was in use; a hand given puts it there, or takes it out when it was there; a
  second one of a pair makes "both hands" (4); a two-handed weapon is 4; armor takes the place of what was
  in its slot; a shield empties the left hand; a torch is held in the left hand (2); ammunition is 1 and the
  other ammunition 0; food, potions and ingredients are used up one at a time; a spell tome is read and
  gone; a book opens the book menu; anything else does nothing.
- **A poison**: the stand-in has the game ask "Do you want to poison your <weapon> with <poison>?" (or, for
  a weapon poisoned already, whether to replace it) in a message box with Yes and No, and bring the page
  back after the answer. The words are from memory. With no weapon in hand it only notes the game's
  notification.
- **The game's box is the stage's.** The page that draws message boxes (`message.md`) is not brought up for
  it: the stage shows a plain box of its own.
- **Stacks.** The stand-in keeps two items as one stack when their type, name, value, weight and stolen mark
  are the same, and puts a new item first in the list (from an event) or last (from a transfer). Where the
  game puts one is not known, and does not show: the page sorts the list.
- **The 3D model and every sound** are only noted in the stage's log.
- **Nothing tells the page the carry weight, the armor rating or (outside barter) the gold.** The plugin
  sends none of them, so the page shows none, and there is no event for them changing other than the list
  itself coming again (gold is an item in it).
- **Wanted from the plugin, and not sent yet.** The page is drawn without them, and none of it is in the
  stand-in or the fixtures:
  - the weight carried and how much can be, the armor rating, and the player's gold in every menu, for the
    bar at the foot;
  - for each item of the list, what it is more closely than its `type` tells (a sword, a bow, a helmet, a
    ring, a potion of health), for a painted icon of its own: every weapon has the same icon now;
  - for each item of the list, its damage or armor rating: it is on the card only, so the list cannot be
    compared at a glance. (An enchantment shows in the list by `tint`, a theft by `stolen`.)
- **The stand-in's events**, the same in every menu: `itemAdded` and `itemRemoved` (the game lists its items
  again with one more or one fewer), `relisted` (again, nothing changed) and `closes` (the game closes the
  menu). Each menu's own are in its contract.
- **When `show` comes.** The game answers the page's `ready` a moment later, and the harness's bridge hands
  the game what a page sends after the page's call has returned for the same reason. The page relies on it: it asks for its list as
  it is shown, with what `connectMenu` returns, and would throw if `show` came inside that call.
- **What the page does with unkind data** (seen in the `stress` scenarios):
  - The game's markup in a card's text (`<font face='$EverywhereBoldFont' ...>50</font>`) is read by the
    page: what a `font` tag holds is drawn stronger, `<br>` is a new line, and every other tag is dropped
    with its words kept. Nothing of it is run. A name is drawn as written, markup and all.
  - A card is drawn from the fields the page knows by name (those listed above). A field it does not know is
    not drawn, and a card of a `type` it does not know shows its weight and value only.
  - A long title is cut at two lines, and a long name in a side's tab, in a row or in the bar at the foot
    ends in an ellipsis.
  - A figure of ten digits pushes its row's other columns to the left: the columns of that row no longer
    line up with the rest.
  - A card with more to say than its box is tall is cut short and fades out at its foot. Nothing in it
    scrolls.
  - An `equipState` over 4 is drawn as in use, with no word for how.
  - The last row in the list's window is drawn under the fade at its foot.
