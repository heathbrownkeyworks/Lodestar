# Widgets in Lodestar's look

2026-11-26. Goal: Fertility Mode's widget (a SkyUI-style bar) looks out of place beside Lodestar's HUD. Can
Lodestar draw widgets like it in its own style, without work for each mod? This is the plan.
Nothing is built yet. It builds on the widget host (`04-hud-widgets.md`), which loads SkyUI widgets' Flash movies
into the HUD movie without SkyUI.

## What a widget is made of

A SkyUI widget is two things from its mod:

- **A script** extending `SKI_WidgetBase`. Its place, anchors, alpha and HUD modes go through the base's setters,
  which since 2026-11-24 are Lodestar's (`Lodestar_SendFloat` and the rest), so the plugin already sees them.
- **A Flash movie** that draws it. The mod's own calls into that movie, the ones that carry what the widget *shows*,
  are plain `UI.Invoke*` on `WidgetRoot + ".<function>"` from the mod's script. They do **not** pass through
  Lodestar's natives. So today the plugin knows where a widget is, but not what it says.

The look is compiled into each movie, and there is no shared SkyUI meter movie to reskin. A widget can only be
drawn in Lodestar's style by taking what the mod sends its movie and drawing it again on Lodestar's HUD page.

## What is in the load order

Rerun of `tools/widget-survey/widgets.py` (both profiles, 2026-11-26), plus a search for the scripts that call
B612's widget:

| Widget | What it shows | Matters? |
|---|---|---|
| **Fertility Mode** (`_JSW_SUB_WidgetCycle` from v3 Fixes and Tweaks; the original's `_JSW_BB_WidgetCycle` sends the same calls) | Movie `Fertility Mode/BeeingFemaleWid1.swf`: SkyUI's meter class (`setPercent`, `setColor`, `setDarkColor`, `setFillDirection`) plus `setPhase` (a text, the phase's name) and `setIcon` (a number: frame `n+1` of a 50-frame icon, frames 1-4 the cycle, 5-19 pregnancy, 20-50 other states). It sends all six in one go on its mod event `FMPatchWidgetUpdate`, with the widget's alpha and place. | **Yes: the only widget in the load order that draws anything.** |
| **B612** announcement (`B612_Announcement`) | Its movie's `announce(text, image, delay, knot)` through UICallback. | No: nothing in the load order calls it. Biggie Traits uses B612's spin icon and traits menu, which are B612's own menus, not widgets. |
| **Biggie Traits** witcher widget | Its movie is not installed. | No. |
| moreHUD (ENB only) | Its own container, not SkyUI widgets. | No. |

So "every widget at once" is, today, Fertility Mode alone. Frostfall and Last Seed meters (reskinned by Untarnished
UI and Dear Diary) would join if those mods were installed.

## The plan: a skin file for each widget, one shared renderer

As with UIExtensions, Lodestar stands in for the movie's functions, but it only does so for widgets it has a
**skin** for. A widget with no skin keeps its own Flash movie, as now.

### The skin

A small JSON file per widget movie, shipped by Lodestar in `Data/SKSE/Plugins/Lodestar/Widgets/`. A mod author or
player could add one for another widget without a new DLL. It names the movie and says what each of the movie's
functions means:

```json
{
  "movie": "Fertility Mode/BeeingFemaleWid1.swf",
  "name": "Fertility",
  "kind": "meter",
  "calls": {
    "setPercent": "fill",
    "setColor": "color",
    "setDarkColor": "color2",
    "setFillDirection": "direction",
    "startFlash": "flash",
    "setPhase": "text",
    "setIcon": "icon"
  },
  "icons": { "0-3": "cycle", "4-6": "pregnant", "7": "cycle", "8": "other", "20": "pregnant" }
}
```

- `kind` is the renderer: **`meter`** (a bar, with an optional label and icon) is the one shared renderer this plan
  builds. Any SkyUI-meter widget (Frostfall's, Last Seed's) is a `meter` with a skin of three or four lines.
- `calls` maps the movie's function names to the meter's parts. Functions not named are passed to the movie only.
- `icons` maps the icon numbers to Lodestar's painted icons. The exact Fertility Mode states for each number
  are to be read from its scripts when the skin is written; the groups above are the movie's frame labels.

Skins are matched by movie, not guessed: a widget whose movie has meter-like functions may draw more than a bar,
and drawing only the bar would lose the rest. With one widget in the load order there is nothing to test a guess
against.

### The plugin (`src/surfaces/widgets/`)

- **At load.** When the widget host's `onLoadInit` has a widget whose movie has a skin, it puts C++ stand-ins in place
  of the functions the skin names, on the loaded `widget` clip, and keeps the movie's own beside them (as
  `uiext` and the message box do). The movie's own still runs, so the movie stays up to date. The holder is made
  clear (`_alpha` 0), not unloaded, so the movie can come back at once.
- **What the widget shows.** Each stand-in call updates the widget's state (fill, colours, text, icon, flash).
  Place, anchors, alpha and modes come from the setters Lodestar already handles.
- **Where it is shown.** The HUD's mode (the holder's `onModeChange`, already routed by the host) and the widget's
  `Modes` decide if it is shown; its `Alpha` and `fadeTo` its opacity, as SkyUI's widget class did.
