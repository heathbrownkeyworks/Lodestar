# Lodestar's own MCM: replacing SkyUI's config scripts

2026-11-24. Goal: Lodestar replaces SkyUI outright, including the MCM. As much as possible goes into
the SKSE plugin in C++, and Papyrus is used only where it is necessary. Builds on the survey,
`02-mcm-survey.md`.

## What in the load order needs SkyUI

Found by `tools/mcm-survey/skyui-deps.py` and a scan of every plugin on in "Nordic Souls - ENB":

| What | Who | Why it matters |
|---|---|---|
| Scripts that **extend `SKI_ConfigBase`** | 39 scripts in 36 mods | Every MCM. Papyrus finds a parent by its name, so a script with that name must exist. |
| Plugins that attach **`SKI_PlayerLoadGameAlias`** to an alias | 39 plugins | Tells a menu's quest the game has loaded (`OnGameReload`). The script must exist by name or the alias logs errors. |
| Scripts that **extend `SKI_QuestBase`** | 4 mods (Atlas, Thieves Guild Requirements, Timing is Everything, moreHUD) | The parent of `SKI_ConfigBase`, with `OnGameReload`. |
| Plugins with **`SkyUI_SE.esp` as a master** | MCMHelper.esp, b612.esp, FSMPM - The FSMP MCM.esp, TKDodgeAddon.esp | The game will not load these without a plugin of that name. |
| Scripts that **look for `SkyUI_SE.esp`** | 6 (Dress Up Lover's, Shooting Stars, Unslaad, Dismembering Framework, Sanguine Symphony, VIGILANT) | They check SkyUI is installed and warn when it is not. |
| **`SKI_ConfigManager`** by name | MCM Recorder | Replays clicks through the manager. |
| **MCM Helper's DLL** | 13 menus | Builds pages from JSON. Besides `SKI_ConfigBase`, it writes straight into SkyUI's config panel movie (`_root.ConfigPanelFader.configPanel.*`) and looks up SkyUI's config manager in `SkyUI_SE.esp`. It cannot work without SkyUI's movie. |
| **`SKI_WidgetBase`** | 2 mods (B612, Biggie Traits) | HUD widgets: a separate surface from the MCM, for later. |

## The plan: C++ does the work, Papyrus keeps the names

Mods are compiled against SkyUI's names, and the game resolves those names when it runs. So Lodestar has to
ship scripts with the same names and the same functions, properties and events, with the same parameters.
Their bodies are Lodestar's own: almost every function is `native`, implemented in the plugin's C++.
SkyUI's code is not copied. Only the names and signatures stay, because mods need them.

### Papyrus (only what mods need by name)

| Script | What is in it |
|---|---|
| `SKI_ConfigBase` | Every function mods call, declared `native`: `AddToggleOption`, `SetSliderDialogRange`, `ShowMessage`, `SetInfoText`, `ForcePageReset`, `LoadCustomContent`... The properties mods read (`ModName`, `Pages`, `CurrentPage`, the `OPTION_FLAG_*`, `TOP_TO_BOTTOM` and type numbers). The events mods override, left empty (`OnPageReset`, `OnOptionSelect`, every `ST` event...). A few lines in `OnInit` to register with the plugin. |
| `SKI_QuestBase` | `OnGameReload`, empty. |
| `SKI_PlayerLoadGameAlias` | Empty or one line: the plugin itself calls `OnGameReload` on every registered menu after a load. |
| `SKI_ConfigManager` | The few functions MCM Recorder calls, `native`. |
| `MCM_ConfigBase` | MCM Helper's script API (`GetModSettingInt`, `SetModSettingBool`, `RefreshMenu`...), `native`. Only if Lodestar takes over MCM Helper, below. |

### C++ (the rest)

- **The list of menus.** Replaces `SKI_ConfigManager`. Menus register the moment they start instead of after
  SkyUI's delay. Their names are translated (the game's translator for `$` keys). The list goes to the mod list
  page that is already built.
- **Building a page.** When the player opens a page, C++ calls the mod's `OnPageReset`. Each `Add*Option` the
  script makes is a native call that adds the option to a page held in C++. When `OnPageReset` returns, the
  whole page goes to the Lodestar page in one message. There is no `UI.Invoke` and no Flash.
