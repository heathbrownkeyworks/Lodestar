# Lodestar — surface map (01)

Every piece of interface the game has, what SkyUI does to it, what feeds it, who else touches it on a real mod
list, and the order Lodestar should take them in. It extends the milestones of [00-launch.md](00-launch.md)
section 4.2 past the notifications module. Written 2026-11-19.

Where each statement comes from:

- **[H]** CommonLibVR headers at the commit Lodestar builds against (`external/CommonLibVR`).
- **[M]** Magelight UI source and docs at 1.9.3 (`external/MagelightUI`).
- **[S]** SkyUI's public source (`github.com/schlangster/skyui`, master). The repo has no source for many of
  the SWFs SkyUI SE ships, so "SkyUI changes it" is only claimed where source exists.
- **[L]** A scan of the Nordic Souls mod folder (loose files only; files inside BSAs were not scanned, so
  counts are floors).
- **[E]** My estimate or proposal. Not verified.

## 1. Findings that shape everything

1. **The host gives no way to replace an engine menu.** Magelight has no API, event or document for
   intercepting, suppressing or hearing about a vanilla menu, and its own hotkeys refuse to open a view while
   the game is paused or the console is open [M]. Taking over a menu is Lodestar's own native work: Lodestar
   listens for menu events through CommonLib and opens its view from C++ with `RequestUIMode`, which is not
   refused because an engine menu is open [M].
2. **Lodestar's pages draw above every gameplay menu and below message boxes.** Pages draw in the host's
   overlay menu at depth 9 [M]. The game's menus sit at depth 0 to 5; `MessageBoxMenu`, `Tutorial Menu` and
   the load spinner are at 10, the console at 12, the cursor at 13 [H]. So a vanilla confirmation box appears
   over a Lodestar page with no work, and a Lodestar page can cover a vanilla menu that is still open
   underneath.
3. **Two ways to own a menu follow from that** [E]:
   - **Replace.** Stop the engine menu from opening and let Lodestar do everything natively. Right for menus
     with little engine state behind them.
   - **Shadow.** Let the engine menu open as usual, hide its movie, draw the Lodestar page over it, and send
     the player's actions through the engine menu's own callbacks. The engine keeps doing the pausing, the 3D
     item preview, the transfer rules and the open/close events other mods listen for. Right for menus with a
     lot of game logic behind them.

   Neither is proven. Section 6 lists the spikes.
4. **A page cannot read game data files.** It reads only `Data/Magelight/` and registered folders: no BSA, no
   SWF, no loose textures elsewhere [M]. Item and category icons therefore need a Lodestar-owned icon set, or
   textures handed over from C++ with `RegisterTextureImageEx` (GPU path only) [M].
5. **Nothing opens a view from the gamepad** [M]. The pad button that opens a menu has to be caught natively.
6. **No blur of the game behind a panel.** The host can freeze the 3D frame behind an opaque, pausing view on
   flat screens; anything translucent dims with CSS only [M].
7. **Memory can refuse a menu.** A UI-mode entry is refused with "low memory" under about 320 MB of free
   commit, and hidden views can be unloaded and come back empty [M]. Every owned menu needs the fallback rule
   of 00-launch: if Lodestar cannot draw it, the vanilla menu shows.
8. **MCM is the real dependency on SkyUI.** On this list at least 28 mods ship scripts that extend
   `SKI_ConfigBase`, 21 ship an MCM Helper config, 4 plugins name `SkyUI_SE.esp` as a master, and 2 mods use
   `SKI_WidgetBase` [L]. The config panel is driven by Papyrus calling into paths inside SkyUI's journal SWF
   (`_root.ConfigPanelFader.configPanel`) [S]. Section 5 covers what that means.

## 2. Menus

Size is the work to own the surface with the same function as SkyUI or vanilla: S (days), M (a week or two),
L (several weeks), XL (a project of its own) [E]. "Replaced here" counts mods on this list that ship a loose
copy of the menu's SWF [L]; Dear Diary Dark Mode and Untarnished UI between them reskin almost everything.

### 2.1 The hub and the item-list family

