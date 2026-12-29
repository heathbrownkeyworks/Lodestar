# Mod configuration menu: contract

**Status:** the list of mods is designed in the browser. The plugin's side exists for all of it
(`src/surfaces/mcm`, 2026-11-24): it runs Lodestar's own `SKI_ConfigBase` (docs/design/03-mcm-replacement.md),
whose native functions build each mod's pages in C++. The option pages are not designed in the browser yet: the
messages for them below are what the plugin sends and hears.

Page: `web/packages/mcm`. Stand-in: `web/packages/harness/src/menus/mcm.js`. Fixture:
`web/packages/harness/fixtures/mcm.json`, written by `fixtures/build/mcm.mjs`.

## How it is reached

The Journal's System tab has the entry `mcm` (Mod Configuration). When Lodestar's `SKI_ConfigBase` runs the
mods' menus and this surface is on, the entry is Lodestar's (`game: false`) and choosing it opens Lodestar's
menu "Lodestar Mod Configuration", a menu of the plugin's own with no movie, above the Journal. The Journal's
page steps aside for it and comes back when it closes. Otherwise the entry gives the Journal back to the game's
movie and SkyUI's panel, as before (`system|mcm`, see journal.md).

The menu shell: `pad: 'actions'`. The page holds Escape the whole time it is up, so Escape and the pad's B
come to the page as `back` (a filter that is on is cleared first) and never close everything out to the game.

## Game to page

### `show` state

```json
{
  "mods": [
    { "id": 0, "name": "SkyUI", "file": "SkyUI_SE.esp", "pages": ["General", "Controls", "Advanced"] },
    { "id": 33, "name": "Ambellina", "file": "CSV_Ambellina.esp", "pages": ["Romance", "Combat", "Outfits", "SkyrimNet"] }
  ],
  "registering": 0
}
```

| Field | Type | Meaning |
|---|---|---|
| `mods` | array | Every mod that has registered a menu, in the order they registered. The page sorts them by name. |
| `mods[].id` | number | The mod's place in the plugin's list of menus, in the order they registered since the game loaded. What `open` names. |
| `mods[].name` | string | The mod's `ModName`, translated: a name that starts with `$` is looked up in the game's translation files (`Interface/Translations/*_<LANGUAGE>.txt`) before it is sent. Many mods name themselves this way (`$PM_Title_MCM`, `$HeelsFix`). Markup a mod put in it is left in; the page strips tags. May be empty. |
| `mods[].file` | string | The plugin the mod's config quest is from. May be empty when it is not known. |
| `mods[].pages` | string[] | The mod's `Pages`, translated as `name` is. Empty for a mod with one unnamed page. |
| `mods[].star` | number | Optional pin tier (`0` unstarred, `1` bronze, `2` silver, `3` gold), persisted in `Data/SKSE/Plugins/Lodestar/MCM Memory/stars.json`. The page sorts Gold, then Silver, then Bronze, then unstarred (alphabetical within each tier). |
| `registering` | number | How many mods have yet to register their menu. Under SkyUI, registering took several seconds after a load. Lodestar's menus register as their scripts start, so the plugin sends 0; the page still shows "N still loading" for any other number. |

### `update`

The same object as `show`'s state, whole, each time the list changes while the page is up (a mod finishes
registering). The page keeps the chosen mod chosen.

```json
{ "mods": [ ... ], "registering": 24 }
```

## Page to game (on `menu`)

| Message | When | What the game does |
|---|---|---|
| `open\|<id>` | Accept, or a click, on a mod | Runs the mod's `OpenConfig`, which builds its opening page: `config` and `page` come back. |
| `star\|<id>\|<tier>` | `Q`, `RB`/`LB`, star button, or detail tier pill | Sets the mod's star tier (`0` none, `1` bronze, `2` silver, `3` gold), persists `stars.json`, and sends the updated `mods` list. |
| `back` | Cancel, Escape or the pad's B (with no filter on) | Runs the shown mod's `CloseConfig` and closes this menu. The Journal, which stayed open under it, comes back on its System tab. |

