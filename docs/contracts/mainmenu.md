# Main menu: message contract

The main menu is the view `mainmenu`, drawn by the page `web/packages/mainmenu`. It shadows the game's Main
Menu (`RE::MainMenu`): the game's own movie kept unseen, the game's scene behind it (the logo in its smoke)
left as it is, and the plugin driving the movie for the page. The page draws no picture of its own, so the
scene the player sees from boot frame 0 before the page is up is the same one behind it after. By default
(`mainmenu.wallpapers: true`), Lodestar picks a random background from `data/Interface/Lodestar/wallpapers/`
at startup (and again after returning to the Main Menu from gameplay), persisting the last-shown filename in
`SKSE/Plugins/Lodestar/mainmenu-wallpaper.txt` so the same background is never used twice in a row, and draws
it natively in D3D11 underneath the snow/mist atmosphere from boot frame 0 through the Main Menu. Lodestar
also ships a fallback scene at `data/meshes/interface/logo/logo.nif`, `logo01ae.nif`, and
`data/textures/interface/objects/mainmenuwallpaper.dds` (the paths main menu replacers use), so disabling
`mainmenu.wallpapers` lets a replacer loaded after Lodestar take over cleanly. The view is fullscreen and sits behind the menu
shell (`MenuShell`), with the pad given to the page as actions (`Pad::kActions`). The page holds Escape and
the pad's B, so both reach it as `back`: nothing but the game ends this menu.

Plugin: `src/surfaces/mainmenu/` (`MainMenu.cpp`; `Entries.h` is the part the unit tests build), with the list
of saves it shares with the Journal in `src/surfaces/saves/` (`Listing.cpp`, `Saves.cpp`).
Stand-in: `web/packages/harness/src/menus/mainmenu.js`.
Tests: `web/packages/harness/tests/mainmenu.spec.js`, `tests/MainMenuTests.cpp`, `tests/SavesTests.cpp`.

The plugin has not run in the game. What it does is read from the main menu movies installed with the game it
was built for (`startmenu.swf` of Untarnished UI and of Dear Diary Dark Mode, both the game's own movie
restyled) and from the names of the game's calls in SkyrimSE.exe 1.6.1170. "Not seen in the game" at the end
lists what is believed and not known.

Every message is text. The game sends JSON on `show` and `update`. The page sends plain text on `menu`, its
parts separated by `|`.

## How the page comes to have the menu

The main menu is the one menu that can be open before Lodestar is ready: the game builds it while the plugin
loads. So the page comes up in one of two ways.

- **The menu is built after the surface started** (a game was left for the main menu): the menu is built
  with its movie unseen and the page is shown as it opens, as for every other shadowed menu.
