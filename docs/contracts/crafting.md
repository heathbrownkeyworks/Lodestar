# Crafting: message contract

The crafting menu is the view `crafting`, drawn by the page `web/packages/crafting`. It stands in front of the
engine's `Crafting Menu` at the workbenches the page covers: those that make things from a list of recipes
(forge, smelter, tanning rack, cooking pot), those that improve a weapon or a piece of armor (grindstone,
workbench), alchemy and enchanting. At any other workbench the game's own menu is shown. It is a menu-shell
page (`src/core/MenuShell.h`) with the pad as actions: the page needs X, Y, the shoulders and the triggers.
The game's own movie stays open under the page, unseen. The plugin reads the list the game made for that
movie, tells the game what the player does through the movie's own callbacks, and stands in for the movie
functions the game calls back. The game's 3D model of the selected item shows in the right of the screen,
which the page leaves clear. Until the page has mounted, the game's own menu opens. Not on VR.

Plugin: `src/surfaces/crafting/Crafting.cpp`.
Stand-in: `web/packages/harness/src/menus/crafting.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `show`

Sent by the menu shell each time the page comes up: as the menu opens, and again after a message box of the
game's has closed over it (the game asks whether to make, improve, disenchant or enchant in a box of its own).

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | The keyboard keys bound to each menu action: `up`, `down`, `left`, `right`, `accept`, `cancel`, each an array of key names. |
| `state` | object | Where the page was, below. |

`state`:

| Field | Type | Meaning |
|---|---|---|
| `selected` | integer | The entry the game was last told is selected, as its place in the game's list (`index` below), or -1. It is -1 at a fresh open: the plugin resets it as the engine builds the menu. After a message box the page comes back on this entry. |
| `category` | integer | At enchanting, the category the page was last on, as the game numbers it (`categories[].index` below), or -1. Reset and kept like `selected`. -1 at the other kinds of crafting. |

```json
{"open":1,"keys":{"up":["KeyW"],"down":["KeyS"],"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"selected":-1,"category":-1}}
```

### `update`

Six different messages come on `update`, told apart by the member they have: `items`, `card`, `needs`,
`slider`, `sliderValue`, `name`. All are dropped while the page is not up.

#### The list (`items`)

The game's list, as it made it for its own movie. Sent in answer to `items`, and unasked whenever the list
differs from the one sent last: after the game has called its movie's `UpdateItemList`, and after `make`,
`category`, `slider`, `craft`, `aux` and `rename`. The plugin compares the whole message, so a change of
`craft`, `aux`, `buttons` or `title` sends it too.

| Field | Type | Meaning |
|---|---|---|
| `title` | string | The name of the furniture the player works at. Empty when it has none. |
| `kind` | string | `"recipes"` (things to make or to improve), `"alchemy"` or `"enchanting"`. |
| `craft` | boolean | The game says what is chosen can be crafted (the movie's `_bCanCraft` or `bCanCraft`), and it has a name for its craft button (`buttons[3]` is not empty). Always false at `"recipes"`. |
| `aux` | string | The game's name for its other button (`buttons[2]`). Present only while the game says it can craft and the name is not empty. |
| `buttons` | array of strings | The game's names for its buttons, as it gave them to its movie: 0 select, 1 exit, 2 the other button, 3 craft. An entry that is not a string is `""`. An empty array when the game gave none. |
| `categories` | array of objects | At enchanting: the four categories, in this order. At `"recipes"`: the materials the recipes are filed under, each once, by `index`: those the game gave its movie (`SetCategoriesList`, kept in the movie's `CategoryList._CategoriesList`), the game's "all" and dividers left out; where the movie has none, those of the game's own recipes (`ConstructibleObjectMenu::recipes[].filterFlag`). Left out at alchemy, at a grindstone or workbench, and at a list of recipes the plugin cannot file. |
| `categories[].index` | integer | At enchanting, the category's place among the game's own, which counts a divider: 0 Disenchant, 2 Item, 3 Enchantment, 4 Soul Gem. This is what `category|<index>` takes. At `"recipes"`, the game's number for the material (`ConstructibleObjectMenu::FilterFlag`): 0 Wood, 1 Hide, 2 Draugr, 3 Iron, 4 Studded, 5 Imperial, 6 Steel, 7 Leather, 8 Dwarven, 9 Elven, 10 Falmer, 11 Orcish, 12 Ebony, 13 Glass, 14 Dragon, 15 Daedric, 16 Jewelry, 17 to 25 the game's spare ones, 26 Bonemold, 27 Chitin, 28 Nordic, 29 Stalhrim. |
| `categories[].text` | string | `"Disenchant"`, `"Item"`, `"Enchantment"`, `"Soul Gem"`, written in the plugin, not translated. A material's name as the game gave its movie, or the plugin's English name for it (above) where the game's is empty, starts with `$`, or the movie has none. |
| `categories[].flag` | unsigned integer | The filter flags of the entries that belong in it. At enchanting as the game keeps them, or the usual ones where it has none: 10 (0x0A), 5 (0x05), 48 (0x30), 64 (0x40). At `"recipes"`, `1 << index`: the movie's flag, which has one bit. An entry belongs in a category when its own `flag` shares a bit with this. |
| `skill` | object | The skill the work trains, where it trains one: `name` (string, the skill's name), `level` (number) and `progress` (number, 0 to 1, how far toward the next level). The skill is the furniture's (`workBenchData.usesSkill`); `level` the player's base value in it; `progress` its `xp` over its `levelThreshold` (`PlayerSkills`). Left out at a workbench that names no skill. |
| `carry` | object | `weight` (number): what the player carries (the actor value InventoryWeight); `max` (number): the most they can carry (CarryWeight). |
| `gold` | number | The player's gold. |
| `items` | array of objects | One for each entry of the game's list, in the game's order. The page sorts them by `text`. |
| `items[].index` | unsigned integer | The entry's place in the game's list. This is what `select`, `make` and `of` use. |
| `items[].text` | string | The entry's name, from the movie's entry. |
| `items[].enabled` | boolean | From the movie's entry: false for a recipe the player lacks something for, an item that cannot be improved further, an ingredient or an enchantment that does not go with what is chosen. The page greys the row. |
| `items[].count` | number | From the movie's entry, where the game put one. The page adds it to the name when it is over 1. |
| `items[].picked` | boolean | At alchemy and enchanting: the entry is chosen. From the game's own list (`isSelected`, `selected`), not the movie's. |
| `items[].flag` | unsigned integer | At enchanting: the entry's filter flags (`EnchantConstructMenu::FilterFlag`): 1 a weapon to enchant, 2 a weapon to disenchant, 4 and 8 the same for armor, 16 a weapon's enchantment, 32 an armor's, 64 a soul gem. At `"recipes"`: `1 << ` the recipe's material (`ConstructibleObjectMenu::recipes[].filterFlag`, read as a number below 32 and as flags above), and only where the movie's entry has no `filterFlag` of its own. |
| `items[].effects` | array of strings | At alchemy: the names of the ingredient's effects the player has found (the `IngredientItem`'s `gamedata.knownEffectFlags`), none of those still unknown. |
| `items[].<other>` | any | Every other plain member of the movie's entry (text, number or boolean) is passed on under its own name, those of other mods included. The page reads `filterFlag` when there is no `flag`. |

`picked` and `flag` are left out when the game's own list is not as long as the movie's.

A list of recipes (two of 59 rows shown, two of eight materials):

```json
{"title":"Blacksmith Forge","kind":"recipes","craft":false,"buttons":["Craft","Exit","",""],"categories":[{"index":1,"text":"Hide","flag":2},{"index":3,"text":"Iron","flag":8}],"skill":{"name":"Smithing","level":42,"progress":0.35},"carry":{"weight":142.5,"max":300},"gold":2380,"items":[{"text":"Iron Dagger","enabled":true,"index":0,"flag":8},{"text":"Iron Sword","enabled":true,"index":1,"flag":8}]}
```

Alchemy, with two ingredients chosen that make something (two of 40 rows shown):

```json
{"title":"Alchemy Lab","kind":"alchemy","craft":true,"aux":"Clear","buttons":["Select","Exit","Clear","Craft"],"skill":{"name":"Alchemy","level":36,"progress":0.6},"carry":{"weight":88.4,"max":300},"gold":940,"items":[{"text":"Blue Mountain Flower","count":7,"enabled":true,"index":0,"picked":true,"effects":["Restore Health","Fortify Conjuration"]},{"text":"Wheat","count":5,"enabled":true,"index":1,"picked":true,"effects":["Restore Health"]}]}
```

Enchanting (two of 32 rows shown):

```json
{"title":"Arcane Enchanter","kind":"enchanting","craft":false,"buttons":["Select","Exit","Rename Item","Craft"],"categories":[{"index":0,"text":"Disenchant","flag":10},{"index":2,"text":"Item","flag":5},{"index":3,"text":"Enchantment","flag":48},{"index":4,"text":"Soul Gem","flag":64}],"items":[{"text":"Iron War Axe of Sparks","enabled":true,"filterFlag":2,"index":0,"picked":false,"flag":2},{"text":"Steel Dagger of Fear","enabled":true,"filterFlag":2,"index":1,"picked":false,"flag":2}]}
```

#### The card (`card`)

The game's item card for the selected entry. Sent in answer to every `select` of an entry the list has, after
`make` at alchemy and enchanting, after `slider`, `craft`, `aux` and `rename`, and when the game calls its
movie's `UpdateItemDisplay`.

| Field | Type | Meaning |
|---|---|---|
| `card` | object | Every plain member of the game's item card object, under the game's own names. Which members there are depends on the item. The page draws the ones it knows (`name`, `type`, `armor`, `damage`, `weight`, `value`, `effects`, `soulLVL`, `itemEffect0` to `itemEffect3`) on the card the item menus share, and nothing of the rest. |
| `of` | integer | The `index` of the entry it is the card of. The page drops a card that is not of its selected row. |

```json
{"card":{"name":"Banded Iron Armor","type":1,"armor":28,"weight":35,"value":200},"of":12}
```

#### What it needs (`needs`)

What the selected recipe needs. The game calls its movie's `UpdateIngredients` with it, a moment after it is
told the selection. Sent at `"recipes"`; whether the game calls it at alchemy or enchanting is not known.

| Field | Type | Meaning |
|---|---|---|
| `needs` | array of objects | Every plain member of each ingredient the game named. The page reads the three below. |
| `needs[].Name` | string | The ingredient. |
| `needs[].RequiredCount` | number | How many the recipe takes. |
| `needs[].PlayerCount` | number | How many the player has. The page reddens a row with fewer than required. |
| `of` | integer | The entry the game had been told is selected when it called. The page drops needs that are not of its selected row. |
| `needsTitle` | string | The game's heading for the list, when it gave one. The page shows it as it came, or "Needs". |

```json
{"needs":[{"Name":"Iron Ingot","RequiredCount":5,"PlayerCount":9},{"Name":"Corundum Ingot","RequiredCount":1,"PlayerCount":2},{"Name":"Leather Strips","RequiredCount":3,"PlayerCount":14}],"of":12,"needsTitle":"Requires"}
```

#### How strong (`slider`)

At enchanting the game asks how strong the chosen enchantment is to be (its movie's `ShowSlider`). The page
asks instead, holds Escape while it does, and answers with `slider|...`.

| Field | Type | Meaning |
|---|---|---|
| `slider.max` | number | The strongest it can be. |
| `slider.min` | number | The weakest. |
| `slider.value` | number | Where it stands. |
| `slider.step` | number | The game's snap interval. The page steps by it, or by 1 when it is 0. |

A value the game did not give as a number is 0.

```json
{"slider":{"max":17,"min":1,"value":17,"step":1}}
```

#### The game moved the strength (`sliderValue`)

The game set the slider itself (its movie's `SetSliderValue`). The page takes the value if it is asking.

```json
{"sliderValue":1}
```

#### A name (`name`)

At enchanting the game asks for the item's name (its movie's `EditItemName`), after `aux`. The page asks
instead, holds Escape while it does, and answers with `rename|...`.

| Field | Type | Meaning |
|---|---|---|
| `name.text` | string | The name to start from. |
| `name.max` | number | The most characters the game takes, or 0 when it gave none. |

```json
{"name":{"text":"Steel Sword","max":32}}
```

## Page to game

All but the first are on `menu`, and are heard only while the page is up and the open menu is one the page
covers. An index or a value that is not a number has the message ignored. Numbers are read as decimals
(`std::from_chars`), an index cut to a whole number.

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the shell with `show` if the menu is open.

### `menu`: `painted|<open>`

Sent two frames after each `show`, with the `open` of that show. The shell then lets the page be seen.

### `menu`: `items`

Asks for the list. Sent at every `show`. The plugin answers with the list, whether or not it has changed. The
first message of an open also has the plugin put its stand-ins in the game's movie.

```text
items
```

### `menu`: `select|<index>`

The page's selection moved, or a new list came: `<index>` is the entry's `index`, or -1 for none. Sent after
every list too, so the game is always told again.

```text
select|12
```

The plugin calls the movie's `SetSelectedItem` with the index, or with -1 when the list has no such entry, and
`ShowItem3D` with whether there is one: the game shows its 3D model. For an entry the list has, the plugin
sends the `card`, and the game answers its movie with what a recipe needs, which becomes `needs`.

### `menu`: `make|<index>`

The player pressed accept on an entry, or clicked it. Ignored when the list has no such entry.

```text
make|12
```

The plugin calls the movie's `ChooseItem`. What the game does follows from the workbench:

- A recipe, or an item to improve: the game asks whether to make or improve it in a message box of its own.
  The page stays drawn under the box, without the keys, and comes back with a new `show`, `state.selected` on the entry. When the
  player lacks what it takes, the game says so itself and there is no box.
- Alchemy: the ingredient is chosen, or let go. The plugin sends the list if it changed, and the card.
- Enchanting: an item, an enchantment or a soul gem is chosen, or let go; under Disenchant the game asks in a
  message box before it destroys the item. The plugin sends the list if it changed, and the card. A chosen
  enchantment may bring a `slider`.

### `menu`: `category|<index>`

At enchanting: the page is on another category. `<index>` is that category's `index` (0, 2, 3 or 4). Sent once
after the first list of a `show`, and at every turn of the categories. Never sent at `"recipes"` or alchemy:
there the categories are the page's own, and the game's list is not narrowed.

```text
category|2
```

The plugin keeps it for `state.category`, calls the movie's `SetSelectedCategory`, and sends the list if it
changed: what the game calls its buttons follows from the category.

### `menu`: `charge|<value>`

The player moved the strength while the page asks for it. `<value>` is the new strength.

```text
charge|16
```

The plugin calls the movie's `CalculateCharge`. Nothing is sent in answer.

### `menu`: `slider|<1 or 0>|<value>`

The page's answer to `slider`: 1 when the player settled the strength, 0 when they backed out (Escape, cancel,
the pad's B), then the value the slider stood at. Also sent with 0 when the page is taken down while it asks.

```text
slider|1|15
```

The plugin calls the movie's `SliderClose` with both, then sends the list if it changed, and the card.

### `menu`: `craft`

The player asks for what is chosen to be made: the R key, or the pad's X. The page sends it only while the
last list said `craft`, and the plugin ignores it unless the last list it sent said so.

```text
craft
```

The plugin calls the movie's `CraftButtonPress`, then sends the list if it changed, and the card. At alchemy
the potion is made. At enchanting the game asks in a message box of its own first.

### `menu`: `aux`

The player pressed the game's other button: the T key, or the pad's Y. The page sends it only while the last
list had `aux`, and the plugin ignores it unless the last list it sent had one.

```text
aux
```

The plugin calls the movie's `AuxButtonPress`, then sends the list if it changed, and the card. What the game
does is its own: the stand-in takes alchemy to let go of everything chosen, and enchanting to ask for the
item's name, which comes as `name`.

### `menu`: `rename|<1 or 0>|<name>`

The page's answer to `name`: 1 and the name as typed, or 0 and nothing when the player backed out. Everything
after the second bar is the name, bars included. Also sent as `rename|0|` when the page is taken down while it
asks.

```text
rename|1|Emberfang
```

The plugin calls the movie's `EndItemRename` with both, then sends the list if it changed, and the card.

### `menu`: `close`

The player pressed cancel while the page asks nothing. The plugin calls the movie's `CloseMenu`.

While the page asks for a strength or a name it holds Escape (`__escapecapture`): Escape and the pad's B then
come to the page as "back" and end the asking. Otherwise they end the menu in the host, and the plugin calls
`CloseMenu` just the same.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The engine builds the Crafting Menu at a workbench the page covers. | Resets `selected` and `category` to -1. The shell sends `show`. If the page has not mounted, the game's own menu opens. |
| The engine builds it at any other workbench. | Nothing: the game's own menu is shown. |
| The game calls its movie's `UpdateItemList` (something was made, an ingredient was chosen, the pack changed). | Runs the movie's own, then sends the list if it differs from the last one sent. |
| The game calls `UpdateItemDisplay` (what it shows of the selection changed). | Tells the game the page's selection again (`SetSelectedItem`, `ShowItem3D`) and sends the `card` anew. The movie's own is not run. |
| The game calls `UpdateIngredients`. | Runs the movie's own and sends `needs`. |
| The game calls `ShowSlider`. | Sends `slider`. The movie's own is not run. |
| The game calls `SetSliderValue`. | Sends `sliderValue`. The movie's own is not run. |
| The game calls `EditItemName`. | Sends `name`. The movie's own is not run. |
| The game opens a message box over the menu. | The page stays drawn under it, as the game's own menu does, and gives it the keys. Updates are dropped meanwhile. When the box closes the page comes back with a new `show`. |
| The game closes the menu. | The page goes. |
| The surface is switched off with the menu open. | The page goes and the game's own menu comes into view. |

The plugin plays no sound for this view: the workbench's sounds are the game's.

## Notes for phase 2

None of the data is captured: the fixture is invented, and everything below about what the game does is the
stand-in's guess unless the plugin's code says it.

- **The members of a list entry are guessed.** The plugin passes on whatever the movie's entries have. The
  page reads `text`, `enabled`, `count` and `filterFlag`, and the fixture sends just those. Whether the game
  sets `count` on a recipe that makes several, and on ingredients and soul gems, is not known.
- **The members of the item card are guessed**: `name`, `type` (the fixture uses 1 armor, 2 weapon, 3 misc, 5
  food, 6 potion, 8 ingredient, 12 soul gem, 15 enchantment), `armor`, `damage`, `weight`, `value`,
  `effects`, `soulLVL`, and `itemEffect0` to `itemEffect3` on an ingredient. The game's `effects` text
  probably carries `<font>` markup: only the `stress` scenario has that.
- **`needs` at alchemy and enchanting.** The stand-in sends none there.
- **The button names are guessed**: "Craft", "Improve", "Cook" for the first at a list of recipes; "Select",
  "Exit", "Clear", "Craft" at alchemy; "Select" or "Disenchant", "Exit", "Rename Item", "Craft" at
  enchanting. The game may give `$` names it has not translated: the `stress` scenarios do.
- **`needsTitle`** is "Requires" in the fixture. The real text is not known.
- **The message boxes and their words are guessed.** The stand-in asks before making ("Would you like to
  create X?"), improving ("Would you like to improve X?"), disenchanting, enchanting, and before leaving
  alchemy or enchanting with something chosen. The library has a callback for each of those, so each is
  likely a box; the words are invented. Whether alchemy asks before it mixes is not known: the stand-in mixes
  at once.
- **Leaving with something chosen.** In the game `close` calls `CloseMenu`, and the game may keep the menu
  open and ask first. The stage closes the menu before the stand-in hears of it, so the stand-in opens it
  again under the box: the page gets one `show` more than the game would send, while it is hidden.
- **What the game says when it will not make something** ("You lack the required items to create this.") is a
  line in the stage's log. The page is told nothing, as in the game.
- **When the game asks how strong.** The stand-in sends `slider` when an enchantment is chosen with an item
  and a soul gem already chosen, with `min` 1, `step` 1 and a `max` worked out from the soul and the skill.
  Backing out leaves the strength as it was. All of that is guessed.
- **`charge` has no answer.** The game works out the charge and answers its own movie, which the plugin does
  not listen to. The page cannot show the charge an enchantment will have.
- **What greys an entry.** The stand-in greys ingredients that share no effect with those chosen, takes three
  ingredients at most, and greys items and enchantments that do not go together (a weapon's with armor). The
  game's own rules may differ.
- **How many enchantments an item takes**, the name's 32 characters, the potion a mix makes and every number
  on a card are invented.
- **A forge's materials are not yet seen in the game** (written 2026-12-02, not built). The plugin reads the
  movie's category list where TidyUI's movie (built on the game's) keeps it: `CategoryList._CategoriesList`
  (or `CategoriesList`) `.entryList`, each `{ text, flag }`, and each entry of the game's list with a
  `filterFlag` that shares a bit with its category. Whether the game's own movie keeps it there, whether its
  names are translated or `$` keys, and whether `ConstructibleObjectMenu::recipes[].filterFlag` is the
  material's number or its flag, are not known: the plugin logs both sources (`[crafting] materials:`) on
  each list the page asks for. A wrong reading gives wrong names or counts in the column, nothing worse.
- **The material names past Daedric are guessed.** 16 is jewelry; what the game files under 17 to 25 (its
  `GenericCraftableKeyword` slots) is not known: the plugin and the stand-in call 17 "Misc" and the rest
  "Other". They are used only where the game's own names are missing.
- **Whether a smelter, a tanning rack or a cooking pot names a skill** (`usesSkill`) is not known: the
  stand-in has them train none.
- **The stand-in's events**: `itemAdded` adds to the pack and has the game list again (a list is sent
  unasked), `skillUp` has the game show the selection anew (the card and the needs again), `strength` has
  the game move the strength it is asking for (`sliderValue`).
- **The 3D model and the sounds** are lines in the stage's log.
- **When `show` comes.** In the game it comes on another thread, well after `ready`, and the harness's
  bridge hands the game what a page sends after the page's call has returned for the same reason. The page relies on it: shown, it
  asks for its list with what `connectMenu` returns, and would throw if `show` came inside that call.
- **What the page does on its own.** None of this is the game's, and none of it changes a message:
  - **The workbench's icon and its heading** come from the `title`'s English words (forge, smelter, tanning,
    cook, grind, workbench, alchem, enchant). A title with none of them gets the icon of its `kind`, and no
    title at all is called "Workbench", "Alchemy" or "Enchanting".
  - **A row's icon** comes from English words in the entry's `text` (sword, bow, helmet, boots, ingot and so
    on). An entry with none of them, and every entry in a game in another language, gets the workbench's
    icon. At alchemy every row is an ingredient; at enchanting a row with no such word gets the icon of its
    `flag` (weapon, apparel, enchantment, soul gem). The game should send what a thing is: until it does,
    this is a guess from a name.
  - **The card's heading word** ("Weapon", "Apparel", "Potion") comes from the card's `type`, with the
    numbers the fixture uses. A card with no `type` keeps the word of the last card that had one.
  - **The column of categories** at the left of the list: enchanting's four; at a forge "All" and the
    materials in `categories`; at alchemy "All ingredients" and each effect in any entry's `effects`, A to
    Z. Each has how many entries it holds. With fewer than two of its own there is no column. Left and
    right (A and D, the shoulders) and a click turn them. At a forge and a lab the page narrows the list
    itself and remembers the category for that workbench until the game quits.
  - **The heading over the list** names the category and how it is sorted, and over the right the column's
    word: "Makes" at a list of recipes, "Quality" at a grindstone or a workbench.
  - **Sorting.** "A to Z", or "Usable first" (`enabled` entries first, each A to Z). Enchanting defaults to
    "Usable first" so eligible items to disenchant, eligible items to enchant and eligible enchantments sort
    before ineligible ones; other kinds default to "A to Z". C, the pad's left stick button, the Sort hint or
    a click on the heading changes it; the selected entry stays selected. Remembered for each kind of crafting
    until the game quits.
  - **The task** over the card, in the page's own words for the workbench ("Choose an ore to smelt"), and
    at enchanting for the category.
  - **Quality.** At a grindstone or a workbench a name's "(Fine)" to "(Legendary)" is drawn as one to six
    marks after the name, and left off the name in the list. The card keeps the game's whole name.
  - **What a recipe needs** stands as "5 Iron Ingot, 9 carried": a tick where `PlayerCount` is at least
    `RequiredCount`, a cross and red where it is not, and over them "2 short", or how many times what is
    carried is enough ("Enough for one", "Enough for 4"). More than six stand two abreast. More than twelve
    are cut to twelve, the short ones first, with "and 16 more" under them.
  - **What is chosen** stands on a plate under the card, and in the list is marked as a worn item is (a
    check and a gold edge). At alchemy the plate has three places, the third "if you like", and says "1 of
    3" until the game says it can craft; a click on a chosen ingredient lets it go (`make|<index>`). At
    enchanting each category but "Disenchant" has a part with what is `picked` in it. "Ready" shows while
    `craft` is true. A click on a part turns to its category (`category|<index>`).
  - **The foot** has the `skill`, its level, a bar toward the next and the next level; then `carry` (red when
    over the most) and `gold`. Each is left out when the list does not have it.
  - **The name given** is shown in the item's part once the page has sent `rename|1|<name>`, until that
    entry is no longer `picked`. The game is not asked: if it refuses the name, the page still shows it.
  - **The strength and the name are asked in dialogs.** The strength has a slider the mouse can set
    (`charge|<value>` for each new value) and "Settle" and "Back" buttons; the name has a text field and
    "Name it" and "Back". While either is up nothing else is sent.
  - **The mouse.** Moving over a row selects it, a click sends `make`, the wheel scrolls three rows, and the
    hints at the foot are buttons for what they name.
  - **A count** shows after the name as "(6)", and only when it is more than one. At a list of recipes it is
    what one making gives, and shows at the right as "×24".
- **What the page does with unkind data** (seen in the `stress` scenarios):
  - An entry with no `text`, or only spaces, sorts first and is called "Unnamed", in the list and on its card.
  - A `needsTitle` that starts with `$` is shown as it came ("$REQUIRES"). Button names that start with `$`
    are replaced by the page's own words ("Make", "Choose", "Craft", "Other").
  - A long `title` is cut at two lines. A long name in the list, in a need or in a part is cut with an
    ellipsis.
  - Markup in a card's `effects` is read by the page, never handed to the browser: a `<font>` tag that holds
    a number alone becomes the page's own emphasis, and every other tag is dropped. A long text is cut and
    fades out.
  - A recipe with no card and no needs shows a card with its name alone, and no plate under it.
  - A count too long for its need ("4,294,967,295 carried") takes half the line and is cut.
  - A `skill` with no name or no number for its level, a `carry` without both numbers, and a `gold` that is
    not a number are left out of the foot.
  - When the card and the plate under it are taller than the screen, the card gives way and its text is cut.