| Menu | What SkyUI does | What feeds it [H] | Engine flags [H] | Replaced here | Size, strategy |
|---|---|---|---|---|---|
| **TweenMenu** (Tab hub) | Ships a SWF; no source, change unknown | Almost nothing: `perkData` only. `CloseTweenMenu()` exists | Depth 0. Pauses, allows saving | 6, the most of any menu | **S, replace** |
| **FavoritesMenu** | Groups (8), group hotkeys, equip sets, category buttons [S] | `favorites` array of form plus inventory entry | Depth 3. Pauses, item menu | 2 | **M, replace or shadow** |
| **InventoryMenu** | Category bar, sortable columns, text search, icons, extended item card, quantity dialog [S] | `ItemList`, `ItemCard`, `BottomBar`; 3D preview through `Inventory3DManager` | Depth 0. Pauses, item menu | 3 | **L, shadow** |
| **MagicMenu** | Same list machinery; shout, power and active-effect columns [S] | `MagicItemList`, `ItemCard`, `BottomBar` | Depth 0. Pauses, item menu | 3 | **M** after Inventory |
| **ContainerMenu** | Same, plus the player/container tab switch [S] | `ItemList`, `ItemCard`, `BottomBar`; modes loot, steal, pickpocket, NPC; `OpenMenu(ref, mode)` | Depth 0. Pauses, item menu | 3 | **M** after Inventory |
| **BarterMenu** | Same, plus the buy/sell tab switch [S] | `ItemList`, `ItemCard`, `BottomBar`, player and merchant gold | Depth 0. Pauses, item menu | 3 | **M** after Container |
| **GiftMenu** | Built from the same components [S] | `ItemList`, `ItemCard`, value transferred, filter list | Depth 3. Pauses, item menu | 3 | **S** after Barter |
| **Crafting Menu** | List layouts for smithing, constructing, enchanting, alchemy; search; item renaming [S] | One `CraftingSubMenu` of four kinds, each with its own recipe or ingredient arrays | Depth 0. Does **not** pause | 4 | **L, shadow**; four screens |

The item-list family is one job done once and reused: the list, the category bar, the item card, the bottom
bar and the quantity dialog are shared in the engine [H] and in SkyUI [S], and should be in Lodestar.

### 2.2 Journal, map, character

| Menu | What SkyUI does | What feeds it [H] | Engine flags [H] | Replaced here | Size, strategy |
|---|---|---|---|---|---|
| **Journal Menu** | Adds the Mod Configuration entry and hosts the config panel; one tab-reload fix [S] | Three tab objects: quests, stats, system (saves, settings, controls) | Depth 5. Pauses, freezes the frame behind it | 3 | **XL**: three screens plus save/load and the settings pages |
| **MapMenu** | Location search panel, mouse-wheel zoom [S] | Map camera, marker arrays, local map; the map itself is the 3D world | Depth 3. Pauses, renders offscreen | 2 | **M** for the overlay (markers stay engine-drawn); the map itself is not ours |
| **StatsMenu** (skills) | Ships a SWF; no source, change unknown | 3D skydome, constellations, camera, skill trees | Depth 3. Pauses, 3D | 2 | **XL**; leave until last or leave vanilla |
| **LevelUp Menu** | Unknown | One flag and a callback | Depth 3. Modal | 2 | **S** |
| **RaceSex Menu** | Unknown | Camera, slider arrays | Depth 3 | 1 (RaceMenu patch) | **L**: Lodestar's page in front of RaceMenu's, which keeps doing the edits (`docs/contracts/racemenu.md`) |

### 2.3 Dialogs and small menus

| Menu | What SkyUI does | What feeds it [H] | Engine flags [H] | Replaced here | Size, strategy |
|---|---|---|---|---|---|
| **MessageBoxMenu** | Y/N/A shortcuts, shrinks long text, can load another movie in its place (the hook MCM dialogs use) [S] | A LIFO queue; `QueueMessage`, `SelectOption` | Depth 10, above our pages. Modal | 2 | **M**; can stay vanilla for a long time because it draws over us |
| **Dialogue Menu** | Unknown | Topic array | Depth 3. Does not pause | 2 | **M**; high visibility, many dialogue mods |
| **Sleep/Wait Menu** | Unknown | Timer, sleeping flag; `ToggleOpenMenu` | Depth 4. Pauses | 2 | **S** |
| **Training Menu** | Unknown | Trainer, skill, cost | Depth 3. Pauses | 2 | **S** |
| **Lockpicking Menu** | Unknown | 3D lock models, pick angles | Depth 3. Pauses, 3D | 2 | **L**; the 3D is the menu. Late or never |
| **Book Menu** | Unknown | 3D book model, page textures | Depth 1. Pauses, 3D | 3 | **L**; late or never |
| **Tutorial Menu** | Unknown | A message | Depth 10. Modal | 2 | **S**; low value |
| Text entry (`textentry.swf`, not a menu class) | Ships a SWF; no source | Used for naming and by MCM input | — | 1 | **S**; a Lodestar dialog covers our own needs |

