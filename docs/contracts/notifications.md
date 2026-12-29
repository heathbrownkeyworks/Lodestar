# Notifications: message contract

The notifications are the view `notifications`, drawn by the page `web/packages/notifications`. It is a
fullscreen, click-through view on the HUD layer, like the other HUD pages: the page measures in 1080ths of the
screen's height, so it needs the whole screen to measure from. The page draws the lines down from the upper
left corner, 56 units in and 56 down, 470 units wide, in full units; the lines in the column are drawn at the
UI scale. Each is the shared `Notice` with a painted icon. The
plugin shows the view when it sends a line while the view is hidden. It hides the view when the page says
`idle` for the last line that was sent, and when the surface is switched off.

Plugin: `src/surfaces/notifications/` (`Page.cpp` the view, `Tap.cpp` where lines are taken from the game,
`Kinds.h` how a line's kind is told, `NotificationSettings.cpp` the settings, `History.cpp` the lines kept for
the history screen).
Stand-in: `web/packages/harness/src/menus/notifications.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

| Field | Type | Meaning |
|---|---|---|
| `theme` | string | The theme every page draws in. |

```json
{"theme":"skyrim"}
```

### `settings`

The page's settings, as JSON. Sent each time the page has mounted, straight after `theme`, and again whenever
the player changes a notification setting. Every value is a whole number, already held inside the range the
page can draw (`PageSettings`). All seven fields are always present.

| Field | Type | Default | Range | Meaning |
|---|---|---|---|---|
| `holdMs` | integer | 5000 | 500 to 60000 | How long a line stays, in milliseconds. |
| `openMs` | integer | 620 | 0 to 3000 | The first lines coming in together from the screen's edge. |
| `closeMs` | integer | 560 | 0 to 3000 | The last lines going back to it. |
| `rowInMs` | integer | 240 | 0 to 2000 | A line arriving while others are up. |
| `rowOutMs` | integer | 200 | 0 to 2000 | A line leaving while others stay. |
| `moveMs` | integer | 240 | 0 to 2000 | Lines closing up. |
| `maxRows` | integer | 3 | 1 to 3 | The most lines shown at once. |

```json
{"closeMs":560,"holdMs":5000,"maxRows":3,"moveMs":240,"openMs":620,"rowInMs":240,"rowOutMs":200}
```

### `notify`

One line. Not JSON: `<seq>|<kind>|<text>`.

| Part | Type | Meaning |
|---|---|---|
| `seq` | unsigned integer | The line's number. It starts at 1 when the game starts and goes up by one with every line sent. |
| `kind` | string | What the plugin can tell of the line without reading its language: `added` an item added, `removed` an item removed, empty every other line. |
| `text` | string | The line as the game handed it to its HUD movie's `ShowMessage`. It may be empty and it may hold `|`: the message is cut at its first two `|` only. |

```text
7|added|Gold (25) Added
8||Bleak Falls Barrow added to your map.
```

The kind is told in `Kinds.h`. The game writes an item line as the item's name, its count, and its own word
for what happened, which it reads from two of its settings: `sAddItemtoInventory` and
`sRemoveItemfromInventory`. The plugin reads the same two settings once, when the surface is installed, and
a line that ends in one of them, with something before it, is of that kind. A setting the game does not have
tells nothing. The page draws `added` with the icon `item-added` and every other line with `info`
(`web/packages/notifications/src/art.js`): there is no painted icon for an item removed.

The view is shown before the line is sent. Nothing is sent when the view is hidden: there is no empty
message on `notify`.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, the surface with `settings`.

### `idle`: `<seq>`

Sent once the last lines have gone and nothing is left to draw. `<seq>` is the number of the last line the page
was given.

```text
7
```

The plugin hides the view if it is shown and `<seq>` is the number of the last line it sent. An `idle` for an
older line is ignored: a newer line is on its way to the page or already there, and the view must stay. A
text that does not start with a number is ignored.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The game shows a plain notification (an item added or removed, a status line, a mod's `Debug.Notification`). | Keeps it for the history screen, shows the view if it is hidden, sends `notify`. The game does not draw the line. |
| The same line comes again. | The same: a new `notify` with a new number. The plugin has no check for repeats. |
| Many lines come at once. | One `notify` each, in order. |
| The game writes a save (a save from the menu, a quicksave, an autosave). | Once it is written, shows the game's own `sSaveSuccessful` ("Save successful.", or "Game saved." if the game has no such setting) as a plain notification, so it comes back through the tap as any other line: kept for the history, sent as `notify` with an empty kind. A save written on a loading screen shows its line when the screen closes; a game loaded before then drops it. Nothing is shown while the surface is off. |
| The player changes a notification setting. | Sends `settings`. |
| The player switches the surface off. | Hides the view without a message. Lines are the game's own from then on. |
| The player switches the surface on. | Sends `settings`. Lines are taken again. |
| The host replaces the page (a reload). | Sends `settings` when the page has mounted. Lines sent before are not sent again, and the numbers go on. |

The plugin plays no sound for this view. The lines of the session (the newest 200, each with the game's date
and time) are kept for the history screen, which is another view and another contract.

## Notes for phase 2

- **The view's size.** The view was 480 by 420 pixels in the upper right corner. It is fullscreen now, because
  the redesigned parts measure in 1080ths of the screen's height (`--u`), which a page reads from the height
  of its own view. The lines keep to the upper left corner, where the design sheet has them, and scale with
  the screen. No setting moves them, although the design (00-launch, 2.5) says the position stays a setting.
- **The kinds are not seen in the game.** That an item line ends in the setting's word is from the game's own
  code for these lines as CommonLib has it (`SendHUDMessage`), not from a capture. The plugin logs both words
  at debug when it reads them. If a language puts the word elsewhere in the line, every line there is drawn
  with `info`, and nothing else changes.
- **A hidden HUD.** The design (00-launch, 2.5) has the notifications hidden and its timers paused while the game's HUD
  is hidden (a menu, `tm`, a cinematic). The plugin does not do this: it hides the view only on `idle` and when
  the surface is switched off. The stand-in follows the plugin, so its `off` and `on` events are the surface's
  switch, not a menu opening.
- **A hidden page.** In the game a hidden view is not painted and its animations are paused. In the harness a
  hidden view is only made unseen: its timers run on. A page hidden by `off` with lines up still sends `idle`
  later, which the plugin ignores, as it would in the game.
- **Lines before the page has mounted.** The plugin leaves them to the game. The stand-in sends the scenario's
  first lines as soon as the page is ready.
- **Repeats.** The game's own check for a line that is already waiting is before the plugin's tap. Whether a
  repeat can reach the tap in the game is a guess: the `again` event assumes it can.
- **The lines themselves are invented.** The words of the item lines ("Iron Sword Added", "Gold (25) Added")
  are from memory of the game.
- **What the page does with unkind lines** (seen in the `stress` scenario): a long line wraps inside its 470
  full units; a long word with no spaces is broken; markup in a line is drawn as the game's movie draws it (seen in the game
  on 2026-11-26: a mod's `<font color="#63ff64">New Spell Learned</font>: Sparks` was shown as written): a
  `<font color>` colours its words, `<b>` and `<i>` are bold and italic, `<br>` is a new line, entities
  (`&nbsp;`, `&amp;`) are read, and any other tag is dropped with its words kept (`@lodestar/ui/markup`
  `runs`); nothing in a line is ever run as markup; a
  line with no text is a row with its icon alone.