- **The page.** A view of its own, `widgets`, fullscreen and click-through on the HUD layer like `effects` and
  `tracker`: every skinned widget's state as JSON, sent when it changes.
- **Giving back.** With the surface switched off, or a skin naming a function the movie does not have, the holder's alpha is restored and the Flash movie draws as before.

No Papyrus, plugin or movie changes. Saves are not touched.

### The page

The `meter` renderer on the HUD page: a slim plate in the style of the vitals bars, the icon in a socket at its
left, the label above the bar, the bar in the mod's colour (kept unless it is unreadable, as the wheel's text
colours are), filling in the mod's direction, flashing when the mod flashes it. Designed in the browser harness
against Fertility Mode's states first.

## Open questions

1. **Approve the approach:** skin files per widget movie, a shared `meter` renderer, widgets with no skin left as
   their Flash movies?
2. **Where skinned widgets stand.** Recommended: in a **widget column** of Lodestar's HUD, under the active effects on
   the right, stacked in the order they register, so they sit with Lodestar's layout. The mods' own X and Y were
   chosen for SkyUI's HUD, whose parts Lodestar has moved. The other choice is to keep each mod's own X and Y, so the
   mod's settings move it.
3. **Fertility Mode's icons.** Lodestar's painted style, one per state group (cycle, pregnant, other) or one per
   state? Painting one per state is more art: Fertility Mode has up to 50.

## Decisions (2026-11-26)

1. **Approved as recommended:** skin files per widget movie, the shared `meter` renderer, unskinned widgets left as
   their Flash movies, skinned widgets in a widget column under the active effects.
2. Fertility Mode's icons: not answered; one painted icon per group (cycle, pregnant, other) to start, since that
   is what the movie's frame labels give. More can come later.
3. **New: the player can drag widgets to other places on the screen,** so they do not overlap Lodestar's HUD.

## Arranging widgets (2026-11-26)

- **Where.** Lodestar Settings already has an empty Widgets page. It gets one entry, **Arrange widgets on screen**,
  which closes the Journal and opens the arrange view over the game (paused).
- **What it shows.** Lodestar's own HUD parts (vitals, compass, quest tracker, active effects, notifications, the
  prompt, the target bar...) as labelled outlines at their real places and sizes: the places the player must not
  cover. Each widget as a card at its place: a skinned one drawn as it looks, a Flash one as an outline of its size
  with its name.
- **Moving.** The mouse drags a widget. Keys and pad: the shoulders or Tab pick the next widget, the arrows or stick
  move it (held: faster), Accept puts it down. A widget dropped over one of Lodestar's parts or another widget slides
  to the nearest free place, and is snapped to a small grid. **Reset** sends a widget back to the column (skinned)
  or to its mod's own place (Flash). **Done** saves and closes; Escape closes without saving.
- **Flash widgets too.** The plugin moves a Flash widget's holder in the HUD movie to the place the player gave it,
  so the arrange view helps widgets with no skin as well.