- **The player's choices.** The page sends what the player did. C++ calls the mod's own event:
  `OnOptionSelect`, or for the state style, puts the script in the option's state and calls `OnSelectST`.
  Dialogs work the same way: C++ calls `OnOptionSliderOpen`, collects what the script sets (range, step,
  start), sends the dialog, then calls `OnOptionSliderAccept` with the value.
- **Changes in place.** `SetToggleOptionValue`, `SetOptionFlags`, `SetInfoText` and `ForcePageReset` update the
  page while it is up.
- **Yes/no boxes.** `ShowMessage` makes the script wait until the player answers. It is a latent native
  function (the script pauses as with `Utility.Wait`), with no wait loop in Papyrus.
- **Key conflicts.** C++ asks every menu's `GetCustomControl` and the game's own bindings before a key is
  taken.
- **Logos.** A `.dds` logo is read and handed to the page as an image (the web view cannot load DDS). A `.swf`
  logo cannot be drawn, so a stand-in shows.

### MCM Helper, done by Lodestar

MCM Helper's DLL draws into SkyUI's movie, so it cannot work once SkyUI is gone. Lodestar would read the same
files and do its job:

- `MCM/Config/<mod>/config.json`: pages and controls (`toggle`, `slider`, `stepper`, `enum`, `menu`, `keymap`,
  `color`, `input`, `text`, `header`, `empty`, `hiddenToggle`, `image`), `groupControl`/`groupCondition`,
  `action: CallFunction`, `help`.
- `MCM/Settings/<mod>.ini` and the user's saved copy: where `ModSetting*` values live. Globals and script
  properties for the other value sources.
- `keybinds.json`.
- The `MCM_ConfigBase` natives that 13 menus call.

The player removes MCM Helper. Lodestar ships `MCM_ConfigBase.pex` and its own `MCMHelper.esp` stand-in if
plugins need it. I will use REA on `MCMHelper.dll` where its behavior is not clear from its JSON format: how it
reads and saves the INI files, how conditions are evaluated, and when it saves.

### `SkyUI_SE.esp`

Four plugins in the load order will not load without it, and six scripts check for it. Lodestar would ship a
small plugin of that name, holding only the records those plugins point to. This makes Lodestar a replacement
for SkyUI in the plainest sense: the two cannot be installed together.

## Where REA comes in

SkyUI's scripts are already readable in full: Champollion decompiled them for the survey, so the protocol and
every function's behavior are known. REA is for what the scripts do not show:

- **`MCMHelper.dll`**: its INI handling, conditions, actions and keybinds.
- **SkyUI's config panel** (the Journal movie's ActionScript): details of the dialogs and the key-conflict box,
  so the Lodestar page behaves as players expect.
- **Which records the four plugins use from `SkyUI_SE.esp`**: a RacerESP read, not REA.

## Decisions (2026-11-24)

1. **Replace outright.** Lodestar ships SkyUI's script names, `MCM_ConfigBase` and a stand-in `SkyUI_SE.esp`.
   Players uninstall SkyUI and MCM Helper.
2. **Two columns**, as the mods' authors laid them out.
3. **Logos are shown**, with a stand-in for the `.swf` ones.
4. **SkyUI's own MCM page goes away** with SkyUI.

## Order of work, once agreed

1. The Papyrus files with native declarations, compiled against the real mods (every one of the 48 must
   compile against them and resolve).
2. The C++ registry and the page builder, with the mod list page connected to it.
3. The option page in the browser harness, designed against fixtures captured from these 48 menus.
4. Dialogs, yes/no, key conflicts, logos.
5. MCM Helper's JSON.
6. `SkyUI_SE.esp` stand-in, then a test in the Lodestar Test profile with SkyUI and MCM Helper off.

## Step 1 done: the Papyrus files (2026-11-24)

`data/Source/Scripts/` holds Lodestar's `SKI_QuestBase`, `SKI_PlayerLoadGameAlias`, `SKI_ConfigBase` and
`SKI_ConfigManager`, compiled to `data/Scripts/`. Compile:

```
PapyrusCompiler.exe "data\Source\Scripts" -all -f="TESV_Papyrus_Flags.flg" -o="data\Scripts"
  -i="data\Source\Scripts;<SKSE Scripts>\Source\Scripts;<Creation Kit>\Data\Scripts\Source\Scripts"
```

