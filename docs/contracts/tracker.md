# Quest tracker: message contract

The quest tracker is the view `tracker`, drawn by the page `web/packages/tracker`: the quests the player
tracks, each with what is left to do, down the right side of the screen, under nothing and clear of the
compass. Two quests at most. It is a fullscreen, click-through view on the HUD layer. Where it stands and its
width are in full units of a 1080-line screen (`--uf`); what is drawn in it (type, icons, the room round them)
is at the UI's scale (`--u`, `theme` below).

Like the compass and the crosshair it fades away while the player stands still, and comes back at the first
step or turn ("Standing still", `docs/contracts/compass.md`).

Plugin: `src/surfaces/tracker/Tracker.cpp` (reads the game), `Board.h` (what is drawn, with no game in it, tested by
`tests/TrackerTests.cpp`). Settings section `tracker`, with `enabled` and `opacity` (default 50%).
Stand-in: `web/packages/harness/src/menus/tracker.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes, with the UI's scale
(`Core::kUiScale`, 0.8). The page sets it as `--ls-scale` (`shared/tokens.css`).

### `tracker`

The whole tracker as a JSON object, or an empty text when the plugin hides the view. Sent only when it differs
from what the page has.

| Field | Type | Meaning |
|---|---|---|
| `quests` | array | The quests drawn, two at most, in the order the game gave them their first objective still listed (the player's objective list, oldest first), the Miscellaneous entry last. Never empty: with nothing to draw the view is hidden. |
| `more` | integer | How many more quests are tracked past the two. Left out when there are none. |
| `still` | boolean | Only while the player stands still, and then `true`: the page fades the tracker away, and brings it back when a message comes without it. The same rule as the compass's. |
| `opacity` | integer, 0 to 100 | How solid the entire quest tracker is, in percent (default 50). Stillness still fades it to 0 and restores it to this opacity. |

Each quest:

| Field | Type | Meaning |
|---|---|---|
| `id` | number | The quest's form ID; 0 for the Miscellaneous entry. The page keys the quest by it. |
| `name` | string | The quest's name. For the Miscellaneous entry the game's translation of `$MISCELLANEOUS`. |
| `art` | string | The quest's painted icon by the Journal's rules (`quest-main`, `quest-side`, `quest-thieves`, ..., `quest-misc`). |
| `objectives` | array | What is left to do, in the game's order: the objectives the game shows and has not marked done or failed. An objective just done or failed stays for 3 seconds with `done` or `failed`. |

Each objective:

| Field | Type | Meaning |
|---|---|---|
| `id` | integer | The objective's index in its quest (for Miscellaneous, its quest's form ID times 1000 plus it). The page keys it by it. |
| `text` | string | Its words, each `<Alias=...>` filled with the name of what fills the alias, as the loading screen fills them (`docs/contracts/loading.md`). |
| `done` | boolean | Only for the 3 seconds after the game marks it done. |
| `failed` | boolean | Only for the 3 seconds after the game marks it failed. |

Which quests: those the player tracks (`IsActive`, the Journal's `active`) with at least one objective the
game shows (`kDisplayed`), or one in its 3 seconds. An objective done or failed stays only if it was drawn as
still to do the moment before, tracked or not, since completing a quest can take its tracking away; one done
long ago is never drawn. Quests of the kinds None (0) and Miscellaneous (6) go under the Miscellaneous entry,
each while the player tracks it. An objective whose `<Alias=...>` cannot be filled is not drawn. A quest whose
last objective is done stays its 3 seconds, then goes.

```json
{"quests":[{"art":"quest-main","id":115123,"name":"Diplomatic Immunity","objectives":[{"id":3,"text":"Meet Malborn in Solitude"}]},{"art":"quest-thieves","id":136529,"name":"Loud and Clear","objectives":[{"done":true,"id":1,"text":"Burn three bee hives (3/3)"},{"id":2,"text":"Find Aringoth's safe"}]}],"more":2}
```

What the page does with it (`web/packages/tracker/src/App.svelte`):

- The column stands at the right, held by its right edge: 56 full units in from the screen's edge and 400
  down, 440 wide, under the active effects, which have the upper right corner (the two
  were one over the other). One soft shade lies behind the whole
  column, thinning out to the left, above and below, so the words read over a bright sky; each quest has a
  metal edge at its right, as a notice has at its left.
- A quest: its name in capitals on one line, its icon at the right, a rule drawn out from the right; under
  it, its objectives, right-aligned, each with a small lozenge at its end. Three objectives at most; past
  that, "+ N more". Under the two, "+ N more tracked" when `more` is sent. An objective with no words is
  not drawn.
- Every line (a quest's head, an objective, "+ N more") moves by itself: one that comes slides in from the
  right as it fades in, one that goes fades where it stands, and the lines under it slide up into its place.
  Only transform and opacity move (`docs/ultralight-risks.md`). An objective that comes has its lozenge lit
  for a moment.
- An objective `done`: a check takes the lozenge's place, the words dim and are struck out. `failed`: the
  failed mark, the words in red.
- Standing still: the column fades out slowly (1.6 s) as it drifts 10 full units to the right, and comes back
  at once (as the compass). A message that changes the quests while it holds (an objective done, a new one)
  brings the column back for 6 seconds, then it fades away again.
- Names are clipped at 48 letters, objectives at 150, with an ellipsis.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the plugin sends `tracker` again if it has text.
The page sends nothing else.

## When it is drawn

In the HUD modes "All", "StealthMode", "Swimming", "HorseMode" and "WarHorseMode", while the game draws its
HUD and is not paused. Hidden in dialogue, in a menu, on the map, with the `tm` command, and when the surface
is switched off.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| A quest is tracked or no longer tracked (in the Journal). | Sends `tracker` with the quests as they now are. |
| A quest gives a new objective. | Sends `tracker` with it. |
| An objective is done or failed. | Sends `tracker` with it `done` or `failed`; 3 seconds later, without it. |
| A quest is completed. | Its last objective stays its 3 seconds as `done`; then the quest goes. |
| A third quest is tracked. | The first two are drawn, and `more` counts the rest. The Miscellaneous entry is always last, so it is the first left out. |
| No quest is tracked, or none has anything left. | Hides the view. |
| The player stands still for 4 seconds, out of combat, not sneaking, nothing drawn. | Sends `tracker` with `still` true. |
| The player takes a step or turns the camera, a fight starts, the player crouches or draws a weapon or spell. | Sends `tracker` without `still`. |
| A menu opens, dialogue starts, the HUD is turned off. | Hides the view; shows it again on the way back. |

## Notes for phase 2

- **Nothing here has been seen in the game.** The plugin reads the player's objective list on the game thread
  four times a second (it holds every objective shown this playthrough), and again when an objective's 3
  seconds are over; the stillness is checked every frame. Aliases are filled as the loading screen fills them
  (`core/QuestWords.h`), under the quest's alias lock. Beliefs, marked in `Tracker.cpp`: a quest completed
  with an objective still displayed counts that objective done; the list may be changed by scripts on their
  own threads while it is read. The log (debug, `[tracker]`) has the first reading.
- **The stand-in's 3 seconds are real time**, and its "The player stands still" stands for the 4 quiet seconds.
- **The quests and their words are invented.**
