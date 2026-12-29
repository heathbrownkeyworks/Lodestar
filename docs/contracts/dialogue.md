# Dialogue: message contract

The dialogue menu is the view `dialogue`, drawn by the page `web/packages/dialogue`. It stands in front of
the engine's `Dialogue Menu`: who speaks, the line being said, and the topics the player may pick. It is a
menu-shell page (`src/core/MenuShell.h`) with the pad typed as keys: the d-pad and the left stick are the
arrows, A is Enter, B is Escape. The game's own movie stays under the page and goes on answering the game.
The plugin listens to what the game tells that movie and passes it on, and answers the game through the
movie's own calls. If the movie has nothing Lodestar can listen to, or the page has not mounted, the game's
own menu is shown.

Plugin: `src/surfaces/dialogue/Dialogue.cpp`.
Stand-in: `web/packages/harness/src/menus/dialogue.js`.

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
| `state` | object | The conversation as the game has told it so far, below. |

`state`, and every `update`, is the same object. All eight fields are always present.

| Field | Type | Meaning |
|---|---|---|
| `speaker` | string | The NPC's name (`SetSpeakerName`). Empty until the game says it. |
| `text` | string | The line being said (`ShowDialogueText`), or empty when none is (`HideDialogueText`). |
| `topics` | array | The topics the game last sent (`PopulateDialogueList`), in the game's order. They are kept while the NPC answers: `list` says whether they are up. |
| `topics[].text` | string | The topic as the player reads it. |
| `topics[].isNew` | boolean | The topic has never been said. |
| `topics[].index` | integer | The game's number for the topic. Sent back in `pick|`. It is not the topic's place in the list. |
| `selected` | integer | The `index` of the topic the game has selected, or -1 for none. |
| `lists` | unsigned integer | Counts the lists of topics the game has sent since the menu was built. It goes up when the topics or `selected` differ from the last. The page sets its selection anew when it changes. |
| `list` | boolean | The topics are up for the player to pick from (`ShowDialogueList`, with at least one topic). False from a pick until the game shows the list again. |
| `exit` | boolean | The game shows a way out. False in a conversation the player may not leave. |
| `closing` | boolean | The game is ending the conversation (`StartHideMenu`). |
| `letterbox` | number (optional) | Active top/bottom cinematic letterbox bar height as a fraction of screen height (e.g. `0.12` when Cinematic Conversation Camera's `SceneDirector.dll` is loaded with `bEnabled=1`, `bLetterbox=1`, `iLetterboxHeight=120`). Omitted when `0`. The page lifts the hint bar, spoken line, and topic plate cleanly clear of both bars. |

When the menu is just built nothing has been said: empty texts, no topics, `selected` -1, `lists` 0, `list`
false, `exit` true, `closing` false.

```json
{"open":1,"keys":{"up":["KeyW","ArrowUp"],"down":["KeyS","ArrowDown"],"left":["KeyA","ArrowLeft"],"right":["KeyD","ArrowRight"],"accept":["KeyE","Enter"],"cancel":["Tab"]},"state":{"speaker":"Hulda","text":"Come on in. Just stoked the fire. Take a seat and get the cold out.","topics":[{"text":"I'd like to rent a room. (10 gold)","isNew":true,"index":4},{"text":"Heard any rumors lately?","isNew":true,"index":3},{"text":"How long have you owned the Bannered Mare?","isNew":false,"index":0}],"selected":-1,"lists":1,"list":true,"exit":true,"closing":false}}
```

### `update`

The whole conversation again, as in `state`, whenever what the game told its movie changed one of the eight
fields. All the game says in one frame makes one update. Also sent straight after a `pick|` that was taken,
with `list` false.

```json
{"speaker":"Hulda","text":"The Gildergreen, up in the Wind District, is looking poorly.","topics":[{"text":"I'd like to rent a room. (10 gold)","isNew":true,"index":4},{"text":"Heard any rumors lately?","isNew":true,"index":3},{"text":"How long have you owned the Bannered Mare?","isNew":false,"index":0}],"selected":-1,"lists":1,"list":false,"exit":true,"closing":false}
```

An update is dropped when the page is not up.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the shell with `show` if the menu is open.

### `menu`: `painted|<open>`

Sent two frames after each `show`, with the `open` of that show. The shell then lets the page be seen.

### `menu`: `pick|<index>`

The player says a topic. `<index>` is the topic's `index`, the game's number, not its place in the list. Sent
on accept with the topics up, on a click on a topic, and on 1 to 9 for one of the first nine.

```text
pick|3
```

The plugin calls the movie's `TopicClicked` with the number, sets `list` false and sends an `update`. It is
ignored when the conversation is closing, when the topics are not up, when no topic has that number, and
until the game takes answers (below).

### `menu`: `skip`

The player cuts the line short. Sent on accept, or a click anywhere, while the topics are down.

```text
skip
```

The plugin calls the movie's `SkipText`. It is ignored when the conversation is closing, when the topics are
up, and until the game takes answers.

### `menu`: `cancel`

The player wants out. Sent on cancel, Escape and the pad's B, whatever is on the screen.

```text
cancel
```

The plugin passes the game's Cancel key to the movie (its `Cancel`): the movie skips a greeting, or fades out
and tells the game to close the menu. If the movie has no `Cancel`, the plugin calls `CloseMenu`. It is taken
at any time.

### When the game takes an answer

A `pick|` or a `skip` is taken only once 750 ms have passed since the game last told the movie a line's voice
is ready (`NotifyVoiceReady`), the movie's own delay. After one is taken, no other is until the game says so
again. A press that comes too soon is dropped without a word to the page: the page sends it and nothing
happens.

### `__escapecapture`: `1`

To the host, not the plugin. The page holds Escape from its first show: Escape and the pad's B come to it as
`back`, and it sends `cancel`. The host never ends this menu on a key.

The page sends no `close`.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| A conversation starts: the menu is built. | Forgets the last conversation, and sends `show` with what the game has said by then. |
| The game names the speaker, says a line, or takes the line away. | Sends `update` with the new `speaker` or `text`. |
| The game sends a list of topics. | Sends `update`. `lists` goes up if the topics or `selected` differ from the last. |
| The game puts the list up. | Sends `update` with `list` true (if there is a topic) and `exit`. |
| A line's voice is ready. | Sends nothing. Answers are taken 750 ms later. |
| A new topic comes while the list is up (a quest moved on). | The game sends the list again: `update`, `lists` up by one. |
| The game ends the conversation. | Sends `update` with `closing` true. The menu then closes and the page goes. |
| A menu opens above (Barter, Training, a container, a message box). | The page steps aside. It comes back with a new `show` when that menu closes. |
| A load screen takes the keyboard. | Calls the movie's `CloseMenu`. |
| The surface is switched off with the menu open. | The page goes and the game's own menu comes into view. |

## Notes for phase 2

- **When the game calls what is guessed.** The stand-in plays a conversation in this order: speaker, line,
  voice ready a moment later, the next line when the last has had its time, then the topics and the list. That
  the game says the voice is ready for each line and once more as a list goes up, how long a line stays, and
  that a greeting is said with the topics already up, are from memory of the game's menu. A capture of the
  calls for one conversation would settle it.
- **Cancel is the movie's, and the stand-in guesses it.** It takes cancel to skip a greeting only while no
  list has been up and answers are taken, to do nothing when `exit` is false, and otherwise to fade out
  (`closing`, then the menu closes 300 ms later).
- **`selected` is -1 in most fixtures.** Whether the game ever selects a topic itself is not known. The
  `stress` scenario does, so the page's handling of it is tested.
- **`index` in the fixtures counts down from the top of the list**, which is a guess at the game's numbering.
  The page only sends it back.
- **Nothing marks a persuade, bribe or intimidate topic, a barter or a training topic.** The game puts
  "(Persuade)" and the like in the topic's text, and the plugin passes no more than the text.
- **A menu above is a box on the stage.** The stand-in uses the stage's message box for Barter, Training and
  a container opening over the conversation. The page steps aside and comes back as it would.
- **When `show` comes.** This page uses what `connectMenu` returns in its first show, so it would throw if
  `show` came inside that call. The harness's bridge hands the game what a page sends after the page's call has returned.
  In the game the show always comes later.
- **What the page does on its own.** None of this is the game's, and none of it changes a message:
  - The world is not darkened. The topics stand on a plate at the right of the middle of the screen, under
    "Speaking with" and the speaker's name. The line being said stands low in the middle, under the name.
  - A topic that ends in the game's own mark has that mark's painted icon before it: "(Persuade)",
    "(Intimidate)", "(Bribe)" and "(<number> gold)". The marks are read in English only, and only at the end of
    the topic. Any other topic has a pip, lit until it has been said. The text is always drawn whole.
  - 1 to 9 are shown beside the first nine topics, to the keyboard only.
  - While the topics are down, up, down, PageUp and PageDown read a line longer than its window. The wheel
    reads it at any time. A click on the line cuts it short, as a click anywhere does.
  - PageUp and PageDown with the topics up go to the last topic a window away that still shows whole.
  - When the game ends the conversation (`closing`) the page fades and takes no more keys.
  - The page's own words are English: "Speaking with", "Say", "Skip", "Leave".
- **What the page does with unkind data** (seen in the `stress` and `longLine` scenarios):
  - Markup and tokens in the speaker, the line and the topics (`<font>`, `&nbsp;`, `$Token`, `<Alias=...>`)
    are drawn as written, and never handed to the browser as markup.
  - A very long line has a window of four lines (five, set smaller, past 260 characters) with a bar of its
    own, and never reaches the topics. With the topics up only the wheel reads it: the keys are the topics'.
  - A long name is cut at two lines, on the plate and over the line.
  - A topic takes up to six lines. A longer one ends in an ellipsis.
  - A list of topics longer than its window (440 full units: the window is the frame, and keeps its height at any UI scale) scrolls to keep the selected one in view, fades at
    the end that has more, and has a bar.