- **Native:** every `Add*Option`, every `Set*OptionValue`, every dialog setter, `SetCursor*`, `SetTitleText`,
  `SetInfoText`, `ForcePageReset`, `SetOptionFlags`, `LoadCustomContent`, and 15 `Lodestar_` functions the
  plugin implements.
- **Papyrus, and why:**
  - The events mods override.
  - The constants.
  - The functions that put the script in an option's state before calling its `ST` event (`GotoState` has to
    run in Papyrus).
  - `ShowMessage`'s wait.
  - Registration with the manager.
- **Saves made with SkyUI keep working:** `_initialized`, `CurrentVersion`, `ModName`, `Pages` and the manager's
  `_modConfigs`/`_modNames` keep SkyUI's names. An old save restores them, and no menu runs `OnConfigInit`
  again, which would reset its settings.

Checked:

- **Parity with SkyUI 6.11** (`tools/mcm-survey/parity.py`): every function, event and property of SkyUI's four
  scripts is in Lodestar's, with the same return and parameter types.
- **The mods compile against them** (`tools/mcm-survey/compile-errors.py`): the 48 decompiled menu scripts,
  compiled against Lodestar's, give no error about SkyUI's API. 19 compile completely. The other 29 stop on
  other mods' or SKSE plugins' scripts that are not on the import path, or on decompiler output. MCM Helper's
  `MCM_ConfigBase` compiles on top of Lodestar's.

### MCM Recorder

**Superseded (2026-11-24):** Lodestar no longer calls MCM Recorder; the MCM memory below replaces it, and MCM
Recorder is to be turned off. The properties its scripts added stay in Lodestar's, so saves and scripts that
name them still load.

MCM Recorder ships its own `SKI_ConfigBase.pex` and `SKI_ConfigManager.pex` as loose files. So in a game with
SkyUI, MCM Recorder's copy is the one running, not SkyUI's. Its copy adds three properties
(`PageNameOrDefault`, `MostRecentlyConfiguredMenuDialogOptions`, `_activeOption`), and its manager adds
`ModNames`/`ModConfigs`. Lodestar's scripts have all five.

Lodestar's scripts have to win over MCM Recorder's loose files: Lodestar is installed after it.

**Decision (2026-11-24): Lodestar calls MCM Recorder's recorder.** The calls are in the plugin's C++,
not in `SKI_ConfigBase.psc`, so the `.psc` still compiles without MCM Recorder's sources for any mod author. The
plugin makes them only when the game has the script `McmRecorder_Recorder`. Its copy hooks the base script at
five points; Lodestar does each:

| MCM Recorder's hook | Lodestar |
|---|---|
| **Each option added** (`AddOption`): `McmRecorder_McmFields.TrackField(ModName, PageNameOrDefault, McmRecorder_McmFields.GetOptionTypeName(type), optionId, text, strValue, numValue, stateName)` | C++, once the page is built (`Lodestar_EndPage`): first the reset below, then `TrackField` for every option, in its callback. |
| **A page being cleared** (`ClearOptionBuffers`): `McmRecorder_McmFields.MarkMcmOptionsForReset()` when `McmRecorder_Player.IsPlayingRecording()` or `McmRecorder_Recorder.IsRecording()` | C++, before the `TrackField` calls. Calling it every time is safe. |
| **An action** (`RecordAction`, details below) | C++, around the dispatch of the mod's event. |
| **`ShowMessage` while a recording plays**: answers yes without asking | Papyrus, done: `ShowMessage` returns true when Lodestar's MCM is not open (`Lodestar_MenuOpen`). |
| **`ForcePageReset` while a recording plays**: `CloseConfig`, `OpenConfig`, `SetPage(CurrentPage, ...)` at once | Papyrus, done: the same when Lodestar's MCM is not open. |

Its copy also skips every call to SkyUI's movie while a recording plays. Lodestar's plugin sends nothing to its
page while its MCM is not open, so nothing more is needed.

`McmRecorder_Recorder.RecordAction(mcm, modName, pageName, optionType, optionId, stateName, recordFloatValue,
recordStringValue, recordOptionType, fltValue, strValue, menuOptions)`. `pageName` is `PageNameOrDefault`,
`optionId` is the full id (index + page number x 256), and `stateName` is the option's state, or "" when it has
none. The order matters: a non-state option that is chosen is recorded **before** the mod's event, because the
event may rebuild the page. Every other action is recorded after.

