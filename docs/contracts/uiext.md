# UIExtensions menus: message contract

The view `uiext`, drawn by the page `web/packages/uiext`. It stands in front of SKSE's `CustomMenu` when the movie
in it is one of UIExtensions' list, text entry or wheel movies (`docs/design/07-uiextensions.md`). It is a
menu-shell page (`src/core/MenuShell.h`) with the pad typed as keys, as the message box is: the d-pad and the left
stick are the arrows, A is Enter, B is Escape. Like the message box, it opens over other menus (Lodestar's MCM, its
character menu): their pages step aside as it opens and come back when it closes. The movie stays open and unseen
under the page; the plugin answers for it.

Plugin: `src/surfaces/uiext/`.
Stand-in: `web/packages/harness/src/menus/uiext.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

### `show`

Sent by the menu shell each time the page comes up.

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | As in the message box contract: `up`, `down`, `left`, `right`, `accept`, `cancel`, each an array of key names. |
| `state` | object | The menu, below. |

`state`, common fields:

| Field | Type | Meaning |
|---|---|---|
| `kind` | string | `"list"`, `"text"` or `"wheel"`. |
| `serial` | unsigned integer | Changes with each `show` and `update`. The page sends it back with its answer. |

`state` is `{ "serial": n }` alone when no menu waits (the page then draws nothing).

#### `kind: "list"`

| Field | Type | Meaning |
|---|---|---|
| `entries` | array | Every entry the mod sent, in the order sent. Each is `{ "id", "parent", "callback", "text" }`: `id`, `parent` and `callback` are integers as the mod wrote them, `text` the entry's text, translated by the plugin when it is a `$` key. Entries whose text was empty are left out, as the movie left them out. |
| `sort` | boolean | The mod asked for sorting (`LM_SetSortingEnabled`). The page then sorts each level by text. |

The list is a tree. The top level is the entries whose `parent` is -1. An entry's children are the entries whose
`parent` is its `id`. Choosing an entry with at least one child opens its children in its place (the movie looked at
the children, not at the mod's `hasChildren` flag, which is not sent). Ids are the mod's and may repeat: the page
answers with an entry's place in `entries`, never its id.

```json
{"kind":"list","serial":1,"sort":false,"entries":[{"id":0,"parent":-1,"callback":-1,"text":"Clear"},{"id":1,"parent":-1,"callback":-1,"text":"Rain"}]}
```

#### `kind: "text"`

| Field | Type | Meaning |
|---|---|---|
| `text` | string | The text the field starts with (`setTextEntryMenuText`). May be empty. |

#### `kind: "wheel"`

| Field | Type | Meaning |
|---|---|---|
| `options` | array of 8 | One per place, in the mod's order (places 0 to 7; where each sits on the wheel is the movie's layout, `build/uiext-survey/as/wheelmenu.as.txt`). Each is `{ "text", "label", "icon", "iconColor", "textColor", "enabled" }`: `text` the option's name (a trailing space dropped, as the movie did), `label` the longer text the movie showed for the highlighted option, `icon` an icon name (often empty), the colours as `0xRRGGBB` integers, `enabled` false for a place that cannot be chosen. A place with empty `text` and `enabled` false is empty. |
| `selected` | integer | The place to highlight first (`setWheelSelection`), -1 for none. The page moves it to the nearest enabled place. |
| `form` | object or null | What the mod passed with the wheel: `{ "name", "actors": [{ "name", "health", "magicka", "stamina" }] }`, the bars as fractions from 0 to 1. A form list gives its actors and the name "$Group" translated. Null when the mod passed none. |

### `update`

More data came for the menu that is up (a mod may send entries in several calls). The same fields as `state`,
with a new `serial`. The page keeps the highlighted entry when it is still there.

## Page to game

### `core`: `ready`

### `menu`: `painted|<open>`

As in the message box contract.

### `menu`: `list|<serial>|<place>`

The player chose an entry with no children: `<place>` is its place in `entries`. `-1` when the player backed out of
the top level. The plugin sends the movie's mod events: `UIListMenu_SelectItemText` (text, callback) and
`UIListMenu_SelectItem` (id as a string, callback), or `""`/-1 and `"-1"`/-1 for -1; then `UIListMenu_CloseMenu`;
then closes `CustomMenu`.

### `menu`: `text|<serial>|<accepted>|<text>`

`<accepted>` is `1` for Accept (only sent with some text) and `0` for Cancel. `<text>` is everything after the third
`|`, and may hold `|`. The plugin sends `UITextEntryMenu_TextChanged` with the text (or `""` on Cancel), then
`UITextEntryMenu_CloseMenu`, then closes `CustomMenu`.

### `menu`: `wheelfocus|<serial>|<place>`

The highlight moved to `<place>`. The plugin sends `UIWheelMenu_SetOption` (place), as the movie did.

### `menu`: `wheel|<serial>|<place>`

The player chose an enabled place, or `-1` when the player backed out. The plugin sends `UIWheelMenu_CloseMenu`,
then `UIWheelMenu_ChooseOption` (place), then closes `CustomMenu`.

An answer whose serial is not the latest is ignored. Only the first answer for a serial is taken; the page dims
until the menu goes.

### `__escapecapture`: `1`

To the host. The page holds Escape from its first show: Escape and the pad's B come to it as `back`. In a list,
back goes up one level, and from the top answers -1. In the text entry it is Cancel. In the wheel it answers -1.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| `CustomMenu` opens with UIExtensions' list, text entry or wheel movie, and the surface is on. | The pages under it step aside; the shell sends `show` once the mod's data has come (one frame with no call after the movie's `_LoadMenu`). |
| `CustomMenu` opens with any other movie. | Nothing. |
| The mod calls the movie's data functions again while the page is up. | `update`. |
| The mod closes `CustomMenu` itself (AddItemMenu and Poser Hotkeys can). | The page goes; nothing is answered. |
| The surface is switched off with the menu up. | The page goes and the movie comes into view. |

The plugin plays the menu sounds the movies played: focus on a move, OK on a choice.

## Notes for phase 2

- The text entry movie turned the game's text input on as it loaded (`skse.AllowTextInput(true)`) and off as it
  answered. The plugin answers in its place, so it turns it off itself.
- Fixtures for the stand-in come from the surveyed mods (`build/uiext-survey/psc/`): Weather Changer's weather list,
  The New Gentleman's size list (`$TNG_...` keys translated), Poser Hotkeys' paged list with its own Back, Next page
  and Search entries, a tree with children, A Horse's Life's wheel (names and labels, no icons), and CBBE's preset
  name (empty start text).
- **The page and its stand-in (built 2026-11-26).** The stand-in takes a scenario as the mod's calls to the movie
  (`LM_AddTreeEntries` strings, the `setWheel*` arrays) and does with them what `Model.cpp` does: empty texts left
  out, numbers that cannot be read taken as 0, one trailing space dropped from wheel values, `$` keys translated in
  entries and in the wheel's text and label, `selected` -1 until the mod sets it. An answer can lead to the next
  menu the mod's script opens (Poser Hotkeys' Next page and Search), so the serial goes on from show to show.
- **What the page does on its own.** None of it changes a message:
  - **List.** A row's text is drawn without the spaces round it (Weather Changer starts every weather with one); an
    entry of spaces alone is an empty row that can still be chosen. Each row with children shows how many and opens
    them; right opens too, left goes up a level. Up from the first row goes round to the last, as in every Lodestar
    list. The list is as tall as the tree's longest level (nine rows at most), so the plate stands still going down
    and up. A text too long for its row is written out whole under the list while it is chosen. The heading is
    "Choose one" at the top, and under it the opened entry's name, with the way down above it.
  - **Filter.** Lodestar's list filter (Space or a click starts it, Enter ends the typing, Escape clears it before
    it backs out) narrows the level that is open; going up or down a level clears it. The chosen row of each level
    is remembered until the game quits, by the list's top level: the same list opened again is found as it was
    left.
  - **Text entry.** The field is the shared `TextEntry.svelte`. A start text is selected, so the first key typed
    replaces it. Tab cancels as Escape does. Accept is greyed out, and Enter does nothing, while the field is empty.
  - **Wheel.** The places stand where the movie put them (two arcs of four, open at the top and the foot). Up and
    down move along the arc the highlight is on, and stop at its end; left and right cross to the other arc at the
    same height, or the nearest enabled place there. A stick pushed on a diagonal types both arrows, which move a
    step each: with the pad typed as keys the page never has the stick's angle, so it cannot point straight at a
    place. The mouse does point: the slice of the ring under it, a socket or a name. A disabled place is passed by
    and cannot be clicked. The first highlight is not sent as `wheelfocus` (the plugin would play the focus sound
    as the menu opens); only moves are.
  - **Wheel text.** Each place shows its `text` (its `label` when it has no text); the hub shows the highlighted
    one's text and, under it, its label when that says more. A mod's `textColor` is drawn for an enabled place
    unless it is white or too dark to read (a greyed-out name is the page's own dim). `iconColor` is not used: an
    icon name the page knows (by words such as sword, potion, horse, follow, trade) is drawn as Lodestar's painted
    icon, and an unknown one as the socket's diamond.
  - **Form.** An actor stands on a plate beside the wheel with its three bars and their percentages; a group shows
    each actor with three slim bars, six at most and how many more.

# The Papyrus mods' CustomMenu screens (added 2026-11-27)

The same view, the same shell and the same rules as above, for eight more movies that mods open in `CustomMenu`
(`docs/design/13-custom-menus.md` has what each does and why the pages are as they are). The movie stays open and unseen;
the plugin answers for it with the movie's own mod events. Everything under "Game to page" and "Page to game" above
holds for these too, with the additions below. The state's `kind` is one of `list`, `text`, `wheel` (above) or `squad`,
`items`, `traits`, `homeowner`, `mortgage`.

## Which movie is which

| `kind` | Mod | Movie (file), root | The mod's calls the plugin stands in for |
|---|---|---|---|
| `squad` | Swiftly Order Squad | `mfc_menu`, `_root.QuickFollowerMenu_mc` | `getFollowersFromString(all, switchedOff)` |
| `items` | Streamlined Fishing | `quickitemmenu`, `_root.MenuHolder.Menu_mc` | `PushEntry(text, localId, modName, equip)`, `SetSenderID(formId)`, `Ready()` |
| `traits` | B612 / Biggie Traits | `b612_traitsmenut`, `_root.Traits_mc` | `addItem(title, description, image)`, `setMaxSelection(n)`, `setMinSelection(n)`, `render()` |
| `homeowner` | Biggie Traits | `homeowner`, `_root.Menu_mc` | `setData("\|price,weekly\|...")` (`setupButtons(visitKey, purchaseKey)` is left to the movie) |
| `mortgage` | Biggie Traits | `HomeownerPapers`, `_root.Menu_mc` | `setData(installments, installmentAmount, totalDebt, amountPaid, remaining, payKey, exitKey)` (`payKey` 0: no Pay) |
| `list` | UILib 1 | `uilib/uilib_1_listmenu`, `_root.listDialog` | `initListData(options...)`, `initListParams(title, startIndex, defaultIndex)` |
| `text` | UILib 1 | `uilib/uilib_1_textinputmenu`, `_root.textInputDialog` | `initData(title, initialText)` |
| `altstart` | Alternate Perspective | `AlternatePerspectiveMenu`, `_root.main` | `openMenu(files...)` (also scans `Data/SKSE/AlternatePerspective/*.json` on open so SkyUI-less installs never hang) |

A movie is found by its root and one of those functions, else by its file name (`homeowner` and `HomeownerPapers` only by
file name, because `_root.Menu_mc` is not theirs alone). The data is complete a frame after the mod's last call, as before;
for `traits` and `items`, whose mods send dozens of calls over several frames and end with `render` and `Ready`, not before
that call (or three seconds, shown as it is).

## Game to page: new fields and kinds

### `kind: "list"` and `"text"` from UILib 1

The same state as above, with:

| Field | Type | Meaning |
|---|---|---|
| `title` | string | List and text. The mod's title (`initListParams`, `initData`), translated when it is a `$` key. Absent for UIExtensions'. |
| `start` | integer | List. The place to highlight first (`startIndex`), -1 for none. Absent for UIExtensions'. |
| `default` | integer | List. The place of the default entry (`defaultIndex`), -1 for none. The page marks it. Absent for UIExtensions'. |
| `empty` | boolean | Text. True when Accept is allowed with no text (UILib's). Absent (false) for UIExtensions'. |

A UILib list is flat: every entry has `parent` -1, `id` its place, `callback` -1, and `sort` is false. Entries after the
first empty one or `None` are left out, as the movie left them.

```json
{"kind":"list","serial":1,"sort":false,"title":"Choose a mode","start":1,"default":0,"entries":[{"id":0,"parent":-1,"callback":-1,"text":"Standard"},{"id":1,"parent":-1,"callback":-1,"text":"Gentle"}]}
```

### `kind: "squad"`

| Field | Type | Meaning |
|---|---|---|
| `followers` | array | The followers in the order the mod sent them (the movie shows 11 at most; the page shows all): `{ "name", "enabled" }`. `enabled` is false for one the player switched off. |

```json
{"kind":"squad","serial":1,"followers":[{"name":"Lydia","enabled":true},{"name":"Serana","enabled":false}]}
```

### `kind: "items"`

| Field | Type | Meaning |
|---|---|---|
| `items` | array | `{ "text", "equip" }` in the order the mod sent them; the page sorts by text, as the movie did. `equip`: 0 none, 1 worn, 2 left hand, 3 right hand, 4 both hands. |

```json
{"kind":"items","serial":1,"items":[{"text":"Fishing Rod","equip":1},{"text":"Master Fishing Rod","equip":0}]}
```

### `kind: "traits"`

| Field | Type | Meaning |
|---|---|---|
| `min`, `max` | integer | How many must and may be chosen (`setMinSelection`, `setMaxSelection`). The movie's defaults, when the mod did not say: 0 and 1. |
| `traits` | array | `{ "title", "description", "image" }` in the order sent. `description` holds `<b>` and `</b>` for bold (the mod's script wrote them); no other markup. `image` is the path as the mod gave it (`TraitPics/Traits_AddictAb.dds`), under `Interface\`, or empty. Titles are translated when they are `$` keys. |

```json
{"kind":"traits","serial":1,"min":1,"max":2,"traits":[{"title":"Addict","description":"You take <b>potions</b> faster.","image":"TraitPics/Traits_AddictAb.dds"}]}
```

The page asks for a picture with `picture|<image>` and the plugin answers with an `update` (below).

### `kind: "homeowner"`

| Field | Type | Meaning |
|---|---|---|
| `houses` | array | `{ "title", "text", "price", "weekly" }` for house 1 to n (the movie has four): `title` and `text` are `$BIGTRAIT_HOME<n>` and `$BIGTRAIT_HOME<n>_DESC` translated; `price` and `weekly` integers (0 when the mod's number cannot be read). |

### `kind: "mortgage"`

| Field | Type | Meaning |
|---|---|---|
| `installments`, `installmentAmount`, `totalDebt`, `amountPaid`, `remaining` | integer | The five figures, in the mod's order. |
| `canPay` | boolean | The mod gave a pay key (the sixth number was not 0): Pay is shown. The keys themselves are not sent: the page holds the keyboard, and its buttons are its own. |

### `update` (more data, and a picture)

An `update` with a menu's fields is more of the same menu, as above (the mortgage's figures after Pay). An `update` with a
`picture` field is not a menu; the page keeps the menu it has:

| Field | Type | Meaning |
|---|---|---|
| `picture` | object | `{ "key", "url" }` in answer to `picture\|<key>`: `url` a PNG as a data URL, or null when the file is missing or will not decode. |

## Page to game: new answers

All are `menu` messages with the serial of the menu on screen; an answer for another serial is ignored. **The ones marked
"stays" do not end the menu** and may come any number of times; the others end it (the first one is taken, the page
dims), and the plugin closes `CustomMenu` after the events. The mod events are those the movie sent, in its order.

| Message | The player | Mod events (name, string, number, sender) | Menu |
|---|---|---|---|
| `squad\|<s>\|command\|<c>` | Chose a command; `<c>` is `StopWaiting`, `StartWaiting`, `Teleport` or `Inventory` | `QuickFollowerMenu`, `<c>`; `QuickFollowerMenu`, `CloseMenuNoChoice`. Sound `UISkillsFocus`. | ends |
| `squad\|<s>\|toggle\|<place>\|<on>` | Switched a follower on (`1`) or off (`0`); `<place>` is its place in `followers` | `QuickFollowerMenu_Toggle`, `false to true` (on) or `true to false` (off), 1 or 0, sender the follower | stays |
| `squad\|<s>\|hide\|<place>` | Held to hide a follower from the menu | `QuickFollowerMenu_Delete`, `follower to remove`, 1, sender the follower | stays |
| `squad\|<s>\|close` | Backed out | `QuickFollowerMenu`, `CloseMenuNoChoice` | ends |
| `items\|<s>\|<place>` | Chose an item; `<place>` is its place in `items` | `QuickItemMenu_SelectItem`, the item's mod name, its local form id, sender `SetSenderID`'s form; `QuickItemMenu_CloseMenu`. Sound `UIMenuOK`. | ends |
| `items\|<s>\|-1` | Backed out | `QuickItemMenu_CloseMenu` | ends |
| `traits\|<s>\|<list>` | Confirmed or backed out; `<list>` is the chosen indexes in the order chosen, `4,17`, or empty for none | `b612_TraitsMenu_Close`, `<list>`, 0 | ends |
| `homeowner\|<s>\|visit\|<n>` | Chose Visit for house `<n>` (1 to the number of houses) | `Traits_VisitHouse`, `<n>` | ends |
| `homeowner\|<s>\|purchase\|<n>` | Chose Purchase | `Traits_PurchaseHouse`, `<n>` | ends |
| `mortgage\|<s>\|pay` | Chose Pay | `Traits_MortgagePapersPay` | stays |
| `mortgage\|<s>\|close` | Closed the papers | `Traits_MortgagePapersClose` | ends |
| `list\|<s>\|<place>` (UILib) | Chose an entry; `-1` when backed out | `UILIB_1_listMenuClose`, "", the place; for -1, the **start index** the mod gave (`start`, or -1) | ends |
| `text\|<s>\|<accepted>\|<text>` (UILib) | Accepted (`1`, with any text, empty too) or cancelled (`0`) | `UILIB_1_textInputClose`, `<text>` (as typed, also on cancel), 0 (accepted) or 1 (cancelled) | ends |
| `altstart\|<s>\|<cat>[|<sub>]` | Chose an origin (or `-1` to cancel without changing selection) | `AP_MessengerMenuSelect`, plugin name (or `""` for None), local FormID (or `-1` for None). Sound `UIMenuOK`. No event on `-1`. | ends |

The plugin does not take: a `squad` toggle, hide or command for a place that is not there; a command it does not know; a
`traits` list with a place that is not there, one repeated, fewer than `min` (an empty one is only for `min` 0) or more than
`max`; a `homeowner` house that is not there; `mortgage` Pay when the mod gave no pay key; an `items` place that is not there.

### `menu`: `picture|<key>`

The page needs the picture `<key>` (a trait's `image`), once for each key. The plugin reads `Interface\<key>` through the game's
files, loose or archived (as the MCM's logos are), and sends an `update` with `{ "picture": { "key", "url" } }`.

## What the page does on its own (none of it changes a message)

- **Squad.** Followers at the left (a check for on; a switched-off one is dim), four command tiles at the right (Stop waiting,
  Start waiting, Teleport, Inventory). Accept on a follower toggles it; **holding** accept (or the Delete key, or the row's
  hide button) for two seconds hides it, as the movie did. Left from the commands goes to the followers and right comes back.
- **Items.** `ListMenu`'s filter and keys, rows with the equip state as a mark and a word (Worn, Left hand, Right hand,
  Both hands), sorted by text.
- **Traits.** Accept toggles the chosen row; at `max`, choosing another drops the last one chosen, as the movie did. Right goes
  to the Random and Confirm buttons, left comes back; Confirm is disabled below `min`. Back answers an empty list when `min`
  is 0 and does nothing otherwise (the movie confirmed in that case; the page does not).
- **Homeowner.** Up and down choose a house; accept (or right) moves to Visit and Purchase; accept there answers. Back does
  nothing: the movie cannot be closed either.
- **Mortgage.** Pay and Close are the two buttons; back is Close.
