# Level up: message contract

The level-up menu is the view `levelup`, drawn by the page `web/packages/levelup`. It stands in front of the
engine's `LevelUp Menu`: the choice at a new level between health, magicka and stamina. It is a menu-shell
page (`src/core/MenuShell.h`) with the pad typed as keys: the d-pad and the left stick are the arrows, A is
Enter, B is Escape. The game's own movie stays under the page, and the plugin makes the choice through the
movie's own calls. The menu has no way out but a choice. Until the page has mounted, the game's own menu opens.

The page is a plate in the middle of the screen under the level's medal, with a card for each attribute in
the game's order: magicka, health, stamina. Health is the chosen card when the page first comes up.

Plugin: `src/surfaces/levelup/LevelUp.cpp`.
Stand-in: `web/packages/harness/src/menus/levelup.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `show`

Sent by the menu shell each time the page comes up: as the menu opens, and again when the player has said no
to the game's question.

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | The keyboard keys bound to each menu action: `up`, `down`, `left`, `right`, `accept`, `cancel`, each an array of key names. An action with no usable key is left out. |
| `state` | object | What the plugin knows of the player: the fields below, each left out when the game does not tell it. With none of them the page shows each attribute as its icon and its name, under the heading "Level up". |

```json
{"open":1,"keys":{"up":["KeyW","ArrowUp"],"down":["KeyS","ArrowDown"],"left":["KeyA","ArrowLeft"],"right":["KeyD","ArrowRight"],"accept":["KeyE","Enter"],"cancel":["Tab"]},"state":{}}
```

There is no `update`: the plugin never sends one for this view.

#### The fields of `state`

Sent since 2026-11-22, all but `perks`, and not yet seen in the game. `level` is the player's level and one
more, on the belief that the game raises the level once the choice is made: check it on the first level taken.

Fields of `state` the page reads when they are there. Each stands alone: the page shows what it is told and
leaves out the rest, so the plugin can send any of them without the others. A field that is not a number is
taken as not sent.

| Field | Type | Meaning | What the page shows |
|---|---|---|---|
| `level` | unsigned integer | The level being taken. | The heading "Level 13" under the small words "Level up". Without it the heading is "Level up". |
| `health`, `magicka`, `stamina` | number | Each attribute as it is now, before the choice (the base value, without what is worn or cast). | On the attribute's card. With `gain`: what it is, an arrow, what it becomes ("180 → 190"). Without `gain`: what it is. |
| `gain` | number | What a choice adds to its attribute. The game's 10, unless a mod has changed it (believed to be the game setting `iAVDhmsLevelUp`). | "+10" on every card, beside the figures, or alone on the card of an attribute that was not sent. |
| `carry` | number | What choosing stamina also adds to the weight the player can carry. The game's 5 (believed to be `fLevelUpCarryWeightMod`). | "+5 carry weight" on stamina's card. Nothing when it is 0 or not sent. |
| `perks` | unsigned integer | The perk points the level brings. The game's 1. | A quiet line under the cards: "A perk to spend comes with the level.", or "3 perks to spend come with the level." Nothing when it is 0 or not sent. |

```json
{"open":1,"keys":{"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"]},"state":{"level":13,"health":180,"magicka":130,"stamina":140,"gain":10,"carry":5,"perks":1}}
```

Numbers are shown whole, with their thousands apart ("2,147,483,640"). A `show` that comes again after a "no"
should carry the same state: the page shows whatever the last `show` said.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the shell with `show` if the menu is open.

### `menu`: `painted|<open>`

Sent two frames after each `show`, with the `open` of that show. The shell then lets the page be seen.

### `menu`: `add|health`, `add|magicka`, `add|stamina`

The player chose an attribute. Sent on accept (the selected card), on a click on a card, and on a click on
the "Choose" hint at the foot (the selected card). Left and up, right and down move the selection round the
three; pointing at a card selects it. Moving the selection sends nothing.

```text
add|stamina
```

The plugin calls the movie's `addHealth`, `addMagicka` or `addStamina`. The game asks in a message box whether
the player is sure, and closes the menu on a yes. Any other text is ignored.

### `__escapecapture`: `1`

To the host, not the plugin. The page holds Escape from its first show, and does nothing with it: Escape,
cancel and the pad's B leave the menu up. The host never ends this menu on a key.

The page sends no `close`.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The level-up menu opens. | Sends `show`. If the page has not mounted, the game's own menu opens instead. |
| The game asks whether the player is sure (a message box). | The page steps aside for the box. |
| The player says yes. | The game raises the attribute and the level and closes the menu. The page does not come back. |
| The player says no. | The box closes and the page comes back with a new `show`. |
| A load screen takes the keyboard with nothing chosen. | The page goes and the game's own menu shows, to take the choice. |
| The surface is switched off with the menu open. | The page goes and the game's own menu comes into view. |

## Notes for phase 2

- **The game's question is guessed.** That the game asks at all is from the plugin's comment. The stand-in
  asks "Increase Health?" with Yes and No in the stage's message box. The words, and whether the unmodded game
  asks, want a capture.
- **The game's box is the stage's.** The page that draws message boxes (`message.md`) is not brought up for
  it: the stage shows a plain box of its own.
- **The plugin sends an empty `state`.** The stand-in hands the page the wanted fields its scenario has
  (`level`, `health`, `magicka`, `stamina`, `gain`, `carry`, `perks`), which the plugin does not do yet. The
  `bare` scenario is the plugin as it is. Whether `level` is the level being taken or the one being left, and
  whether the attributes are base values, wants a capture.
- **The selection is kept between shows.** After a "no" the card that was chosen is still the chosen one. The
  page cannot tell a show after a "no" from a new level's, so a second level taken in one sitting also starts
  on the card chosen last, not on health. A field of `state` that says which it is would settle it.
- **The stand-in has no events.** The game does nothing to this menu unasked.
- **When `show` comes.** This page uses what `connectMenu` returns in its first show, so it would throw if
  `show` came inside that call. The harness's bridge hands the game what a page sends after the page's call has returned.
- **What the page does** (seen on the stand-in): a key hint names only the first key bound to its action.
  With two bound to accept (the `stress` scenario's keys), the second works and is not shown. Up and down
  move the selection as left and right do, and have no hint.
