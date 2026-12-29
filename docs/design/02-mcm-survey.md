# MCM survey: how the mod configuration menus in Heath's load order are built

2026-11-24. Read from the "Nordic Souls - ENB" profile: every mod that is on, its loose scripts and the scripts
inside its `.bsa` files, and every MCM Helper config. Mods that are off in that profile (Nether's Follower
Framework, SkyrimNet, Bathing Beauties, Obsidian Weathers) are not counted.

How to run it again: `tools/mcm-survey/collect.py`, then Champollion on `build/mcm-survey/pex`, then
`analyze.py` and `table.py`. The decompiled scripts stay in `build/mcm-survey/` (git ignores it): they are
other authors' code.

## What there is

- **48 menus.** 35 are written in Papyrus by hand. 13 use **MCM Helper**, where the menu is a JSON file
  (`MCM/Config/<mod>/config.json`) and MCM Helper's DLL builds the page from it.
- **About 3,500 option calls** in the hand-written ones. SmoothCam alone has 9,877 lines and 869 option calls
  over 6 pages. The smallest have 2 options.
- **1 to 8 pages** per mod; most have 1 to 4.

The table at the end lists every menu.

## The finding that matters most

**No mod draws its menu itself.** Every one of the 48, both the hand-written and the MCM Helper ones, builds
its page by calling SkyUI's base script, `SKI_ConfigBase`. No mod script calls `UI.Invoke` or touches the
Journal movie directly (checked across every decompiled script). MCM Helper's DLL also goes through the same
`SKI_ConfigBase` functions.

`SKI_ConfigBase` is the only thing that talks to the screen. It talks to the Journal movie's config panel in
a small, fixed language:

- **Script to screen:** `UI.Invoke*` calls on `Journal Menu`, `_root.ConfigPanelFader.configPanel`. The
  page's options go across as parallel arrays filled in a buffer and sent in one go (`flushOptionBuffers`):
  each option's type, text, value as text, value as a number, and flags. Then come the page names
  (`setPageNames`), the description line (`setInfoText`), the dialog settings (`setSliderDialogParams`,
  `setMenuDialogOptions`, `setColorDialogParams`, `setInputDialogParams`), the yes/no box
  (`showMessageDialog`), a logo (`loadCustomContent`), a title (`setTitleText`), changes to one option in
  place (`optionCursor` values, `setOptionFlags`), and `forcePageReset`.
- **Screen to script:** 18 mod events named `SKICP_*`: `modSelected`, `pageSelected`, `optionHighlighted`,
  `optionSelected`, `optionDefaulted`, `sliderSelected`/`sliderAccepted`, `menuSelected`/`menuAccepted`,
  `colorSelected`/`colorAccepted`, `inputSelected`/`inputAccepted`, `keymapChanged`, `dialogCanceled`,
  `messageDialogClosed`, `configManagerReady`, `configManagerReset`.

So the screen side of every MCM is one panel speaking one protocol. The 48 menus differ only in what their
scripts send through it.

## Why converting each mod's Papyrus to HTML would not work

The pages are not fixed layouts. Scripts build them each time a page opens, from the game as it is:

- **Options depend on the game's state.** VioLens disables or replaces whole groups depending on an INI value
  and whether another mod is installed. Many menus grey options out (`OPTION_FLAG_DISABLED`: 17 menus, 195
  times) depending on other settings.
- **Lists are built at run time** in 7 menus: one option per follower, per installed preset, per recorded
  file (DynDOLOD, Faster HDT-SMP, The New Gentleman, VioLens, SmoothCam, Reading Is Good, Swiftly Order
  Squad).
- **Pages rebuild after a change.** 17 menus call `ForcePageReset` (203 times), so choosing one option can
  change the rest of the page.
- **Values live in the scripts.** They are script properties, globals, StorageUtil/JContainers data, or the
  DLL's own settings. The screen only ever sees values the script chooses to send.

