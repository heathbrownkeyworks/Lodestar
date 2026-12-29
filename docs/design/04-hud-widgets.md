# Lodestar's own HUD widgets: replacing SkyUI's widget manager

2026-11-24. Goal: Lodestar replaces SkyUI outright. The MCM is done (`03-mcm-replacement.md`). What is
left of SkyUI that mods use at run time is its HUD widget system: `SKI_WidgetBase`, `SKI_WidgetManager` and the
widget loader movie. In the "Lodestar Test" profile, with SkyUI off, no SkyUI-style widget appears. This is the
plan to host them without SkyUI, in the same way as the MCM: Papyrus keeps SkyUI's names, the plugin's C++ does
the work.

**Approved on 2026-11-24 and built the same day: see "What was built" at the end.** Question 2 (Biggie
Traits' missing movie) had no answer: it is left as it is.

## How SkyUI does it

Read from SkyUI 6.11's scripts (`build/skyui/psc/ski_widgetbase.psc`, `ski_widgetmanager.psc`) and its loader
movie, `Interface/exported/skyui/widgetloader.swf`, taken apart with a small AVM1 disassembler (REA does not read
SWF files). There are three parts.

**1. The manager** (`SKI_WidgetManager`, on the quest `SKI_WidgetManagerInstance` in `SkyUI_SE.esp`). When the
HUD movie is open, it:

- makes `_root.widgetLoaderContainer` in the HUD movie (depth -1000);
- loads `skyui/widgetloader.swf` into it, waits 0.5 s, and if that failed, loads `exported/skyui/widgetloader.swf`
  and sets the loader's root path to `exported/`;
- hands the loader the sources of every widget it knows (`loadWidgets`);
- sends the mod event `SKIWF_widgetManagerReady`, with itself as the sender.

It holds up to 128 widgets, each with an ID from 0 to 127.

**2. The widget's script** (`SKI_WidgetBase`, which each mod's widget script extends). Its `OnGameReload` (from
`SKI_PlayerLoadGameAlias` on the mod's own quest, or `OnInit` the first time) listens for
`SKIWF_widgetManagerReady`. When the event comes, the widget:

- asks the manager for an ID;
- sets `WidgetRoot` to `_root.WidgetContainer.<ID>.widget`;
- asks the manager to load `GetWidgetSource()`.

When the movie has loaded, the manager calls the widget's `OnWidgetLoad`. That calls `OnWidgetReset`, which sends
the widget its settings through `UI.Invoke*` on `WidgetRoot`: `setClientInfo`, `setHAnchor`, `setVAnchor`,
`setPositionX`, `setPositionY`, `setAlpha`, then `setModes`. Mods then call their own movie's functions on
`WidgetRoot` the same way, and use the base's `FadeTo` and `TweenTo`.

The properties: `X` and `Y` (pixels at 1280x720), `HAnchor` and `VAnchor`, `Alpha` (0 to 100), `Modes` (the HUD
modes the widget shows in, by default All, StealthMode, Favor, Swimming, HorseMode, WarHorseMode), and the read-only
`WidgetName`, `WidgetID`, `WidgetRoot`, `Ready`. Note that `Ready` is true once the script has initialised, not
once its movie has loaded, so mods' setters call into the movie before it exists. Those calls go nowhere, and
`OnWidgetReset` sends everything again once it has loaded.

**3. The loader movie** (`WidgetLoader`, about 100 lines of ActionScript 2):

- `_root.WidgetContainer`, made at depth -16384 and locked to the top left (`Lock("TL")`);
- for each widget, an empty clip in it named by its ID, and `MovieClipLoader.loadClip(rootPath + "widgets/" +
  source)`: that is, `Interface/exported/widgets/<source>`;
- once the movie has loaded (`onLoadInit`):
  - the loaded movie must have a clip named `widget` at its root, or the error `WidgetInitFailure` is sent;
  - the holder's `onModeChange` passes HUD mode changes on to `widget.onModeChange`;
  - `widget.setHudMetrics({hMin, hMax, vMin, vMax})` gives the widget the screen's safe area in `_root`'s
    coordinates;
  - `widget.setRootPath(rootPath)`;
  - the mod event `SKIWF_widgetLoaded` is sent with the ID;
- a failed load sends `SKIWF_widgetError` with `WidgetLoadFailure`;
- reloading (every game load) unloads every clip in the container and takes it out of the HUD's `HudElements`
  first;
- also, when it first loads, it sends `SKIWF_hudModeChanged` on every HUD mode change, and makes three of the HUD's
  own texts clear (`WeightTranslated`, `ValueTranslated` and the level-up text). Neither has anything to do with
  widgets.

**What the widget's own movie does.** Everything else: positioning, anchors, fading, tweens and the HUD modes is
done by SkyUI's ActionScript class `skyui.widgets.WidgetBase`, which is compiled into each widget's own SWF. That
class's `setModes` puts the holder into the HUD movie's `HUDMovieBaseInstance.HudElements` with a flag for each
mode, and the HUD movie itself then shows and hides it by mode. So once a widget's movie is loaded, SkyUI's
part is done.

**What the HUD movie needs.** SkyUI's own `hudmenu.swf` has no widget code. Widgets need only the vanilla HUD's
`HUDMovieBaseInstance.HudElements` and `HUDModes`. The HUD movie that wins in the Lodestar Test profile, Untarnished
UI's, has both. Lodestar does not replace the HUD movie: its HUD parts are its own page, and it makes the vanilla
clips it replaces clear (`HudVeil`). It never touches `_root.WidgetContainer`.

## What in the load order uses it

Found by `tools/widget-survey/widgets.py`, over every mod enabled in "Nordic Souls - ENB" or "Lodestar Test",
loose files and archives. Scripts are copied to `build/widget-survey/pex/`, widget movies to
`build/widget-survey/swf/`.

| Mod | Script | Movie | What it does with it |
|---|---|---|---|
| **Fertility Mode v3 Fixes and Tweaks** (Lodestar Test only) | `_JSW_SUB_WidgetCycle extends SKI_WidgetBase`, in its archive | `Fertility Mode/BeeingFemaleWid1.swf`, in Fertility Mode's archive | Sets `Alpha`, `X`, `Y`; calls its movie's `setFillDirection`, `setColor`, `setDarkColor`, `setPhase`, `setIcon`, `setPercent`, `initCommit` |
| **Fertility Mode** (Lodestar Test only) | `_JSW_BB_WidgetCycle extends SKI_WidgetBase`, in its archive | the same movie | The original of the above; also sets `HAnchor`/`VAnchor` |
| **B612** | `B612_Announcement extends SKI_WidgetBase`, loose | `B612_Announcement.swf` | Calls its movie's `announce` through `UICallback`. Its movie does not use SkyUI's `WidgetBase` class, so the base's `setPositionX` and the rest find no function there and do nothing, as with SkyUI. |
| **Biggie Traits** | `Traits_Witcher_Widget extends SKI_WidgetBase`, loose | `WitcherToxicityWidget.swf`: **not installed** in any mod of either profile | `X`, `Y`, `FadeTo`, its movie's `update`. Without its movie it fails to load with SkyUI too. |
| **moreHUD SE** (ENB only; off in Lodestar Test) | `AHZMainQuest` registers for `SKIWF_widgetManagerReady` | its own `_root.AHZWidgetContainer`, not SkyUI's | Uses the event only as "the HUD is ready": it sends its settings again. So Lodestar must still send that event once per load. |

No other script names `SKI_WidgetBase`, `SKI_WidgetManager`, its quest, `WidgetContainer` or any `SKIWF_` event.

Not SkyUI widgets, though they ship SWFs under `Interface/exported/widgets`:

- **The Dragonborn's Bestiary**: its DLL loads `exported/widgets/bestiary/bestiarywidget.swf` into its own menu,
  `BestiaryWidget`. It needs nothing from SkyUI.
- **Frostfall and Last Seed meters**: reskins that Untarnished UI and Dear Diary ship for mods that are not
  installed. They would load through this system if those mods were.
- **TrueHUD, True Directional Movement**: their own movies and menus, not SkyUI's widget system.

Fertility Mode is not in the MCM survey's table (`03-mcm-replacement.md`) because that survey reads only "Nordic
Souls - ENB", and Fertility Mode is enabled only in "Lodestar Test".

## The plan: C++ is the loader and the manager, Papyrus keeps the names

As for the MCM, Lodestar ships scripts with SkyUI's names, functions, properties and events, with the same
parameters, and their bodies are Lodestar's own: most functions are `native`. And the loader movie is not
replaced by a movie: the plugin does in C++ what `widgetloader.swf` did, on the HUD movie, through Scaleform's API.
Lodestar has no ActionScript compiler, and needs none.

### Papyrus (only what mods need by name)

| Script | What is in it |
|---|---|
| `SKI_WidgetBase` | Every property of SkyUI's, the same functions with the same parameters, the events mods override (`OnWidgetInit`, `OnWidgetLoad`, `OnWidgetReset`, `GetWidgetSource`, `GetWidgetType`, `GetDimensions`). The property setters store the value and call one native to send it. `FadeTo`, `TweenTo`, `TweenToX`/`Y` and the `UpdateWidget*` functions are `native`. `OnGameReload` sets the defaults as SkyUI does and calls one native, `Lodestar_RegisterWidget`. |
| `SKI_WidgetManager` | Kept because `SKI_WidgetBase`'s saved variable `_widgetManager` has its type, and because `OnWidgetManagerReady` takes the manager. `GetWidgets`, `RequestWidgetID` and `CreateWidget` are native. No quest runs it. |
| `SKI_QuestBase`, `SKI_PlayerLoadGameAlias` | Already Lodestar's (MCM). Widgets use them unchanged: the alias calls `OnGameReload` after every load. |

**Saves made with SkyUI keep working.** The script variables keep SkyUI's names (`_initialized`, `_widgetID`,
`_widgetRoot`, `_x`, `_y`, `_alpha`, `_hAnchor`, `_vAnchor`, `_modes`, `_widgetManager`), so an old save restores
each widget's place, alpha and modes, and no widget runs `OnWidgetInit` a second time. The settings stay in
Papyrus because that is where the save keeps them; C++ only sends them.