| Action | optionType | When | Values |
|---|---|---|---|
| Choose (`SelectOption`), no state | `clickable` | before `OnOptionSelect` | none |
| Choose, with state | `clickable` | after `OnSelectST` | `stateName` |
| Slider accepted (`SetSliderValue`) | `slider` | after the event | `fltValue` = value, `recordFloatValue`, `recordOptionType` |
| List accepted (`SetMenuIndex`) | `menu` | after | `fltValue` = index, `recordFloatValue`, `recordOptionType`, `menuOptions` = `MostRecentlyConfiguredMenuDialogOptions` |
| Colour accepted (`SetColorValue`) | `color` | after | `fltValue` = colour, `recordFloatValue`, `recordOptionType` |
| Text accepted (`SetInputText`) | `input` | after | `strValue` = text, `recordStringValue`, `recordOptionType` |
| Key set (`RemapKey`) | `keymap` | after | `fltValue` = key code, `recordFloatValue`, `recordOptionType` |

Resetting an option to its default (`ResetOption`) is not recorded, as in MCM Recorder's copy.

One difference from MCM Recorder's copy: its `AddOption` takes a sixth parameter, `stateName`. Lodestar's keeps
SkyUI's five, because mods built against SkyUI pass five.

## Step 2 done: the plugin's side (2026-11-24)

`src/surfaces/mcm/`:

- **`Page.h`/`Page.cpp`**: one page as a mod's script builds it, with no game headers. It holds SkyUI's rules
  exactly: 128 places, the cursor and its two fill modes, option ids (place + 256 x page number), state names
  (found without regard to case), no adding outside `OnPageReset`, no changing inside it, type checks on the
  value setters, and each dialog's defaults. Unit tested: `tests/McmPageTests.cpp`, 13 cases.
- **`Natives.cpp`**: every native function of Lodestar's `SKI_ConfigBase` (64), bound to the page of the quest
  that calls it. `Lodestar_Register` reads the script's `ModName` and `Pages` from the object itself. SkyUI's
  error messages go to Lodestar's log with the mod's name.
- **`Mcm.cpp`**:
  - **The menu:** "Lodestar Mod Configuration", a menu of the plugin's own with no movie, registered with the
    engine and shadowed like the others (`Shadow` now hides a menu that has no movie). It opens above the
    Journal, and the Journal's page steps aside for it.
  - **Calls into the mods' scripts:** `OpenConfig`, `SetPage`, `HighlightOption`, `SelectOption`,
    `ResetOption`, the dialogs' Request and Accept functions, `RemapKey` and `CloseConfig`, each with a
    callback when it returns.
  - **Key conflicts:** the game's control map, then each menu's `GetCustomControl` in turn, as SkyUI's manager
    did.
  - **Yes/no boxes:** `ShowMessage` waits on the page's answer. A box opened while the menu is closed answers
    itself.
  - **MCM Recorder:** its calls, as in the table above.
  - **Ready event:** `SKICP_configManagerReady` is sent once after each load, with `SKI_ConfigManagerInstance`
    as the sender. The list is cleared before each load.
- **Journal:** the System tab's Mod Configuration entry opens Lodestar's menu when Lodestar's scripts run the
  menus (`Mcm::Own`), and SkyUI's panel otherwise.

The contract is `docs/contracts/mcm.md`. The plugin builds with no warnings, and all 155 unit tests pass.

**Known only in the game, not yet:**

- That a menu with no movie opens and closes as expected with the engine (`kShow`/`kHide`).
- That the VM takes the dispatched calls and the recorder's arguments (a script object, an array) as built.
- The timing of the ready event against the menus' own registration.

**Nothing is deployed yet**: the option pages are designed first (step 3).

## Step 3: the option pages in the browser (2026-11-24, review)

`web/packages/mcm`: `App.svelte` (the two views), `Options.svelte` (a page), `Dialogs.svelte`, `Seal.svelte`,
`nav.js`, `text.js`. Fixtures: the 14 MCM Helper menus of the load order, read whole from their JSON and
translation files, and 4 menus made by hand from the decompiled scripts, with logos
(`fixtures/build/mcm.mjs`; logos converted by `tools/mcm-survey/logos.py` into a folder git ignores). Tests:
`tests/mcm.spec.js`, 21 in Chromium and WebKit. Review: `shots/states/mcm.json`.

