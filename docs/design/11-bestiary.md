# The Dragonborn's Bestiary in Lodestar's look

2026-11-27. Goal: skin The Dragonborn's Bestiary (Nexus 123521, by jpsteel) with Lodestar, as the first of the
staple mods that bring screens of their own. The page is built and tested in the harness against the installed mod's
real data; the plugin side is `src/surfaces/bestiary/`, written as below and compiled, not yet tried in the game.

## How the Bestiary works

Read from its DLL (installed 1.5.x; its log says plugin version 1.4.0), its public source
(github.com/jpsteel/skyrimbestiary, now at 1.6) and its ActionScript (`BestiaryMenu/BestiaryMenu.as` there).

- **Its menu** is a Scaleform menu of the DLL's own, `BestiaryMenu` (`interface/bestiarymenu.swf`): pauses the game,
  modal, blurred background, topmost-rendered, depth 3. It opens from its key (`iKeycode`, K by default) when the
  game is not paused and no dialogue or crafting is up, or from `Bestiary.Open()`; `Bestiary.SetBlocked()` stops it.
- **What it shows** comes two ways. The DLL, in a UI task it queues when the menu opens, calls four functions on
  `_root.BestiaryMenu_mc`: `getResistanceMod` (`vanilla`, `r&w`, `kye2`, `req`), `getGamepadStatus`, `getLastEntry`
  (`CATEGORY,CREATURE NAME,CREATURE ID,variant`) and `getAllCreaturesLists`, one string of every unlocked variant
  with its counters: `category:creature_VARIANT#kills#summons#transforms[#unread]@VARIANT#...,creature_...&...`.
  The movie then reads the creatures' files itself with `LoadVars`: `interface/creatures/categories.json`, and for
  each variant `<category>/<creature>/<variant>.json` (name, description), `_LOOT.json`, `_RESIST.json` (a list for
  each resistance mod), and the picture `<variant>.dds`.
- **What it sends back** through its delegate: in 1.6, `PlaySound`, `CloseMenu` (with the last entry, which the DLL
  saves in the co-save; it then hides the menu, takes the blur off and plays `UIJournalClose`) and `MarkEntryRead`.
  In 1.5 (installed here) only `PlaySound`: the DLL closes the menu from its own key handler (its key, Escape, Tab),
  reading the last entry from the movie's `sendLastEntry` first. While a Lodestar page has the keyboard that handler
  hears nothing, which is why the first in-game test (2026-11-27) could not close the menu. Version 1.6 also opens a tutorial message (`HelpBestiaryShort`) each time the menu opens.
- **Also:** a HUD pop-up for a new entry (`BestiaryWidget`, its own always-open menu), a hint through the HUD movie's
  `ShowTutorialHintText`, and an INI option (off) that puts a Bestiary entry on the Journal's System page.

In the test load order (Lodestar Test) the base mod and nine add-ons give 356 variants in 39 categories, 1,428 files
in all. 22 of the add-ons' `_RESIST.json` have a comma before a closing bracket, which Flash's parser lets pass, and
one (`Holgeir_RESIST.json`) is broken past that. The pictures are 720 by 720 DXT5, cut out on transparency.

## What Lodestar does

**Shadow**, as for the Journal and UIExtensions: the Bestiary's menu opens as it always does, Lodestar hides its movie
and its page stands in front. Its key, its script calls, its block, its pause and its blur all keep working, and
other mods that watch for `BestiaryMenu` opening still see it.

The plugin side, `src/surfaces/bestiary/` (the reading and the book in `Model.cpp`, unit tested):

1. **Turned on** by its setting (section `bestiary`, on by default); it takes the menu over once the game has one
   called `BestiaryMenu` (the Bestiary registers it as data loads, perhaps after Lodestar starts), and does nothing
   without the Bestiary.
2. **Catching the DLL's calls.** As the engine builds the menu (the shadow's builder), and again as it opens if its clip
   was not there yet, before the DLL's UI task can run, Lodestar sets three of the functions on
   `_root.BestiaryMenu_mc` (`getResistanceMod`, `getLastEntry`, `getAllCreaturesLists`) to functions of its own (`GFxMovieView::CreateFunction`)
   that call the movie's own and then keep the arguments, so the hidden movie stays as the Bestiary left it. The
   page comes up as the menu opens and draws its frame; once `getAllCreaturesLists` has come, the book goes to it.
   If the list has not come 1.5 seconds on (a Bestiary that has changed its calls), the surface gives the menu back:
   the Bestiary's own movie shows, and the log says why.