`SkyUI_SE.esp`'s stand-in gets no new record: no script names `SKI_WidgetManagerInstance`, and the four plugins
that master `SkyUI_SE.esp` point at no record in it (`03-mcm-replacement.md`).

### C++ (the rest): `src/surfaces/widgets/`

- **The list of widgets.** Replaces `SKI_WidgetManager`. `Lodestar_RegisterWidget` gives the widget an ID: the
  one it had in its save if that is free, so `WidgetRoot` stays the same from one load to the next, or else the
  first free one. 128 at most, as in SkyUI; the 129th is logged and gets none. The list is cleared before each
  load (`kPreLoadGame`, `kNewGame`) and each widget registers again from its `OnGameReload`. No 0.5 s waits and no
  mod event round trip: a widget is loaded the moment it registers.
- **The container.** On the HUD movie's thread, through Core's HUD hook (as `HudVeil` and `MovieTap` already do):
  `_root.WidgetContainer` at depth -16384, locked top left, made the first time a widget needs it and again if the
  HUD movie is ever replaced.
- **Loading a widget.** An empty clip named by its ID, and a `MovieClipLoader` the plugin makes, whose listener's
  `onLoadInit` and `onLoadError` are C++ functions (`CreateFunction`, as the crafting and HUD surfaces already
  use). The path is `exported/widgets/<source>`; on a load error, `widgets/<source>` is tried, as SkyUI tried its
  two roots.