### With a mod open

`<place>` is an option's place on the page, 0 to 127 (the `index` in `page.options`): even places are the left
column, odd the right.

| Message | When | What the game does |
|---|---|---|
| `page\|<index>` | A page of the mod, by its place in `config.pages`; `-1` for the opening page | Runs the mod's `SetPage`: `page` comes back. |
| `highlight\|<place>` | The selection comes to an option | Runs `HighlightOption`: `info` comes back. |
| `select\|<place>` | Accept on a text or toggle option | Runs `SelectOption`. The mod may answer with `options`, `page` or `message`. |
| `default\|<place>` | The option back to its default | Runs `ResetOption`. |
| `slider\|<place>`, `menu\|<place>`, `color\|<place>`, `input\|<place>` | Accept on an option with a dialog | Runs the mod's Open event: `dialog` comes back. |
| `sliderAccept\|<value>`, `menuAccept\|<index>`, `colorAccept\|<0xRRGGBB as a number>`, `inputAccept\|<text>` | The dialog accepted | Runs the mod's Accept event. |
| `keymap\|<place>\|<key>` | A key pressed for a key map option, by name: a keyboard key by the browser's `KeyboardEvent.code` (`KeyG`, `F1`), `Mouse1`-`Mouse8`, `WheelUp`, `WheelDown`, or a pad button (`A`, `LB`, `DpadUp`...); `none` clears it | Finds the game's or another mod's use of the key, then runs `RemapKey` with SKSE's code for it. The mod may ask with `message`. |
| `message\|1` or `message\|0` | The answer to `message` | The mod's `ShowMessage` returns. |
| `leave` | Back from the mod to the list | Runs the mod's `CloseConfig`. |

### Updates with a mod open

