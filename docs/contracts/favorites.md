# Favorites: message contract

The favorites menu is the view `favorites`, drawn by the page `web/packages/favorites`. It stands in front of
the engine's `FavoritesMenu`: the player's favorites three abreast under tabs (All, Gear, Aid, Magic), the
eight hotkeys, and eight groups of the plugin's own, each a set of favorites used as one. It is a menu-shell page
(`src/core/MenuShell.h`) with the pad as actions: the page needs a button of its own for the groups (X),
another to use a group (Y), the shoulders for the tabs and the triggers to page. The game's own movie stays
open under the page, unseen. The plugin reads the favorites from the list the game filled in that movie, and
uses a favorite or sets a hotkey through the game's own menu, which it tells which favorite is selected. The
groups are the plugin's: kept with the save game, and used from the page or, during play, with a key of the
settings. Until the page has mounted, the game's own menu opens. Not on VR.

Plugin: `src/surfaces/favorites/Favorites.cpp`, with `Groups.h` (the groups) and `GroupUse.cpp` (using one).
Stand-in: `web/packages/harness/src/menus/favorites.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `show`

Sent by the menu shell each time the page comes up: as the menu opens, and again after a message box of the
game's has closed over it.

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | The keyboard keys bound to each menu action: `up`, `down`, `left`, `right`, `accept`, `cancel`, each an array of key names. |
| `state` | object | The keys the page needs besides the menu's own, below. |

`state`:

| Field | Type | Meaning |
|---|---|---|
| `closeKeys` | array of strings | The keys of the game's Favorites control during play, as key names (`"KeyQ"`). The key that opened the menu closes it: the page sends `close` at one of these. |
| `hotkeys` | array of 8 arrays of strings | The keys of the game's eight hotkey controls (`hotkey1` to `hotkey8`), in order, each an array of key names. Over a favorite, one of these puts it on that hotkey. While the page asks for a group, they name the eight groups. |

`state` is `{}` when the game's control names cannot be read. The page then has no close key but cancel, and
no hotkeys. Nothing in `state` says where the page was: the page itself keeps, until the game quits, the tab
it was left on and the favorite and scroll under each tab (`web/packages/ui/src/memory.js`), and comes back to
them at every `show`. The first time it starts on the All tab, on its first row. Typing narrows the favorites
under any tab to those whose name holds what was typed (`web/packages/ui/src/filter.svelte.js`, as in
`items-shared.md`); nothing of it is sent.

```json
{"open":1,"keys":{"up":["KeyW"],"down":["KeyS"],"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"closeKeys":["KeyQ"],"hotkeys":[["Digit1"],["Digit2"],["Digit3"],["Digit4"],["Digit5"],["Digit6"],["Digit7"],["Digit8"]]}}
```

### `update`

There is one message on `update`: all the page lists. Sent in answer to `favorites`, `group` and `groupset`,
and never unasked. Dropped while the page is not up.

| Field | Type | Meaning |
|---|---|---|
| `favorites` | array of objects | One for each entry of the movie's `ItemList.entryList`, in the game's order. Empty when the menu is not open or its movie has no such list. |
| `favorites[].index` | unsigned integer | The game's number for the favorite: the entry's own `index`, or its place in the list when it has none. This is what `use`, `hotkey` and `group` take, and what `sets[].main` and `sets[].off` name. It changes when a favorite before it leaves the list. |
| `favorites[].text` | string | Its name, as the game wrote it for its own movie. Empty when the entry has none. |
| `favorites[].equipState` | number | How it is in use: 0 not, 1 worn or in use, 2 in the left hand, 3 in the right hand, 4 in both. 0 when the entry has none. |
| `favorites[].hotkey` | number | The hotkey it is on, 0 to 7 for the keys 1 to 8, or -1. |
| `favorites[].kind` | string | The tab it is listed under: `"gear"` (a weapon, armor, ammunition, a light), `"aid"` (a potion, food or poison, an ingredient), `"magic"` (a spell, a scroll, a shout), or `""` for anything else, which is under All only. From the game's own list of the favorites, by `index`. |
| `favorites[].groups` | array of unsigned integers | The groups it is in, 0 to 7, lowest first. Empty for none. |
| `favorites[].type` | unsigned integer | Sent since 2026-11-22, not yet seen in the game. The game's number for the favorite's form type (`RE::FormType`), as the item menus' lists have it: 41 a weapon, 26 armor, 42 ammunition, 31 a light, 46 a potion, food or a poison, 30 an ingredient, 22 a spell, 23 a scroll, 119 a shout. The plugin reads the form type already, to say `kind`. With it the page gives a favorite the icon and the word of what it is; without it, those of its tab. |
| `favorites[].tint` | string | Sent since 2026-11-28, not yet seen in the game. `"enchanted"` (an enchanted weapon or piece of armor: its name is blue) or `"consumable"` (a potion or a poison, a scroll, or a book that teaches a skill or a spell: green), from `HudArt::Tint`. Left out for the rest. |
| `favorites[].stolen` | boolean | Sent since 2026-11-28, not yet seen in the game. It belongs to someone other than the player: its owner, on the item itself, is not the player or a faction of theirs (`HudArt::Stolen`), as the game's card says stolen. The page marks it after its name and draws the name in the theme's red, over `tint`. False for a spell or a shout. |
| `sets` | array of 8 objects | How each of the eight groups is used, in order. Empty when the menu is not open. |
| `sets[].unequipArmor` | boolean | Using the group takes off the armor the player wears that the group has no piece for. |
| `sets[].unequipHands` | boolean | Using the group empties both hands first. |
| `sets[].main` | integer | The `index` of the favorite that is the group's main hand (the right), or -1. |
| `sets[].off` | integer | The `index` of the favorite that is the group's off hand (the left), or -1. |
| `full` | unsigned integer | Present only in the answer to a `group` that could not add the favorite: the group, 0 to 7, has its 32 already. |

Two of 27 favorites, with all eight sets:

```json
{"favorites":[{"index":0,"text":"Banded Iron Shield","equipState":1,"hotkey":-1,"kind":"gear","groups":[0]},{"index":21,"text":"Steel Sword","equipState":3,"hotkey":0,"kind":"gear","groups":[0]}],"sets":[{"unequipArmor":false,"unequipHands":true,"main":21,"off":0},{"unequipArmor":false,"unequipHands":true,"main":-1,"off":-1},{"unequipArmor":false,"unequipHands":true,"main":-1,"off":6},{"unequipArmor":false,"unequipHands":false,"main":-1,"off":-1},{"unequipArmor":false,"unequipHands":false,"main":-1,"off":-1},{"unequipArmor":false,"unequipHands":false,"main":-1,"off":-1},{"unequipArmor":false,"unequipHands":false,"main":-1,"off":-1},{"unequipArmor":false,"unequipHands":false,"main":-1,"off":-1}]}
```

The answer to a `group` for a group that is full is the same message with one member more, `"full":0` for
the first group. The page then says "Group I is full." until the next key.

## Page to game

All but the first are on `menu`, and are heard only while the page is up. Numbers are whole and not negative
(`std::from_chars` into an unsigned integer). A message whose number cannot be read is ignored.

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the shell with `show` if the menu is open.

### `menu`: `painted|<open>`

Sent two frames after each `show`, with the `open` of that show. The shell then lets the page be seen.

### `menu`: `favorites`

Asks for the list. Sent at every `show`, and 60 ms and again 300 ms after each `use`, `hotkey` and `usegroup`:
the game acts on those in its own time and the plugin says nothing when it has. The plugin answers with
`update`.

```text
favorites
```

### `menu`: `use|<index>`

The player pressed accept on a favorite. `<index>` is its `index`.

```text
use|21
```

The plugin has the game's menu act as if that favorite were selected in it (the movie is given a
`selectedIndex` that answers with the index, and the movie's `ItemSelect` is called): the game equips it, or
takes it off if it is on, or the player drinks or eats it. Nothing is sent in answer. The game may ask in a
message box first (a poison): the page steps aside and comes back with a new `show`.

### `menu`: `hotkey|<index>|<key>`

The player pressed one of the eight hotkeys over a favorite. `<key>` is 0 to 7 for the keys 1 to 8.

```text
hotkey|21|0
```

The plugin gives the game's menu a press and a release of that hotkey control, with the favorite selected as
for `use`: the game puts the favorite on the key, or takes it off the key it is on. A key over 7 is ignored.
Nothing is sent in answer.

### `menu`: `group|<index>|<group>`

The player put a favorite in a group, or took it out. `<group>` is 0 to 7. Sent when the player answers the
page's "which group" (the group key, F or the pad's X, over a favorite, then a hotkey or accept on the group),
and at once when the group key is pressed over a favorite under a group's own tab.

```text
group|21|1
```

The plugin puts the favorite in the group, or takes it out when it is in. One taken out is no longer the
group's main or off hand. A group takes 32. The plugin answers with `update`, with `full` when the group could
take no more. Ignored when the game has no favorite of that index.

### `menu`: `groupset|<group>|<what>`

The player pressed accept on one of the three settings under a group's tab that say how the group is used.

| `<what>` | The setting | What the plugin does |
|---|---|---|
| 0 | Take off other armor | Turns `unequipArmor` on or off. |
| 1 | Empty both hands first | Turns `unequipHands` on or off. |
| 2 | Set hands from what you hold | Makes what the player holds now the group's main hand (right) and off hand (left), as far as those are favorites of the group. A hand holding anything else leaves that hand to the order the favorites were added in. A two-handed weapon is the main hand only. |

```text
groupset|0|2
```

The plugin answers with `update`. Any other `<what>` is ignored.

### `menu`: `usegroup|<group>`

The player asks for all of a group at once: the R key, or the pad's Y, under the group's tab, when the group
has a favorite.

```text
usegroup|0
```

The plugin equips every favorite of the group as far as hands, voice and body have room: the off hand first,
then the main hand, then the rest in the order they were put in. With `unequipHands` both hands are emptied
first. With `unequipArmor` the armor the player wears in places the group has no piece for comes off after. A
potion or food is taken, a poison goes on last. A favorite of the group that the player no longer has as a
favorite is taken out of the group. Nothing is sent in answer.

### `menu`: `close`

The player pressed cancel, or one of `closeKeys`, while the page asks nothing. The plugin asks the game to
hide the Favorites menu.

While the page asks which group, it holds Escape (`__escapecapture`): Escape and the pad's B then come to the
page as "back" and end the asking. Otherwise they end the menu in the host, and the plugin hides the game's
menu just the same.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The Favorites menu opens. | Sends `show`. If the page has not mounted, the game's own menu opens instead. |
| The game equips, takes off or uses up a favorite (after `use` or `usegroup`, or by itself). | Nothing. The page hears of it when it next asks with `favorites`. |
| The game puts a favorite on a hotkey, or takes it off (after `hotkey`). | Nothing, likewise. |
| A favorite leaves the list (the last potion drunk). | Nothing. The favorites after it have new numbers, which the page learns with its next `favorites`. |
| The game opens a message box over the menu. | The page steps aside for it. When the box closes the page comes back with a new `show`. |
| The player presses a group's key during play (settings `groupKey1` to `groupKey8`; F1 to F4 at first, the rest none). | Uses the group, as for `usegroup`. Only while nothing is paused, no menu or page has the keys and nothing is being typed. The menu has no part in it. |
| The game saves. | Writes the groups and their options to the co-save. |
| A save is loaded. | Reads them. A favorite of a plugin that is gone is left out. |
| A new game starts, or a load begins. | Empties every group. |
| The game closes the menu. | The page goes. |
| The surface is switched off with the menu open. | The page goes and the game's own menu comes into view. |

Nothing is sent to the page unasked but `show` and `theme`. The plugin plays no sound for this view.

## Notes for phase 2

None of the data is captured: the fixture is invented, and everything below about what the game does is the
stand-in's guess unless the plugin's code says it.

- **What the game writes in `text` is guessed.** The stand-in takes the game to put the count in the name
  (`"Steel Arrow (87)"`), since the plugin sends no count of its own. One capture of an `update` settles it.
- **`equipState` and `hotkey` are decimals in the plugin** (the movie's numbers, passed on). Its JSON may
  write `3.0` where the stand-in writes `3`. The page does not care.
- **The key names in `state` are guessed**: `"KeyQ"` for the Favorites control and `"Digit1"` to `"Digit8"`
  for the hotkeys. Whether a pad button can appear among them is not known.
- **What `use` does to each kind of favorite is guessed** (the movie's `ItemSelect`): a weapon or a scroll to
  the right hand, a light to the left, a spell to the right hand or to both when it is already in the other,
  a power or shout to the voice, armor on, and all of them off again when they are on; a potion or food is
  taken and its count goes down, and the last one leaves the list.
- **The poison's message box is guessed**: "Do you wish to poison your X?", Yes or No, and a line in the HUD
  when no weapon is drawn. In the stand-in it is the stage's plain box.
- **What a hotkey press does is guessed**: on that key and off any other favorite that had it, or off when
  it is already on it.
- **How soon the game has acted.** The page asks again 60 ms and 300 ms after `use`, `hotkey` and
  `usegroup`. The stand-in acts a turn later, or after the scenario's `delay` (150 ms in `stress`: the first
  asking then shows the list as it was, the second the change). If the game can take longer than 300 ms, the
  page shows the old list until something else asks.
- **The list goes stale.** The plugin sends nothing when the favorites change under the page. A favorite
  that leaves the list moves the numbers of those after it, and until the next `favorites` the page's rows
  carry the old ones: `use|<index>` then uses another favorite. The stand-in's `favoriteGone` event shows
  it, and `tests/favorites.spec.js` has a test of it.
- **Where the page was is not kept.** `state` has no selection and no tab, so after a message box (a poison)
  the page is back on the All tab's first row.
- **Using a group.** The stand-in follows `GroupUse.cpp` step by step, but knows only the favorites: with
  `unequipArmor` it takes off the favorite pieces of armor, where the game takes off everything the player
  wears. What the player holds for `groupset|<group>|2` is likewise one of the favorites or nothing.
- **Not imitated at all**: the group keys during play (the harness has no play), the co-save, and a
  favorite of a group whose plugin is gone.
- **The stand-in's events**: `handsEmptied` empties the player's hands and `favoriteGone` takes the first
  favorite out of the pack. Neither tells the page, as the plugin would not.
- **When `show` comes.** In the game it comes on another thread, well after `ready`, and the harness's
  bridge hands the game what a page sends after the page's call has returned for the same reason. The page relies on it: shown, it
  asks for its list with what `connectMenu` returns, and would throw if `show` came inside that call.
- **The stand-in sends the wanted `type` only in a scenario that asks** (`"wanted": true`, the `told`
  scenario). Every other scenario is the plugin as it is.
- **What the page does on its own.** None of this is the game's, and none of it changes a message:
  - The favorites stand three abreast, in the game's order along the rows. Twelve rows show at once, and a
    longer list scrolls with a bar. Every favorite of the tab is drawn, in view or not: 220 in `stress`.
  - Left and right step along a row and on into the next; up and down step a row, and come round from the
    top and the foot, but not for a held key. PageUp, PageDown and the triggers move a window of rows.
  - The tabs turn with Z and C, which are the page's own keys as F and R are, with the shoulders and with
    the mouse. Left and right no longer turn them. A player who has bound Z or C to one of the menu's
    actions gets both.
  - The groups are written I to VIII, so that a group is not taken for a hotkey. A group's tab says how many
    favorites it has. A favorite carries the marks of its groups, but under a group's tab not that group's.
  - Under a group's tab its three settings stand in a row below the favorites, always in view: down from
    the last row goes to them, and up from the first.
  - Along the foot of the plate, the eight hotkeys and what is on each. A click on one selects that
    favorite, under All when the tab up does not show it. The pad sees the strip too, though it sets none.
  - "Which group" is a box over the menu: the eight groups, each with how many it has, or "In it".
  - A favorite with no name is "Unnamed". Spaces before and after a name are not drawn.
  - The page's own words are English: the tabs, "Gear", "Aid", "Magic" and "Weapon", "Apparel" and the
    like under a name, "In use" and the hands, "Free", the settings, and the hints.
- **What the page does with unkind data** (seen in the `stress` and `empty` scenarios):
  - Markup and `&amp;` in a name are drawn as written, and so is a `$` name the game did not translate.
  - A long name is cut with an ellipsis, in the list and shorter still in the strip of hotkeys.
  - A favorite in many groups has a mark for each, and its name is cut the shorter for them.
  - With `state` `{}` there is no "Hotkey" hint. The strip still shows the eight keys, as 1 to 8.