Decisions made in the design:

- **Opening a mod:** the left plate turns into the mod's pages, as SkyUI's panel did. Its opening page is listed
  first as Overview. When that page comes empty (most MCM Helper mods), the mod's first page opens instead and
  Overview is left out. A mod with no pages has one row, Settings.
- **The page:** the mod's two columns, row for row (even places left, odd right), in the Journal's Settings
  rows. The help line of the highlighted option runs along the foot of the plate.
- **Option controls:**
  - A slider shows its value through the mod's format ("0.75 s", "35 %") and opens a dialog; its range is only
    known once the mod's Open event runs.
  - A list shows its choice with a down mark.
  - A colour shows a swatch and its hex.
  - A key map option shows a key cap, or "Not set".
  - A typed text sits on an underline.
  - Headers are small capitals over a rule; disabled options are dimmed; hidden ones keep their place.
- **Text:** mods' `<font color>`, `<b>` and `<i>` are drawn as written. Any other markup is dropped.
- **Logos:** centred on the page. A `.swf` one, which a page cannot draw, has the mod's seal and name in its
  place. The plugin does not convert `.dds` logos to images yet.
- **Dialogs:** a slider (the value large, the range under it), a list, a palette of 32 colours with the old and
  new colour side by side, a text field, "Press a key" (Escape leaves the key; Clear key when the mod allows
  it), and the mod's own questions. Default (T, pad Y) where the mod gives one.
- **Keys:**
  - Up and down move in a column, skipping headers and empty places; left and right cross the columns, and
    left from the left column goes to the pages.
  - 1-9 or the shoulders change page; PageUp and PageDown move a window of options.
  - Escape steps back one level: a dialog, then the mod, then the menu.

## Steps 4 to 6 done (2026-11-24; option pages approved)

- **Logos** (`src/surfaces/mcm/Logo.cpp`): a mod's `.dds` is read through the game's files (loose or in an
  archive), decoded with DirectXTex (any format, sRGB kept) and sent to the page as a PNG data URL, kept for the
  session. A `.swf` has no URL, and the page shows its stand-in.