| Update | Meaning |
|---|---|
| `{ config: { id, name, pages } }` | The mod chosen, after its `OpenConfig`. `pages` translated. |
| `{ page: { name, number, title, options, content? } }` | A page the mod built. `number` is 0 for the opening page, else 1 + its place in `pages`. Each option: `{ index, type, text, value, number, flags }`, and a key map option's `key`, its key by the same names `keymap` sends ("" for none), an empty place `{ index, type: 0 }`; up to the last place that holds one. `type`: 0 empty, 1 header, 2 text, 3 toggle, 4 slider, 5 menu, 6 colour, 7 key map, 8 input. `value` is a text, menu or input option's value, or a slider's format string (`{0}` for no decimals, `{1}` for one; with words around it, `"{0} %"`), which the page fills with `number`. `number` is a toggle's 1 or 0, a slider's value, a colour, a key code. `flags`: 1 disabled, 2 hidden, 4 with a way to clear the key. Text is translated except a slider's format string. `content`: `{ source, url, width, height, x, y }`, a picture in place of the options: `source` as the mod named it under `Interface\`; `url` a PNG the page can load (the plugin converts the mod's `.dds`), or null for a `.swf`, which the page cannot draw; `width` and `height` its size in pixels. The page centres it and leaves `x`, `y` (positions in SkyUI's panel) aside. The plugin does not convert logos yet: `url` is null until it does. |
| `{ options: [ option ] }` | Options the mod changed while the page is shown, as in `page`. |
| `{ selected: { index, rebuild } }` | The mod's `SelectOption` for `select\|<index>` has returned. `rebuild`: it called `ForcePageReset`, whose `page` is still to come if it has not come already. Until then the page shows the option as busy and sends no other change, so a second click cannot undo the first. |
| `{ title }` | The text over the options. |
| `{ info: { index, text } }` | The highlighted option's help line. |
| `{ dialog: { kind, index, ... } }` | `slider`: `start`, `default`, `min`, `max`, `interval`. `menu`: `options`, `start`, `default` (-1 for none). `color`: `start`, `default` (-1 for none). `input`: `text`. |
| `{ message: { text, accept, cancel } }` | A question over the menu. `cancel` is "" when there is only one answer. |

### Updates a mod asks for through SkyUI's panel (NL_MCM; src/surfaces/mcm/Panel.cpp)

| Update | Meaning |
|---|---|
| `{ opened: id }` | The plugin is opening this mod (its `OpenConfig` runs): the page shows the mod's view, and `config` and `page` follow. Comes with the list or another mod shown. |
| `{ list: true }` | The mod shown was left (its `CloseConfig` ran): the page goes back to the list. |
| `shown: id` in the state the page is shown with | A mod asked to be opened as the menu came up (NL_MCM's hotkey): the page sends `open\|<id>` for it. |

Plus the menu shell's own (`painted|<n>`, `__escapecapture`).

## The memory (MCM memory, in place of MCM Recorder)

Lodestar remembers the options the player changes in its menu and puts them back in a new game or a loaded save,
or when asked (docs/design/03-mcm-replacement.md, "MCM memory"). Remembered: each option changed (by mod, page, the
option's state name or its label, its type) with the value its page shows once built again. In named profiles, one
active. Restored: automatically once a new game is under way or a save has loaded, and on demand from the list. MCM
Recorder is not called any more.

### In the state and as an update

`show`'s state has `memory`, and `{ memory }` comes as an update whenever any of it changes:

```json
{
  "memory": {
    "profile": "Default",
    "profiles": ["Default", "Survival"],
    "settings": 34,
    "mods": { "12": 5, "33": 9 },
    "restoring": { "done": 3, "total": 9, "mod": "Ambellina" },
    "last": { "restored": 31, "failed": 1, "unavailable": 2, "mods": 9 },
    "failed": { "33": 1 },
    "unavailable": { "33": 2 },
    "excluded": { "14": "default", "21": "user" },
    "autoRestore": "both"
  }
}
```

| Field | Meaning |
|---|---|
| `profile` | The active profile's name. New changes go into it; restores read it. |
| `profiles` | Every profile, sorted, `Default` always there. |
| `settings` | How many options the active profile holds, over every mod (registered or not). |
| `mods` | For each registered mod (by its `id`) that the profile holds options of: how many. A mod not in it has none. |
| `restoring` | Null, or a restore under way: mods `done` of `total`, and the `mod` being restored now (its name, translated). While it is not null the plugin does not open a mod (`open` is answered with nothing): the page shows the restore instead. |
| `last` | Null, or what the last restore did: options `restored` (put back, or found as they were), options that `failed` (script rejection, timeout, uncallable script, or no value to put back), options `unavailable` (missing page/option, disabled/hidden option, or absent menu choice), over how many `mods`. |
| `failed` | For each registered mod (by its `id`): how many of its remembered options its last restore failed to put back (`Outcome::kFailed`), while they are still remembered. A mod not in it has none. Kept until the game quits, the mod is restored again, or the option is forgotten or changed again. |
| `unavailable` | For each registered mod (by its `id`): how many of its remembered options its last restore found unavailable (`Outcome::kUnavailable`), while they are still remembered. A mod not in it has none. |
| `excluded` | For each excluded registered mod (by its `id`): `"default"` (built-in exclusion) or `"user"` (excluded by the player). Excluded mods are skipped during automatic and bulk restores and are not recorded. |
| `autoRestore` | Automatic restore mode: `"both"` (new game and save load), `"newgame"` (new game only), or `"manual"` (on demand only). |

### A mod's remembered settings

Asked for with `memorySettings|<id>`, and sent again after `memoryForgetSetting` of that mod:

```json
{
  "remembered": {
    "id": 33,
    "settings": [
      { "page": "General", "section": "Display", "state": "BAR_WIDTH", "nth": 0, "label": "Bar width", "type": "slider", "number": 120, "text": "", "key": "", "status": "restored", "failed": null },
      { "page": "", "section": "", "state": "", "nth": 0, "label": "Hotkey", "type": "keymap", "number": 35, "text": "", "key": "KeyH", "status": "unavailable", "failed": "the option is not on its page" }
    ]
  }
}
```

| Field | Meaning |
|---|---|
| `id` | The mod's `id`, as asked for. `settings` is empty when the profile holds nothing of it. |
| `page` | The page the option is on, as the mod named it; `""` for the opening page. |
| `section` | Optional translated text of the nearest column-aware header above the option; `""` when none or legacy `version: 1` entry. |
| `state` | Optional state name the option was added with (`Add*OptionST`); `""` for stateless options. |
| `nth` | Zero-based occurrence index among stateless options of the same label and type on the page. |
| `label` | The option's text as the mod gave it (markup and all). |
| `type` | `toggle`, `slider`, `menu`, `color`, `keymap`, `input` or `text`. |
| `number` | A toggle's 1 or 0, a slider's value, a 24-bit RGB colour, a key code. |
| `text` | A menu's choice as shown, a text option's or an input's text. |
| `key` | A key map option's key by the plugin's name for it (as `option.key`), else `""`. |
| `status` | `"restored"`, `"unavailable"`, `"failed"`, or `null` (not attempted in this session). |
| `failed` | Null, or why the mod's last restore did not put it back. Unavailable reasons (`status: "unavailable"`): `the mod has no page "<page>" now`, `the option is not on its page`, `the option is disabled`, `the option is hidden`, `the menu does not have that choice`. Failure reasons (`status: "failed"`): `the mod did not take the value`, `the mod did not answer`, `the mod's script could not be called`, `it has no value to put back`. |