- **Kept** in `Lodestar.json` (the widgets surface's section), by the widget's script and movie, not its ID, and
  relative to the nearest corner of the screen, so a place survives other resolutions, aspect ratios and UI scales.
  A placed widget no longer follows its mod's X and Y; the others do as before.
- **Lodestar's parts' places** are measured by the HUD-layer pages themselves (`hud`, `effects`, `tracker`,
  `compass`, `notifications`, `banners`, `subtitles`) and sent to the plugin, which passes them to the arrange view,
  so the outlines match what is drawn. Each page sends the room its part takes at its largest (six effects, two
  quests), not what it shows at the moment, so a widget is not put where a part will grow later.

The contract is `docs/contracts/widgets.md`.

## Order of work, once agreed

1. The skin file format and its reader, unit tested (no game).
2. The stand-ins at load, the widget state, the `widgets` channel, giving back.
3. The `meter` renderer in the browser harness, with Fertility Mode's states as fixtures.
4. Fertility Mode's skin file and icons.
5. In game, Lodestar Test: Fertility Mode's widget in Lodestar's look, updating as the cycle
   moves, hidden in the HUD modes the mod leaves out, and back to its Flash movie with the surface off.

## Plugin side built (2026-11-26)

The surface `widgets` (`src/surfaces/widgets/`), built against `docs/contracts/widgets.md` with no change to its
messages. Built into a private folder with no warnings; the unit tests pass. Not deployed, not seen in game.

- **Skins** (`Skins.h`, game-free, unit tested in `tests/WidgetSkinsTests.cpp`): read once from
  `Data/SKSE/Plugins/Lodestar/Widgets/*.json` as the game starts; a skin that cannot be used, a part that is none
  and an icon key that is not a number or a range are logged. Fertility Mode's ships as `FertilityMode.json`.
  `setFlashColor` is left out of it, so it goes to the movie only. `tools/deploy.ps1` copies the folder.
- **At load**, a widget whose movie has a skin gets C++ stand-ins for the skin's functions on its `widget` clip
  (the movie's own kept as `Lodestar_<name>` and called first, as `uiext` does), before its script's
  `OnWidgetLoad`, and its holder `_alpha` 0. A movie lacking one of the functions keeps its own look, logged.
  The stand-ins go in even with the surface off, so a widget switched on later has its state.
- **What it shows**: each stand-in call updates the meter (fill, colours, direction, flash count, text, icon).
  `setAlpha`, `fadeTo` and `setModes` from Lodestar's natives are kept as well as passed on; the plugin steps fades
  each frame. `shown` is the widget's `Modes` against the HUD mode the holders are told (`onModeChange`, first
  read from `HUDMovieBaseInstance.HUDModes`), and false while the HUD is not drawn (`Hud::Visible`).
- **The view `widgets`**: fullscreen, click-through, HUD layer. A frame tick sends the list when it changes (a
  mod's call, a fade, a mode, the HUD hidden, a page's layout, the screen size); an empty text hides it.
- **The column** (moved 2026-11-26: under the active effects there was no room at 16:9, since the quest
  tracker and the prompt fill the right side): each skinned widget 304 x 64 units, left-aligned above the `hud`
  view's `Vitals` box, stacked upward 8 units apart. A widget that would overlap any page's layout box or a placed
  widget goes up past it, and none goes off the screen. With no `Vitals` layout the column starts 56 units in from
  the bottom left corner.
- **Layouts**: Core (`Host`) listens on `layout` on every view it makes and keeps the last text by view name
  (`Host::Layouts`, `Host::LayoutsChanged`).
- **Places**: `widgets.places` in `Lodestar.json`, by `"<script>|<movie>"`, by nearest corner (`Places.h`, unit
  tested), kept on the screen. A placed Flash widget's holder is moved so its drawn box (`getBounds`, through
  `Stage.visibleRect`) has its top left at the place; its mod's anchor and position calls are kept but not sent,
  and sent again when the place goes. The place is put back after each HUD mode change, since SkyUI's anchors
  move the holder.
- **Arranging**: `system|lodestar|arrange` closes the Journal; once it has closed, every Flash widget is measured
  and Lodestar's own menu, `Lodestar Arrange Widgets` (paused, modal), opens with the page `widgetarrange` in
  front. `place`, `reset`, `done` and `cancel` as the contract says; `update` carries the same object as `show`'s
  `state`. `preview` is laid out with the view's unsaved places, and its widgets are all `shown`, so the page can
  draw them while the game's HUD is down.
- **Switched off**: every skinned holder's `_alpha` back to 100, every placed holder back where it stood with its
  mod's last anchors and position sent again, and the view hidden.

Only the game can show: that the stand-ins are reached by the mod's `UI.Invoke*` calls (an instance member over
the class's function); that the holder stays clear through HUD mode changes; that `getBounds` and
`Stage.visibleRect` give the boxes in the units the pages use (a placed Flash widget landing where it was put, at
16:9 and ultrawide); a Flash widget reset in the arrange view is shown where it stands until Done puts it back at
its mod's place; and Fertility Mode's meter updating as the cycle moves.
