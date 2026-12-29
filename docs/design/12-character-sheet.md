# Skyrim Character Sheet in Lodestar's look

2026-11-27. Decision (`10-custom-menu-survey.md`): skin Skyrim Character Sheet (Nexus 56069, by mlthelama) with
Lodestar, second after the Bestiary. No other scope. The page is built and tested in the harness; the plugin side is
written and compiles, and has not been run in the game.

## How the mod works

Read from the installed copy (1.1.4.0, `D:\Nordic Souls\mods\Skyrim Character Sheet`), its public source
(github.com/mlthelama/SkyrimCharacterSheet, read at its latest commit, which is still numbered 1.1.4.0) and the
movies it ships (their placement was read from the SWF tags).

It is a SKSE plugin that registers **four menus of its own**, each loading one loose movie from `Interface\`. Every
one is built in C++ (`LoadMovieEx`), and the data is written into the movie by C++ in the menu's `PostCreate`, once,
as the menu opens. Nothing is Papyrus.

| Menu | Movie | Flags | What it is |
|---|---|---|---|
| `ShowStats` | `ShowStats.swf` | pauses the game (unless Skyrim Souls is there or `pause_game` is off), uses the cursor, topmost rendered, depth 3, its own `MenuControls` handler | The stats sheet: six columns, and a line of facts under them |
| `ShowFactions` | `ShowFactions.swf` | the same | Three columns: factions, thane of, champion of |
| `ShowStatsInventory` | `ShowStatsInventory.swf` | no pause, no input, custom rendering, depth 0 | A panel of four columns shown over the Inventory or Magic menu |
| `ShowTweenHintMenu` | `ShowTweenHintMenu.swf` | as the panel | A key hint over the Tab menu, opened only when `tween_menu_only` is on (off by default) |

### What it writes into each movie

All in `_root.rootObj`. A list is a CLIK `ScrollingList` whose `dataProvider` the plugin sets to an array it made
(`CreateArray`) and then pushes objects onto: `{ displayName, displayValue, iconKey, iconScale }`. Texts are set with
`htmlText` after the plugin has translated any `$` key itself (`util::translation`), so the movie holds finished text.
Values are already strings, with their endings put on by the plugin: `85%`, `100 (150)` (value and permanent value),
`85% (80%)` (value, and the cap it was cut to).

| Menu | Text fields | Lists (`rootObj.`) | Buttons |
|---|---|---|---|
| `ShowStats` | `title`; headers `playerValuesHeader`, `playerDefenceHeader`, `playerAttackHeader`, `playerPerksMagicHeader`, `playerPerksWarriorHeader`, `playerPerksThiefHeader`; six facts, each a name and a value: `name`/`nameValue`, `level`/`levelValue`, `race`/`raceValue`, `perks`/`perksValue`, `beast`/`beastValue`, `xp`/`xpValue` | `playerItemList`, `defenceItemList`, `attackItemList`, `perksMagicItemList`, `perksWarriorItemList`, `perksThiefItemList` | `menuClose`, `playerNextScreen` (labelled with the other screen's name) |
| `ShowFactions` | `title`; headers `factionValuesHeader`, `factionThanesHeader`, `factionChampionHeader`; counts `factionCount`/`factionCountValue`, `thaneCount`/`thaneCountValue`, `championCount`/`championCountValue` | `factionItemList`, `thaneItemList`, `championItemList` | `menuClose`, `factionPrevScreen` |
| `ShowStatsInventory` | headers `inventoryEquipHeader`, `inventoryArmorHeader`, `inventoryWeaponHeader`, `inventoryEffectHeader` | `equipItemList`, `armorItemList`, `weaponItemList`, `effectItemList` | `menuClose` (hidden) |

The movie calls back into the plugin through its `FxDelegate`: `ShowStats` has `CloseMenu`, `NextMenu`, `Log`;
`ShowFactions` has `CloseMenu`, `PrevMenu`, `Log`; `ShowStatsInventory` has `CloseMenu`, `Log`. `NextMenu` and
`PrevMenu` are how the two screens lead to each other: the plugin closes one menu and opens the other (two UI
messages).

### What decides what is shown

The data is the player's actor values and a lot of rules, in JSON files the player can edit
(`SKSE\Plugins\SkyrimCharacterSheet\`): `_Player.json` has 116 stats, each with a `stats_column` (player, defence,
attack, magic, warrior, thief, none) and a `stats_inventory_column` (equip, armor, weapon, effect, none), an
`actor_value` and how to make the number, an `ending`, an `icon_string`; `_Menu.json` names the columns and menus;
`_Faction.json`, `_Champion.json`, `_Thane.json` say which quests and factions count; `_ModDetection.json` switches the
rows of Blade and Blunt, Hand to Hand, Skyrim Unbound, Armor Rating Rescaled and Skyrim Souls on and off. The
equipment column is built in C++ from the slots (`util::player::get_equipment`). The source's latest commit (still numbered 1.1.4.0) also
reads a `_Player_LastSeed.json` (Last Seed's hunger, thirst, fatigue and vitality) that the installed copy does not
have; its rows would arrive as rows like any other.

All of that stays the mod's. Lodestar does not recompute a stat: it reads what the mod put in its movie and draws that.
Whatever a config change, a mod detection or a translation adds shows up, as it would in the mod's own movie.

### Input

The mod listens for keys itself, in three places: a sink on `BSInputDeviceManager` (the open and close keys, `U` by
default), a hook on `MenuControls::ProcessEvent` (the inventory panel's keys, `0` by default, and the Tab menu's open
key when `tween_menu_only` is on), and the handler each sheet menu registers (Escape; the page keys `A`/`D`, the
arrows, the numpad 4 and 6, and pad codes). The open and close keys are the same set; each is a combination of
scan codes (`[22]`), and pad and mouse buttons are numbered after the keys (266 and up for the pad).

## What Lodestar does

### The sheet and the factions: one page, two screens, over the mod's own menus

**Shadow, with an own menu in front**, as UIExtensions does it (`07-uiextensions.md`). The mod's menus open as they
always do (its key, its pause, the open and close events other mods hear), Lodestar hides their movies as they are
built, and one page of its own stands in front of whichever of the two is open. The page has the two screens as tabs.

Why one page for two menus: the mod itself moves between them by closing one and opening the other, and a player
thinks of one sheet. Two shells would be two views, two loads of the page and a flicker between them.

The plugin side, `src/surfaces/charactersheet/`:

1. **Turned on** when the game has menus called `ShowStats` and `ShowFactions` once data is loaded, the surface's
   setting is on (Lodestar Settings lists it with the other surfaces) and Magelight is there. Lodestar's builder goes
   in front of each menu's own.
2. **Built hidden.** As the engine builds either menu, and the page is ready, Lodestar hides its movie (`_root._visible`,
   as every shadow does). The mod's `PostCreate` then fills it, hidden.
3. **Reading it back, not catching its writes.** The mod writes into the movie once and does not call anything of ours,
   so there is nothing to put a stand-in on (UIExtensions' way). Once the menu is open and two frames have passed, a
   Lodestar tick on the game thread reads the movie back: each text field's `text`, and each list's `dataProvider`
   (an array of objects, read with `GetArraySize`/`GetElement`/`GetMember`). That is the data in the mod's own words
   with the mod's own translations and rules, which is what the player would have seen. If a field or a list is not
   there (a changed movie), what is there is read, and a menu with no list at all is handed back to the mod's own movie
   with a line in the log.
4. **Lodestar's own menu.** Once the data is read, Lodestar opens a menu of its own with no movie (`Lodestar Character
   Sheet`, modal, as UIExtensions' is) and the page comes up in front of it with the data in its `show`. So the page
   never comes up empty, whatever order the engine does its work in, and the menus under it see a menu that takes
   input open above them whatever the mod's flags say. The own menu stays while either sheet menu is open, and a short
   grace (one second) covers the moment between the two as the mod changes screens.
5. **The page's answers** go through the mod's own callbacks, by name, on the open menu's `FxDelegate`:
   `CloseMenu` to close, `NextMenu` from the stats screen and `PrevMenu` from the factions screen to change screen.
   The mod then does what it always does (closes one menu, opens the other), Lodestar reads the new one back and sends
   the page an `update` with the other screen.
6. **When the page cannot come up** (not ready, host refused the keyboard, nothing read in three seconds), the movie
   comes into view and the mod's own sheet works as it always did.

The message contract: `docs/contracts/charactersheet.md`.

### The panel over the inventory and the magic menu

The mod opens `ShowStatsInventory` by itself when the Inventory (or, if `inventory_auto_show_magic`, the Magic) menu
opens. Lodestar already draws both menus in front of the game's, so the panel's movie, which the engine draws in the
game's own layer, would be behind Lodestar's page and its scrim.

**Decision: the panel is its own view, drawn beside Lodestar's page, not inside it.** A second Magelight view of the
same page (`charactersheet-panel`, panel layer, click-through, never takes the keyboard), raised above the inventory
page when it is shown and hidden when `ShowStatsInventory` closes. Reasons:

- The inventory page is shared by five menus (`items`). Putting the panel in it would mean changing a page and a
  contract this step does not own, and the panel would have to be added to Magic by itself as well.
- The panel follows the mod's menu, not Lodestar's: the mod decides when to open it (auto-show, its key, hiding it
  while the item is zoomed in the 3D preview). A view that follows `ShowStatsInventory` opening and closing keeps
  all of that and needs nothing from the inventory surface.
- It needs no input. The panel has no focus, so it can be a click-through view that never competes for the keyboard.

Where it sits: the right-hand band of the screen, above the item card, where the mod's own movie put it (its columns
start at about x 930 on a 1920 stage, from the top). Lodestar's list takes the left 800 px and the card the lower
right, so the band is free; the engine's 3D preview of the item is drawn in it too, as under the mod's own panel, which
the mod takes away itself when the item is zoomed. The panel is kept compact (four narrow columns, a dozen rows at
most, "+ N more" after that) so it covers as little of the preview as it can.

The panel is read back from the movie as the sheet is, and read again about four times a second while it is open: the
mod refreshes its lists after an equip change in a UI task of its own, and nothing is called that Lodestar could hear.
A change is sent only when the lists differ from the last send.

### The Tab menu hint

`ShowTweenHintMenu` is **not skinned in this step.** It opens only when `tween_menu_only` is on, and it is off in
the local `SkyrimCharacterSheet_Input.json`. The reason it cannot just be redrawn is in the next section: while
Lodestar's Tab menu holds the keyboard, the key the hint names does nothing.

### Keys while Lodestar holds the keyboard

Magelight, while a page has UI mode, mutes the engine keyboard device, so SKSE input sinks, input-dispatcher hooks and
`MenuControls` handlers do not hear keys (`magelight-ui` references, section 6). That decides what works:

| Key | In the game | With Lodestar's page up |
|---|---|---|
| Open the sheet (`U`) | the mod's sink opens `ShowStats` | **Works**, in play: no page is up. Does not work from the Tab menu or the inventory, where a page holds the keyboard. |
| Close the sheet (`U`) | the mod's sink closes it | The page closes on it: the plugin gives the page the close combinations from `_Input.json`. |
| Escape, pad B | closes | The page holds Escape and closes. |
| Page keys (next, previous) | the mod's handler | Not read. The page has its own keys (below). |
| Inventory panel key (`0`) | the mod's `MenuControls` hook toggles the panel | **Does not work** while Lodestar's inventory page is up. The panel follows `inventory_auto_show_inventory` and `_magic` only. |
| Tab menu open key with `tween_menu_only` | the hook opens the sheet from the Tab menu | **Does not work** under Lodestar's Tab menu. |

The last two need the Tab menu's page and the items page to forward one key each. That is a change to two pages that
are not this step's, so it is left as an open question (below).

## The page

- **Two screens as tabs.** Stats (six columns under a line of the character's facts) and Factions (three columns).
  Tabs, Q and E, LB and RB switch between them; Left at the first column and Right at the last go across too, so the
  nine columns read as one strip.
- **Columns of label and value rows**, each a Lodestar plate with its heading from the mod, rows with a painted icon,
  the name at the left and the figure at the right. Left and right move between columns, up and down along a column,
  PageUp and PageDown (the triggers) a window at a time. A row too long for its column is written out whole in a
  line under the columns while it is chosen. Nothing can be chosen to do anything: the sheet reads, it does not act.
- **The facts line**: name, level, race, open perks, beast form and XP, from the six fields under the mod's columns.
- **The mod's own words** are drawn as they come: column headings, row names, values with their endings. Where the
  mod gives no heading, the page names the column itself.
- **Icons.** The mod's `iconKey`s (`av_health`, `av_armor`, `default_misc`) name pictures in a Flash icon set, which a
  page cannot draw. The page maps each to one of Lodestar's painted icons (health, magicka, stamina, armor rating,
  damage, the skills, fire, frost and shock, weight) and uses the line icon of a diamond for any it does not know.
- **Empty states**: a new character (every row is there but values are zero: drawn as they are), a faction screen with
  nothing joined ("You belong to no faction yet"), and a sheet the mod gave nothing for.

## Decisions for review

- **One page, two tabs** for the sheet and the factions, in place of the mod's "next screen" button (which stays
  working: the page's tab calls it).
- **The page's own titles** ("Character", "Factions"). The mod's titles in the translation file ("Show Stats", "Show
  Factions") read as button labels, not names. The column headings are the mod's.
- **Left and right move across columns and screens.** The mod's `page_next_keys` and `page_previous_keys` are not used.
  Their defaults (`A`, `D`, the arrows) are the menu's own left and right, so the same key would do two things.
- **The panel is a view of its own** (above), compact, and does not take the keyboard.
- **Read back, not recomputed.** What the mod shows is what Lodestar draws, rule for rule.
- **Painted icons stand in** for the mod's Flash icon set. The pairing is in `web/packages/charactersheet/src/icons.js`.

## Not in this step

- The Tab menu hint (`ShowTweenHintMenu`).
- The mod's key for the panel and for the sheet from the Tab menu, while a Lodestar page holds the keyboard (open
  questions).
- Editing the mod's JSON from Lodestar's settings.
- Hand to Hand, Skyrim Unbound and the other detected mods' rows need nothing: they are rows in the lists.

## Open questions

1. **Forwarding two keys.** Lodestar's Tab menu (`hub`) and inventory (`items`) pages hold the keyboard, so the mod's
   panel key and, with `tween_menu_only`, its open key from the Tab menu are not heard there. To keep them, each page's
   `show` would carry the mod's key (the plugin reads `_Input.json` already) and the page would send `statskey` when it
   is pressed; the plugin then does what the mod's hook does (opens or closes `ShowStatsInventory`, opens
   `ShowStats`). About 15 lines in each page and its surface. They are outside this step: say if you want them.
2. **The panel over the 3D preview.** The panel and the engine's item preview share the upper right, as in the mod.
   The mod removes the panel while an item is zoomed; the panel here follows. If it is in the way in play, it can sit
   under the card instead.

## Plugin side built (2026-11-27)

`src/surfaces/charactersheet/` (surface `charactersheet`, on by default like the others, listed in Lodestar Settings as
"Skyrim Character Sheet"), with `Model.cpp` (no game headers) unit tested in `tests/CharacterSheetTests.cpp`: where
each column and fact lives in the movies, the page's state (empty rows, facts and columns left out), the panel
message, the mod's key combinations as key names, the page's `screen|serial|target`. It compiles and its tests
pass; it has not run in the game.

- **Shell and shadows.** The same pieces UIExtensions uses: `Core::Shadow` for `ShowStats`, `ShowFactions`,
  `ShowStatsInventory` and Lodestar's own menu, one `Core::MenuShell` for the own menu (opening over other menus, the
  pad as actions). The shadows go in from the surface's frame tick once the engine's table has the mod's menus: the mod
  registers them at the same message the surfaces start at, in no set order. The Bestiary's surface (on
  `browser-first`) uses the same core pieces and has no helper of its own to share; nothing here is Character Sheet
  specific in `Core`, so a later adapter for another C++-driven menu can do the same.
- **Reading.** `ReadScreen` takes `<root>.<field>.text` and `<root>.<list>.dataProvider` (array, elements'
  `displayName`, `displayValue`, `iconKey`) for each column in the tables of `Model.cpp`. Two frames' worth of time
  (40 ms) after the menu is built and while the engine has it open. A menu with not one list is the wrong movie: after
  three seconds it is given back.
- **The own menu** opens once a sheet is read, and closes a second after neither sheet menu is open. A request for the
  other screen calls `NextMenu` or `PrevMenu` on the open menu; the mod changes menus, the tick reads the new one and
  sends an `update`.
- **Closing** calls `CloseMenu` on whichever sheet menu is open and asks for Lodestar's menu to close.
  The mod closes a menu only by `UIMessageQueue` `kHide` (its `CloseMenu` callback, Escape and its key combos in its own
  input handler all end in that), and hears no key while the page has the keyboard (the Bestiary's first in-game test, 11-bestiary.md).
  So the plugin does not rely on the mod: a close that has not taken the sheet away a second later is repeated as the
  mod's own `kHide` on each sheet menu still open, and again every second until it is gone (`WatchClose`). The mod's menus carry no blur or
  close sound, so there is nothing else to undo.
- **The panel.** A second view `charactersheet-panel` of the same page (panel layer, click-through, raised when shown),
  made through `Host::CreateView` with the page's folder named, no change to `HudView`. The movie is hidden only when
  that view is ready. `ShowStatsInventory` is read every 15 frames while open and sent when the text differs.
- **The mod's close keys** are read from `Data\SKSE\Plugins\SkyrimCharacterSheet\SkyrimCharacterSheet_Input.json` when the
  surface starts.

Only the game can show:

- That the mod's menu is built and filled by the time 40 ms have passed, and that `GetVariable` reaches the lists'
  `dataProvider` as arrays holding the objects the mod pushed.
- That a text field's `text` is the plain text the mod set with `htmlText`.
- That the own menu opens above the mod's menu and the page comes up in front of both with the keyboard.
- That the gap between `ShowStats` closing and `ShowFactions` opening is shorter than the one second Lodestar's menu
  waits.
- That the mod's panel is read at the right moment after an equip change.
- That the second view of the page draws above Lodestar's inventory page, and that two views of one page load as one.

## Risks for the in-game pass

- **Reading the movie back.** That `GetVariable` reaches `_root.rootObj.<list>.dataProvider` as an array after the
  mod's `DataProvider(...)` call, and that the text fields' `text` is the plain text. The log says what was read, field
  by field, and falls back to the mod's movie.
- **Timing.** That the menu is built and filled by the time two frames have passed, on the engine's menu thread,
  and the menu is in the engine's open set. The tick waits two frames and for the menu to be open.
- **Changing screens.** The own menu surviving the one-second gap between `ShowStats` closing and `ShowFactions`
  opening (the mod sends the two messages one after the other).
- **Keys muted.** The table above is from Magelight's documentation, not tried with this mod.
- **Pause.** The sheet menus pause the game as the mod's flags say; with `pause_game` off they do not, and the page
  is the same.
- Ultralight: `docs/ultralight-risks.md`, the entries for this page.