### Page to game

| Message | What the game does |
|---|---|
| `memoryRestore` | Restores every registered non-excluded mod the active profile holds options of. `restoring` comes, then `last`. |
| `memoryRestore\|<id>` | The same for one mod. |
| `memoryRetryFailed` | Retries only settings currently recorded in `failed` or `unavailable` across registered non-excluded mods. |
| `memoryRetryFailed\|<id>` | The same for one mod. |
| `memoryForget\|<id>` | The active profile forgets this mod's options. |
| `memoryForgetUnavailable` | The active profile forgets every option currently classified as `unavailable` across all mods. |
| `memoryForgetUnavailable\|<id>` | The same for one mod; sends `{ remembered }` and `{ memory }`. |
| `memoryForgetFailed` | The active profile forgets every option currently classified as `failed` across all mods. |
| `memoryForgetFailed\|<id>` | The same for one mod; sends `{ remembered }` and `{ memory }`. |
| `memorySettings\|<id>` | Sends `{ remembered }` for this mod. |
| `memoryForgetSetting\|<id>\|<n>` | The active profile forgets the `n`th of this mod's settings, as `remembered` last listed them. `{ memory }` and `{ remembered }` come. |
| `memoryClear` | The active profile forgets every option it holds, of mods not here too. |
| `memoryProfile\|<name>` | Makes `<name>` the active profile, made empty if there is none of that name. Names: 1 to 40 characters, none of `<>:"/\|?*`. |
| `memoryDelete\|<name>` | Deletes a profile. Not `Default`. Deleting the active one makes `Default` active. |
| `memoryExclude\|<id>` | Excludes this mod from memory recording and automatic/bulk restores. |
| `memoryInclude\|<id>` | Removes this mod's exclusion so it is recorded and restored again. |

## Page decisions (not the game's)

- Sorted by name, ignoring case and anything before the first letter or digit (`[SE] Bandolier Bags` is with
  the B's). No `Intl` in the host, so accented first letters sort after z.
- The name shown: the mod's name without markup, else the plugin's name without its extension, else
  "Unnamed mod".
- Filter as you type on the name; the chosen mod and the list's scroll are remembered until the game quits
  (`place` `mcm/mods`).
