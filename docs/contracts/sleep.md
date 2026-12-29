# Waiting and sleeping: message contract

The sleep and wait menu is the view `sleep`, drawn by the page `web/packages/sleep`. It stands in front of
the engine's `Sleep/Wait Menu`: for how many hours to wait or sleep, and the hours counting down as they
pass. It is a menu-shell page (`src/core/MenuShell.h`) with the pad typed as keys: the d-pad and the left
stick are the arrows, A is Enter, B is Escape. The game's own movie stays under the page. The plugin reads the
movie's clock and slider, listens to what the game tells the movie, and starts the hours through the movie's
own call. Until the page has mounted, the game's own menu opens.

The page is "Horizon", chosen by Heath on 2026-11-26 out of three designs: the next day as a band of sky
across the screen, now at its left end, under the game's date and the question. The hours to pass are the sky
lit from now to when they end, where the sun (6:00 to 20:00) or the moons stand over the band; the rest lies in
shadow, and what is past `max` within the day is hatched. The five parts of the day are named over the band
where they start (Dawn 5:00, Morning 8:00, Afternoon 12:00, Evening 18:00, Night 21:00), and the hours of the
day are marked under it. Under the band: the hours, large, between a button for an hour fewer and one for an
hour more (and a day fewer and more when `max` is over 24); the clock now and when the hours end ("9:42 AM →
4:42 PM", "Afternoon", "Dawn · tomorrow", "Night · in 31 days"); the five parts of the day as jumps, each with
the hours it takes to reach its start ("Evening +9"); and the two answers. While the hours pass the band is a
meter of the hours left, the count says how many are left, and the only answer left is to stop.

How the player counts, all on the page's own count:

- Left and right: an hour fewer or more; held, a twentieth of `max` at a time.
- Up and down: to the next start of a part of the day, or back to the last one, within 1 and `max`.
- The mouse on the band: a click or a drag sets the hours to where it ends, whole days already counted kept.
  The buttons beside the count, and the jumps under it.

Without the hour of the day (below) the band has no sky and no parts of the day: it is the hours from now,
marked "3h", "6h", up to a day or to `max`, and the page says nothing of when they end.

Plugin: `src/surfaces/sleep/Sleep.cpp`.
Stand-in: `web/packages/harness/src/menus/sleep.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `show`

Sent by the menu shell each time the page comes up.

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | The keyboard keys bound to each menu action: `up`, `down`, `left`, `right`, `accept`, `cancel`, each an array of key names. An action with no usable key is left out. |
| `state` | object | What the game and its movie have now, below. |

`state`, and every `update`, is the same object. All five fields are always present.

| Field | Type | Meaning |
|---|---|---|
| `sleeping` | boolean | The player is sleeping (in a bed). False: waiting. |
| `time` | string | The date and time as the game wrote it into the movie (the text of `CurrentTime`). Empty when the movie has no such field. |
| `hours` | number | What the movie's slider is at (`getSliderValue`): the hours to pass, and those left while they pass. 1 when the movie does not say. |
| `max` | number | The most the slider goes to (`HoursSlider`'s maximum). 24 when the movie does not say, or says less than 1. |
| `waiting` | boolean | The game was told how many hours and is passing them. It stays true until the menu is built anew. |

`state` is `{}` when the menu is not open, and the page then draws nothing: a state with no `max` above 0 is
no menu.

```json
{"open":1,"keys":{"up":["KeyW","ArrowUp"],"down":["KeyS","ArrowDown"],"left":["KeyA","ArrowLeft"],"right":["KeyD","ArrowRight"],"accept":["KeyE","Enter"],"cancel":["Tab"]},"state":{"sleeping":false,"time":"Morndas, 9:42 AM, 17th of Last Seed, 4E 201","hours":1,"max":24,"waiting":false}}
```

What the page makes of them:

- `time` is shown as it is, all of it, on as many lines as it takes. It is text: markup in it is never run.
  When it is empty the page has no date.
- `hours` is where the count starts, as a whole number from 1 to `max`: 2.5 is 3, 0 is 1, 900 of 744 is 744.
  While the hours pass it is shown as sent (30.5 is "30.5 hours left"), and never as less than 0.
- `max` is taken down to a whole number and is never less than 1: 744.6 is 744.

#### Sent since 2026-11-22, not yet seen in the game

One more field of `state` and of every `update`. The page reads it when it is there and does without it when
it is not.

| Field | Type | Meaning | What the page shows |
|---|---|---|---|
| `hour` | number | The hour of the day, from 0 up to 24, with the minutes as its fraction (the `GameHour` global: 9.7 is 9:42 AM). | The band of sky from now, the parts of the day on it, the sun or the moons where the hours end, and when they end: "5:42 PM", "7:08 AM" with "Dawn · tomorrow", "12:59 AM" with "Night · in 31 days". |

Without `hour` the page reads the hour out of `time`: the first clock time in it, "9:42 AM" or "21:42". That
works for the English text of the fixtures; what the game writes in other languages is not known, which is
why the field is wanted. When `time` holds no clock time either, the page has no sky, no parts of the day,
neither sun nor moons, and does not say when the hours end. The end is written as `time` writes its clock: with AM and PM when `time`
has them (or holds no clock), else on a 24-hour clock. When the hours begin to pass the end is worked out
once, from the hour then and the hours asked for, and kept: it does not depend on the game writing the time
anew each hour.

```json
{"open":1,"keys":{"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"sleeping":false,"time":"Morndas, 9:42 AM, 17th of Last Seed, 4E 201","hours":1,"max":24,"waiting":false,"hour":9.7}}
```

### `update`

The same five fields, read anew, each time the game tells its movie something: the time (`SetCurrentTime`),
sleeping or waiting (`SetSleeping`), or a new value for the slider (`sliderChange`, which the movie's slider
calls each time its value changes). All the game says in one frame makes one update. While the hours pass the
game takes one off the slider each second, so an update comes each second with `hours` one less.

```json
{"sleeping":false,"time":"Morndas, 10:42 AM, 17th of Last Seed, 4E 201","hours":2,"max":24,"waiting":true}
```

Until `waiting` is true the page keeps its own count of the hours and takes only `sleeping`, `time` and `max`
(and `hour`, when it is sent) from an update; a count above a new, lower `max` comes down to it. Once
`waiting` is true the page shows the update's `hours` as those left, of the most it has seen since the hours
began: the hours it asked for, or those of the `show` that came with the hours already passing. An update is
dropped when the page is not up, and none is sent once the menu has closed.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the shell with `show` if the menu is open.

### `menu`: `painted|<open>`

Sent two frames after each `show`, with the `open` of that show. The shell then lets the page be seen.

### `menu`: `ok|<hours>`

The player says how many hours. Sent once, on accept or a click on the answer ("Wait" or "Sleep", on the
page or in the hint bar). `<hours>` is a whole number from 1 to `max`. Nothing is sent while the player
counts: the keys, the band, the buttons beside the hours and the jumps change the page's own count only.

```text
ok|8
```

The plugin keeps the hours within 1 and `max`, sets the movie's slider to them, stops the movie taking
another answer (`bDisableControls`), and calls the movie's `OK` with the hours. `waiting` is true from then
on, and the hours pass: an `update` each second. It is ignored when the menu is not open, when the hours are
already passing, and when what follows `ok|` is not a number.

### `menu`: `close`

The player pressed cancel, or clicked "Back" (while choosing) or "Stop" (while the hours pass). The plugin
calls the movie's `Cancel`: the menu closes, and hours that are passing stop.

The page does not hold Escape: Escape and the pad's B end the menu in the host, and the plugin calls `Cancel`
just the same.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The menu opens (the wait key, or a bed). | Forgets that hours were passing, and sends `show`. If the page has not mounted, the game's own menu opens instead. |
| The game's clock moves on with the menu open. | Sends `update` with the new `time`. |
| An hour passes. | Sends `update` with `hours` one less, and the new `time` if the game wrote one. |
| The last hour passes. | The game closes the menu and the page goes. |
| The player leaves while the hours pass. | Calls the movie's `Cancel`: the hours stop where they are. |
| The game stops the hours itself (the player is attacked, a message box). | Whatever the game tells the movie is passed on as `update`. A message box puts the page aside until it closes. |
| A load screen takes the keyboard. | Calls the movie's `Cancel`. |
| The surface is switched off with the menu open. | The page goes and the game's own menu comes into view. |

## Notes for phase 2

- **How the hours pass is from the plugin's comments.** The stand-in takes one hour off each second and
  closes the menu after the last. It sends an `update` at once on `ok|` with `waiting` true, where the plugin
  sends one only when the game moves the slider or the clock. The page marks itself as waiting when it sends
  `ok|`, so it does not need that first update.
- **`time` while the hours pass is the fixture's.** The stand-in takes the next text from the scenario's
  `times` for each hour, and keeps the clock still when there is none. Whether the game writes the time anew
  each hour is not known.
- **`waiting` is the plugin's own flag, not the game's.** If the game refuses to pass the hours (enemies
  near, in the air) it says so in a message box and the menu stays open: the plugin would still say `waiting`
  true, and the page would take no second answer. The stand-in never refuses. This wants a capture, and
  perhaps a change in the plugin.
- **`hours` and `max` are numbers, not always whole.** They are the movie's slider values. The fixtures use
  whole numbers. A mod that lets the player wait longer changes `max` (the `stress` scenario has 744).
- **The stand-in's events**: `clock` moves the minute in `time` on by one and sends an `update`, as the game
  does when its clock moves with the menu open. `hour` passes one hour at once while they pass (the `passing`
  and `odd` scenarios are shown with the hours passing and stand still until it is run). `bed` turns waiting
  into sleeping and back, as `SetSleeping` would. `limit` halves `max`. The last two are there to try what the
  page takes from an update; whether the game ever does either with the menu open is not known.
- **The stand-in fills in whatever a scenario leaves out** (`hours` 1, `max` 24, not waiting), so the `empty`
  scenario still sends all five fields, with an empty `time`. The `closed` scenario is the plugin's `{}` (the
  menu not open): the page draws nothing.
- **`hour` is the stand-in's only in `typical`.** Every other scenario is the plugin as it is today, and the
  page reads the hour out of `time`. The stand-in moves `hour` on with each hour that passes and with `clock`.
- **Odd values are the fixtures' own.** `stress` (hours above `max`, both in fractions), `odd` (hours passing
  in fractions and above `max`, a 24-hour clock, markup in `time`) and `least` (`hours` 0, `max` under 1, which
  the plugin says it never sends) are there to see the page stand, not because the game is known to send them.
- **The page's own words want Heath's eye**: "Pass the time" and "Wait how long?", "Rest" and "Sleep how
  long?", "Time passes" and "Waiting", "Resting" and "Sleeping", the answers "Wait", "Sleep", "Back",
  "Stop", the parts of the day and their hours (`web/packages/sleep/src/sky.js`), "Now", "Part of the day",
  "tomorrow" and "in N days". The game's own menu asks its question in the game's language; the page's words
  are English only.