- **The menu is already open as the game's own** (the game has just started): once the page is ready the
  shell shows it in front of the game's menu and asks for the keyboard. The game's movie is hidden only when
  the page has said `painted` for that show. Until then the game's own menu is whole behind the page, and if
  the host refuses the keyboard, or the page has not painted three seconds on, the page is taken down and the
  game's own menu stays, working. The menu is not taken over while a menu that takes the player's keys is
  open above it (a message of the game's), while the player is in a part of the game's own menu (its movie
  is not at its entries), or after the page gave the menu to the game (below); it is tried again when
  another menu closes.

With Theo's Render Pipeline loaded (`TheosRenderPipeline.dll`) on Magelight UI older than 1.11.1, the surface
does not start and the main menu is the game's own. That mod builds the frame from the scene and what it catches
of the game's interface pass, and older Magelight hosts bypassed the UI pass at the main menu. From Magelight UI
1.11.1 onward, main-menu pages composite through the UI pass and the surface runs normally with TRP.

When a game starts loading the game closes the main menu, the page goes down with it, and nothing brings it
back in the game: the page is shown only for an open Main Menu.

## Game to page

### `show`

The menu shell's message each time the page comes up: as the main menu opens or is taken over, and again
after a menu or a message box of the game's that the page stepped aside for has closed. `state` is the main
menu's own part.

| Field | Type | Meaning |
|---|---|---|
| `open` | integer | Counts the times the page has come up. The page answers `painted|<open>`. |
| `keys` | object | The menu keys as the player has them bound, an array of key names for each of `up`, `down`, `left`, `right`, `accept`, `cancel`. |
| `state.entries` | array | The menu's entries, in the game's order. See below. |
| `state.last` | object or null | The save Continue loads. See below. Null when there is no save. |
| `state.version` | string | The game's version: as the game gave it to its movie, and until it has, the version of the game's file (`1.6.1170.0`). |
| `state.resumed` | boolean | The page was up for this main menu before and is up again: it stays where the player left it. False the first time the page comes up for a main menu the game has built: it starts at the entries. |
| `state.mayLoad` | integer | With `resumed`: the row of the save the game said may be loaded while the page was aside (after a message of the game's the player said yes to), or -1. |
| `state.yielded` | boolean | Always `false` on `show`: clears any mod-overlay yield banner when the page resumes. |

An entry:

| Field | Type | Meaning |
|---|---|---|
| `id` | string | Made from the entry's text in the game's movie, which is a key of the game's translations: `$CONTINUE` is `continue`, `$NEW` is `new`, `$LOAD` is `load`, `$QUIT` is `quit`, `$HELP` is `help`, `$MOD MANAGER` is `mod-manager` (letters and digits in lower case, a dash for anything between them). `entry-<row>` for a text with neither. |
| `text` | string | The game's words for the entry, translated. The page has its own for `continue`, `new`, `load`, `creations`, `credits` and `quit`, and shows these for any other. |
| `disabled` | boolean | The game has it shut. It is drawn dim and cannot be chosen. |
| `game` | boolean | The entry is a menu or a panel of the game's own (every entry but `continue`, `new`, `load` and `quit`), or one of those four that Lodestar cannot do for the game with this movie. The page says `game|<id>`. |

The game's movie keeps Continue and Load in its list when there is no save, and shuts them: they come with
`disabled`. When the movie's list cannot be read (a movie that is not built like the game's, or one the game
has yet to set up) the entries are `continue`, `new`, `load` and `quit`, with `continue` and `load` shut when
the plugin finds no save.

`last` is a save as a row of the list of saves, read by the plugin from the newest file in the game's folder
of saves, not by the game:

| Field | Type | Meaning |
|---|---|---|
| `text` | string | The place the save was made, from the file's header. |
| `file` | object | `{ name, level, played, saved }`: the character's name, the level, the minutes played, and when the save was made, from the file's name. When the name tells nothing the first three are the header's and `saved` is left out. |
| `raceName` | string | The race's name. Left out when the game does not know the race the file names. |
| `shot` | object or null | The save's picture: `{ src, width, height }`, `src` a `data:` URL no wider than 320. Null when it cannot be read. |

```json
{"open":1,"keys":{"up":["KeyW"],"down":["KeyS"],"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"entries":[{"id":"continue","text":"Continue","disabled":false,"game":false},{"id":"new","text":"New","disabled":false,"game":false},{"id":"load","text":"Load","disabled":false,"game":false},{"id":"mod-manager","text":"Creations","disabled":false,"game":true},{"id":"credits","text":"Credits","disabled":false,"game":true},{"id":"quit","text":"Quit","disabled":false,"game":false}],"last":{"text":"Breezehome","file":{"name":"Ragna","level":27,"played":3672,"saved":"2026-11-21 20:13"},"raceName":"Nord","shot":{"src":"data:image/png;base64,...","width":320,"height":192}},"version":"1.6.1170.0","resumed":false,"mayLoad":-1}}
```

### `update`

Everything else. A message sent while the page is not up is dropped.

#### The game has set its menu up anew

Sent when the game sets its movie up (`entries`, `last` and `version`), when the game tells its movie what is
left to continue from and to load after the last save was deleted, after every `delete|<row>` (`entries` and
`last`), and when the plugin has come to listen to more of the movie than it did (`entries` alone). The page
takes each field that is there. Its light stays on the entry it was on when that can still be chosen, and
otherwise goes to the first that can.

| Field | Type | Meaning |
|---|---|---|
| `entries` | array | As in `show`. |
| `last` | object or null | As in `show`. |
| `version` | string | As in `show`. |

```json
{"entries":[{"id":"continue","text":"Continue","disabled":true,"game":false},{"id":"new","text":"New","disabled":false,"game":false},{"id":"load","text":"Load","disabled":true,"game":false},{"id":"quit","text":"Quit","disabled":false,"game":false}],"last":null}
```

#### Saves, or characters, a batch at a time

The list of saves is the Journal's, message for message (`docs/contracts/journal.md`, "System: saves, or
characters, a batch at a time" and the three sections after it), without `tab` and `menu`: one piece of code
serves both (`src/surfaces/saves/Listing.cpp`).

Answers `saves|load`, `characters`, `character|<row>`, `character|all`, `list` and `delete|<row>`.

| Field | Type | Meaning |
|---|---|---|
| `saves.saving` | boolean | Always false here: the list is one to load from. |
| `saves.characters` | boolean | The rows are characters, not saves. |
| `saves.from` | integer | The row the batch starts at. 0 starts the list over. |
| `saves.rows` | array | The rows from `from` on. |
| `saves.processed`, `saves.total` | integer | The saves the game has read so far, and those there are. |

A save's row: `text` (where it was made), `fileNum` (the save's number or the game's word for it, shown on a
plate in front of the name; the Journal's contract says where it comes from), and `file` (`{ name, level, played, saved }`: what the
name of its file tells, `played` in minutes) when the plugin is sure whose file it is. A character's row:
`text` (the name), `id`, `flags`. A character with no `id`, or every bit of one set, is the game's row for
every character's saves.

