# Loading screen overlay: message contract

The loading overlay is the view `loading`, drawn by the page `web/packages/loading`. It replaces what the
game's loading menu draws over the loading screen's art (the level meter and the tip text); the art itself,
the 3D model the game picks from its loading screens, stays the game's. It is a fullscreen, click-through
view with no keys. The page is drawn only where the art leaves room: along the bottom of the screen and in its
top right corner, with the middle left clear.

**Needs Magelight 1.10.0 to draw on loading screens.** Up to Magelight 1.9.3 no view is drawn while the
loading menu is up: the game presents those frames from its own render thread and Magelight skips them. 1.10.0
(released 2026-11-28, from Heath's PR Severause/MagelightUI#17) adds `SetViewLoadingScreen(view, true)` on API v4, the manifest key
`"loadingScreen": true` and `QueryCapability("loadingScreen")`. The plugin marks the view only when
`hostVersionNumber` is 11000 or more and the capability is 1. The capability is 0 with `pageThread` off or
`"loadingScreenPages": false` in Magelight.json, and a marked view is still not drawn in engine mode (Smooth
Motion under composite `auto`) or behind a swapchain that refused its device. In every one of those cases
the surface stays off and the game's own overlay is drawn, so the plugin keeps that fallback.

A marked view draws while the loading menu is open, and in the game like any other view, so the plugin must
hide it when the loading menu closes.

While the page is up the plugin hides the loading menu's own movie (its level meter and tip, and anything a
mod has put in that movie), and hides the game's `LoadWaitSpinner` movie so save loads never draw a second
overlapping spinner underneath the page's Celestial Astrolabe spinner, showing both again when the page goes.
It does so in each menu's `AdvanceMovie` (hooked), on the thread that advances and draws that movie, so no
movie is touched while it draws. The 3D model is not part of the movie (believed, not yet seen in game).
Setting `"hideGameText": false` (section `loading`) leaves the loading menu's movie as it is.

Plugin: `src/surfaces/loading/Loading.cpp`, settings section `loading`.
Stand-in: `web/packages/harness/src/menus/loading.js`.

Every message is text. A channel name goes one way only.

## What the plugin reads, and when

The game's main thread is busy for the whole load, so nothing can be read from the game while the screen is
up. On AE, `MenuOpenCloseEvent` can also arrive on a thread that is not the game's (Magelight's MenuSink says
so), so the player is not read in that sink either. The plugin keeps a snapshot current on the game thread
instead: it reads the player about once a second (every 60 frames the game polls its input in, in play and in
menus, never at the main menu). When the loading menu opens it sends the last snapshot and shows the view; it
hides the view when the loading menu closes.

There are two kinds of load:

- **`travel`**: a load door, fast travel, `coc`, a cell the player is moved to. The player is the one in the
  world: the snapshot is sent.
- **`save`**: a save being loaded, from the main menu, the Journal, a quickload or Continue. SKSE names the
  save's file as its load starts (`kPreLoadGame`); the plugin reads that file's header and sends it in place of
  the snapshot: the character's name, level, race (its editor ID, and its name when the game knows the race by
  it), where the save was made and the time played. Which comes first, the loading menu or the save's name, is
  not known, so the plugin waits a quarter of a second after the menu opens for a save to be named before it
  sends the snapshot, and a save named after that replaces it. At the main menu there is no snapshot, so only a
  save is ever shown there.
- **`new`**: New Game from the main menu. There is no character yet (RaceMenu comes after the load), so only
  the kind is sent: `{"kind":"new"}`. Lodestar's main menu surface tells the plugin when the game answers
  `ConfirmNewGame` (`Loading::NewGame`), from Lodestar's page or the game's own movie; the next loading screen
  is then the new game's, unless a save is named first. With the main menu surface off a new game shows the
  game's own overlay, as before.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `loading`

What the overlay shows, as JSON, or an empty text when the plugin hides the view. A field the plugin cannot
read is left out; the page leaves out what goes with it.

