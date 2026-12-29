# Message box: message contract

The message box is the view `message`, drawn by the page `web/packages/message`. It stands in front of the
engine's `MessageBoxMenu`: a text and one or more buttons. It is a menu-shell page (`src/core/MenuShell.h`)
with the pad typed as keys: the d-pad and the left stick are the arrows, A is Enter, B is Escape. It is the
one menu that opens over other menus: their pages step aside as it opens and come back when it closes. The
game's own movie stays under the page, and the plugin presses its buttons.

Some messages stay the game's own: one built at the main menu or on a loading screen, one that is HTML, one
with no button, and one whose text starts with `$$` (it tells the game's movie to load another movie).

Plugin: `src/surfaces/message/Message.cpp`.
Stand-in: `web/packages/harness/src/menus/message.js`.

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
| `state` | object | The message the game's box shows, which is the last one it was given, below. |

`state`:

| Field | Type | Meaning |
|---|---|---|
| `text` | string | The message (`bodyText`). May hold line breaks. May be empty. |
| `buttons` | array of strings | The buttons' labels (`buttonText`), in the game's order. At least one. |
| `cancel` | integer | Which button backing out presses, counted from 0, or below 0 for none. It is the one the game names (`cancelButtonIndex`) when that is a button. Otherwise it is the first button whose label is exactly Done, No, Cancel, Exit or Back in the player's language. |
| `cancellable` | boolean | The game's `isCancellable`. The page does not use it. |
| `html` | boolean | The game's `useHtml`. Always false in a message the page gets. |
| `vertical` | boolean | The game's `verticalButtons`: the buttons go under one another. The page also puts them so by itself when there are more than three. |
| `kind` | integer | The game's `warningType`. The page does not use it. |
| `serial` | unsigned integer | A number that changes with each message and each time the page comes up. The page sends it back in `press|`. |

`state` is `{ "serial": n }` alone when no message waits.

```json
{"open":1,"keys":{"up":["KeyW","ArrowUp"],"down":["KeyS","ArrowDown"],"left":["KeyA","ArrowLeft"],"right":["KeyD","ArrowRight"],"accept":["KeyE","Enter"],"cancel":["Tab"]},"state":{"text":"The Warrior Stone\n\nThose under the sign of The Warrior will learn all combat skills 20% faster.\n\nAccept the blessing of the Warrior Stone?","cancel":1,"cancellable":true,"html":false,"vertical":false,"kind":0,"buttons":["Yes","No"],"serial":1}}
```

### `update`

Another message for the box that is already up: one came while it was up, or the one under the message just
answered shows again. The same fields as `state`, with a new `serial`. The page starts over with it: the
selection goes back to the first button.

```json
{"text":"The Scroll will blind you for a time. Are you sure?","cancel":1,"cancellable":true,"html":false,"vertical":false,"kind":0,"buttons":["Yes","No"],"serial":3}
```

Nothing is sent when the game tells its movie of the message the page already has. An update is dropped when
the page is not up.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the shell with `show` if the box is open.

### `menu`: `painted|<open>`

Sent two frames after each `show`, with the `open` of that show. The shell then lets the page be seen.

### `menu`: `press|<serial>|<button>`

The player pressed a button. `<serial>` is the `serial` of the message on the page, `<button>` the button's
place in `buttons`, counted from 0. Sent on accept (the selected button), on a click, on the first letter of a
label when one button alone starts with it and the key is not a menu key, and on cancel, Escape and the pad's
B when `cancel` names a button.

```text
press|1|0
```

The plugin calls the movie's `buttonPress` with the button's number. The game does what the button does and
closes the box, or shows the next message. The serial then moves on, so a second press for the same message
answers nothing. A press is ignored when its serial is not the latest, when no message waits, and when the
message has no such button.

### `__escapecapture`: `1`

To the host, not the plugin. The page holds Escape from its first show: Escape and the pad's B come to it as
`back`, and press the `cancel` button if there is one. The host never ends this menu on a key.

The page sends no `close`: a message box is left by a button.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| A message box opens, and the message is one the page draws. | The pages of the menus under it step aside, and the shell sends `show`. |
| A message box opens with a message the page does not draw. | Nothing: the game's own box is shown. |
| Another message comes while the box is up. | Sends `update` with the new message and a new `serial`. |
| The player answers, and another message waited under that one. | Sends `update` with the message under it and a new `serial`. |
| The player answers the last message. | The game closes the box, the page goes, and the pages under it come back. |
| The next message is one the page does not draw. | Gives the box back: the page goes and the game's own box comes into view. |
| A load screen takes the keyboard with the message unanswered. | The page goes and the game's own box shows the message. |
| The surface is switched off with the box open. | The page goes and the game's own box comes into view. |

The plugin plays no sound for this view.

## Notes for phase 2

- **How the serial counts.** It goes up by one with each `show`, each `update` and each press that is taken.
  A box answered and opened again is 1, then 3. A page should only send back what it was sent.
- **The order of messages that wait is guessed.** The stand-in keeps a stack: the last message given is the
  one shown, and the one under it shows when it is answered. That matches the plugin's comments, not a capture.
- **What a button does is the game's.** In the stand-in a button closes the box, or brings the message the
  fixture names for it (`answers`).
- **`cancellable` and `kind` are passed on as the game has them, and their meanings are not checked.** The fixtures make `cancellable` true unless said otherwise. No message in the fixtures is from
  a capture.
- **Labels that back out are English in the stand-in.** The plugin translates Done, No, Cancel, Exit and Back
  into the player's language once, as the surface starts.
- **A message that is the game's own closes the page on the stage.** The stage has no game box to bring into
  view: the stand-in notes it and takes the page down.
- **When `show` comes.** This page uses what `connectMenu` returns in its first show, so it would throw if
  `show` came inside that call. The harness's bridge hands the game what a page sends after the page's call has returned.
- **What the page does on its own.** None of this is the game's, and none of it changes a message:
  - A first line of no more than 44 characters, set apart by an empty line and not ending in punctuation, is
    drawn as the heading ("The Warrior Stone"). Everything else is the text.
  - A text of more than 320 characters is set to the left on a wider plate.
  - Up to three buttons stand beside one another, the one that backs out drawn quieter. More than three, or
    `vertical`, stand under one another in a list.
  - The medal on the plate is a scroll for a question (more than one button) and a lantern for a notice.
  - The plate dims once a press is sent, until the game answers. A second press is not sent.
- **What the page does with unkind data** (seen in the `stress` scenario):
  - A message taller than the screen stays on it. The text has a window of its own (500 units, 280 when the
    buttons stand under one another) and so has the list of buttons (436 units), each with a bar. The windows
    are the plate's, in full units (--uf) as its width is: at a smaller UI scale more of the text and more
    buttons fit in them.
  - Down reads the text on before it moves to the next button. Up moves back through the buttons, and from
    the first button goes back up the text; with the text at its top it goes round to the last button. Left
    and right move between the buttons alone. PageUp, PageDown and the wheel move the text alone. The pad
    comes to this view as keys, so it reads with down and up: it has nothing that pages.
  - The chosen button is kept in view in its list. A long label takes up to three lines.
  - Markup and tokens (`<font>`, `&nbsp;`, `$Token`) are drawn as written, in the text and on the buttons: the
    page never hands a message's text to the browser as markup. A button with an empty label is an empty
    button that can still be pressed.