### 2.4 Outside play, and never

| Menu | Note | Decision |
|---|---|---|
| Main Menu | Depth 0. Magelight can show pages here on flat since 1.7.1 [M] | Late, optional |
| Loading Menu | Depth 9, the same as our pages; no documented way to draw a page on a load screen [M] | Leave to existing mods |
| Console, Cursor Menu, Fader Menu, Mist Menu, LoadWaitSpinner, SafeZoneMenu, Kinect Menu, Credits Menu, TitleSequence Menu, Creation Club Menu, Mod Manager Menu, Console Native UI Menu | Engine plumbing or storefront | **Never** |
| WSActivateRollover | VR only [H] | With VR, if ever |

## 3. HUD

The HUD is one engine menu (depth 2, always open) made of objects that each read HUD messages [H].
SkyUI adds a widget loader and one widget; the source for its `hudmenu.swf` is not public [S]. The third
column names mods that are installed on this list [L]; which element each one covers is from general
knowledge of those mods, not from the scan.

| Element | Engine side [H] | Installed here that covers it | Size | Decision |
|---|---|---|---|---|
| Corner notifications | HUD message type 1 | TrueHUD's recent-loot list takes item lines | — | **Owned** (module 1) |
| Centre banners: quest, objective, skill, word, dragon soul, discovery | `HUDNotifications`, types 14 to 22 and 26 | — | M | Next HUD piece; already listed as "later" in 00-launch |
| Location name, hint text | Types 29, 30 | — | S | With the banners |
| Active effects | Not vanilla HUD; SkyUI's widget, off by default [S] | — | M | Yes: the one HUD piece SkyUI itself adds |
| Health, magicka, stamina | `ActorValueMeter` x3, types 11 to 13 | TrueHUD, SkyHUD, Untarnished | M | Late; crowded |
| Enchant charge | `HUDChargeMeter` | SkyHUD | S | With vitals |
| Shout cooldown | `ShoutMeter` | SkyHUD, Casting Bar | S | With the compass |
| Compass | `Compass` | Compass Navigation Overhaul, SkyHUD | L | Late; CNO owns it for most players |
| Crosshair and activate prompt | Types 2 to 4, 24, 28, 31, 33 | moreHUD, QuickLoot IE, TrueHUD | L | Late; the most hooked element |
| Enemy health | Part of the HUD movie | TrueHUD | M | Probably never |
| Stealth eye | `StealthMeter` | SkyHUD | S | With the crosshair |
| Subtitles | Types 5, 6, 9 | — | S | Cheap and uncontested; a good early HUD piece |
| Arrow count, favor, survival | Types 7, 27, 35 | — | S each | With vitals |
| Third-party widgets | SkyUI's `SKI_WidgetBase`: a mod loads its SWF into the HUD [S] | 2 mods | — | Cannot be hosted by a web page; they keep working only while SkyUI's HUD pieces stay installed |

HUD pieces that update every frame (compass, crosshair, meters) are the hardest test of "zero cost when
idle" and of the 60 fps page cap [M]. That and the crowding are why the HUD comes after the menus.

## 4. Shared pieces to build once