- **Once loaded.** The same as SkyUI's loader: the `widget` clip must be there; the holder's `onModeChange` is a C++
  function that passes the mode to `widget.onModeChange`; `setHudMetrics` with the safe area computed the same
  way (`Stage.safeRect` and `Stage.visibleRect`, taken into `_root`'s coordinates); `setRootPath("exported/")`.
  Then the widget's `OnWidgetLoad` is called on its script, which sends its settings as before.
- **Errors**, which SkyUI only traced: a missing file, a movie with no `widget` clip, a widget with no valid mode,
  and a full list, each logged once with the widget's script and mod.
- **Reloading.** Before each load, every holder is unloaded and taken out of `HudElements`, as SkyUI's
  `loadWidgets` did, so a widget of the last save does not stay on screen.
- **The native setters** (`setPositionX`, `setAlpha`, `setModes`, `fadeTo`, `tweenTo`...) are calls on the
  widget's movie from C++, queued to the HUD movie's thread. A call for a widget whose movie is not loaded yet is
  dropped, as SkyUI's went nowhere.
- **Mod events.** `SKIWF_widgetManagerReady` is sent once after each load, once the HUD movie is up, because moreHUD
  listens for it (Lodestar's `SKI_WidgetBase` ignores it: its widgets register from `OnGameReload`).
  `SKIWF_widgetLoaded` and `SKIWF_widgetError` are sent as SkyUI's loader sent them, in case another mod listens
  (none in this load order does). `SKIWF_hudModeChanged` has no listener here, so it is left out unless one
  appears.
- **Owning the surface.** As with `Mcm::Own`: the plugin acts only when Lodestar's `SKI_WidgetBase` calls it, which
  happens only when Lodestar's scripts are the ones installed. In "Nordic Souls - ENB", where SkyUI's scripts run,
  the plugin's widget code never wakes, and the same DLL can ship to every profile.

### What is not carried over

- **SkyUI's own active effects widget** goes with SkyUI. Lodestar already draws active effects itself
  (`src/surfaces/effects`).
- **The three HUD texts SkyUI's loader made clear** (carry weight and value in the HUD's item card, and the
  level-up text) are not a widget matter. Lodestar leaves them as the HUD movie draws them.
- **The `_global.WidgetLoader.SKYUI_RELEASE_IDX` version number**: only SkyUI's manager read it.
- **VR**: Core has no HUD hook on VR yet, so neither do widgets.

## Options

1. **Where widgets draw.** Recommended: in the game's HUD movie, as now. The mods' movies are Flash and can only
   draw there, and they keep their own looks, HUD modes and fades. The other way, drawing them in Lodestar's web
   page, would mean rewriting each widget by hand.
2. **A widget list in Lodestar's settings** (move, hide, scale each widget, which SkyUI never had): not in this
   plan. It could come later, since C++ will hold every widget's place and alpha.
3. **Overlap with Lodestar's HUD page**: Lodestar's page draws above the HUD movie. A widget placed where Lodestar
   draws its bars or prompt would sit under them. Recommended: leave it, since widgets keep the places their mods
   give them and the mods' own settings move them.

## Order of work, once agreed

1. `SKI_WidgetBase.psc` and `SKI_WidgetManager.psc` with native declarations, checked with the parity script
   against SkyUI 6.11 (every function, event and property, same types), and the three widget scripts of this load
   order compiled against them. The two files already exist (commit f3e5796, the MCM session): they have SkyUI's
   exact variables, properties and signatures, draw nothing, and `RequestWidgetID` returns -1. They went in so that
   a save made with SkyUI does not crash on its next save under the MCM stand-in (the widget objects in it failed to
   link without their base). This step swaps their empty bodies for the natives and keeps every variable's name and
   type.
2. The C++ list, container and loader, with unit tests for the ID rules (pure C++, no game).
3. `tools/deploy.ps1` ships the two scripts with the DLL in the Lodestar mod.
4. In game, in the Lodestar Test profile: Fertility Mode's cycle widget and B612's announcements appear, move and
   fade; a save made with SkyUI loads with the widgets where they were; a second load does not leave two of each.

## Open questions

1. Approve the plan as written (widgets stay in the HUD movie, C++ loader, Papyrus names only)?
2. Biggie Traits' witcher widget has no movie installed (see the survey table): leave it, or look for the missing
   file in its archive on Nexus?

## What was built (2026-11-24)

`src/surfaces/widgets/` (`Ids` for the ID rules, unit tested in `tests/WidgetIdsTests.cpp`; `Widgets` for the rest)
and `data/Source/Scripts/SKI_WidgetBase.psc`. Where it differs from the plan above, and why:

- **The setters.** `UpdateWidget*`, `FadeTo` and `TweenTo` keep SkyUI's signatures and are Papyrus, each calling one
  of four natives (`Lodestar_SendFloat`, `Lodestar_SendFloats`, `Lodestar_SendString`, `Lodestar_SendStrings`) with
  the widget's ID, the movie function's name and the values. A native in place of the function itself would have
  had to read the script's variables from C++. An array is passed as separate arguments, as SKSE's `UI.Invoke*A`
  passes it. A call for a widget whose movie is not loaded is dropped.
- **`SKI_WidgetManager`** is left as the MCM session made it (no natives): no mod in the load order calls it, only
  SkyUI's own scripts did.
- **Registering.** `OnGameReload` ends with `Lodestar_RegisterWidget(_widgetID, GetWidgetSource(), self as String)`.
  The widget is known by that string (its script and its quest), so two widget scripts on one quest are two widgets;
  its script's name, read from it, is where `OnWidgetLoad` is called. It no longer listens for
  `SKIWF_widgetManagerReady`, and unregisters the listening a save made with SkyUI left on it.
- **Clearing.** Before a game loads (`kPreLoadGame`) and when the main menu opens, not at `kNewGame`: a new game's
  widget scripts may register before that message arrives, and would be lost.
- **The thread.** Every touch of the HUD movie is an SKSE UI task, the same path as the `UI.Invoke` calls the mods'
  own widget scripts make, not Core's HUD hook. `MovieClipLoader`'s `onLoadInit` and `onLoadError`, and the holder's
  `onModeChange`, are C++ functions on the same thread.
- **Checked:** Lodestar's `SKI_WidgetBase` compiles; `tools/mcm-survey/parity.py` passes (SkyUI's 21 functions and
  12 properties, and Lodestar's 5 natives); B612's and Fertility Mode v3's widget scripts compile against it (Biggie
  Traits' and the original Fertility Mode's fail only on their own mods' scripts, not on the base). Not seen in game.

To check in game (Lodestar Test): the log's `[widgets]` lines name each widget, its ID and its movie, loaded or
not; Fertility Mode's cycle widget and B612's announcements appear, move and fade; a second load leaves one of each.
