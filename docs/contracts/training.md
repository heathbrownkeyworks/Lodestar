# Training: message contract

The training menu is the view `training`, drawn by the page `web/packages/training`. It stands in front of
the engine's `Training Menu`: the skill a trainer teaches, what a lesson costs, and one thing to do, train.
It is a menu-shell page (`src/core/MenuShell.h`) with the pad typed as keys: A is Enter, B is Escape. The
game's own movie stays under the page. The plugin reads what the game wrote into that movie's text fields and
asks for a lesson through the movie's own call. Until the page has mounted, the game's own menu opens.

The page is a plate in the middle of the screen under the skill's medal: the skill and its level, a meter of
the way to the next level, the trainer's rank, the lessons taken this level as pips, the cost of the next
lesson beside the player's gold, a Train button, and Train and Exit in the bar at the foot.

Plugin: `src/surfaces/training/Training.cpp`.
Stand-in: `web/packages/harness/src/menus/training.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `show`

Sent by the menu shell each time the page comes up: as the menu opens, and again after a message box of the
game's has closed over it.

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | The keyboard keys bound to each menu action: `up`, `down`, `left`, `right`, `accept`, `cancel`, each an array of key names. An action with no usable key is left out. |
| `state` | object | What the game wrote into its movie, below. |

`state`, and every `update`, is the same object.

| Field | Type | Meaning |
|---|---|---|
| `skill` | string | The text of the movie's skill field (`skillName`): the skill, as the game writes it. |
| `trainer` | string | The text of the movie's `trainerSkill` field: the trainer's rank. |
| `trained` | string | The text of the movie's `timesTrained` field: how many times the player has trained this level, and may (`"0/5"`). |
| `cost` | string | The text of the movie's `trainCost` field: what the next lesson costs. |
| `gold` | string | The text of the movie's `currentGold` field: the player's gold. |
| `progress` | number | The percent of the way to the skill's next level, from the game's own count of the skill, not the movie. Left out when the game has no such count (no skill data, a skill outside the eighteen, or a level that needs nothing). Not kept within 0 and 100. |

The five texts are as the game prints them. A field the movie does not have is an empty text. `state` is `{}`
when the menu is not open, and the page then draws nothing.

```json
{"open":1,"keys":{"up":["KeyW","ArrowUp"],"down":["KeyS","ArrowDown"],"left":["KeyA","ArrowLeft"],"right":["KeyD","ArrowRight"],"accept":["KeyE","Enter"],"cancel":["Tab"]},"state":{"skill":"Smithing 42","trainer":"Master","trained":"0/5","cost":"1050","gold":"3250","progress":37.5}}
```

#### What the page reads out of the texts

The page draws more than the words when a text is in the form it expects, and the text as written when it is
not. It never guesses: a text it cannot read takes no part in anything the page works out.

| Text | Read as | When it is so | When it is not |
|---|---|---|---|
| `skill` | A name, a space and a whole number at the end (`"Smithing 42"`): the skill and the player's level in it. | The name is the heading and the level stands under it (`42`, thousands apart). The meter says "To level 43". | The whole text is the heading, there is no level, and the meter says "To the next level". Empty: the heading is "Training". |
| `skill`, for the icon | One of the eighteen skills' English names at the start (`One-Handed`, `Heavy Armor`, `Speech`; with or without the hyphen, in any case). | The medal is that skill's painted icon, and the plate is lit in its stone's colour. | The medal is the training dummy (`train`), in turquoise. A game in another language gets this for every skill until the plugin sends `id`, below. |
| `trained` | Two whole numbers with a stroke between (`"2/5"`). | A pip for each lesson the level allows, gold for each one taken, with the text as written beside them. More than ten allowed: the text alone. More taken than allowed (`"12/5"`): every pip gold. | The text as written. |
| `cost`, `gold` | A whole number, with or without commas between the thousands (`"1050"`, `"1,050"`). | Drawn with its thousands apart. | The text as written. |
| `trainer` | Nothing: any text. | | |
| `progress` | A number. | A meter, kept within nothing and full, with the percent rounded down. | Not sent or not a number: no meter. |

An empty text is drawn as a dash.

What the page says of a lesson before it is asked for, each only from what it could read:

| The page says | When |
|---|---|
| "Cannot afford", and how much gold is short | `cost` and `gold` are both numbers and `gold` is the smaller. The cost is drawn in the colour of a loss. |
| "No lessons left" | `trained` is two numbers and the first is not less than the second. |
| "Fully taught" | `limit` (below) was sent, the level could be read, and the level is not less than `limit`. |
| How much gold a lesson leaves | `cost` and `gold` are both numbers, and none of the three above is said. |

None of these stops the page from sending `train`: the gold may have changed since the page was told, and
the game is the judge. The Train button is drawn quieter while one of the first three is said.

#### Sent since 2026-11-22, not yet seen in the game

Fields of `state` and of `update` the page reads when they are there. Each stands alone: the plugin can send
any of them without the others, and the page is whole without all three.

| Field | Type | Meaning | What the page shows |
|---|---|---|---|
| `id` | string | The actor value's name of the skill taught, as in the skills menu's contract (`OneHanded`, `Marksman`, `Speechcraft`). | The skill's own icon and colour whatever language the game is in. An `id` the page does not know is passed over, and the name is tried. |
| `trainerName` | string | The trainer's name. | The small words over the heading: "Training with Eorlund Gray-Mane". Without it: "Training". |
| `limit` | number | The level the trainer teaches up to. | "Teaches to level 90" under the rank, and "Fully taught" once the level is there. |

```json
{"skill":"Verzauberung 74","trainer":"Experte","trained":"1/5","cost":"4440","gold":"18250","progress":58,"id":"Enchanting","trainerName":"Sergius Turrianus","limit":75}
```

### `update`

What the movie says after a `train`, read on the game thread's next task. Sent after every `train`, whether
or not there was a lesson. Not sent when the menu has closed, and dropped when the page is not up (a message
box of the game's has put it aside).

```json
{"skill":"Smithing 43","trainer":"Master","trained":"1/5","cost":"1075","gold":"2200","progress":0}
```

The page takes a lesson to have landed when an `update` has a higher level than the page had (in a skill of
the same name), or a higher count of lessons taken. It then shows it: a ring of light leaves the medal, "+1"
rises beside the level and what was paid beside the gold, the new pip turns gold, and the meter runs to its
end before it starts the new level where `progress` says. An `update` with neither changes the figures
quietly, and so does every `show`.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the shell with `show` if the menu is open.

### `menu`: `painted|<open>`

Sent two frames after each `show`, with the `open` of that show. The shell then lets the page be seen.

### `menu`: `train`

The player asks for a lesson. Sent on accept (once for a held key), on a click on the Train button on the
plate, and on a click on the Train hint at the foot. Nothing goes with it.

```text
train
```

The plugin calls the movie's `Train`. The game gives the lesson and writes the new figures into its movie, or
says in a message box of its own why not. The plugin then sends `update`.

### `menu`: `close`

The player pressed cancel, or clicked the Exit hint at the foot. The plugin calls the movie's `Exit`, and the
game closes the menu.

The page does not hold Escape: Escape and the pad's B end the menu in the host, and the plugin calls `Exit`
just the same.

Up, down, left and right do nothing here.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The training menu opens. | Sends `show`. If the page has not mounted, the game's own menu opens instead. |
| A lesson is given. | Sends `update` with the new figures (after the page's `train`). |
| The game refuses a lesson and says why in a message box. | The page steps aside for the box. The `update` is dropped. When the box closes the page comes back with a new `show`. |
| The player's gold changes with the menu open. | Nothing. The page hears of it with the next `update` or `show`. |
| The game closes the menu. | The page goes. |
| A load screen takes the keyboard. | Calls the movie's `Exit`. |
| The surface is switched off with the menu open. | The page goes and the game's own menu comes into view. |

Nothing is sent to the page unasked but `show` and `theme`.

## Notes for phase 2

- **What the game writes into the five fields is guessed.** The fixtures take `skill` to be the skill's name
  and level in one text (`"Smithing 42"`), `trainer` a rank word (`"Master"`), and `cost` and `gold` plain
  numbers. The plugin's comments give only `"0/5"` for `trained`. One capture of a `show` settles all five,
  and with it how much of the page's reading holds: a `skill` text in another form loses the level and the
  "To level" words, and nothing else.
- **The icon is found by the skill's English name.** Until the plugin sends `id`, a game in another language
  shows the training dummy for every skill. The `told` scenario is such a game with `id` sent.
- **The price of a lesson is invented** in the stand-in (`costBase + costMult * level`), and so is `progress`
  going to 0 after one.
- **Why the game refuses, and in what words, is guessed.** The stand-in refuses when the lessons of this level
  are used up, when the skill is at the trainer's limit, and when the gold is short, each with a text of its
  own in the stage's message box. Whether the game says all three in a message box is not known.
- **The game's box is the stage's.** The page that draws message boxes (`message.md`) is not brought up for
  it: the stage shows a plain box of its own.
- **The stand-in sends the wanted fields only in a scenario that asks** (`"wanted": true`, the `told`
  scenario). Every other scenario is the plugin as it is. A scenario's `texts` put a text in a field whatever
  the stand-in counts with, for texts that are not numbers (the `garbled` scenario).
- **The stand-in's events**: `gold` changes the player's gold without telling the page, as the plugin would
  not, and `shut` closes the menu from the game's side.
- **What the page does with unkind data** (seen in the `stress` and `garbled` scenarios):
  - A long skill name is set smaller, in four steps by its length, and goes on to the next line. It is never cut.
  - A long rank with no space in it is set small and broken across lines inside its plaque.
  - `$` tokens and markup in a text are drawn as written. Nothing in a text is ever run.
  - `progress` over 100 is drawn as a full bar and "100%"; under nothing, an empty bar and "0%".
  - Gold that is short by the page's count may not be short in the game (the `gold` event): the page says
    "Cannot afford" until the next `update` or `show`, and asks for the lesson all the same.
  - The page cannot tell a `show` after a refusal from a new menu: both come up quietly.
