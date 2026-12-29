# The Papyrus mods' CustomMenu screens in Lodestar's look

2026-11-27. Heath's decision (`10-custom-menu-survey.md`): skin the Papyrus mods that open SKSE's `CustomMenu` with a
movie of their own, in the same surface as UIExtensions (`07-uiextensions.md`). This is what each movie really does,
read from the mods' scripts and their movies (AS2 taken apart with `tools/uiext-survey/swfbody.py` and `as2dec.py`),
the pages chosen for them, and what changed in the plugin. The messages are in `docs/contracts/uiext.md`.

Nothing here is new machinery: the surface catches the movie in `CustomMenu`, puts C++ stand-ins in its data
functions, shows a Lodestar page, and answers with the movie's own mod events in the movie's order, so the mod's
Papyrus cannot tell. What is new is eight more movies, and four things the three UIExtensions movies never needed:

1. A mod event can carry a **sender form** (the movie passed a form id as a fourth argument to `skse.SendModEvent`).
2. A page can ask for a **picture** (the trait pick shows each trait's `.dds`).
3. A movie is told apart by its **file name** as well as its root (`_root.Menu_mc` is two different movies here).
4. Two answers (a follower toggled, a mortgage paid) **do not end the menu**.

## What each movie does

### 1. Swiftly Order Squad (Quick Follower Commands): `mfc_menu.swf`

Opened by `qfcAliasScript.showMenu` on a hotkey: `UI.OpenCustomMenu("mfc_menu")`, then one `UICallback` to
`_root.QuickFollowerMenu_mc.getFollowersFromString` with two strings.

- **Data.** Both are `Name,FormID,Name,FormID,...` (a trailing comma is dropped; the form id is decimal, from
  `GetFormID()`, and can be negative for a form above 0x7FFFFFFF). The first string is **every** follower; the second
  is the ones the player switched off (a subset: the movie finds each by id in the first and clears its flag). A name
  holding a comma splits in two in the movie (it splits on every comma); the plugin reads them the same way and drops a
  name left without an id.
- **Commands.** Four, set out as a cross in the movie: up Stop waiting, left Start waiting, right Teleport, down
  Inventory. Choosing one sends `QuickFollowerMenu` with the command as the string (`StopWaiting`, `StartWaiting`,
  `Teleport`, `Inventory`), then `doClose`: `QuickFollowerMenu` `CloseMenuNoChoice`, then `skse.CloseMenu`. The
  script's `MenuEvent` runs the command for every follower that is not switched off. The movie plays `UISkillsFocus` on a
  choice.
- **Per follower.** A follower row toggles on a short press and is hidden on a hold of two seconds (A on the pad, the
  left mouse button). Toggle sends `QuickFollowerMenu_Toggle` with the string `false to true` or `true to false`, the
  number 1 or 0, and the follower's form as sender. Hiding sends `QuickFollowerMenu_Delete` (`follower to remove`, 1,
  sender); the script adds the actor's base to its block list (the MCM lists it for putting back). Neither closes
  the menu.
- **Keys.** Arrows highlight a command and a second press of the same arrow chooses it; Enter/A chooses the
  highlighted; X, LB or Shift moves into the follower list, where up and down move (wrapping), and X, B, Tab, Right, RB or
  Shift moves back; B, Tab or Back close (`CloseMenuNoChoice`). The movie shows at most 11 followers.
- **Why a plugin wrapper is enough.** One function, `getFollowersFromString`, carries all of it; nothing is read back
  from the movie.

### 2. Streamlined Fishing: `quickitemmenu.swf` (inside `StreamlinedFishing.bsa`)

