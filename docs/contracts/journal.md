# Journal: message contract

The Journal is the view `journal`, drawn by the page `web/packages/journal`. It shadows the game's Journal
menu (`RE::JournalMenu`): the game's own movie is built and kept unseen, and the plugin drives it for the
page. The page has three tabs, numbered as the game numbers them: 0 Quests, 1 General Stats, 2 System. The
System tab has pages of its own for settings, controls and help. The view is fullscreen and sits behind the
menu shell (`MenuShell`), with the pad given to the page as actions (`Pad::kActions`). The page holds Escape
and the pad's B, so both reach it as `back`.

Plugin: `src/surfaces/journal/` (`Journal.cpp` the frame, `Quests.cpp`, `Stats.cpp`, `System.cpp` with
the list of saves it shares with the main menu in `src/surfaces/saves/`, and `Settings.cpp`,
`LodestarSettings.cpp`, `Controls.cpp`, `Help.cpp` for the System tab's pages).
Stand-in: `web/packages/harness/src/menus/journal.js`.
Tests: `web/packages/harness/tests/journal.spec.js`.

Every message is text. The game sends JSON on `show` and `update`. The page sends plain text on `menu`, its
parts separated by `|`.

## Game to page

### `show`

The menu shell's message each time the page comes up: as the Journal opens, and again after a message box of
the game's that the page stepped aside for has closed. `state` is the Journal's own part.

| Field | Type | Meaning |
|---|---|---|
| `open` | integer | Counts the times the page has come up. The page answers `painted|<open>`. |
| `keys` | object | The menu keys as the player has them bound, an array of key names for each of `up`, `down`, `left`, `right`, `accept`, `cancel`. |
| `state.tab` | integer | The tab to show, 0 to 2. For a Journal the game has just built it is System (2) when Escape (the game's "Pause") opened it and Quests (0) when J or the pad's Start (its "Journal") did; opened any other way, it is the tab the game's movie is on (`iCurrentTab`, the tab it was closed on). For a page that comes back up it is the tab the player left it on. |
| `state.tabsDisabled` | boolean | The game has shut every tab but the one shown (`bTabsDisabled`). |
| `state.closeKeys` | array of strings | The keys bound to the Journal in the gameplay controls. Each closes the Journal as it opened it. Empty when none is bound. |

```json
{"open":1,"keys":{"up":["KeyW"],"down":["KeyS"],"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"tab":0,"tabsDisabled":false,"closeKeys":["KeyJ"]}}
```

### `update`

Everything else. Each message has `tab`, the name of the tab it is for: `"quests"`, `"stats"` or `"system"`.
The page hands the message to that tab's part. A message sent while the page is not up is dropped.

Each message for the System tab also has `menu`, an integer that counts the Journals the game has built. A
message with another `menu` than the part's own is from a Journal that has closed, and the part passes it
over, unless it has `hello`.

The messages below are told apart by the fields they carry. The tables leave out `tab` and `menu`.

#### Quests: the list

Answers `quests|open`.

| Field | Type | Meaning |
|---|---|---|
| `quests` | array | The quests in the game's order, with an entry for Miscellaneous last when there are such objectives. |
| `quests[].index` | integer | The quest's place in the game's list. The page names the quest by it. |
| `quests[].text` | string | The quest's name. For the Miscellaneous entry, the game's translation of `$MISCELLANEOUS`, or `Miscellaneous`. |
| `quests[].formID` | number | The quest's form ID. 0 for the Miscellaneous entry. |
| `quests[].instance` | number | The quest's instance. |
| `quests[].active` | boolean | The quest is tracked. For the Miscellaneous entry, the miscellaneous objectives are shown during play. |
| `quests[].completed` | boolean | The quest is completed. |
| `quests[].type` | number | The game's number for the kind of quest: 1 main, 2 College, 3 Thieves Guild, 4 Dark Brotherhood, 5 Companions, 6 miscellaneous, 7 Daedric, 8 side, 9 Civil War, 10 Dawnguard, 11 Dragonborn. |
| `quests[].misc` | boolean | Present and true on the Miscellaneous entry only. |
| `at` | integer | The `index` of the quest the game kept selected, or -1. |
| `showOnMap` | boolean | The game allows show on map. |

Apart from `index`, `misc` and the Miscellaneous entry's `text`, an entry carries every plain member (text,
number, boolean) the game wrote to the movie's entry, under the game's names. A member the game left out is
absent.

```json
{"tab":"quests","quests":[{"text":"Loud and Clear","formID":136529,"instance":0,"active":true,"completed":false,"type":3,"index":0},{"text":"Miscellaneous","formID":0,"instance":0,"active":true,"completed":false,"type":0,"index":1,"misc":true}],"at":0,"showOnMap":true}
```

#### Quests: one quest's text and objectives

Answers `quests|select|<quest>`, and comes again after `quests|objective|<quest>|<objective>`.

| Field | Type | Meaning |
|---|---|---|
| `of` | integer | The `index` of the quest. |
| `description` | string | The quest's text. Empty when the game gave none, and for the Miscellaneous entry. |
| `objectives` | array | The quest's objectives in the game's order. Under Miscellaneous, every miscellaneous objective. |
| `objectives[].index` | integer | The objective's place in the list. The page names the objective by it. |
| `objectives[].text` | string | The objective. |
| `objectives[].active` | boolean | The objective is tracked. |
| `objectives[].completed` | boolean | It is completed. |
| `objectives[].failed` | boolean | It has failed. |
| `objectives[].target` | boolean | The game can show it on the map (the entry has a `questTargetID`). |
| `objectives[].questTargetID` | number | The game's handle for the place. Absent when there is none. |
| `objectives[].formID`, `objectives[].instance` | number | Under Miscellaneous, the quest the objective belongs to. |

As with the quests, an objective carries every plain member the game wrote, plus `index` and `target`.

```json
{"tab":"quests","of":2,"description":"Brynjolf has sent me to Goldenglow Estate.","objectives":[{"text":"Speak to Vex about Goldenglow Estate","completed":true,"failed":false,"active":false,"index":0,"target":false},{"text":"Burn three bee hives (1/3)","completed":false,"failed":false,"questTargetID":662278,"active":true,"index":1,"target":true}]}
```

#### Quests: a quest is tracked, or no longer

Answers `quests|toggle|<quest>`.

| Field | Type | Meaning |
|---|---|---|
| `quest.index` | integer | The `index` of the quest. |
| `quest.active` | boolean | Whether it is tracked now. |

```json
{"tab":"quests","quest":{"index":2,"active":false}}
```

#### Stats

Answers `stats|list`.

| Field | Type | Meaning |
|---|---|---|
| `categories` | array | The game's six categories, in its order: General, Quest, Combat, Magic, Crafting, Crime. |
| `categories[].text` | string | The category's name in the player's language. |
| `categories[].stats` | array | The category's stats. Empty when the game gave none. |
| `categories[].stats[].text` | string | The stat's name in the player's language. |
| `categories[].stats[].value` | number, string or null | The stat's value as the game gave it. |
| `player.name` | string | The player's name. |
| `player.level` | integer | The player's level. |
| `player.progress` | number | The way to the next level, 0 to 1. Absent when the game does not say. |
| `player.date` | string | The date and time as the game writes it. Absent when the game does not say. |

```json
{"tab":"stats","categories":[{"text":"General","stats":[{"text":"Locations Discovered","value":143}]},{"text":"Combat","stats":[{"text":"Favorite Weapon","value":"Skyforge Steel Greatsword"}]}],"player":{"name":"Ragna","level":27,"progress":0.62,"date":"Loredas, 9:14 PM, 23rd of Sun's Dusk, 4E 201"}}
```

#### System: the tab's list

Answers `system|open`.

| Field | Type | Meaning |
|---|---|---|
| `hello` | boolean | Always true. Marks the answer to `open`. |
| `entries` | array | The tab's entries in order: `save`, `load`, `settings`, `lodestar` (Lodestar Settings, always Lodestar's own), `mcm` (only when Lodestar runs the mods' menus or the movie hosts a mod configuration panel), `controls`, `help`, `about`, `quit`. |
| `entries[].id` | string | Which entry. |
| `entries[].disabled` | boolean | The game has it shut. |
| `entries[].game` | boolean | The entry is the game's own Journal's: choosing it gives the Journal back to the game's movie. Always true for `mcm`, never for `quit`. |
| `asked` | integer | The row of the save the game is still being asked about, or -1. |
| `mayLoad` | integer | The row of the save the game has said may be loaded, or -1. |

A `hello` with the `menu` the part already has means the page was away for a message of the game's and is
back. A `hello` with a new `menu` starts the part over.

```json
{"tab":"system","menu":1,"hello":true,"entries":[{"id":"save","disabled":false,"game":false},{"id":"load","disabled":false,"game":false},{"id":"settings","disabled":false,"game":false},{"id":"mcm","disabled":false,"game":true},{"id":"controls","disabled":false,"game":false},{"id":"help","disabled":false,"game":false},{"id":"quit","disabled":false,"game":false}],"asked":-1,"mayLoad":-1}
```

#### System: the tab's list anew

Sent when the game marks entries as shut or open while the page is up. `entries` is as above.

```json
{"tab":"system","menu":1,"entries":[{"id":"save","disabled":true,"game":false},{"id":"load","disabled":false,"game":false},{"id":"settings","disabled":false,"game":false},{"id":"controls","disabled":false,"game":false},{"id":"help","disabled":false,"game":false},{"id":"quit","disabled":false,"game":false}]}
```

#### System: saves, or characters, a batch at a time

Answers `system|saves|save`, `system|saves|load`, `system|characters`, `system|character|<row>`,
`system|character|all`, `system|list`, and follows `system|delete|<row>`. The game fills its list in batches
and the page gets each batch as it lands.

| Field | Type | Meaning |
|---|---|---|
| `saves.saving` | boolean | The list is one to save in. Its row 0 is then the row for a new save. |
| `saves.characters` | boolean | The rows are characters, not saves. |
| `saves.from` | integer | The row the batch starts at. The page keeps its rows below `from` and replaces the rest. 0 sends the whole list. |
| `saves.rows` | array | The rows from `from` on. |
| `saves.processed` | number | The saves the game has read so far. |
| `saves.total` | number | The saves there are. |

A row of saves carries every plain member the game wrote to the movie's row, and:

| Field | Type | Meaning |
|---|---|---|
| `text` | string | The save's name: the place it was made in. |
| `fileNum` | number or string | The save's number, or `"AUTO"`, or the game's mark for a quicksave. The page shows it on a plate in front of the save's name, as the game's own list does (`Saves.svelte`). |
| `isNew` | boolean | Present and true on the row for a new save (the movie's `$[NEW SAVE]`). |
| `file` | object | What the name of the save's file tells, before the game has read the save. Absent when the file's name is not the game's own shape, and for every row once the plugin finds that the rows and the engine's saves are not the same list, read either way (the engine's list is oldest first in AE 1.6.1170, the rows newest first: the plugin finds which way from the first batch). |
| `file.name` | string | The character's name. |
| `file.level` | integer | The character's level. |
| `file.played` | integer | The time played, in minutes. |
| `file.saved` | string | When the save was made, `YYYY-MM-DD hh:mm` on the machine's clock. |

Where `fileNum` comes from: the game writes it into each row of the movie's list as it fills the list (the
number the game's own Load menu shows in front of a save), and the plugin passes the row on as it is
(`Listing.cpp`, `Core::Plain`): nothing reads it from the save's file. It is the number in the file's name
(`Save58_…` is 58; the game's `Autosave` rows get `"AUTO"`), which the plugin relies on to match a row to
the engine's save (`Saves::Fits` in `Saves.h`). AE 1.6.1170 sends it as a number (`58.0`), and `"AUTO"` for
an autosave; what it sends for a quicksave has not been seen in the game (the stand-in's `"QUICK"` is a
guess). The save's header has a number of its own (`saveNumber`, after the version), which is not always the
file name's and is not used.

A row of characters:

| Field | Type | Meaning |
|---|---|---|
| `text` | string | The character's name. `$ShowAllSave` on the game's own row for every character's saves. |
| `id` | number | The character's id. Absent, or 4294967295, on the game's own row for every character's saves. |
| `flags` | number | The game's flags for the row. |

```json
{"tab":"system","menu":1,"saves":{"saving":false,"characters":false,"from":0,"rows":[{"text":"Breezehome","fileNum":"AUTO","file":{"name":"Ragna","level":27,"played":3672,"saved":"2026-11-21 20:13"}},{"text":"Dragonsreach","fileNum":58,"file":{"name":"Ragna","level":27,"played":3644,"saved":"2026-11-21 19:45"}}],"processed":2,"total":2}}
```

```json
{"tab":"system","menu":1,"saves":{"saving":false,"characters":true,"from":0,"rows":[{"text":"Ragna","id":1513889550,"flags":0},{"text":"Dar'Zhan","id":461259938,"flags":0}],"processed":0,"total":0}}
```

#### System: what the game read of a save

Answers `system|detail|<row>`, once the game has read the save. It is for the row asked about last.

| Field | Type | Meaning |
|---|---|---|
| `detail` | object | The row as the game has it now: the row's members as above (without `file`), and what the game wrote after reading the save. |
| `detail.row` | integer | The row. |
| `detail.name` | string | The character's name. |
| `detail.raceName` | string | The character's race. |
| `detail.level` | number | The character's level. |
| `detail.playTime` | string | The time played, as the game writes it. |
| `detail.dateString` | string | When the save was made, as the game writes it. |
| `detail.corrupt` | boolean | The save cannot be read. |
| `detail.obsolete` | boolean | The save is of a version the game no longer loads. |
| `shot` | object or null | The save's screenshot, when the plugin is sure which file is the row's: the file in the saves' folder whose name has the row's kind and number and the character, level and time played the game has just read, made on the row's day before any other, and whose header names the row's place. |
| `shot.row` | integer | The row. |
| `shot.src` | string | A `data:` URL of the picture. |
| `shot.width`, `shot.height` | integer | The picture's size in pixels (the game's own is 320 by 192). |
| `fileless` | boolean | What the game read is not what the file's name told. The page drops `file` from every row, and no more is told from file names for this list. |

```json
{"tab":"system","menu":1,"detail":{"text":"Breezehome","fileNum":"AUTO","name":"Ragna","raceName":"Nord","level":27,"playTime":"061.12.07","dateString":"11/21/2026 8:13 PM","row":0},"shot":{"row":0,"src":"data:image/png;base64,iVBORw0KGgo=","width":320,"height":192},"fileless":false}
```

#### System: a save may be loaded

The game's yes to `system|ask|<row>`, when it gives it without a message of its own.

| Field | Type | Meaning |
|---|---|---|
| `mayLoad` | integer | The row. |

```json
{"tab":"system","menu":1,"mayLoad":0}
```

#### System: nothing more will come

What the part waits for will not come: the game refused, backed out, or has done it with nothing further to
say (after a delete, just before the list).

| Field | Type | Meaning |
|---|---|---|
| `idle` | boolean | Always true. |

```json
{"tab":"system","menu":1,"idle":true}
```

#### System: the ways to quit

Answers `system|quitlist`.

| Field | Type | Meaning |
|---|---|---|
| `quit.desktop` | boolean | The desktop is offered as well as the main menu. True on a PC, and when the game does not answer. |

```json
{"tab":"system","menu":1,"quit":{"desktop":true}}
```

#### System, settings page: the categories

Answers `system|settings|open`.

| Field | Type | Meaning |
|---|---|---|
| `settings.categories` | array of strings | The categories' names in the player's language, in the game's order: Gameplay, Display, Audio. A category is named by its place. |

```json
{"tab":"system","menu":1,"settings":{"categories":["Gameplay","Display","Audio"]}}
```

#### System, settings page: a category's settings

Answers `system|settings|list|<category>` and `system|settings|reset`, and comes again when a
`system|settings|set` could not be done.

| Field | Type | Meaning |
|---|---|---|
| `settings.list.category` | integer | The category. |
| `settings.list.rows` | array | Its settings in the game's order. A setting is named by its place. Settings the game gives no id are left out. |
| `rows[].text` | string | The setting's name in the player's language. |
| `rows[].kind` | string | `"slider"`, `"steps"` or `"check"`. |
| `rows[].value` | number | A slider: 0 to 1. Steps: the place of the chosen one of `choices`. A check: 0 or 1. Kept inside the range. |
| `rows[].choices` | array of strings | For steps, the choices in the player's language. Empty otherwise. |
| `rows[].disabled` | boolean | The game marks the setting as not to be changed. |
| `rows[].default` | boolean | The game has a default for it, which `reset` puts back. |

```json
{"tab":"system","menu":1,"settings":{"list":{"category":0,"rows":[{"text":"Invert Y","kind":"check","value":0,"choices":[],"disabled":false,"default":true},{"text":"Look Sensitivity","kind":"slider","value":0.35,"choices":[],"disabled":false,"default":true},{"text":"Difficulty","kind":"steps","value":3,"choices":["Very Easy","Easy","Normal","Hard","Very Hard","Legendary"],"disabled":false,"default":true}]}}}
```

#### System, settings page: the game has saved

Answers `system|settings|save`, once the game says the settings are written.

| Field | Type | Meaning |
|---|---|---|
| `settings.saved` | boolean | Always true. |

```json
{"tab":"system","menu":1,"settings":{"saved":true}}
```

#### System, Lodestar Settings page: the values

Answers `system|lodestar|open`. Every setting of Lodestar's is here: the UI scale, and every setting the
settings store describes (`SettingsStore::Panel`), which is each surface's on/off switch and its own settings,
and Core's theme. The Journal's own switch is not among them: off, it would take away the way back to this
page (it can still be switched off in `Lodestar.json`). The Tab menu has no switch either, and no settings.

| Field | Type | Meaning |
|---|---|---|
| `lodestar.values.scale` | number | Lodestar's UI scale (Core's `scale`, `Core::kUiScale` by default, 0.8). |
| `lodestar.values.scaleMin`, `scaleMax`, `scaleStep` | number | Its bounds and its step: 0.5, 1.1, 0.05. The most is a step under 1.15, where text first outgrows its room. |
| `lodestar.settings` | array | The described settings: one group for each section that describes a panel, in the order the surfaces are registered (Core's first). |

A group:

| Field | Type | Meaning |
|---|---|---|
| `section` | string | The section's name in `Lodestar.json`: `core`, or a surface's id (`notifications`, `effects`, ...). Sent back in `set|`. |
| `title` | string | The section's name, as the page prints it. |
| `fields` | array | The settings, in the order to show them. A surface's first field is always `enabled`, its switch. |

A field:

| Field | Type | Meaning |
|---|---|---|
| `key` | string | The setting's name in its section. Sent back in `set|`. |
| `label` | string | What to print beside it. |
| `value` | boolean, number or string | What the setting is now. Its type says what kind of setting it is. Left out when the section has no such setting. |
| `min`, `max`, `step` | number | A number's range and the amount one press changes it by. Numbers only. |
| `unit` | string | What to print after a number (`"ms"`, `"s"`, or empty). Numbers only. |
| `choices` | array of `{ "value", "label" }` | The values a setting may take, and what to print for each. A setting with choices is changed by going round them. |
| `kind` | `"key"` | Only on a key setting: `value` is a key name (`KeyR`), shown as its key cap. Accept on it sends `readkey`. |
| `combo` | boolean | Only with `"kind": "key"`: when `true`, the Shift, Ctrl and Alt held with the key count, and `value` is a combination such as `Shift+Digit5`: the modifiers in the order `Shift+`, `Ctrl+`, `Alt+` (left and right alike), then the key name. The page draws each part as a key cap, joined by `+`. |
| `kind` | `"action"` | Only on an action field: a button with no `value`, labelled by `act`. Accept on it sends `act`. |
| `act` | string | An action field's button label (`"Retake"`). Action fields only. |
| `shownWhen` | `{ "key", "value" }` | The field shows only while the field `key` of the same section has `value`. A change made on the page hides or brings it at once. No field uses it since the Unit frames choice went (2026-12-02); Retake portraits was its first. |

The page shows every setting on one screen that scrolls, in seventeen sections of its own, each under a large
heading: General (the UI scale and `core`, which holds the theme and the Enable Cheats switch, and between them the
entry Arrange HUD and widgets), Main Menu (`mainmenu`), HUD (`vitals`, `portraits` as Portraits (Retake portraits alone), `followers`, `effects`, `tracker`),
Notifications (`notifications`, `banners`), Floating Bars (`nameplates`), Target Cards (`target`), Crosshair
(`crosshair`, `prompt`), FastLoot (`quickloot`), Compass, Dialogue (`dialogue`, `subtitles`), Loading Screens (`loading`), Items
(`favorites`, `inventory`, `magic`, `container`, `barter`, `gift`, `crafting`), Character (`skills`, `levelup`,
`racemenu`, `training`), Cheats (`cheats`: the Cheat Menu's two keys), Map, Other Menus (`message`, `uiext`, `sleep`, and any section no other names) and
Widgets (`widgets`). The mod configuration menu (`mcm`) is always
Lodestar's and is not offered: the game sends no section for it. A section with nothing in it is
left out. A part whose first field is its switch is one row, its `title` with the switch, and its other fields
are set in under it. Beside the list, a shortcut to each section glides the list to it (an ease-out over about
half a second) and lights its heading; up and down in the shortcuts do the same, accept or a click goes into
the list at the section's first setting, and in the list up and down go through every setting of every
section. None of this changes a message.

```json
{"lodestar":{"values":{"scale":0.8,"scaleMin":0.5,"scaleMax":1.1,"scaleStep":0.05},"settings":[{"section":"core","title":"Lodestar","fields":[{"key":"theme","label":"Theme","choices":[{"value":"skyrim","label":"Lodestar"},{"value":"regal","label":"Regal"},{"value":"obsidian","label":"Obsidian"},{"value":"frost","label":"Frost"}],"value":"skyrim"}]},{"section":"notifications","title":"Notifications","fields":[{"key":"enabled","label":"Enabled","value":true},{"key":"holdMs","label":"A line stays","min":500,"max":60000,"step":250,"unit":"ms","value":5000}]}]}}
```

```json
{"tab":"system","menu":1,"lodestar":{"values":{"scale":0.85,"scaleMin":0.5,"scaleMax":1.1,"scaleStep":0.05}}}
```

#### System, controls page: the bindings

Answers `system|controls|list` (with `reset` false), `system|controls|reset` (with `reset` true) and
`system|controls|rebind|<text>` (with `bound`).

| Field | Type | Meaning |
|---|---|---|
| `controls.rows` | array | The bindings the game lists for the device it is played with, in the movie's order (by `sortIndex`). Absent when `bound` is null. |
| `rows[].text` | string | The action's name for the game. The page names the action by it. |
| `rows[].name` | string | The action's name in the player's language. |
| `rows[].buttonName` | string | The game's name for what is bound: `W`, `L-Shift`, `Mouse1`, `360_A`. Empty or absent when nothing is. |
| `rows[].sortIndex` | number | The action's place in the list. |
| `rows[].fixed` | boolean | The control map keeps the action as it is. |
| `controls.reset` | boolean | Present on the answers to `list` (false) and `reset` (true). |
| `controls.bound` | boolean or null | Present on the answer to `rebind`. True: the game took the press. False: it did not: the control map keeps the action's binding as it is, or the button is bound to an action whose binding it keeps. Null: the game waits for no press after all (one was waited for already), and `rows` is absent. |

A row carries every plain member the game wrote to the movie's entry, plus `name` and `fixed`.

```json
{"tab":"system","menu":1,"controls":{"reset":false,"rows":[{"text":"Forward","buttonName":"W","sortIndex":0,"name":"Forward","fixed":false},{"text":"Ready Weapon","buttonName":"R","sortIndex":7,"name":"Ready/Sheathe","fixed":false},{"text":"Pause","buttonName":"Esc","sortIndex":30,"name":"Pause","fixed":true}]}}
```

```json
{"tab":"system","menu":1,"controls":{"bound":null}}
```

#### System, help page: the topics

Answers `system|help|open`.

| Field | Type | Meaning |
|---|---|---|
| `help.topics` | array | The topics in the movie's order (sorted by their texts as the game gave them). |
| `help.topics[].index` | integer | The game's number for the topic. The page names the topic by it. |
| `help.topics[].text` | string | The topic's name in the player's language. |

```json
{"tab":"system","menu":1,"help":{"topics":[{"index":0,"text":"Combat"},{"index":6,"text":"Crime and Punishment"}]}}
```

#### System, help page: a topic's text

Answers `system|help|text|<index>`.

| Field | Type | Meaning |
|---|---|---|
| `help.text.index` | integer | The topic. |
| `help.text.title` | string | The title the game wrote, or the topic's name when it wrote none. |
| `help.text.lines` | array | The text's lines that are not empty. Each line is an array of pieces. A piece is a string, or `{"key": <the game's name for a button>}` where the text names a control in square brackets that has a button. A control without a button stays in the text as written. |

```json
{"tab":"system","menu":1,"help":{"text":{"index":0,"title":"Combat","lines":[["Press ",{"key":"R"}," to draw or sheathe your weapons and spells."],["When your Health is low, back away and heal."]]}}}
```

## Page to game

All on the channel `menu`. `painted|<open>` and `close` are the menu shell's own. The rest reach the
Journal's code: `tab|<n>` the frame, and `<tab>|<rest>` the code of that tab with `<rest>`. A message the
code does not know, or with a number where it expects one missing, does nothing.

A quest or an objective is named by the `index` it came with. A save, a character, a setting and a category
are named by their row, counted from 0 as the game counts them.

### The frame

| Message | When | What the game does |
|---|---|---|
| `painted|<open>` | Two frames after a `show`. | The shell shows the view. |
| `close` | Cancel or back with no state of the tab's own to leave, or a key in `closeKeys`. | Closes the Journal as the movie does (`CloseMenu` with the tab the page is on and the selected quest's form ID and instance), so the game opens it next time on that tab and that quest. |
| `tab|<0 to 2>` | The page went to another tab. | Remembers the tab, for the next `show`. Nothing is answered. |

Example: `tab|2`

### Quests

| Message | When | What the game does |
|---|---|---|
| `quests|open` | The tab comes up, on a `show` or a switch. | Asks the game for the quests (`RequestQuestsData`) and answers with the list. If the game does not answer as expected, the game's own Journal is shown. |
| `quests|select|<quest>` | The list arrived (for the quest selected), and whenever the selection moves. | Has the game write the quest's text and objectives (`RequestObjectivesData`), once for each quest in a list, and answers with them. The plugin remembers the quest as the one selected: for `at` in the next list, and to tell the game when the Journal closes. |
| `quests|toggle|<quest>` | Accept on a quest that is not completed. | Tracks the quest or stops (`ToggleQuestActiveStatus`), plays the game's sound, and answers `{quest}`. On the Miscellaneous entry it shows or hides the miscellaneous objectives during play. Nothing for a completed quest. |
| `quests|objective|<quest>|<objective>` | Accept on an objective under Miscellaneous. | Tracks that objective's quest or stops, and answers with the objectives again. Nothing for an objective of any other quest. |
| `quests|map|<quest>|<objective>` | Show on map (M, or the pad's X), when the selected objective, or else the first, has `target`. `<objective>` is -1 when none is selected. | Closes the Journal on the quests tab and opens the map on the objective's target, or the first objective's when the one named has none. The target glows on the map until the map moves or closes (`map.md`, "The found place's glow"). Nothing when the game does not allow it or there is no target. |

Examples: `quests|open`, `quests|select|2`, `quests|toggle|2`, `quests|objective|23|1`, `quests|map|2|-1`

### Stats

| Message | When | What the game does |
|---|---|---|
| `stats|list` | The tab comes up. | Has the game list every stat, and answers with the categories and the player. |

Example: `stats|list`

### System

| Message | When | What the game does |
|---|---|---|
| `system|open` | The tab comes up, also when the page is back from a message of the game's. | Answers `{hello, entries, asked, mayLoad}`. |
| `system|saves|save` | Accept on Save. | Has the game list the saves of the character being played, to save in, and answers a batch at a time. `{idle}` when the game has saving shut. The game's own Journal when the movie's answers cannot be listened to. |
| `system|saves|load` | Accept on Load. | The same, to load from. |
| `system|list` | The page is back from a message of the game's with a list open. | Sends the whole list again, from row 0. |
| `system|characters` | T, or the pad's Y, in a list to load from. | Has the game list the characters there are saves of, and answers with them (`characters` true). `{idle}` when no list to load from is open. |
| `system|character|<row>` | Accept on a character. | Has the game list that character's saves, and answers a batch at a time. `{idle}` for a row that is not a character. |
| `system|character|all` | Accept on the row the page adds for every character's saves. | Lists every character's saves. |
| `system|detail|<row>` | The selection has rested 150 ms on a save the page has no detail of. | Has the game read the save (`PrepSaveGameScreenshot`), and answers `{detail, shot, fileless}` for the row asked about last. |
| `system|stop` | Cancel or back from the list. | Forgets the list. |
| `system|save|<row>` | Accept on the row for a new save, or a yes to "Save over this game?". | Saves (`SaveGame`) and closes the Journal on the System tab. `{idle}` when the row is not one to save in. |
| `system|ask|<row>` | Accept on a save to load. | Asks the game whether the save may be loaded (`IsOKtoLoad`). The game answers at once (`{mayLoad}` or `{idle}`), or opens a message of its own, which the page steps aside for: the answer is then in the next `hello`. |
| `system|load|<row>` | A yes to "Load this game?". | Loads the save, if it is the one the game said may be loaded. `{idle}` otherwise. |
| `system|noload` | A no to "Load this game?", or cancel while the part waits. | Forgets what the game was asked. |
| `system|delete|<row>` | A yes to "Delete this save?" (X, or the pad's X). | Deletes the save (`DeleteSave`), answers `{idle}` and then the whole list. `{idle}` alone when the row is not a save. |
| `system|quitlist` | Accept on Quit. | Asks the game whether this is a PC and answers `{quit}`. `{idle}` when the game has quitting shut. |
| `system|quit|menu` | A yes to "Quit to main menu?". | Quits to the main menu. |
| `system|quit|desktop` | A yes to "Quit to desktop?". | Quits to the desktop. |
| `system|mcm` | Accept on Mod Configuration. | Gives the Journal back to the game's movie with its mod configuration panel open. `{idle}` when the movie has none. |
| `system|game` | Accept on an entry marked `game`, or a page that cannot do what it is for. | Gives the Journal back to the game's movie, on its system tab. |

Examples: `system|open`, `system|saves|load`, `system|character|1`, `system|detail|0`, `system|ask|9`,
`system|load|9`, `system|delete|0`, `system|quit|desktop`

### System, settings page

| Message | When | What the game does |
|---|---|---|
| `system|settings|open` | The page comes up. | Answers `{settings: {categories}}`. |
| `system|settings|list|<category>` | Accept on a category. | Has the game write the category's settings, plays the game's sound, and answers `{settings: {list}}`. The game's own Journal when the game lists none. |
| `system|settings|set|<row>|<value>` | A setting is changed: a slider moved a twentieth, another choice, a check turned. `<value>` is a decimal number. | Gives the game the value (`OptionChange`), which has it at once. Nothing is answered. When the row is no setting, is disabled or does not take the value, the list is sent again. |
| `system|settings|reset` | A yes to "Reset settings to default values?" (T, or the pad's Y). | Puts every setting of the open category that has a default back to it, and answers with the list. |
| `system|settings|save` | A second after the player leaves the categories, if a category was opened. | Has the game save the settings (`SaveSettings`) and answers `{settings: {saved}}` when the game says they are written. |

Examples: `system|settings|list|0`, `system|settings|set|1|0.4`, `system|settings|set|6|4`

### System, Lodestar Settings page

| Message | When | Plugin does |
|---|---|---|
| `system|lodestar|open` | The page comes up. | Answers `{lodestar: {values, settings}}`. |
| `system|lodestar|set|scale|<number>` | Left or right on UI Scale (a step of 0.05), or the mouse on its slider. | Puts the number inside 0.5 to 1.1 on a step of 0.05 and sets Core's `scale`: every page is sent `theme` again with it at once (`Host::SetScale`), and `Lodestar.json` is written to keep it (`SettingsFile::Save`). Not answered: the page has the value, and an answer to one press could come after the next. |
| `system|lodestar|set|<json>` | A described setting changed: accept or a side on a switch, a side on a number (running on while held) or a choice, accept on a choice (the next), or the mouse. `<json>` is `{ "section", "key", "value" }`. | Takes it if the section has a setting of that name, the value is of the same kind, and it is not what the setting already is, and never for the `journal` section. It takes effect at once (a switch starts or stops its surface) and `Lodestar.json` is saved. Not answered, as for the scale; one not taken is ignored without a word, and so is text that is not a JSON object. |
| `system|lodestar|readkey|<json>` | Accept on (or a click on) a key setting, one whose field has `"kind": "key"`. `<json>` is `{ "section", "key" }`. | Lends the game the keyboard and the pad (`MenuShell::LendKeys`) and reads the next press. A keyboard key other than Escape becomes the setting's value, unless it is refused: a key on the game's Activate in the gameplay controls, or the key of another key setting of the same section (quick loot's Take All and Search may not share one). A refused key leaves the setting as it was. A field with `"combo": true` is read at the press of its key, with the Shift, Ctrl and Alt held then (a press of a modifier alone is not read); its value is the combination's text (`Shift+Digit5`), it is refused when it equals the section's other key setting, Escape as the key leaves it, and Activate's keys are refused only as a plain key. Otherwise the key becomes the setting's value, as its key name (`KeyT`), and `Lodestar.json` is saved; Escape or a pad control leaves it as it was (the pad's controls for such a setting are fixed). Either way the answer is `{lodestar: {values, settings}}`, and the page shows "Press a key…" until it comes. A field that is not a key setting is answered at once with the panel as it is. |
| `system|lodestar|act|<json>` | Accept on (or a click on) an action field, one whose field has `"kind": "action"`. `<json>` is `{ "section", "key" }`. | Runs the deed the section added for that key (`Core::Actions::Add`, run on the game thread). A pair nothing added, or text that is not a JSON object, runs nothing. Answered with `{lodestar: {values, settings}}` as for `open`, whether the deed ran or not; the button is disabled until it comes. |
| `system|lodestar|arrange` | Accept on General's entry Arrange HUD and widgets, under the theme. | Closes the Journal (as its own way out does, on the system tab) and opens the view `widgetarrange` once it has closed (`docs/contracts/widgets.md`). Nothing is answered. When the view cannot open (its page is not ready), the Journal stays and the answer is `{lodestar: {values, settings}}`. |

Examples: `system|lodestar|set|scale|0.85`, `system|lodestar|set|{"section":"notifications","key":"holdMs","value":5250}`

### System, controls page

| Message | When | What the game does |
|---|---|---|
| `system|controls|list` | The page comes up, and when it is back from a message of the game's. | Has the game list its bindings (`RequestInputMappings`) and answers `{controls: {rows, reset: false}}`. The game's own Journal when it lists none. |
| `system|controls|rebind|<text>` | Accept on an action. `<text>` is the row's `text`, whatever it holds. | Lends the game the keyboard and the pad (`MenuShell::LendKeys`) and has it wait for a press (`StartRemapMode`). The page gets no key until the game has read one. Then the page has the keys back, a binding the game took is written to the player's files, and the answer is `{controls: {rows, bound}}`. `{controls: {bound: null}}` when a press is waited for already. The game reads the action's name from the text it was given when the press comes, so the plugin keeps that text until the game has answered. |
| `system|controls|reset` | A yes to "Reset the controls to their default values?" (T, or the pad's Y). | Puts every binding back (`ResetControlsToDefaults`), writes them, and answers `{controls: {rows, reset: true}}`. |

Example: `system|controls|rebind|Left Attack/Block`

### System, help page

| Message | When | What the game does |
|---|---|---|
| `system|help|open` | The page comes up. | Has the game list its help topics (`PopulateHelpTopics`) and answers `{help: {topics}}`. The game's own Journal when they cannot be listed. |
| `system|help|text|<index>` | A topic is selected for the first time. | Has the game write the topic's title and text (`RequestHelpText`) and answers `{help: {text}}`. The game's own Journal when neither comes. |

Example: `system|help|text|15`

## Game events

The plugin pushes very little. Nearly everything the page shows is an answer to something it asked, so a
change in the game shows the next time the page asks.

| What happens in the game | What the plugin does |
|---|---|
| The Journal opens. | Sends `show` with the tab, `tabsDisabled` and `closeKeys`. |
| The game marks entries of the System tab as shut or open (saving in combat, say). | Sends `{entries}`, while the page is the Journal shown. |
| The game fills its list of saves or characters. | Sends `{saves}` for each batch, without being asked again. |
| The game has read the save the page asked about. | Sends `{detail, shot, fileless}`. |
| The game answers whether a save may be loaded, or backs out. | Sends `{mayLoad}` or `{idle}`. If it opened a message of its own first, the page stepped aside and nothing is sent: the next `hello` has `asked` and `mayLoad`. |
| The game opens a message box above the Journal (a save with missing content, a corrupt save, a setting it asks about). | The page steps aside (`MenuShell::StepAside`) and comes back with a fresh `show` when the box closes. |
| The game has read the press for a binding. | Takes the keys back and sends `{controls: {rows, bound}}`. |
| The game says the settings are written. | Sends `{settings: {saved}}`. |
| The game saves, loads, quits, or opens the map from a quest. | The Journal closes. Nothing is sent. |
| An objective is completed, a quest is added or completed. | Nothing. It shows the next time the page sends `quests|open`. |
| A stat changes. | Nothing. It shows the next time the page sends `stats|list`. |
| A setting changes outside the page. | Nothing. It shows the next time the page sends `system|settings|list|<category>`. |
| The game makes a save (an autosave, a quicksave). | Nothing. It shows the next time the page asks for the saves. |
| The player goes from the keyboard to the pad, or back. | Nothing. The game lists the other device's bindings the next time the page sends `system|controls|list`. |

The stand-in has these as events: `objectiveCompleted`, `questAdded`, `statChanged`, `settingChanged`,
`saveAppeared`, `saveShut`, `savesApart` and `deviceChanged`. Only `saveShut` sends anything. `savesApart`
puts the engine's list of saves in an order that is neither the movie's nor its reverse (the stand-in's
engine list is otherwise oldest first, as the game's is), so that no row of saves carries `file` and a save's character, level
and times come only with `detail`.

## Notes for phase 2

What the stand-in could not imitate faithfully:

- **The game's own Journal.** When the plugin gives the Journal back to the game's movie (`system|game`,
  `system|mcm`, or any answer of the game's that is not as expected), the game's movie is shown in the page's
  place. The harness has no such movie: the stand-in writes a note and closes the menu.
- **Loading, quitting, saving.** The stand-in closes the menu and writes a note. A load does not change the
  game the fixture describes.
- **The press read for a binding.** `game.readKey()` hears the keyboard and the pad but no mouse button, so a
  mouse binding cannot be tried.
- **Timing.** In the game `show` comes from another thread, well after the page says `ready`, and the
  harness's bridge hands the game what a page sends after the page's call has returned for the same reason. The Journal's frame
  relies on it: it would throw if `show` came inside its own `connectMenu` call. Batches of saves come 60 ms
  apart and a save is read in 30 ms, both made up.
- **The clock.** `file.saved` is on the machine's clock in the plugin. The stand-in leaves the time as the
  file's name has it, so screenshots are the same everywhere.
- **Screenshots of saves.** The stand-in draws a picture for each save. The real ones are the game's.

Guesses, to check against a capture:

- Which members the game writes to a quest, an objective, a save's row, a character's row and a binding
  beyond those the plugin reads by name. The plugin passes every plain member on, so the page may get more
  than the tables list, or less.
- Whether an objective of a regular quest carries `active`, and whether it follows the quest's tracking. The
  stand-in works it out when the objectives are first asked for and does not change it after a toggle, as a
  list the game wrote once would not.
- The order of a quest's objectives (the stand-in lists them oldest first), where a new quest lands in the
  list, and whether completed objectives stay under Miscellaneous.
- The batch size of the saves (30), and that a list to load from with no saves becomes the list of characters.
- The shape of the game's own row for every character's saves (`$ShowAllSave`, `id` and `flags` 4294967295),
  and whether the game gives one at all. The typical scenario has none, the stress scenario has one.
- That the row for a new save has `text` alone, that a quicksave's `fileNum` is `"QUICK"`, and the formats of
  `playTime`, `dateString` and `raceName`.
- That the number of a new save is one more than the highest of any character's, and that saving over a save
  keeps its number.
- The texts and buttons of the game's messages for a corrupt save and for a save with missing content.
- That the game asks before it takes a change to Survival Mode. The settings page has no way to hear that the
  player said no: it shows the value it set until the category is listed again.
- Rebinding, as read from the game's code (`Controls.cpp` names the functions) and not yet seen in the game:
  the game waits for a button of the device it takes the player to be on and passes over the rest; it
  refuses the press for an action whose binding the control map keeps, and a button bound to an action
  whose binding it keeps, in the first input context that has the action; the action which had the button
  gets the one this action had. The stand-in also refuses the keys of its fixture's `reserved` (Esc, Tilde,
  F12) for every action, which the game does only where those keys are bound to an action it keeps.
- The game's names for keys and for the pad's buttons, the pad's list of bindings, and all help text.
