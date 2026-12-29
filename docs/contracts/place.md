# Place name: message contract

The place name is the view `place`, drawn by the page `web/packages/place`: the name of the place the player
has come to, shown for a moment under the compass. It is a fullscreen, click-through view on the HUD layer.
The page draws the name with the shared `Banner` in its plainest form, the name and the marked rule under it,
centred, 172 full units down from the top of the screen, under the compass and the target bar (a unit is a
1080th of the screen's height; the name itself is drawn at the UI scale).
The plugin shows the view when the game sets a location name and the page takes it. It hides the view when the
page says `idle` for the name it has now, and when the banners surface is switched off.

Plugin: `src/surfaces/banners/Banners.cpp` (`g_placeView`). It belongs to the banners surface: one switch
turns both on and off.
Stand-in: `web/packages/harness/src/menus/place.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `place`

One name, or an empty text when the plugin hides the view. Not JSON: `<seq>|<name>`.

| Part | Type | Meaning |
|---|---|---|
| `seq` | unsigned integer | The name's number. It starts at 1 and goes up by one with every name the page takes. |
| `name` | string | The name as the game gave it to its HUD movie's `SetLocationName`. Never empty. It may hold `|`: the message is cut at the first `|` only. |

```text
3|Sleeping Giant Inn
```

The view is shown with the message. A newer name may come while an older one is still up: it takes its place.
What was sent last is sent again if the host replaces the page while the view is shown.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`.

### `idle`: `<seq>`

Sent when the name has had its time and is off the screen. `<seq>` is the name's number.

```text
3
```

If a name is up and `<seq>` is its number, the plugin hides the view, sending an empty text on `place`. An
`idle` for an older name is ignored, so a late answer cannot hide the view under a newer name. A text that
does not start with a number is ignored.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The game sets a location name (the player comes to a place). | Sends `place` with the next number and shows the view. The game's movie does not draw the name. |
| The game sets an empty name. | Nothing: the call goes to the game's own movie, and the page keeps what it has. |
| A second name comes while the first is up. | Sends it. Only the second is answered for. |
| The player switches the banners surface off. | Hides the view, sending an empty text. The game's movie draws the names from then on. |
| The page is not ready when a name comes. | Leaves the name to the game's movie. |

The plugin plays no sound for this view.

## Notes for phase 2

- **When the game sets a name is guessed.** The plugin only stands in for `SetLocationName`. That the game
  calls it on entering a place, and again with an empty name to clear its own field, is from memory of the
  game's HUD, not from the code.
- **A place discovered.** The "Discovered" banner is a banner (`banners.md`, type 0). The stand-in's
  `discover` event assumes the game also sets the place's name as the player walks in. That wants a capture.
- **The page's time is its own**: a name stays 4 seconds, the last 0.3 of them fading out. It is not a setting, so the tests move the page's
  clock on instead of waiting.
- **A late `idle`.** The page stops its own timer when a newer name comes, so with this page an `idle` for an
  older name never happens. The plugin's check is kept in the stand-in all the same.
- **What the page does with unkind names** (seen in the `stress` scenario): a long name wraps inside 1400
  full units and a word longer than that is broken; markup in a name (`<font>`, `&nbsp;`) is drawn as written.