`QuickItemMenu.psc` (Source ships): `UI.OpenCustomMenu("quickitemmenu")`; the movie sends `QuickItemMenu_LoadMenu` from
`InitExtensions`; the script answers with one `UICallback` to `_root.MenuHolder.Menu_mc.PushEntry` per item
(name, local form id as an int, mod name, equip state 0 none, 1 worn, 2 left, 3 right, 4 both), then `SetSenderID`
(the quest's form id, an int) and `Ready` (an explicit end of data).

- **List.** Sorted by text in the movie's own `InvalidateData` (plain `<` on the strings), names cut at 35 characters,
  the equip state a small icon. A mouse wheel moves it.
- **Answer.** Choosing: `QuickItemMenu_SelectItem` with the **mod name** as the string, the **local form id** as the number
  and the sender form (`SetSenderID`'s), then the fade out, then `QuickItemMenu_CloseMenu`, then `skse.CloseMenu`. Tab (B) goes
  straight to the fade out: only `QuickItemMenu_CloseMenu`. The script sets its result from `SelectItem` only.
- Only Streamlined Fishing uses it (the fishing rods), so for the player it is a short list, a few rods at most.

### 3. Biggie Traits with B612

**(a) The trait pick: `b612_traitsmenut.swf`** (B612's, and Untarnished UI's reskin, the same code). `Traits_QuestScript.ShowTraitsMenu`
shows a spinner, then `b612_TraitsMenu.Init` (opens the movie and waits until the movie sets `_root.isLoaded`), one
`addItem(title, description, imagePath)` per trait (`InvokeStringA`, so three string arguments), `setMaxSelection`,
`setMinSelection`, `render` (the end of data). The description has `<` and `>` turned into `<b>` and `</b>`; the image is
`TraitPics/<EditorID>.dds` under `Data\Interface` (60 or so of them, from Biggie Traits - Thumbnail Overhaul).

- **What the player sees.** A list of titles on the left, the focused trait's picture and scrolling text on the right, a
  counter (`$B612_TRAITSCOUNTER`, with `<count>`, `<max>`, `<min>`), a **Random** button and a **Confirm** button (disabled until
  `min` are chosen). Choosing a trait toggles it; at the limit, choosing another drops **the last one chosen**.
- **Answer.** One mod event, `b612_TraitsMenu_Close`, with the chosen indexes as a comma list **in the order they were chosen**
  (`"4,17"`), and the **script** closes `CustomMenu` (`UI.CloseCustomMenu`). Confirm sends it when at least `min` are
  chosen. **Random** picks one to `max` indexes at random (may repeat; the plugin does not) and sends it. Tab sends `''` when
  `min` is 0 (nothing chosen: the script asks whether to go on), and **confirms what is chosen** when `min` is above 0 and
  met (the page does not copy that: back does nothing then).
- **A page decision.** The survey called this a "card grid". It is a list and a detail pane, so the page is the same,
  with the list shown through Lodestar's list.

**(b) Homeowner: `homeowner.swf`** (the reskin ships it; the mod's own archive does not) and **(c) the mortgage papers:
`HomeownerPapers.swf`** (Biggie Traits' `Interface`). Both root `_root.Menu_mc`, so they are told apart by file name.

- **Homeowner** (`Traits_HomeownerQuestScript.ShowPurchaseMenu`, at the start of the game): `setupButtons(visitKey,
  purchaseKey)` (two DirectInput codes, `Ready Weapon` and `Activate`), then `setData("|price,weekly|price,weekly|...")`, one
  pair per house (the movie has four: Breezehome, Honeyside, Vlindrel Hall, Proudspire; titles and text are the keys
  `$BIGTRAIT_HOME<n>` and `$BIGTRAIT_HOME<n>_DESC`, n from 1). It cannot be closed (Tab does nothing). The two buttons send
  **`Traits_VisitHouse`** or **`Traits_PurchaseHouse`** with the house number (1 to 4) as a string. The script also listens
  for the two keys itself; the page uses the mod events, which the script registered for exactly this. The page does not
  show the two keys on its buttons, as the movie did: its keys are Lodestar's (accept, the arrows), and a key from the
  game's own list that Papyrus also hears might or might not reach the script while the page holds the keyboard (see the
  end of this note).
- **Mortgage papers** (`ShowMortgageMenu`): `setData(installments, installmentAmount, totalDebt, amountPaid,
  remainingBalance, payKey, exitKey)`, seven ints (`payKey` 0 hides Pay: not time to pay). **Pay** sends
  `Traits_MortgagePapersPay` and **the menu stays** (the script pays and sends the figures again, or shows a message box
  for too little gold). Close, Tab or the exit key sends `Traits_MortgagePapersClose`.

**(d) `ResetTrait.swf` is not a CustomMenu movie, and is left alone.** `Traits_ResetMenuScript` loads it into
**`MagicMenu`** (`createEmptyMovieClip`, `loadMovie`), where it adds a button to SkyUI's item list and a `isTraitItem`
flag the script reads with a key press. It lives inside the magic menu, which Lodestar's magic page draws; skinning it would
be a feature of that page (a "Remove trait" action on a trait row), not this adapter. The survey placed it with the other
two; it does not belong.

### 4. UILib 1: `uilib/uilib_1_listmenu.swf`, `uilib/uilib_1_textinputmenu.swf`

One script (`UILIB_1.psc`, in VioLens' and Fertility Mode's archives, and also in Bathing Beauties and Nether's Follower
Framework) opens `CustomMenu`; each movie sends `UILIB_1_listMenuOpen` or `UILIB_1_textInputOpen` from a one-millisecond
timer after it loads, and the script answers with its data.

- **List.** `initListData(options...)` (one string per option; an empty one or `None` ends the list; each option goes
  through the game's translator, nested `{...}` included), `initListParams(title, startIndex, defaultIndex)`. It is not a
  choose-and-close list. Choosing marks an entry as **active** (the picker's selected option); **Exit** (Tab, B) closes with
  the active entry. A **Default** button (the `Ready Weapon` key) makes the default entry active. Close sends
  `UILIB_1_listMenuClose` with **the active index as the number** (`-1` if none was ever active), and the movie closes
  `CustomMenu`. There is no cancel: Exit keeps whatever was active at the start (`startIndex`).
- **Text.** `initData(title, initialText)`. Enter accepts (with any text, **empty too**, unlike UIExtensions'), Tab cancels.
  Close sends `UILIB_1_textInputClose` with the text and the number `0` (accepted) or `1` (cancelled); it turns the game's
  text input on at load and off at close, as UIExtensions' does.
- **Mapped onto the existing pages** (no new page): the list page draws it as a flat list, choosing an entry answers at once
  (select and Exit together, which is what the player does), and back answers with the start index. The text page takes a
  title and "empty is fine".

## The pages

One web package, one view, as before (`web/packages/uiext`); five new kinds in `App.svelte`. All use the pad typed as keys
and the same keys: up and down, left and right, accept, back (`__escapecapture` is held from the first show, so Escape never
closes `CustomMenu` for the host).

| Kind | Page | What it is |
|---|---|---|
| `squad` | `SquadMenu.svelte` | Follower list at the left (toggle, hide), the four commands as tiles at the right |
| `items` | `ItemsMenu.svelte` | A filtered list of rows with the equip state, as `ListMenu` |
| `traits` | `TraitsMenu.svelte` | Titles at the left, picture and text at the right, counter, Random, Confirm |
| `homeowner` | `HomeMenu.svelte` | Four houses at the left, price, weekly pay and text at the right, Visit and Purchase |
| `mortgage` | `MortgageMenu.svelte` | A small plate of five figures, Pay and Close |

Reasons: the squad menu is the one that needs its own layout (two zones, hold to hide); the quick list is `ListMenu`'s
rows with a mark, small enough that a third component would be more than the copy; the trait pick needs a picture and a
bounded multi-select, which no existing page has; the homeowner screens are two separate fixed-form dialogs that could
not be a list without losing what they show (price, weekly pay, the key).

## The plugin

- `Kind` gets `kUiLibList`, `kUiLibText`, `kSquad`, `kItems`, `kTraits`, `kHomeowner`, `kMortgage`. The UILib kinds show as
  `list` and `text` pages with the extra fields; the others have pages of their own. `KindOfFile` knows the new file names.
- `ModEvent` gets `form`, the sender's form id (0 for none). The plugin sends it as the event's sender.
- `Answer` gets the new answers. One more thing on `Reply`: an answer that **does not close** the menu, and so is not "final":
  a follower toggled or hidden, a mortgage paid, a wheel moved.
- The movie table in `UiExt.cpp` gets each movie's root and the functions to stand in for (listed in the contract). A movie
  whose root is shared (`_root.Menu_mc`) is chosen by its file name first.
- A trait's picture is read by `Mcm::LogoOf` (the MCM's `.dds` to PNG), only when the page asks, once for each image.
- Where the contract left room: names the movies translated by themselves (the homeowner's `$BIGTRAIT_HOME<n>` keys, a
  UILib option's `$` keys) are translated by the plugin; a name from the mod is left as it came.

## What only the game can show

- That each movie's functions are there to stand in for as the menu is built (the log says so when not), in particular the
  four movies whose clip is loaded a frame after the menu opens.
- That Papyrus' `UICallback` arguments reach the stand-ins in the order read above (QFC's two strings, Streamlined
  Fishing's four values, UILib's three).
- That `skse.SendModEvent`'s fourth argument is what the sender form is (read from the movies' calls and the scripts'
  `Form sender`; SKSE's own source for the call was not read). The squad toggle and the fishing choice depend on it.
- That `UI.CloseCustomMenu()` from Biggie Traits' script after the plugin has closed the menu does nothing.
- That the trait pictures convert (60 `.dds` files from the Thumbnail Overhaul) and look right.
- Whether Papyrus' `RegisterForKey` events (Homeowner's Ready Weapon and Activate, the mortgage's Jump) still fire while
  the page holds the keyboard. If they do, pressing that game key does what the movie's button did, once, besides the page's
  own buttons; if they do not, the buttons are the only way, which is enough (they send the same mod events).
- That the follower names a mod passes (with commas, with a `$`) arrive as the movie would have had them.