3. **Reading the files** through the game's file system (loose or in an archive), each time the menu opens. A comma
   before a closing bracket is taken out (outside strings) before parsing, as the installed nlohmann has no option
   for it; a file that still will not parse counts as missing. `categories.json` is read as `ordered_json`, so its
   order holds. The key comes from the Bestiary's INI, read as the menu opens.
4. **Pictures** on request, as `Mcm::LogoOf` reads MCM logos: the file read on the game thread, then DDS to PNG with
   DirectXTex on a worker thread of the surface's, one at a time, and sent as a data URL. Two changes from LogoOf:
   the picture is made 384 pixels a side (from 720), since a list asks for a dozen at a time; and the PNG is tagged
   sRGB (`WIC_FLAGS_FORCE_SRGB`), not given a gamma of 1.0, which DirectXTex and `texconv` write for a texture that
   is not sRGB and a browser draws far too light (seen in the harness). `Mcm::LogoOf` still writes the gamma: if MCM
   logos look washed out in the game, that is why.
5. **The page's answers** go to the Bestiary's own delegate callbacks (the menu's `FxDelegate`, by name):
   `MarkEntryRead` with the variant, `CloseMenu` with the entry. Closing through `CloseMenu` keeps the Bestiary's
   last entry, blur and sound exactly as its own menu does. Version 1.5 has no `CloseMenu` (the menu's delegate is
   asked): the plugin does what its DLL's key handler does (hides the menu, plays `UIJournalClose`, takes the blur
   off), and the page opens on the entry it was closed on until the game quits, since that DLL keeps none. A close
   is passed on once for each opening, as each takes the blur off; if the menu is still up a second later, it may
   be tried again.

The page and its messages: `docs/contracts/bestiary.md`.

## The page

- At the left, every unlocked creature under its category's heading, in `categories.json`'s order, each with a small
  picture; the filter finds creatures by their names and their variants' names. At the right, the entry: the picture
  standing in a pool of light, the variants under it, the lore, and what the creature resists, is weak to and leaves.
- The Bestiary's own keys stay: Q and R (LB and RB) for variants, PageUp and PageDown (LT and RT) for the lore, its
  key to close. Left and right jump between categories. It opens on the entry the Bestiary kept, as its own does.
- Version 1.5 and 1.6 both work: 1.6's unread entries are marked in the list, on the category, in a count by the
  title and on the variant's pip, and are marked read as they are shown.

## Decisions for review

- **Names in title case.** The Bestiary writes names in capitals (`DWARVEN ARMORED MUDCRAB`) and categories in
  small letters (`unique enemies`); the page shows both in title case. A name in mixed case (`DacOda`) is left as
  written.
- **Words for the resistances.** The Bestiary's movie shows them as icons with no words. The page names them:
  Slashing, Piercing, Blunt, Bolts, Unarmed, Silver, Sun, Mind magic (`affect`), Killing blows (`skull`) and the
  elements; the last two are guesses at what their authors meant. `lore.js` has the list.
- **Lodestar's painted icons stand in** for the Bestiary's loot and resistance icons. There is no painted icon yet
  for the Bestiary itself (the werewolf stands in) or for the creature categories. Painting a set (a bestiary book,
  and one for each of the ten base categories) goes through `tools/icons` and the image API.
- **A creature's own variant first**, then the rest by name. The Bestiary keeps them in no order.
- **The counters:** kills always, summons and transformations once they are above 0, as the Bestiary does; written
  in full, with thousands apart.

## Not in this step

- The Tween Menu Overhaul add-on's Bestiary button: Lodestar's Tab menu (Hub) does not read `interface/tweenoptions/`.
  Reading those files would bring back every such add-on's button, not only this one.
- The INI's System page entry: Lodestar's Journal does not show it; it is off by default.

*(Updated: `BestiaryWidget`'s new-entry pop-up and `HUDMovieBaseInstance.ShowTutorialHintText` now route to Lodestar's notifications surface.)*

## Risks for the in-game pass

- **The Bestiary's key while the page holds the keyboard.** The page closes on it; if the DLL also hears it (its
  input sink is on `BSInputDeviceManager`), it calls the movie's `CloseMenu` too, with the movie's own entry. Check
  that one close happens and the entry kept is the page's.
- **Timing of the catch.** Lodestar's sink must run before the DLL's queued UI task; both are on the game thread, the
  task after the event's dispatch, so it should. The log says when the calls were caught.
- **1.6's tutorial message** opens over the page each time, as it opens over the Bestiary's own menu.
- Ultralight: `object-fit: contain` and `filter: drop-shadow()` on the pictures (`docs/ultralight-risks.md`).