| Piece | Used by | Notes |
|---|---|---|
| Menu shell | Every menu | Takes focus and pause, dims the game, owns Escape and the pad's B, restores the game cleanly on load screens and forced closes [M], and falls back to the vanilla menu on any refusal |
| Takeover service | Every menu | The replace and shadow mechanisms of section 1, once each, in Core |
| Input map and hint bar | Every menu | Mouse, keyboard and pad; glyphs from the host's `getPrompt` [M]; a native catcher for the pad button that opens a menu |
| List | Item family, favorites, crafting, map search, journal, MCM | Virtualised rows, sortable columns, text search, category filter. The host's pad navigation has a `getCandidates` hook meant for this [M] |
| Item card | Item family, crafting, favorites | SkyUI's extended fields as the baseline [S] |
| Icon set | Item family, favorites, map | Lodestar-owned, loaded from our own folder (finding 4) |
| 3D item preview | Inventory, container, barter, crafting | Stays engine-rendered; the page leaves a clear region for it. Depends on the shadow spike |
| Dialogs | Everywhere | Confirm, quantity slider, text input, list pick, colour, key capture. MCM needs all six [S] |
| Sound map | Everywhere | Vanilla `UI*` descriptors through the host [M] |
| State rebuild | Everywhere | One message that rebuilds a page from nothing, because hidden pages can be unloaded [M] |
| Entry registry | Tab menu | A drop-in file format so other mods add hub entries, replacing what Tween Menu Overhaul add-ons do by editing the SWF |

## 5. MCM

What mods depend on [S]:

- A quest script extending `SKI_ConfigBase`, registered with `SKI_ConfigManager` (limit 128 configs).
- Eight option types (empty, header, text, toggle, slider, menu, colour, keymap) plus input in API version 4;
  128 option cells per page; state options; `ShowMessage`; custom SWF or DDS content in the panel.
- The panel itself is SkyUI's SWF inside the journal, driven from Papyrus by `UI.Invoke` on fixed paths.
- MCM Helper builds on the same scripts and panel.

Options [E]:

| | What it means | Cost |
|---|---|---|
| **A. Keep SkyUI installed** | Lodestar owns surfaces one by one; `SkyUI_SE.esp`, the `SKI_` scripts and the config panel stay SkyUI's. The Mod Configuration entry keeps opening SkyUI's panel | None now. Lodestar is not yet a full replacement, and the journal has to stay SkyUI's (or shadowed) while this lasts |
| **B. Lodestar draws the panel** | Keep SkyUI's scripts and ESP; replace only the panel with a Lodestar page that answers the same calls | Large. Papyrus addresses paths inside a SWF, so this needs a shim movie or a native hook on those calls. Custom SWF content in configs cannot be shown in a page |
| **C. Lodestar is the MCM** | Lodestar ships its own implementation of the `SKI_` scripts and a native config host | Largest. Needs an ESP and Papyrus (00-launch question 7), a compatibility promise to every MCM mod, and clarity on whether SkyUI's script API may be reimplemented and shipped |

Recommendation: **A until the item menus are done, then B.** C only if SkyUI's licence terms and your no-ESP
rule both allow it. I have not read SkyUI's licence.

## 6. Spikes before committing

| # | Question | Passes when |
|---|---|---|
| S1 | Replace: can Lodestar stop `TweenMenu` opening and show its own view from the same key press, on keyboard and pad? | The hub opens in one press with no vanilla flash, closes cleanly, and Skills, Items, Magic and Map still open their vanilla menus from it |
| S2 | Open latency of a prepainted, focused, pausing view | Press to first painted frame is in the same range as the notification window (10 to 80 ms) |
| S3 | Shadow: can a page sit over a hidden `InventoryMenu` and drive it? | Select, equip, drop and favourite work through the engine's callbacks; the 3D preview shows through a clear region; other mods still see the menu's open and close events |
| S4 | List scale | A 2,000-row inventory scrolls and sorts at 60 fps in Ultralight, and its data arrives without hitting the 256-queued-calls limit [M] |
| S5 | Icons | One of the two icon routes of finding 4 gives sharp icons at every UI scale |
| S6 | What other mods lose | For each owned menu, list what on this mod list injects into its SWF (moreHUD Inventory Edition, LoreBox, Character Suggestor, the Tween Menu Overhaul add-ons, Custom Skills Framework) and decide: provide an equivalent, or document the loss |

S1 and S2 gate the Tab menu. S3 to S5 gate the item family.

### 6.1 Results: S1 and S2 (AE 1.6.1170, Magelight UI 1.9.3, 2026-11-19)

