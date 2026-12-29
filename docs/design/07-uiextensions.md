# UIExtensions' menus in Lodestar's look

2026-11-26. Goal: the list menus that mods such as AddItemMenu and Phenderix Weather Changer open look like
SkyUI. Can Lodestar catch them all at once, rather than mod by mod? It can. This is the plan.
Nothing is built yet.

## Why they look like SkyUI

These mods do not draw with SkyUI. They open **UIExtensions** menus (expired6978's framework), and UIExtensions'
Flash movies are built from SkyUI's list, button and font parts. Untarnished UI's patch reskins three of them, so in
both profiles the list, text entry and wheel movies that win are Untarnished's.

## How a UIExtensions menu works

Read from UIExtensions' own scripts (their sources ship in `UIExtensions.bsa`) and its movies, taken apart with an
AS2 decompiler.

1. A mod fills a menu's script with data: `AddEntryItem`, `SetPropertyIndexString("optionText", i, ...)`, or
   `SetPropertyString("text", ...)`. The scripts are quests in `UIExtensions.esp`, found by `UIExtensions.GetMenu`.
2. `OpenMenu` registers for the menu's mod events, opens SKSE's `CustomMenu` with the menu's movie
   (`UI.OpenCustomMenu("listmenu")`) and waits in a loop (`Utility.Wait(0.1)`, five seconds at most for the lock)
   for an answer.
3. The movie sends `<Menu>_LoadMenu` once it has loaded. The script answers by calling the movie's functions with
   the data (`UI.InvokeStringA("CustomMenu", "_root.listMenu.LM_AddTreeEntries", entries)`).
4. When the player chooses, the movie sends the answer as mod events and closes `CustomMenu`. The script stores the
   answer and lets `OpenMenu` return it.

So the movie is the only part that draws, and everything goes through mod events and the movie's own function
names.

### The three menus in use

| Menu | Movie, root | Data the script sends | What the movie sends back, in order |
|---|---|---|---|
| List | `listmenu`, `_root.listMenu` | `LM_AddTreeEntries(...)`: each entry `text;;parent;;id;;callback;;hasChildren`, any number of calls; `LM_SetSortingEnabled(bool)` | Chosen: `UIListMenu_SelectItemText` (text, callback), `UIListMenu_SelectItem` (id as a string, callback), `UIListMenu_CloseMenu`. Backed out at the top: the same with `""`, `"-1"`, -1. |
| Text entry | `textentrymenu`, `_root.textEntry` | `setTextEntryMenuText(string)`: the starting text | Accept (only with some text): `UITextEntryMenu_TextChanged` (text), `UITextEntryMenu_CloseMenu`. Cancel: the same with `""`. |
| Wheel | `wheelmenu`, `_root.WheelPhase.WheelBase` | `setWheelOptions`, `setWheelOptionLabels`, `setWheelOptionIcons`, `setWheelOptionIconColors`, `setWheelOptionTextColors`, `setWheelOptionsEnabled` (8 each), `setWheelSelection(index, silent)`, `setWheelForm(form)` | Each move: `UIWheelMenu_SetOption` (index). Chosen: `UIWheelMenu_CloseMenu`, then `UIWheelMenu_ChooseOption` (index). Backed out: the same with -1. |

The list is a tree. An entry whose id is another entry's `parent` opens a child list in place, and backing out
of a child goes up one level. A wheel's form is an actor or a form list: the movie shows its name and the
actors' health, magicka and stamina bars beside the wheel. All mod events are sent with the movie's `skse.SendModEvent`,
and the closing with `skse.CloseMenu("CustomMenu")`.

## What in the load order uses them

Found by `tools/uiext-survey/uiext.py` over every mod on in "Nordic Souls - ENB" or "Lodestar Test" (scripts
decompiled into `build/uiext-survey/psc/`).

| Mod | List | Text | Wheel | How |
|---|---|---|---|---|
| **AddItemMenu - Ultimate Mod Explorer** (with the NG DLL) | yes | yes | | **Its own copies** of the list and text scripts, on its own quests in `AddItemMenuSE.esp`. They open the movies themselves. The items then show in the container menu, which Lodestar already draws. |
| **Poser Hotkeys Plus SSE** | yes | yes | yes | Its own copy of the list script (`mzinPoserHotKeysListmenu`); UIExtensions' text and wheel menus |
| **CBBE 3BA** (`RaceMenuMorphsCBBE`) | | yes | | **Renamed copies** of all of UIExtensions' scripts (`RaceMenuMorphsCBBEUI*`); its text entry opens `textentrymenu` to name a preset, **inside RaceMenu** |
| **Phenderix Weather Changer** | yes | | | UIExtensions' scripts, called from its MCM |
| **Dress Up Lover's NPC Outfit Changer** | yes | yes | | UIExtensions' scripts |
| **The New Gentleman** | yes | | | UIExtensions' scripts, **called from its MCM**. Its DLL only checks that `UIExtensions.esp` is there. |
| **A Horse's Life** | | yes | yes | UIExtensions' scripts |
| **MCM Recorder** (ENB only; to be turned off) | yes | | | UIExtensions' scripts |

No mod uses the selection, cosmetic, dye, stats or magic menus.

The survey also lists `messagebox.swf` from SkyUI, Untarnished UI and Dear Diary. That is the game's own message box
movie, not a UIExtensions menu, and Lodestar already draws it.

## The plan: catch the movie, not the scripts

The MCM and the widgets were replaced by shipping scripts with SkyUI's names. That does not work here: three of the
mods (AddItemMenu, Poser Hotkeys, CBBE) carry their own copies of UIExtensions' scripts, so they would never call
Lodestar's. All eight do the same thing in the end, though: open `CustomMenu` with one of three movies, call that
movie's functions, and wait for its mod events. Lodestar catches it there, as the message box surface already does
with the game's message box:

- **UIExtensions stays installed.** Its plugin, scripts and movies are left as they are. Lodestar ships no script
  and no plugin for this, so saves and mods are not touched.
- **Owning the menu.** When `CustomMenu` opens, the plugin looks at its movie's root. If it is UIExtensions' list,
  text entry or wheel movie (`_root.listMenu`, `_root.textEntry`, `_root.WheelPhase.WheelBase`), Lodestar shadows
  it: the movie stays open and unseen under Lodestar's page, as the game's message box does. `CustomMenu` stays open
  until the player answers, so the scripts' `UI.IsMenuOpen("CustomMenu")` checks work as before. Any other movie a
  mod opens in `CustomMenu` is left alone.
- **Taking the data.** Before the movie sends `_LoadMenu`, the plugin replaces the movie's data functions
  (`LM_AddTreeEntries`, `LM_SetSortingEnabled`, `setTextEntryMenuText`, the `setWheel*` functions) with C++ functions
  of the same names, as `Message.cpp` does for the game's box. The mods' `UI.Invoke*` calls then arrive in C++ with
  the data. The page gets the menu as one message once the script stops sending (one frame with no call after
  `_LoadMenu`), and updates if more comes.
- **Answering.** The page sends what the player chose. C++ sends the same mod events, in the same order and with the
  same arguments as the movie (the table above), then closes `CustomMenu`. The script cannot tell the difference.
- **Over other menus.** The New Gentleman and Weather Changer open their lists from their MCM pages, and CBBE opens
  its text entry from RaceMenu. Lodestar's page opens above Lodestar's MCM and character menus, as the message box
  page does, and they come back when it closes.
- **Text.** Entries are drawn as plain text. Entries that start with `$` are translated with the game's translator,
  as the Flash text field did (The New Gentleman's are all `$TNG_...`).
- **Owning the surface.** A Lodestar setting turns it off; then the plugin leaves `CustomMenu` alone and
  UIExtensions' own movies draw again.

### The pages

One web package with three views. All of them use the keys and pad the other menus use (accept, back, the arrows).

- **List:** Lodestar's list rows, with filter as you type (consistent with every Lodestar list). Sorted when
  the mod asks for it, else in the mod's order. A child list opens in place with its parent's name as the heading;
  back goes up one level, and from the top answers "backed out". Many mods put their own "Back", "Next page" or
  "Search" entries in the list (Poser Hotkeys does); they are ordinary entries.
- **Text entry:** a plate with one text field, Accept and Cancel. Accept is greyed out while the field is empty, as
  in UIExtensions. The text field from the MCM's text dialog is reused.
- **Wheel:** see question 2.

### What is not carried over

- The selection, cosmetic, dye, stats and magic menus: no mod in either profile uses them. They keep UIExtensions'
  own movies.
- UIExtensions' wheel icon set (`skyui_icons_psychosteve.swf`): a page cannot draw a Flash icon. Lodestar draws its
  own icon for each icon name it knows, and none for the others.

## Open questions

1. **Approve the approach:** catch UIExtensions' three movies in `CustomMenu`, with no script replaced and
   UIExtensions kept installed?
2. **The wheel's look.** It has 8 places, one for each stick direction, and Poser Hotkeys and A Horse's Life use
   it as a quick radial choice. Recommended: keep it a wheel in Lodestar's style, so the stick still points at an
   option. The other choice is to draw it as a short list, like the other two menus.
3. **Untarnished UI - UIExtensions Patch:** once this works, it no longer shows. Keep it installed (it changes
   nothing when Lodestar draws the menus, and draws them when the setting is off), or turn it off?

## Decisions (2026-11-26)

1. **Approved:** catch the three movies in `CustomMenu`; no script replaced; UIExtensions stays installed.
2. **The wheel stays a wheel**, in Lodestar's style.
3. Not answered. Untarnished's patch is left installed: it does nothing while Lodestar draws the menus.

The contract is `docs/contracts/uiext.md`.

**Pages approved (2026-11-26)** as built in 65ba7f7, with the choices in the contract's "Notes for
phase 2" (wheel keys by arc, the hub showing the label, mods' text colours kept unless unreadable).

**Checked in game (2026-11-26), Lodestar Test, deployed from 9d402f8:** AddItemMenu's mod list and
search, Weather Changer, a The New Gentleman list from its MCM, CBBE's preset name inside RaceMenu and A Horse's
Life's wheel all worked: each choice reached its mod, and backing out did nothing.

## Order of work, once agreed

1. C++: owning `CustomMenu` for the three movies, the stand-in functions, the mod events, the menu stacking. Unit
   tests for parsing entries and building the tree (no game).
2. The page in the browser harness, with fixtures taken from the surveyed mods (Weather Changer's weather list,
   The New Gentleman's size list, Poser Hotkeys' paged list and its wheel, A Horse's Life's wheel, CBBE's preset
   name).
3. Review the pages in the browser.
4. In game, in Lodestar Test: AddItemMenu's mod list and search, Weather Changer, a TNG list
   from its MCM, CBBE's preset name inside RaceMenu, a Horse's Life's wheel. Each one returns the right choice, and
   backing out returns "backed out".

## Plugin side built (2026-11-26)

`src/surfaces/uiext/` (surface `uiext`, on by default like the others), with `Model.cpp` (no game headers) unit
tested in `tests/UiExtTests.cpp`: reading entries, the tree's children, the page's state, the page's answers, the
mod events for each answer in the contract's order, and the serial.

- **Catching the movie.** Lodestar's builder sits in front of SKSE's `CustomMenu` builder. As the menu is built it
  looks for `_root.listMenu`, `_root.textEntry` or `_root.WheelPhase.WheelBase` (with the function the mods call
  first), else at the movie's file name (`listmenu`, `textentrymenu`, `wheelmenu`). Any other movie is left alone.
  One of the three is hidden, and its data functions are replaced by C++ ones under the same names; the movie's
  own are kept beside them and still run first, so the movie stays filled in and can take over at any time. A
  movie whose clip is not there yet as it is built gets the stand-ins on the next frame; one that never has them
  is given back after three seconds.
- **Lodestar's own menu.** The page does not stand in front of `CustomMenu` itself. Once the mod's data has come
  (a call, then a whole frame with no call; or three seconds with no call at all, shown as it is), the plugin
  opens a menu of its own with no movie (`Lodestar UIExtensions`, modal) above `CustomMenu`, and the page comes up
  in front of that one, over Lodestar's other pages as the message box does. So `show` carries the data, and the
  pages under it step aside whatever `CustomMenu`'s own flags are. Later calls are sent as `update`, once a frame
  has passed with no call. The menu closes with `CustomMenu`.
- **Answering.** The plugin sends the mod events through SKSE's mod event source, in the movie's order, plays
  `UIMenuFocus` for a wheel move and `UIMenuOK` for a choice, turns the game's text input off for the text entry
  (`ControlMap::AllowTextInput(false)`), then closes `CustomMenu` and its own menu. An answer that does not fit
  (an entry with children, a place that cannot be chosen, Accept with no text) is not taken.
- **Giving back.** When the page cannot come up, loses the keyboard with the menu unanswered (a load screen), or
  the surface is switched off, the movie comes into view and answers for itself.

Choices made where the contract left room:

- A list entry's `callback` is sent as the mod event's number, as the integer it is. The movie passed it on as the
  string it had split out; the id goes back as the mod wrote it (`"07"` stays `"07"`).
- The wheel's `text` and `label` are translated when they are `$` keys, as the movie's text fields did. A wheel
  form that is neither an actor nor a form list is `null`. An actor's name is its reference's display name.
- A number in an entry that cannot be read is taken as 0.

Only the game can show:

- That SKSE's `CustomMenu` is in the engine's table by the time Lodestar starts, and keeps Lodestar's builder (the
  log warns when a `CustomMenu` opens without it).
- That the movie's clips are there as the menu is built (the log says "its functions are not there yet" if not),
  and that `UI.Invoke*` reaches the stand-ins with the arguments laid out as above, a wheel form among them.
- How many frames a mod's data takes to arrive, and so how often a menu shows in part and then updates.
- That keys pressed between `CustomMenu` opening and the page coming up (a few frames) reach the hidden movie.
- That a mod's own key listeners (AddItemMenu's paste key) are not heard while the page holds the keyboard.
- Each surveyed mod returning the right choice, and "backed out" when backed out (the in-game list above).