A conversion by hand would need redoing for every mod and every update, and could not run the scripts' logic.
A Lodestar page that speaks the panel's protocol shows every one of the 48 without knowing any of them,
including mods Heath installs later.

## What the pages are made of

What the panel has to draw, by how many menus use it (hand-written / MCM Helper):

| Part | Menus | Notes |
|---|---|---|
| Header | 33 / 12 | A section title in a column. |
| Toggle | 20+12 / 12 | On or off. 12 menus use the "state" style (`AddToggleOptionST`): same thing on screen. MCM Helper also has `hiddenToggle` (5 configs), a toggle that is never shown and only drives other options. |
| Slider | 21+9 / 14 | Opens a dialog: start value, default, range, step. The value is shown through a format string: `{0} %`, `{1}`, `{2} sec`. |
| Text | 20+9 / 6 | A label and a value. Used three ways: plain information, a button ("Reset to defaults"), and a value that cycles each time it is chosen (VioLens's "Killmoves: Always/Never"). The screen cannot tell these apart; all are choosable unless disabled. |
| Menu (drop-down) | 15+5 / 7 | Opens a list dialog: options, start index, default index. MCM Helper calls it `enum`; its `stepper` (1 config) is the same list, moved through with left and right. |
| Key map | 11+4 / 8 | Waits for a key press. Checks the key against every other mod's keys (`GetCustomControl`) and asks before taking a key in use. `OPTION_FLAG_WITH_UNMAP` (6 menus) adds a way to clear the key. |
| Empty | 21 | A blank cell, to line things up across the two columns. |
| Input (typed text) | 5+2 / 2 | Opens a text field with start text. Profile names, file names, numbers. |
| Colour | 0 / 1 | Opens a colour picker. Only Hotkey Reminder (6 colours). moreHUD has the events but no colour option. |
| Description line | 32 / 14 | `SetInfoText` when an option is highlighted (1,596 calls): the one line of help at the foot of the panel. MCM Helper's `help`. |
| Yes/no box | 14 | `ShowMessage`. The script stops until it is answered ("Reset all settings?"). |
| Logo | 14 / 4 | `LoadCustomContent`: an image shown in place of the options, usually on the mod's opening page. 11 are `.dds`, 4 are `.swf` (SkyUI, Dismembering Framework, Sanguine Symphony, QuickLoot IE). |
| Title | 2 | `SetTitleText`: the text over the options. |

**Layout:** two columns, up to 128 options per page. The script places each option with a cursor:
`SetCursorFillMode(TOP_TO_BOTTOM)` (30 menus) fills the left column, then the right;
`LEFT_TO_RIGHT` (9) fills across in rows. `SetCursorPosition` (21 menus) jumps to a cell: even numbers are
the left column, odd the right. Headers and empty cells make the columns line up as the author intended.

**Text:**

- **Translation keys.** Most names, options and page names are `$` keys looked up in the mods' translation
  files (`Interface/Translations/<mod>_<LANGUAGE>.txt`). Some carry values inside them
  (`$qlie_ModVersion{1.2}`).
- **Markup.** 5 menus colour their text with Flash's HTML (`<font color='#b9a132'>Interface</font>`).

**MCM Helper extras**, read from the JSON by its DLL and turned into the same calls:

- `groupControl` / `groupCondition` (7 configs; TrueHUD 119 conditions): options shown or greyed out by
  another option's value.
- `action: CallFunction` (5): a button that runs a Papyrus function.
- Where values live: `ModSetting*` in the mod's INI (most), `GlobalValue` (4), `PropertyValue*` (2).
- `keybinds.json` for hotkeys outside the pages.

## Odd cases

- **SkyUI's own menu** (`SKI_ConfigMenu`, 3 pages) sets SkyUI's item list columns, the favorites and the
  widgets. Under Lodestar most of those settings would do nothing.
- **MCM Recorder** records and replays clicks in other mods' menus by calling their scripts' events. It should
  keep working if the protocol stays the same.
- **Stormcrown** registers a menu with no options (23 lines): an empty entry in the list.
- **The four `.swf` logos** cannot be drawn in a web page. They would need a stand-in: the mod's name large,
  or a picture made from the SWF once.

## Questions for the discussion

1. **A generic page instead of a conversion per mod?** One Lodestar page in the theme that draws whatever
   `SKI_ConfigBase` sends, for every mod at once. This is what the survey points to.
2. **Keep SkyUI as the script layer?** The generic page needs SkyUI's scripts and `SkyUI_SE.esp` (option A
   in `01-surface-map.md`): SkyUI's config panel is replaced, its scripts are not. The C++ side would hook
   the config panel's calls, as it does for the other menus.