`saves|load` is answered with `characterList` (the sidebar of characters, sorted most-recently-played first,
with per-character counts and total save count) alongside the saves of the character whose save is the last:
the game lists the characters first, as its own movie has it do, and the plugin snapshots the character rows,
sends `characterList`, and asks for the last-used character's saves. When that character is not among them
it falls back to the newest character in `characterList`, or to every character's saves (`"all"`).

#### Main menu character sidebar

Sent on `saves|load`, when switching characters (`character|id|<id>` or `character|all`), and after
`delete|<row>` to refresh save counts (pruning characters with zero saves left).

| Field | Type | Meaning |
|---|---|---|
| `characterList.total` | integer | Total number of `.ess` save files on disk. |
| `characterList.selected` | integer or `"all"` | Active character ID, or `"all"` for every character's saves. |
| `characterList.items` | array | `{ id, text, count? }` sorted most-recently-played first (`count` omitted when disk stats have no matching ID). |

```json
{"characterList":{"total":24,"selected":572341502,"items":[{"id":572341502,"text":"Averie","count":18},{"id":289451023,"text":"Rowan","count":5},{"id":459128321,"text":"Myra","count":1}]}}
```

```json
{"saves":{"saving":false,"characters":false,"from":0,"rows":[{"text":"Breezehome","fileNum":"AUTO","file":{"name":"Ragna","level":27,"played":3672,"saved":"2026-11-21 20:13"}}],"processed":1,"total":14}}
```

#### What the game read of a save

Answers `detail|<row>`.

| Field | Type | Meaning |
|---|---|---|
| `detail` | object | The row as the game leaves it once it has read the save: `row`, `text`, and `name`, `raceName`, `level`, `playTime`, `dateString`, or `corrupt` or `obsolete`. |
| `shot` | object or null | The save's picture: `{ row, src, width, height }`, `src` a `data:` URL. Null when the plugin is not sure the file is the row's. |
| `fileless` | boolean | What the game read is not what the names of the files told: the page drops every row's `file`. |

```json
{"detail":{"row":0,"text":"Breezehome","fileNum":"AUTO","name":"Ragna","raceName":"Nord","level":27,"playTime":"061.12.07","dateString":"11/21/2026 8:13 PM"},"shot":{"row":0,"src":"data:image/png;base64,...","width":320,"height":192},"fileless":false}
```

#### A save may be loaded

Answers `ask|<row>`, when the game has no objection of its own. The page then asks the player.

```json
{"mayLoad":0}
```

#### Nothing more will come

What the page waits for will not happen: the game refused, or the plugin cannot ask the game for it with this
movie.

```json
{"idle":true}
```

#### Yielded for external mod overlays

Sent when the shell releases Magelight UI mode so external overlays (Community Shaders, ENB, SkyrimNet, or
other Magelight UI mods) can open and receive keyboard and mouse input at the Main Menu. The page hides its
plates and shows an unobtrusive bottom status pill until the menu resumes.

```json
{"yielded":true}
```

## Page to game

All on `menu`.