- **Key prompt:** a key, a mouse button (`Mouse1`-`Mouse5`), the wheel or a pad button (by the plugin's names); the
  pad's B leaves the key as it is, as Escape does.
- **MCM Helper, done by Lodestar:**
  - `data/Source/Scripts/MCM_ConfigBase.psc` is MCM Helper's script surface; the parity check shows the same 28
    functions and types.
  - The natives are in `src/surfaces/mcm/HelperNatives.cpp`. The config and settings logic, which has no game in
    it, is in `Helper.cpp`, with tests in `tests/McmHelperTests.cpp`.
  - A menu's config is read as it registers. Its script's ModName and Pages are set from `displayName` and the
    pages.
  - Values come from where `valueOptions` says: ModSetting (`settings.ini`, the player's values written to
    `MCM\Settings\<folder>.ini` as they change), GlobalValue, or PropertyValue.
  - `groupCondition` disables, hides or leaves out a control (`groupBehavior`). A group's control rebuilds the
    page when it changes.
  - Actions (`CallFunction`, `CallGlobalFunction`, `{value}` in params), `OnSettingChange`, `OnPageSelect`,
    `SetMenuOptions`, `RefreshMenu` and `GetCustomControl` are all handled.
- **`SkyUI_SE.esp` stand-in** (`data/SkyUI_SE.esp`, source `tools/skyui-standin/`): one record, the quest
  `SKI_ConfigManagerInstance` at `000802`, ESL-flagged as SkyUI's own. Its quest fragment is
  `SKI_QF_ConfigManagerInstance` (stage 1, `ForceReset`). The four plugins that master SkyUI_SE.esp point at no
  record in it. The six scripts that check for SkyUI were read: Shooting Stars looks up `0x802`, which is here;
  the other five only check that the file is there. `TKDodgeAddon.esp` also masters `MCMHelper.esp`, which has no
  records, so it needs the file only.

**Not done yet:**

- MCM Helper's `keybinds.json` (hotkeys outside the menu), and the question MCM Helper asked before taking a key
  another control uses (the key is taken).
- B612's announcement widget uses SkyUI's widget manager (`SKI_WidgetBase`), which goes with the HUD widgets
  surface.
- Since 2026-11-30 there is one Lodestar mod: `tools/deploy.ps1` ships the scripts, `SkyUI_SE.esp`, the
  translations and `MCMHelper.esp` with the plugin, and the separate "Lodestar MCM" mod and `tools/deploy-mcm.ps1`
  are gone. The Nordic Souls - ENB profile keeps SkyUI, MCM Helper and MCM Recorder on for comparison, with
  Lodestar off: SkyUI's and MCM Helper's scripts are in BSAs, so Lodestar's loose scripts would beat them in any
  MO2 order.
- The 8 words of SkyUI's that mods pass as `$` keys ship as `MCMHelper_<language>.txt` (loaded with the
  `MCMHelper.esp` stand-in), not `SkyUI_SE_<language>.txt`, since 2026-11-30. SkyUI reskins ship SkyUI's whole
  translation file under that name (Vel'dun UI: 312 keys), and Lodestar's 8-key file was hiding it, so the
  reskins' menus showed bare `$` keys. The game merges every loaded plugin's file into one table.

## Saves made with SkyUI (2026-11-24)

A save from before Lodestar MCM crashed on the next save, the autosave of a cell change included
(`BSScript::Object`, AE ID 104246, under the VM's save at 104293; a keyword where a script object should be). A new
game with the same load order saved fine. The save holds objects of two widget scripts that extend SkyUI's
`SKI_WidgetBase`: Biggie Traits' `traits_witcher_widget` and Fertility Mode's `_JSW_SUB_WidgetCycle`. Without
`SKI_WidgetBase` their classes cannot link ("Unable to bind script ... because their base types do not match" in
Papyrus.log), and those objects are what the VM trips on as it writes the save. A new game never makes them.

Lodestar MCM now ships `SKI_WidgetBase` and `SKI_WidgetManager` with SkyUI's variables (names, types and defaults, so
the saved ones load), properties and functions; `parity.py` checks both. They draw nothing yet: the HUD widget
session (docs/design/04-hud-widgets.md) builds on these files, putting its natives where the empty bodies are.
To be confirmed in the game: an old save saves after a cell change.

Also in that save, and not Lodestar's: the manager's list holds menus of mods that are not in Lodestar Test
(`TrueHUD_MCM`, `QuickLootIEMCM`, `ahzconfigmenu`, SkyUI's own `SKI_ConfigMenu`), whose `GetFormID` fails in
`CleanUp`, as it would with SkyUI. One crash on a door (ID 38985, cell attach, from RicochetFramework's activate
hook) had no Lodestar frame.

## Mods that reach into SkyUI's panel: NL_MCM (2026-11-24)

NL_MCM ("A Modular MCM Framework", disabled in Lodestar Test; no mod in either profile uses it yet) extends
`SKI_ConfigBase`, so its menus build their pages through Lodestar's natives as any other. It also talks to SkyUI's
movie past `SKI_ConfigBase`, with SKSE's `UI` functions on `"Journal Menu"` at `_root.ConfigPanelFader.configPanel`:
the title to know its menu is shown (`IsMCMOpen`, `CloseMCM`, `GoToPage`), `setPageNames` when a module joins or
is renamed, the page list's `doSetSelectedIndex`/`onItemPress` (`GoToPage`), `showList` (`CloseMCM`), the mod list's
`sortOn`, `itemCount`, `doSetSelectedIndex`, `selectedEntry.modIndex` and `onItemPress` with
`_root.QuestJournalFader.Menu_mc.ConfigPanelOpen` (its hotkey opens its menu straight from the game), `_state`
(its hotkey closes the menu only when nothing is up), and `optionCursorIndex`/`optionCursor.numValue` (a key map
option's old key, in `OnKeyMapChangeST` and `OnDefaultST`). The MCM survey found no other mod that does this.

`src/surfaces/mcm/Panel.cpp` puts those objects and functions into the Journal's (hidden) movie each time it
opens, when the movie has no `ConfigPanelFader` of its own, and keeps their values with Lodestar's menu: the title
is the shown mod's `ModName`, the mod list is the manager's `_modConfigs` in config ID order, the cursor is set to
an option before the mod hears of it. The functions do through Lodestar's menu what they did in SkyUI's. NL_MCM's
scripts are not replaced or changed. The page follows a mod the plugin opens (`opened`), goes back to the list on
`list`, and opens the mod named `shown` when it comes up after the hotkey (docs/contracts/mcm.md).
Not done: the paper font (NL_MCM checks the panel's background for Dear Diary's; it gets the default).

## MCM memory, in place of MCM Recorder (2026-11-24)

Goal: MCM Recorder's recordings failed to load (its autorun replays every recording each time a menu
closes; for mods not registered, `GetMcmInstance` reads index -1, 174 times in one session), and recordings
pile up that are no longer wanted. In their place, a memory like MCM Memory's (legendman89/MCMMemory, GPL-3.0,
read for the idea only: it reads SkyUI's script buffers and replays through the scripts' own functions), Lodestar's
own. Decisions (2026-11-24): restore automatically in a new game and on demand; remember the options the
player changes, not snapshots; named profiles; MCM Recorder dropped with no import.

- **What is kept** (`src/surfaces/mcm/Memory.h`, unit tested in `tests/McmMemoryTests.cpp`): for each option the
  player changes in Lodestar's menu, its mod (`ModName` and plugin), page, state name or label and which of that
  label and type it is, type, and the value it shows once the mod has heard (a menu's index as chosen too). In the
  order first changed, so a toggle that switches others on comes before them. A text option is kept only if its
  value changed: one that keeps it is a button (an action, a reset), never replayed. Headers and empty places are
  never kept.
- **Where** (`src/surfaces/mcm/Recall.cpp`): `Data\SKSE\Plugins\Lodestar\MCM Memory\<profile>.json`, the active
  profile in `memory.json` there (under MO2, in overwrite). Written after each change.
- **Capture:** the menu's own messages (`select`, `default`, `keymap`, the dialogs' accepts) take the option
  (`Recall::OptionAt`) and, once the mod's event has returned, build its page again (`SetPage`) and read the option's
  value from it (`Recall::Changed`). Many mods show a new value only through `ForcePageReset`, whose rebuild comes
  after the event returns (Fertility Mode's FM+ Enabled), or never set it on the option at all (Weather Changer's
  hotkey calls `SetKeyMapOptionValueST` with no state, which SkyUI ignores too): read straight away, the old value
  was remembered (fixed 2026-11-25). Restores do not go through the page, so they are not captured.
- **Restore:** per mod, `OpenConfig`, then for each setting its page (`SetPage`), the option found again
  (`Memory::Find`), and what the player did: `SelectOption` for a toggle, and for a text until it shows the value
  (at most 12, stopping when it cycles back or stops changing); the dialog's `Request...DialogData` then
  `SetSliderValue`/`SetMenuIndex` (by the choice's text, else the index)/`SetColorValue`/`SetInputText`;
  `RemapKey` for a key, with no conflict asked. After each, the page is built again and the option read: a setting
  counts as put back only if it then shows the value, and each one that does not is logged with why. An option
  already as remembered is counted and left. Lodestar's `ForcePageReset` with no one looking keeps the page it was
  on (it built the opening page before 2026-11-25, so every option after a reset was "not found"). A disabled or
  hidden option is tried again after the mod's others. Then `CloseConfig`. Each call waits for the last to
  return; a mod silent for 15 seconds is given up. With no one looking, Lodestar's `SKI_ConfigBase` answers yes to
  a mod's questions and builds pages again at once (as for MCM Recorder). The HUD says how many were restored.
- **When:** on demand from the menu's list (all, or one mod). In a new game and after loading a save (
  2026-11-25: settings follow every save): in a new game once no menu has registered for 10 seconds, at least 20
  seconds after the start; after a load once none has for 3 seconds, at least 5 seconds after it (a save's menus all
  register again within two seconds: 75 in 1.5 s, 2026-11-26); either with the game not paused (character creation
  waits). Opening the Mod Configuration menu before then starts the restore at once, so the menu never shows the
  save's values (observed 7 seconds after a load). Menus that register later in
  the first 10 minutes are restored as they settle. Each mod once per game started or loaded. After a load the HUD
  says nothing when every setting was as remembered already.
- **The page:** docs/contracts/mcm.md, "The memory". While a restore runs, no mod opens.
- Not done yet: restoring from the main menu before a game; per-option forgetting.