| Field | Type | Meaning |
|---|---|---|
| `kind` | `"travel"`, `"save"` or `"new"` | What is loading (above). `"new"` comes with no other field. |
| `name` | string | The character's name. |
| `race` | string | The race's name, in the game's language. |
| `raceId` | string | The race's editor ID (`NordRace`, `NordRaceVampire`): the page picks the race's painted icon from it. |
| `level` | integer | The character's level. |
| `progress` | number | How far the player is to the next level, 0 to 1: experience over the experience the level needs. Left out for a save. |
| `skills` | array of `{ id, name, level }` | The five highest skills, highest first; at the same level, in the game's order. `id` is the actor value's name (`OneHanded`, `Marksman`), `name` the skill's name in the game's language, `level` the base level without fortifications. Left out for a save. |
| `gold` | integer | The gold the player carries (`Gold001` in the inventory). Left out for a save. |
| `followers` | array of `{ name, level }` | Every actor following the player, as the game counts them (the player's teammates, `IsPlayerTeammate`), among the actors the game runs in full (`highActorHandles`), with horses, summoned or raised creatures and the dead left out. By name. Left out for a save. |
| `day` | string | The weekday and time: `"Loredas, 9:14 PM"`. Left out for a save. |
| `date` | string | The day of the month, the month and the year: `"23rd of Sun's Dusk, 4E 201"`. Left out for a save. |
| `night` | boolean | Between 8 PM and 6 AM game time: the page shows the moons, else the sun. |
| `location` | string | Where the player is: the current location's name, else the cell's or worldspace's. For a save, where it was made. |
| `quest` | `{ name, objective, art }` | The tracked quest: of the objectives the game shows and has not marked done, the one shown last whose quest the player tracks (`IsActive`); its quest's name, its words with each `<Alias=...>` filled with the name of what fills the alias, and the quest's painted icon by the Journal's rules (`quest-main`, `quest-side`). `objective` is left out when a tag in its words cannot be filled. Left out when no quest is tracked, and for a save. |
| `perks` | integer | Perk points not spent. Left out when 0. |
| `souls` | integer | Dragon souls not spent. Left out when 0. |
| `bounty` | `{ gold, hold }` | The largest bounty on the player (violent and non-violent together) and the name of the crime faction it is owed to, which stands for the hold. Left out when there is none. |
| `played` | string | Time played, as the save's header writes it (`"061.12.07"`: hours, minutes, seconds). Only for a save. |

The page writes the time played as "61 hours, 12 minutes".

```json
{"kind":"travel","name":"Ragna","race":"Nord","raceId":"NordRace","level":27,"progress":0.62,"skills":[{"id":"TwoHanded","name":"Two-Handed","level":74},{"id":"HeavyArmor","name":"Heavy Armor","level":68},{"id":"Smithing","name":"Smithing","level":61},{"id":"Block","name":"Block","level":47},{"id":"Restoration","name":"Restoration","level":39}],"gold":12480,"followers":[{"name":"Lydia","level":27},{"name":"Meeko","level":8}],"day":"Loredas, 9:14 PM","date":"23rd of Sun's Dusk, 4E 201","night":true,"location":"Whiterun","quest":{"name":"Diplomatic Immunity","objective":"Meet Malborn in Solitude","art":"quest-main"},"perks":2,"souls":3}
```

```json
{"kind":"save","name":"Ragna","race":"Nord","raceId":"NordRace","level":27,"location":"Breezehome","played":"061.12.07"}
```

## Page to game

Nothing. The page takes no keys and sends nothing but Core's `ready`.

## What the page draws

- **Bottom left, the character:** the race's icon, the name, the level and race (a long race name is cut), and the level meter with
  how far it is to the next level. Under it, each of perk points, dragon souls and bounty that is there.
- **Bottom centre, the skills:** the five highest, each its icon, its level in gold and its name.
- **Bottom right, loading spinner:** the Celestial Astrolabe loading spinner (matching `loadwaitspinner.swf`),
  shown on every load screen (`travel`, `save`, and `new`) so the player can always see loading activity.
- **Above bottom right, purse and company:** the gold, and the followers under it, raised above the spinner so
  they never overlap. Six names at most; past six, the sixth line says how many more.
- **Top right:** the day and date with the sun or the moons, where the player is, and the tracked quest with
  its objective.
- A save draws the character on its own, with the place it was made and the time played in place of the
  meter, and the loading spinner at bottom right.
- A new game draws, in the character's place, Lodestar's seal (`lodestar`) where the race's icon goes, "A new
  life begins" where the name goes and "New game" where the level goes, and the loading spinner at bottom right.

A dark band rises from the bottom edge, so the words read over bright art; the rest of the art is left as the
game draws it.