| Message | When | Meaning |
|---|---|---|
| `painted|<open>` | Two frames after a `show` | The menu shell's: the page has drawn. For a menu being taken over, this is when the game's own movie is hidden. |
| `continue` | The player said yes to "Continue from your last saved game?" | The game is asked to continue, as its movie asks when the entry is chosen. When the game agrees (it tells its movie to ask the player, which the plugin keeps from the movie: the player has been asked) the game is told the menu fades out and, a fifth of a second on, to load. A loading screen ends the menu. If the game has a message of its own first, the page steps aside for it. |
| `new` | The player said yes to "Start a new game?" | The same, for a new game. |
| `quit` | The player said yes to "Quit to desktop?" | Quit the game. |
| `game|<id>` | Accept on an entry marked `game` | The game's movie is told the entry was chosen. For `credits` and `help`, whose menus pause the game, the page steps aside until that menu closes, and comes back with `resumed`. For any other entry the page goes and the main menu is the game's own, in view and working, until the game builds it again. |
| `saves|load` | Accept on Load | List the saves of the character played last, a batch at a time. |
| `characters` | The characters key (T, the pad's Y) in the list of saves | List the characters there are saves of. |
| `character|<row>` | Accept on a character | List that character's saves. `<row>` is the character's row among the game's rows. |
| `character|id|<id>` | Pick a character in the Main Menu character sidebar | Request that character's saves by numeric character ID (`characterList` + `saves`). |
| `character|all` | Accept or click "All Characters" | List every character's saves (`characterList` + `saves`). |
| `list` | The page came back up with the list open | Send the whole list again. |
| `detail|<row>` | The selection has rested on a save for 150 ms | Read the save and tell what the game knows of it. |
| `ask|<row>` | Accept on a save | Ask the game whether the save may be loaded. Answered with `mayLoad`, with a message box of the game's (the page steps aside), or with `idle`. |
| `load|<row>` | The player said yes to "Load this game?" | Load the save the game said may be loaded: the game is told the menu fades out and, a fifth of a second on, to load the row. A loading screen ends the menu. |
| `noload` | The player said no, or left while the game was asked | Forget the save that was asked about. |
| `delete|<row>` | The player said yes to "Delete this save?" (X, the pad's X) | Delete the save. Answered with `idle`, the whole list again, and `entries` and `last` as they are now. |
| `stop` | Cancel in the list of saves | The list is closed. |
| `yield` | `End` or clicking "Mod overlays" at the main entries | Releases Magelight UI mode so external overlays (Community Shaders, ENB, SkyrimNet, etc.) can open and receive full input. Automatically resumes when another Magelight UI mod closes, or when the player presses `Esc` or gamepad `B`. |

The page never sends `close`: only the game ends the main menu. The player is asked once: by the page. The
game's movie never puts its own question while the page has the menu.

## Game events

What the game does by itself while the menu is up, which the stand-in can be told to do:

| Event | What happens |
|---|---|
| A message of the game's opens above the menu | The page steps aside. When the message closes the page is shown again with `resumed`, where the player left it. |
| The game sets its menu up anew, with no save left | `update` with `entries`, `last` and `version`: Continue and Load are shut and the last save is gone. |

## What the plugin does to the game's movie

For whoever reads the log beside this. The names are the game's and its movie's.

- The plugin listens to what the game tells the movie by putting a function of its own where the movie's
  answers the call, the movie's kept beside it: `sendMenuProperties`, `ConfirmContinue`, `ConfirmNewGame`,
  `OnDeleteSaveUISanityCheck`, `onSaveLoadBatchComplete`, `onFillCharacterListComplete`, `ConfirmOKToLoad`,
  `ScreenshotReady`, `OnSaveDataEventLoadCANCEL`. While the game's movie is in view (the menu is the game's
  own) the movie's function always runs and Lodestar only notes the call. While the page has the menu, the
  movie's functions for the list of saves, and for a question the page asked for, do not run: the movie stays
  at its entries, silent, which is where it is when the menu goes back to the game.
- The page's entries are the movie's `MainList.entryList`. A `game|<id>` entry is chosen in the movie by
  calling its `onMainButtonPress` with the entry.
- Continue is `CONTINUE`, then `fadeOutStarted` and `ContinueLastSavedGame`; New is `NEW`, then
  `fadeOutStarted` and `StartNewGame`; a save is `fadeOutStarted` and `LoadGame(row)`; Quit is
  `QuitToDesktop`; the list starts with `PopulateCharacterList`; a delete that empties the list is followed
  by `DoDeleteSaveUISanityCheck`.
- An entry whose answers cannot be listened to with the installed movie comes with `game`, and is the game's
  own.

## Not seen in the game

Each of these is logged where it happens (`[mainmenu]`, `[saves]` in Lodestar.log).

- That the main menu is open when the page is ready, and that a page can be shown and given the keyboard
  there (`docs/design/01-surface-map.md`: "Magelight can show pages here on flat since 1.7.1").
- That the game answers `CONTINUE` and `NEW` with `ConfirmContinue` and `ConfirmNewGame` and wants no more
  of the movie than `fadeOutStarted` and the call that follows its fade.
- That the newest file in the folder of saves is the save the game continues from.
- That a character's `id` in the game's list is the number in the names of that character's files.
- The entries of the game's own movie, unreplaced: read here from two replacements of it. An entry whose key
  is not `$CREATIONS` or `$CREDITS` is shown with the game's words and no picture of its own.
- What the game's movie does after Credits or Help has closed: the page comes back over it either way.
- The fixture `web/packages/harness/fixtures/mainmenu.json` is invented: its entries have the page's ids
  (`creations`), where the game's movie may give another (`mod-manager`).