3. **Two columns, or one?** The mods' layout is two columns lined up with empty cells. Keeping them is
   faithful; one column reads better on a pad but loses the authors' pairing.
4. **The logos**: show the `.dds` ones, and a stand-in for the `.swf` ones, or leave logos out?
5. **SkyUI's own page**: hide it, or keep only the settings that still mean something under Lodestar?

## Every menu

| Mod | Script | Pages | Options written | Lines | What stands out |
|---|---|---:|---:|---:|---|
| A Horse's Life | `AHLControllerMCM` | 1 | 211 | 1644 | logo AHLSplash.dds, asks yes/no, keys, typed text, coloured text |
| Atlas Map Markers SE - Updated with MCM - Settings Loader | `atlasmcmscript` | 4 | 165 | 2708 | states, asks yes/no, coloured text |
| Better Third Person Selection - BTPS | `BetterThirdPersonSelection_MCM` | 1 | 3 | 120 | MCM Helper, states |
| Biggie Traits | `Traits_MCM` | – | from JSON | 41 | MCM Helper |
| CBBE 3BA (3BBB) - Settings Loader | `Mus3BAddonMCM` | 1 | 4 | 1055 | MCM Helper, states |
| Dismembering Framework | `DFMainQuestSettingsMCMScript` | 5 | 158 | 1719 | logo logo.swf |
| Dress Up Lover's NPC Outfit Changer | `QNOC_MCMScript` | 2 | 41 | 738 | asks yes/no, keys, typed text |
| DynDOLOD DLL NG | `SHESON_DynDOLOD_MCM` | 4 | 72 | 478 | lists built at run time, logo DynDOLOD.dds |
| Faster HDT-SMP | `FSMPM` | 8 | 45 | 1006 | states, lists built at run time, logo Logo.dds |
| Footprints | `footprintsConfigMenu` | 1 | 36 | 512 | states |
| Heels Fix - Settings Loader | `HeelsFixMCM` | 1 | 26 | 419 | MCM Helper |
| Hotkey Reminder | `HotkeyReminder_Config` | – | from JSON | 26 | MCM Helper |
| Improved Alternate Conversation Camera | `IACCMCM` | 1 | 46 | 934 | states |
| Leveling Freedom - Configure your XP Curve | `AAACharmicsLevelingControlScript` | 1 | 22 | 213 |  |
| LoreBox - Item and Spell Tooltips | `LoreBox_MCM` | – | from JSON | 24 | MCM Helper |
| MCM Recorder | `McmRecorderMCM` | 3 | 39 | 455 | asks yes/no, keys, typed text, coloured text |
| moreHUD SE | `ahzconfigmenu` | 6 | 82 | 1154 | states, logo AHZmoreHUDLogo.dds, asks yes/no, keys, typed text |
| Nocturnal Moths | `JP_NM_MCM` | 1 | 2 | 59 |  |
| Phenderix Weather Changer | `PhenderixWeatherMCMScript` | 1 | 2 | 71 | states, keys |
| PhotoMode | `PhotoMode_MCM` | – | from JSON | 20 | MCM Helper |
| Poser Hotkeys Plus SSE | `mzinPoserHotKeysMCM` | 4 | 232 | 4702 | logo Poser Hotkeys.dds, asks yes/no, keys, typed text |
| Precision | `Precision_MCM` | – | from JSON | 37 | MCM Helper |
| Quest Journal Limit Bug Fixer - Recover Disappeared Quests | `RefreshQuestLogScript` | 1 | 2 | 123 |  |
| QuickLoot IE - A QuickLoot EE Fork | `QuickLootIEMCM` | 4 | 92 | 1704 | states, logo QuickLootIE_splash.swf, asks yes/no, keys, typed text |
| Reading Is Good (SKSE) | `RIG_InfoMenu` | 2 | 6 | 173 | states, lists built at run time, logo RIG_splash.dds |
| Rebalancing Anniversary Edition - Quest Requirements | `raeMCMscript` | – | from JSON | 187 | MCM Helper |
| Sanguine Symphony | `SSMainQuestSettingsMCMScript` | 5 | 108 | 1238 | logo logo.swf, coloured text |
| Shooting Stars SE | `_StarSkyUIConfig` | 1 | 6 | 151 | logo title.dds |
| Sil Gahrot - Improved Shouts Learning | `SG_MCMScript` | – | from JSON | 60 | MCM Helper |
| SkyUI | `SKI_ConfigMenu` | 3 | 60 | 1703 | states, logo skyui_splash.swf, asks yes/no, keys |
| SmoothCam | `SmoothCamMCM` | 6 | 869 | 9877 | lists built at run time, asks yes/no, keys, typed text |
| SMP Wind | `JGWD_MCM` | 1 | 15 | 343 |  |
| Stormcrown - A Shout Overhaul | `MAG_GeneralControllerAlias_Script` | – | 0 | 23 |  |
| Swiftly Order Squad - Follower Commands UI | `qfcMCMScript` | 1 | 9 | 119 | states, lists built at run time, keys |
| The Elder Scrolls Legends - Loading Screens | `JLS_MCM_Quest_Script` | 1 | 2 | 52 |  |
| The New Gentleman - Latest | `TNG_MCM` | 5 | 43 | 1180 | lists built at run time, asks yes/no, keys |
| Thieves Guild Requirements SE - Settings Loader | `tgr_mcmscript` | 4 | 63 | 1353 | states, logo TGRTitle.dds, asks yes/no |
| Timing is Everything SE | `TIE_MCMScript` | 3 | 53 | 986 | logo TiE_Title.dds, asks yes/no, coloured text |
| TK Dodge RE Addon | `StyyTKDodgeMCM` | – | from JSON | 79 | MCM Helper |
| Toggle Compass Hotkey | `hcomMCMScript` | 1 | 3 | 83 | states, keys |
| True Directional Movement - Modernized Third Person Gameplay | `TrueDirectionalMovement_MCM` | – | from JSON | 20 | MCM Helper |
| TrueHUD - HUD Additions | `TrueHUD_MCM` | – | from JSON | 124 | MCM Helper |
| Ultimate fix - SPID for Footprints (and kids addon) | `Footprints_MCM` | – | from JSON | 63 | MCM Helper |
| Unslaad SE | `CrbMCMScript` | 1 | 6 | 153 | keys |
| VIGILANT SE | `VigMCMScript` | 1 | 7 | 165 | keys |
| VioLens - A Killmove Mod SE - Legacy Settings Loader | `vl_configmenu` | 5 | 190 | 4249 | states, lists built at run time, asks yes/no, keys |
| Wyrmstooth | `WT_MCMScript` | 1 | 13 | 216 | logo wyrmstoothsplash.dds |
| YASTM - Yet Another Soul Trap Manager | `YASTM_ConfigMenu` | 3 | 40 | 1216 | states, asks yes/no |

"Options written" counts the option calls in the script, not the options on screen: a call inside a loop
draws many. "–" pages: the menu sets none in its script (MCM Helper sets them from its JSON). "states":
options written in SkyUI's state style (`AddToggleOptionST`), which looks the same on screen.