Run with the spike in `src/surfaces/hub` in its "shadow" mode: Lodestar's builder replaces the engine's in
`UI::menuMap`, the game's own `TweenMenu` is built with `_root._visible` false, and the page drives it through
the callbacks its movie would have called. Eleven opens in one session, keyboard and pad.

**S1 passes in shadow mode.**

- Every open came through the builder. Which of them were opened from the pad is not in the log.
- Skills, Magic, Items and Map each opened on the first request, with `HighlightMenu(n)` then
  `OpenHighlightedMenu(n)`: Skills 1, Magic 2, Inventory 3, Map 4 (0 is "None"). Skills opened within 1 ms,
  the others 65 to 230 ms later. The engine did not need `OpenAnimFinished` first.
- Leaving any of the four also closed the Tab menu, out to the game. The hub never has to come back from one.
  The Tab menu closes as the map opens; under Skills, Magic and Items it stays open until they close.
- Tab closes through the page, Escape and the pad's B through the host's UI-mode exit. The d-pad works through
  the host's pad-as-keys layer.
- No frame of the vanilla menu shows (confirmed by eye in game).
- "replace" mode (a bare stand-in menu, Lodestar opening the four menus itself) was never run. Shadow needs
  nothing it offers, so it is dropped: shadow is the takeover strategy for the Tab menu.

**S2 passes.** Timed from the engine building the menu, which happens on its input thread in the frame of the
key press:

| | First open of the session | The other ten |
|---|---|---|
| Page shown and UI mode asked for | 14.7 ms | 4.4 to 5.0 ms |
| Page has the keyboard | 35.0 ms | 19.7 to 26.2 ms |
| First painted frame | 45.6 ms | 20.8 to 26.6 ms, once 35.2 ms |

The view was not pausing on its own (the game's hidden menu pauses), so a pausing view is still unmeasured.

What the menu shell takes from this:

- The engine builds menus and sends their open events on its input thread, not the main thread. Anything a
  builder or a `MenuOpenCloseEvent` sink touches is shared with the game thread.
- A channel name goes one way only. A message the plugin sends on a name it also listens on reaches no
  handler in the page, with no error.
- A refused UI mode must fall back to the game's own menu. The spike closes the menu instead.

## 7. Order

| Step | Surface | Why here |
|---|---|---|
| 0 | Core v0 and notifications to done (00-launch M2, M3) | Every surface needs the registry, settings store, theme and HUD-visibility service |
| 1 | Menu shell, takeover service, input map (S1, S2) | Needed by settings and history as well as by every menu |
| 2 | **Tab menu**, with the settings panel and notification history opened from it (00-launch M5, M6) | Smallest real menu; the most replaced file on this list, so players clearly want it changed; the natural home for Lodestar's own screens |
| 3 | Favorites | Small list, used constantly, first user of the list and item card |
| 4 | Centre banners, subtitles, active effects | Uncontested HUD pieces that reuse the notification work |
| 5 | Inventory, then Magic, Container, Barter, Gift (S3 to S6) | The heart of SkyUI; one shared build |
| 6 | Crafting | Reuses the list; four screens |
| 7 | Dialogs: message box, quantity, text entry | Needed in full by MCM; vanilla ones work over our pages until then |
| 8 | Journal, then MCM option B | The largest single menu, and the step that lets SkyUI's SWFs go |
| 9 | Map overlay, Sleep/Wait, Training, LevelUp, Dialogue | Independent, any order |
| 10 | Vitals, compass, crosshair | Only if there is demand; crowded by good existing mods |
| Never | Skills constellation, lockpicking, book, console and plumbing | 3D-first or owned by others |

## 8. Decisions needed from you

1. **MCM**: option A now, as recommended?
2. **"Replacement for SkyUI"**: is it acceptable that SkyUI stays installed as the MCM layer until step 8?
3. **What players lose** (S6): provide extension points for other mods' additions, or accept the losses per
   surface and document them?
4. **HUD scope**: stop at step 4's pieces unless there is demand?
5. **SE 1.5.97**: some functions have no SE address in CommonLib (for example `BarterMenu::OpenMenu`) [H].
   Is AE-first acceptable for menus, with SE verified per surface?
