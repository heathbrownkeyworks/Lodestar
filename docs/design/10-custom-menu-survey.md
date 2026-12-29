# Mods that bring their own screens: what Lodestar does not draw yet

2026-11-27. Goal: after The Dragonborn's Bestiary, which other mods in the load order show the player a screen
of their own, so Lodestar can skin them one adapter at a time? This is the survey and a recommendation. Nothing is
built. Read-only: no code changed.

## How it was found

Every mod switched on (`+`) in `Lodestar Test` or `Nordic Souls - ENB` (1,981 mods together; `Lodestar Test` has 1,946,
ENB 1,974), looked at four ways:

1. **SKSE plugins**: every `SKSE\Plugins\*.dll` (192 mods have one), strings searched for `.swf`, `_root.`,
   `CustomMenu`, menu registration, ImGui, PrismaUI, Magelight, SKSE Menu Framework. Then the mods that matched were
   read closer (menu names, the movie's function names, source paths).
2. **Loose SWFs** under `interface\` (58 mods). Vanilla-menu replacements and skins (Untarnished, Dear Diary, Tween Menu
   Overhaul, B612's own reskins and so on) were set aside, as was `interface\exported\widgets`.
3. **Papyrus that opens `CustomMenu`**: every loose `.pex` that mentions it. Outside UIExtensions this gave B612,
   Biggie Traits, Hotkey Reminder and Swiftly Order Squad. The archives that hold SWFs were read by file
   list; Fertility Mode's and VioLens' `UILib_1` was unpacked and read.4. **ImGui, PrismaUI, Magelight, SKSE Menu Framework** users, from the same strings.

What this cannot see: scripts inside archives other than the two UILib ones (a mod that keeps its `.pex` in a BSA and
opens `CustomMenu` would be missed; every archive's file list was read for SWFs, and the only menu movies found were UIExtensions', UILib's, Streamlined Fishing's and RaceMenu's),
and a plugin that builds its movie from a path it computes at run time (none was found that way). No PrismaUI plugin is
enabled in either profile. The Creation Club files add no menu movie.

`Lodestar Test` lacks QuickLoot IE, TrueHUD, moreHUD, BTPS, SkyUI and the other HUD mods; those are ENB only. Where it
matters the tables say which profile has the mod.

## Already covered or not Lodestar's job

| Mod | Why it needs nothing here |
|---|---|
| AddItemMenu (both builds), Poser Hotkeys Plus, CBBE 3BA, Phenderix Weather Changer, Dress Up Lover, The New Gentleman, A Horse's Life, MCM Recorder | UIExtensions' list, text entry and wheel: `07-uiextensions.md`, built and checked in game. |
| Horde, Romantasy, Tailor, Phantasm | Draw with Magelight already (their own pages). Nothing to skin. |
| RaceMenu, Chroma (adds a RaceMenu panel) | The character menu replaces RaceMenu's screen. |
| Tween Menu Overhaul, Untarnished UI, Dear Diary, Infinity UI, Loading Menu Overhaul, Convenient Reading UI | Replacement movies for the game's own menus; they belong to the menu they replace. |
| TrueHUD, Casting Bar, Oxygen Meter 2, Compass Navigation Overhaul, Contextual Crosshair, moreHUD, BTPS (its overlay is a `DebugOverlayMenu` selection marker) | HUD pieces, not screens. They are the HUD and widget-skin work of `04` and `08`. Dynamic Tooltips is probably the same; its strings only showed an SKSE Menu Framework page (not checked further). |
| Character Suggestor, LoreBox, Inventory Injector, Constructible Object Custom Keyword System, Custom Skills Framework | Inject into a vanilla menu's movie (inventory, crafting, skills). They follow that menu. |

## Mods that show their own screen

Ranked by how much a typical player sees them (my estimate: how often it opens in ordinary play, then how many people
install it). Profile column: **both**, or the one that has it.

| # | Mod | Profile | Screen it shows | Draws with |
|---|---|---|---|---|
| 1 | **QuickLoot IE** | ENB | The loot list when the crosshair is on a container or body | Own IMenu, C++ |
| 2 | **Skyrim Character Sheet** | both | Stats sheet, faction sheet, stats panel over the inventory, tween-menu hint | 4 own IMenus, C++ |
| 3 | **The Dragonborn's Bestiary** | both | Full-screen creature book, journal entry | Own IMenu, C++ |
| 4 | **Swiftly Order Squad** (Quick Follower Commands) | both | Follower command menu on a hotkey | `CustomMenu`, Papyrus |
| 5 | **Biggie Traits** (with **B612**) | both | Trait pick at the start, homeowner papers, mortgage | `CustomMenu`, Papyrus |
| 6 | **Streamlined Fishing** | both | Quick item (bait, rod) list | `CustomMenu`, Papyrus |
| 7 | **Hotkey Reminder** | both | Keyboard cheat sheet | `CustomMenu`, Papyrus |
| 8 | **UILib 1** (in VioLens and Fertility Mode) | both / Lodestar Test | A list and a text prompt, from their config pages | `CustomMenu`, Papyrus |
| 9 | **Screen Archer Menu** | both | Photo and pose tool | Own IMenu, C++ |
| 10 | **SkyInteract** | both | Interaction list over the HUD | HUD movie clip, Papyrus |
| 11 | **Awww** (test build) | both | Cursor and scene HUD during a scene | Own IMenu, C++ |
| 12 | ImGui and Menu Framework windows | both | Settings and tool windows | Dear ImGui |

Details follow in the order of the table.

### 1. QuickLoot IE

- **Menu and movie:** `LootMenu`; `Data\Interface\LootMenuIE.swf` (an older `LootMenu.swf` is refused: "installed
  version of LootMenuIE.swf"). Untarnished UI's QuickLootIE patch ships its own `LootMenuIE.swf` in ENB.
- **Root and functions:** `_root.lootMenu` with `itemList`, `title`, `weight`, `buttonBar`, `infoBar`. The plugin builds
  a `dataProvider` of entries (`displayName`, `iconLabel`, `textColor`, `formType`, `weightClass`, `enchanted`,
  `knownEnchanted`, `specialEnchanted`, `soulSize`, `gemSize`, `bookType`, `teachesSpell`, `teachesSkill`, `equipSlot`,
  `partMask`, `baseDamage`, `critDamage`, `valuePerWeight` and so on), sets `selectedIndex`, calls `invalidateData`, and
  hides or shows the menu. Button texts (`sTake`, `sTakeAll`, `sSearch`, `sSteal`, `sStealFrom`) come from translation.
  Item icons come from the inventory movie's icon set (`showItemIcons`).
- **Data:** C++ only; no Papyrus. Open and close are on a menu event; it follows the crosshair every frame.
- **Plugin API:** other mods register open/close/take handlers (`kRegisterOpenLootMenuHandler`,
  `kRegisterTakeItemHandler`, ...). A skin that shadows the movie leaves these working, because the plugin keeps
  running underneath.
- **Source:** public, `github.com/MissCorruption/QuickLootIE` (fork of QuickLootEE). Nexus 120075.
- **Size:** S as a list (one column, an info bar, two buttons). The difficulty is that it sits over the world, is
  always on screen while looting and must not take input focus from the game. It is closer to a HUD piece than a menu.
- **Notes:** Only ENB has it. Lodestar already draws the container menu it replaces; the icon problem (finding 4 of `01`)
  applies again.

### 2. Skyrim Character Sheet

- **Menus and movies** (all loose in `interface\`): `ShowStats.swf` (stats sheet), `ShowFactions.swf`,
  `ShowStatsInventory.swf` (a panel next to the inventory or magic list), `ShowTweenHintMenu.swf` (key hint in the
  tween menu). Plugin classes `stats_menu`, `faction_menu`, `stats_inventory_menu`, `tween_hint_menu`.
- **Root:** `_root.rootObj` (item lists `armorItemList`, `attackItemList`, `defenceItemList`, `championItemList`,
  `effectItemList`, plus value fields such as `beast`, `championCount`); closing through `_root.rootObj.menuClose`.
- **Data:** C++ walks the player's stats and writes them into those lists. What a column shows is data, not code: the
  JSON files under `SKSE\Plugins\SkyrimCharacterSheet\` (`_Menu.json` columns and `$` titles, `_Player`, `_Faction`,
  `_Champion`, `_Thane`, `_Keys`, `_Input`, `_ModDetection`). It detects Blade and Blunt, Hand to Hand, Skyrim Unbound,
  Armor Rating Rescaled and Skyrim Souls and adds their stats. Text keys come from `Interface\Translations`.
- **Source:** public, `github.com/mlthelama/SkyrimCharacterSheet` (found from a search, not opened). Nexus 56069.
- **Size:** M: four screens, but all are tables of label and value in columns. The stats panel opens over the
  inventory and magic menus Lodestar already shadows, so it has to sit beside Lodestar's page, not behind it.
- **Notes:** The one adapter with many screens that every player with it sees on a key press.

### 3. The Dragonborn's Bestiary

- **Menu and movie:** `BestiaryMenu`; `bestiarymenu.swf` (the loose copy in ENB is Untarnished's patch). Root
  `_root.BestiaryMenu_mc`. Opened by a key (K default, set in `Data\Dragonborns Bestiary.ini`), by `Open` in Papyrus, or
  from a **Bestiary entry the plugin adds to the journal's System page** (`_root.QuestJournalFader.Menu_mc.SystemFader.Page_mc`,
  `SetShowMod`; `iEnableSystemMenuOption`).
- **Functions seen in the plugin:** `getAllCreaturesLists`, `getGamepadStatus`, `getLabelText`, `getLastEntry`,
  `getResistanceMod`, `sendLastEntry`. The brief that started this survey gives the call as
  `_root.BestiaryMenu_mc.getAllCreaturesLists`; the exact argument shapes are for the adapter session to read from the movie.
- **Data files the movie reads:** `Interface\creatures\categories.json` (ten categories) and one folder per creature,
  `creatures\<category>\<creature>\` with `<creature>.json`, `<creature>_LOOT.json`, `<creature>_RESIST.json`, `<creature>.dds`
  (the portrait). Unlocks are saved in the SKSE cosave (`BestiaryDataMap`); `UnlockEntry`, `SetBlocked`, `Open` are Papyrus.
  Add-on mods drop more creature folders. Keywords come from SPID/KID rules named `Bestiary<id>`.
- **Also:** `BestiaryWidget` (HUD, `exported\widgets\bestiary`, size and place from the INI) is a widget and goes with
  the widget skins; a first-open tutorial hint goes through `HUDMovieBaseInstance.ShowTutorialHintText`.
- **Source:** public, a "GitHub Source" link on the Nexus page; repo path in the DLL is `Dragonborns-Bestiary-SE`
  (not opened). Nexus 123521, v1.5.2.
- **Size:** L: a book-style screen (category list, creature list, portrait, text, resistances and loot tabs, gamepad
  mode). The portraits are DDS in the game folder: a page cannot read them (finding 4 of `01`), so C++ converts them or
  hands over textures.

### 4. Swiftly Order Squad (Quick Follower Commands)

- **Menu and movie:** `CustomMenu` with `mfc_menu.swf` (+ `mfc_assets.swf`); root `_root.QuickFollowerMenu_mc`.
- **Data in:** Papyrus. `UI.OpenCustomMenu("mfc_menu")`, then a `UICallback` to `getFollowersFromString` with two comma
  strings (`Name,FormID,Name,FormID,...` enabled and disabled followers). The movie shows them and sends mod events
  back (`SendModEvent`: `FollowerCallback`, `FollowerDisableCallback`, `CloseMenuNoChoice`) that
  `qfcAliasScript` and `qfcManageScript` read.
- **Source:** the Papyrus ships with the mod (`Source\Scripts`); the movie's source does not.
- **Size:** S: a list of followers with a command per row and a toggle. High value for a follower-heavy list like this one.

### 5. Biggie Traits with B612

- **Menus:** (a) the **trait pick** (`b612_traitsmenut.swf`, root `_root.Traits_mc`: `addItem`, `setMaxSelection`,
  `setMinSelection`, `render`; `Traits_QuestScript` through B612's `b612_TraitsMenu`); (b) **homeowner papers**
  (`HomeownerPapers.swf` or Untarnished's `homeowner.swf`, root `_root.Menu_mc`: `setupButtons`, `setData`; returns
  `activeItemIndex`; opens as `UI.OpenCustomMenu("HomeownerPapers")`/`"homeowner"`); (c) `ResetTrait.swf` (**corrected 2026-11-27, `13-custom-menus.md`:** not a `CustomMenu` movie; Biggie's script loads it into `MagicMenu`, so it belongs to the magic page).
- **Data in:** Papyrus `UI.Invoke*` on `CustomMenu`; answers as mod events and `UI.GetInt`. B612 is a library
  (selection list, accordion slider, quantity slider, item and spell select, training menu, notification manager, a
  spin icon, an announcement widget); **only Biggie Traits uses it** in this list.
- **Source:** Papyrus public (shipped); B612's Papyrus is `.pex` only (decompiled for this survey), movies without source.
- **Size:** M for the trait pick (a list with a detail pane and min and max selection, as built; first read as a card grid), S each for the other two.

### 6. Streamlined Fishing

- **Menu and movie:** `CustomMenu` with `quickitemmenu.swf` (from the mod's archive; the ActionScript and FLA ship in
  `Source\Interface`). Root `_root.MenuHolder.Menu_mc`. A centred list of items.
- **Data:** Papyrus `QuickItemMenu.psc` registers three mod events and fills the list; the movie answers
  `QuickItemMenu_LoadMenu`, `QuickItemMenu_SelectItem` (mod name, form ID) and `QuickItemMenu_CloseMenu`, then `skse.CloseMenu("CustomMenu")`.
  This is the same pattern as UIExtensions' selection menu.
- **Size:** S.

### 7. Hotkey Reminder

- **Menu and movie:** `CustomMenu` with `HotkeyReminder.swf`; root `_root.keyboard`.
- **Data:** `setPresetColors`, optional `disableEdit`, `setData` with a JSON text from `Data\Interface\hotkeysreminder_data.json`
  (or the default file). The player can edit the layout in the menu: the movie sends the new JSON back as a mod event
  and the script writes the file (`MiscUtil.WriteToFile`).
- **Source:** `.pex` only. **Size:** M: a drawn keyboard, which is not a list. Low reach; skip unless it is wanted.

### 8. UILib 1 (VioLens, Fertility Mode)

- **Menus:** `CustomMenu` with `uilib/uilib_1_listmenu` (root `_root.listDialog`: `setPlatform`, `initListData`,
  `initListParams`) and `uilib/uilib_1_textinputmenu` (root `_root.textInputDialog`: `setPlatform`, `initData`), with
  `uilib_1_notificationarea.swf` loaded into the HUD for popups. Mod events `UILIB_1_listMenuOpen/Close`,
  `UILIB_1_textInputOpen/Close`.
- **Used by:** VioLens' config menu, and Fertility Mode (Lodestar Test only). Both carry the same script and movies in
  their archives, so it behaves like UIExtensions' copies in `07`.
- **Source:** `UILib_1.psc` ships in both archives. **Size:** S, and shares its pages with the UIExtensions list and text entry.

### 9. Screen Archer Menu (Skyrim AE)

- **Menu and movie:** `ScreenArcherMenu` (plugin `samrim.dll`, built on `RegisterMenu`), `ScreenArcherMenu.swf`;
  root `_root.ScreenArcherMenu_mc`, with `listSliders`, `rotateTool`, and bone, node and light overlays drawn on the
  world (`boneOverlay.boneMarkers`, `lightOverlay.lights`). It also reads and writes body morphs, camera, skeleton,
  console and its own input. Config is YAML. No Nexus id in the mod folder (hand-installed).
- **Source:** the Fallout 4 original is public (author maximusmaxy); a repo for this AE build was not found.
- **Size:** XL. Many sliders and tools, 3D overlays the page cannot draw (a page can leave a clear region, as the item
  preview does). A photographer's tool few players open. Not recommended.

### 10. SkyInteract

- **How it draws:** not a menu. Papyrus loads `skyinteract_movie.swf` into `_root.HUDMovieBaseInstance.skyinteract_instance`
  and calls `Menu_mc.add`, `remove`, `clear`, `setPosition`, `setScale`. It is a HUD panel, like a widget; it belongs with
  `08-widget-skins.md` if it is wanted. Source: Papyrus shipped.

### 11. Awww (test build)

- Registers a menu that opens only during a scene and draws a cursor and HUD from `Interface\Awww.swf`, with a page in
  SKSE Menu Framework. No Nexus id (a test build).
- **Decided (2026-11-27): third-party mod, not skinned.** It is a newer mod with an active author, who can
  fix his own screen.

### 12. ImGui and SKSE Menu Framework windows (noted; not skinnable)

Drawn by Dear ImGui over the swap chain, so Lodestar cannot restyle them. Decision (2026-11-26): do not touch SKSE
Menu Framework; its pages are left out of the table.

| Mod | Window | Opens with |
|---|---|---|
| Modex (AddItemMenu's successor) | Mod and item explorer; its own hotkey popup | Key set in its INI |
| Immersive Equipment Displays | Full config UI (`ImmersiveEquipmentDisplays_ImGui.ini`); source `github.com/SlavicPotato/ied-dev` | Hotkey |
| Open Animation Replacer (+ RaySense) | Config and conditions editor ("Menu key") | Hotkey |
| KreatE | Real-time weather, cell-lighting and imagespace editor; opens with END; blocks mouse and keyboard | END |
| PhotoMode (powerofthree) | Photo mode: ImGui panels, overlays, filters; also lists `CustomMenu` among menus it ignores | Hotkey |
| Rumble | "Rumble Config Menu" | Key |
| Native Mesh Light Flicker Fix | Overlay with a toggle key | Key |
| Better Facial Animations, Dynamic Tooltips, Awww | Pages inside SKSE Menu Framework | The framework's key |

No plugin in either profile uses PrismaUI.

## What the Papyrus group shares

Mods 4 to 8 (and the UIExtensions ones already done) all work the same way: open `CustomMenu` with a movie, call that
movie's functions with `UI.Invoke*` or `UICallback`, wait for mod events, and close with `skse.CloseMenu("CustomMenu")`.
That is the case `07` solved by catching the movie in `CustomMenu` and putting stand-in functions in its place, with
no script replaced. The surface (`src/surfaces/uiext/`) recognises a movie by its root name. The new ones add these
roots, which is the whole of the engine side:

| Root the surface would learn | Mod | Functions to stand in for |
|---|---|---|
| `_root.QuickFollowerMenu_mc` | Swiftly Order Squad | `getFollowersFromString` |
| `_root.Traits_mc` | B612 / Biggie Traits | `addItem`, `setMaxSelection`, `setMinSelection`, `render` |
| `_root.Menu_mc` (homeowner) | Biggie Traits | `setupButtons`, `setData` |
| `_root.MenuHolder.Menu_mc` | Streamlined Fishing | its entries call |
| `_root.keyboard` | Hotkey Reminder | `setPresetColors`, `disableEdit`, `setData` |
| `_root.listDialog`, `_root.textInputDialog` | UILib 1 | `initListData`, `initListParams`, `initData`, `setPlatform` |

`_root.Menu_mc` is not a unique name (UIExtensions' selection menu and other movies use it too), so those two need the
movie's file name as well as its root. The new pages are small except the trait pick and the keyboard.

The C++-driven ones (1, 2, 3, 9, 11) are different. Each plugin registers its own `IMenu`, builds its movie, and
calls its functions from C++. Lodestar shadows them as it does `TweenMenu`: take the builder, hide the movie, replace
the data functions with C++ ones, draw the page. Each needs its own adapter.

## Recommendation: what to skin first

1. **Skyrim Character Sheet** first after the Bestiary. Public source, four tables of text, every player who has it
   sees it, and no art problem (no portraits). It also tests the "page beside a menu Lodestar already draws" case
   (the stats panel over the inventory), which the Bestiary does not.
2. **The Papyrus `CustomMenu` group in one go**, starting with Swiftly Order Squad's follower menu and Streamlined
   Fishing's quick list. These are an extension of `07` (more roots in the same surface, small pages), so they cost the
   least per mod and cover five mods. Biggie Traits' trait pick comes in the same batch because it is the only one of
   them a new game always shows.
3. **QuickLoot IE**, but as a HUD-weight piece, after the shadow works for the others. (**Decided, 2026-11-27: no
   adapter.** Lodestar gets its own quick loot, built from scratch in a separate session; the old mod is not skinned.)
   Original reasoning: It is the most seen of all
   (every container) and public, but it is real-time and sits over the world, so it is its own risk: focus, frame
   cost, and the plugin API its dependants use. ENB profile only, so it needs enabling in `Lodestar Test` to test.
4. **Leave alone:** Screen Archer Menu (XL, niche, 3D overlays), Hotkey Reminder (drawn keyboard, low reach), SkyInteract
   (HUD, widget skins), Awww (third-party; its author maintains it), and every ImGui window.

The Bestiary stays the pilot. Its adapter will settle how a C++-driven `IMenu` with art on disk is shadowed, which
1, 2, 3 and 9 all depend on.

## Decisions (2026-11-27)

1. **Go on 1 and 2:** the Skyrim Character Sheet adapter, then the Papyrus `CustomMenu` group.
2. **QuickLoot IE:** no adapter. Lodestar builds its own quick loot, in a separate session.
3. **Awww:** third-party, not skinned.
