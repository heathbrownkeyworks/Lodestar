# Skills and perks: message contract

The skills menu is the view `skills`, drawn by the page `web/packages/skills`. It stands in front of the
game's `StatsMenu`: the player's level and attributes, the skills, each skill's tree of perks, taking a perk,
and the way to the level-up menu (`levelup.md`). The view is fullscreen and sits behind the menu shell
(`MenuShell`), with the pad given to the page as actions (`Pad::kActions`).

The game's menu stays open behind the page, hidden. Unlike the other menus it is not driven through its
movie: that movie only draws text over a sky the game builds, turns and takes the keys for in its own code.
The plugin reads the skills and the trees from the game's own records and gives a perk to the player
directly. The game's sky stays where it was, so the page covers the whole screen with a night of its own.

The game's own menu is shown instead of the page: until the page has mounted; while the player is a
Vampire Lord or a werewolf (the game then shows that form's one tree, whose perk points the plugin cannot
read); on VR; and from the moment the game's menu is found to have gone into a tree under the page (see
"What reaches the game's menu").

Plugin: `src/surfaces/skills/Skills.cpp`, with what needs no game in `src/surfaces/skills/Tree.h`
(`tests/SkillTreeTests.cpp`). **It has not run in the game yet**: "Believed, not yet seen" lists what the
first session has to settle.
Stand-in: `web/packages/harness/src/menus/skills.js`.
Tests: `web/packages/harness/tests/skills.spec.js`.

Every message is text. The game sends JSON on `show` and `update`. The page sends plain text on `menu`, its
parts separated by `|`.

## Game to page

### `show`

The menu shell's message each time the page comes up: as the menu opens, and again after a menu above it (the
level-up menu, a message box) has closed.

| Field | Type | Meaning | Where it comes from |
|---|---|---|---|
| `open` | integer | Counts the times the page has come up. The page answers `painted\|<open>`. | The shell. |
| `keys` | object | The menu keys as the player has them bound, an array of key names for each of `up`, `down`, `left`, `right`, `accept`, `cancel`. | The shell: the game's control map, menu context. |
| `state.player` | object | The player, below. Left out when the game has none. | |
| `state.at` | string | The `id` of the skill the page was last on, in this session of the game. Left out before the first. The page starts there. | The plugin remembers the last `select`. The game's own selection is not read. |
| `state.resumed` | boolean | The page comes back with the game's menu still open: it stays on the skill it was on. False the first time the page comes up after the game built its menu. | The plugin, from the game building the menu. |
| `state.closeKeys` | array | The keys of the controls that close the menu besides `cancel`. | The keyboard keys bound to "Quick Stats" and "Tween Menu" in the game's control map, gameplay context. |

`player`:

| Field | Type | Meaning | Where it comes from |
|---|---|---|---|
| `name` | string | As the game prints it. Left out when empty. | The player's name (`GetName`). |
| `race` | string | As the game prints it. Left out when empty. | The name of the player's race (`GetRace`). |
| `level` | integer | The player's level. | `GetLevel`. |
| `progress` | number, 0 to 1 | How far the next level is. | The player's skills record: `xp` over `levelThreshold`. |
| `levelUp` | boolean | A level is waiting to be taken. | The same record: `xp` has reached `levelThreshold`. |
| `perkPoints` | integer | Perks the player may take now. | The player's `perkCount`. |
| `dragonSouls` | integer | Dragon souls held. | The actor value `DragonSouls`. |
| `health`, `magicka`, `stamina` | integer | The three attributes at their full. | Each actor value's permanent value and what is on the player for a time (the temporary modifier). |

```json
{"open":1,"keys":{"up":["KeyW"],"down":["KeyS"],"left":["KeyA"],"right":["KeyD"],"accept":["KeyE"],"cancel":["Tab"]},"state":{"at":"OneHanded","closeKeys":["Slash","Tab"],"player":{"dragonSouls":3,"health":250,"level":23,"levelUp":false,"magicka":140,"name":"Brynja","perkPoints":2,"progress":0.62,"race":"Nord","stamina":190},"resumed":false}}
```

### `update`: the skills

The answer to `skills`, and sent again after a perk was taken.

| Field | Type | Meaning |
|---|---|---|
| `skills` | array | The eighteen skills, in the plugin's fixed order: round the game's sky from Smithing to Enchanting (`kSkills` in `Tree.h`). A skill the game has no record of is left out. |
| `player` | object | The player as in `show`, as the player is now. |

A skill:

| Field | Type | Meaning | Where it comes from |
|---|---|---|---|
| `id` | string | The actor value's name (`OneHanded`, `Marksman`, `Speechcraft`). Sent back in every message about the skill. Never holds a `\|`. | Fixed in the plugin for each of the eighteen actor values (6 to 23). |
| `name` | string | As the game prints it. | The actor value's record (`ActorValueInfo`): its name. |
| `group` | string | `combat`, `magic` or `stealth`. Anything else, or left out, is a skill of no group. | Fixed in the plugin. |
| `level` | integer | The skill's level as the game shows it, effects included. | `GetActorValue`, its whole part. |
| `mod` | integer | How much of `level` comes from effects, above or below. Left out when none. | `level` less the whole part of `GetBaseActorValue`. |
| `progress` | number, 0 to 1 | How far the skill's next level is. | The player's record of the skill: `xp` over `levelThreshold`. |
| `legendary` | integer | How many times the skill was made legendary. | The player's `legendaryLevels` for the skill. |
| `canLegendary` | boolean | The game would make it legendary now. **Always false from the plugin**: see "Legendary". | |
| `description` | string | The game's line about the skill. | The actor value's record: its description. |
| `perks` | object | `{ "taken", "of" }`: the ranks of perks taken in its tree, and how many there are. | Counted from the tree, below. |

The page may be sent a skill without `level` (the page is built for a Vampire Lord's or a werewolf's tree,
which has none); the plugin sends none such.

```json
{"player":{"level":23,"perkPoints":2},"skills":[{"canLegendary":false,"description":"The art of combat using one-handed weapons such as daggers, swords, maces, and war axes.","group":"combat","id":"OneHanded","legendary":0,"level":54,"name":"One-Handed","perks":{"of":21,"taken":6},"progress":0.4}]}
```

### `update`: a tree

The answer to `select|<id>`, and sent again for a skill after a perk of it was taken.

| Field | Type | Meaning |
|---|---|---|
| `of` | string | The skill's `id`. The page drops a tree that is not the selected skill's. |
| `tree` | array | The skill's perks, one node for each perk with all its ranks, in the order of their indices. Empty for a skill with none. |

A node:

| Field | Type | Meaning | Where it comes from |
|---|---|---|---|
| `id` | integer | The node's index in the game's tree. Sent back in `take\|`. | `BGSSkillPerkTreeNode::index`, for every node with a perk that is reached from the actor value's `perkTree` through `children`. |
| `x`, `y` | number | Where the game puts it: `x` across and `y` up. The first perk is lowest. | `perkGridX + horizontalPosition` and `perkGridY + verticalPosition`. |
| `parents` | array of integer | The nodes one of which must be taken before this one. | The node's `parents` that have a perk. The tree's first node has none and is left out, so a first perk has no parents. |
| `open` | boolean | The way to it is open: it has no parents, or the player has a rank of one of them. | Worked out by the plugin (`Open` in `Tree.h`). |
| `ranks` | array | Its ranks, first to last. | The node's perk and the chain of `nextPerk` from it. |

A rank:

| Field | Type | Meaning | Where it comes from |
|---|---|---|---|
| `name` | string | The perk's name at this rank. | The perk's record. |
| `description` | string | What it does. May hold the game's markup, which the page reads and never runs. | The perk's record. |
| `level` | integer | The skill level the rank asks for. 0 for none. | The highest level the perk's conditions hold the skill's value to (`GetBaseActorValue` or `GetActorValue` of this skill, at least or more than a number). |
| `taken` | boolean | The player has it. | `HasPerk`. |
| `met` | boolean | Every condition of the perk passes now, the skill level among them. The game's perks ask for the perk before them in their conditions too, so a rank of a node that is not `open` is as a rule not `met`. | The perk's conditions run on the player. |

The page lets a perk be taken when the player has a point to spend, the node is `open`, and its first rank
not yet taken is `met`. The plugin holds a `take` to the same three, read anew.

```json
{"of":"OneHanded","tree":[{"id":1,"open":true,"parents":[],"ranks":[{"description":"One-handed weapons do 20% more damage.","level":0,"met":true,"name":"Armsman","taken":true},{"description":"One-handed weapons do 40% more damage.","level":20,"met":true,"name":"Armsman","taken":false}],"x":5.0,"y":0.0}]}
```

## Page to game

All on `menu`.

| Message | When | What the plugin does |
|---|---|---|
| `painted\|<open>` | Two frames after a `show`. | The shell logs how long the page took. |
| `skills` | On every `show`. | Sends the skills. |
| `select\|<id>` | The selected skill changed, and once the skills are in. | Remembers the skill for the next `show` and sends its tree. The game's own sky is not turned. An `id` it does not know is ignored. |
| `take\|<id>\|<node>` | The player said yes to taking the next rank of a perk. | Reads the tree anew. With a point to spend, the way open and the rank's conditions met: gives the player the rank (`AddPerk`), takes one from `perkCount`, plays the game's sound for it, and sends the skills and that tree again. Otherwise nothing, with the reason in the log. |
| `legendary\|<id>` | The player said yes to making a skill legendary. | Nothing, with a line in the log: see "Legendary". The page never sends it, since no skill is `canLegendary`. |
| `levelup` | The player asked for the level that is waiting. | When the game says a level is waiting: the game is asked to show its `LevelUp Menu`, and the page stays drawn under it without the keyboard. When that has closed, the page comes back with a new `show`. Otherwise nothing. |
| `close` | The player left the menu. | Asks the game to hide its `StatsMenu`. |

Both questions ("Take this perk?", "Make this skill legendary?") are the page's own dialogs. While one is
up the page holds Escape (`__escapecapture` `1`), so Escape and the pad's B answer no and do not end the
menu; the same while the keys are in a tree, where they lead back to the list of skills.

## What the page does on its own

- **Groups.** The skills are listed under "All" and under each group that has one: The Warrior (`combat`),
  The Mage (`magic`), The Thief (`stealth`), and "Other" for the rest. Left and right step the groups while
  the keys are in the list; the selected skill stays selected when the new group has it. With one group or
  none, no tabs are drawn.
- **The list and the tree.** Up and down move through the skills; accept, or a click on a skill, takes the
  keys into its tree, and cancel brings them back. In the tree the four directions go to the nearest perk
  that way, and accept asks to take the selected perk when it can be taken. A click on a star selects it,
  and a click on the selected star asks. The page remembers the star it was on in each tree while it is up.
- **Keys of its own**: R (the pad's X) makes the skill legendary when the game says it can be; L (the pad's Y)
  asks for the waiting level. PageUp and PageDown page the list, and in the tree go to the skill before and
  after; the pad's shoulders go to the skill before and after from either place.
- **Closing.** Cancel and the keys in `closeKeys` close the menu from the list only. A close key that is
  also the cancel key is taken as cancel.
- **A tree's layout.** The page fits the game's positions into its own box, whatever their range, and draws
  the lines between a node and its parents. A parent a node names that the tree does not have is left out.
  A star has its name under it where the name has room; the selected star always has.
- **A perk's state** is drawn from `ranks`, `open` and `met`: taken, some ranks taken, can be taken now,
  or not yet, with what is missing said in words (a skill level, a perk before it, a point, "other
  requirements"). A rank that is not `met` lacks the skill level when its `level` is above the skill's level
  without effects; otherwise it lacks "other requirements", which is said only of a node that is `open`,
  since a node that is not has the perk before it among its conditions.
- **The filter.** Typing narrows the list to the skills whose name holds what was typed, as in the item
  menus (`items-shared.md`): Space starts it, Enter ends the typing, Escape clears. Nothing of it is sent.
- **The group** the page was left on is kept until the game quits, and is the one it comes back up on.
- **Numbers** are written with their thousands apart. A skill or a perk with no name is "Unnamed".
- **The night.** The page is opaque from edge to edge: the game's sky behind it is not seen.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The skills menu opens. | The shell sends `show`. |
| The game opens its level-up menu above (by itself as its skills menu opens with a level waiting, or asked by `levelup`). | The page stays drawn under it, as the game's own menu is, and gives that menu the keyboard. The level-up page is drawn in front (each page is raised as it shows), and so is the message box that asks whether the player is sure. The game shows its own skills movie again meanwhile; the plugin hides it again each frame. |
| A menu above closes, the skills menu still open. | The shell sends `show` again, with `resumed`, the player as they now are. |
| The game's menu goes into a tree while the page is up. | The page goes and the game's own menu is shown for the rest of this open, with a warning in the log. |

The game is paused under this menu: nothing changes that the page did not ask for.

## What reaches the game's menu

The game's menu takes its keys in its own code, so the page must have them alone. Read from the host's and
the shell's code:

- **The keyboard** does not reach the game while a page has the keyboard: the host skips the game's
  keyboard poll, so no key press exists in the game at all.
- **The pad** does not reach it while the page holds the pad: the host takes every button and stick out of
  the game's input before the game's menu controls see them. (With the host's gamepad layer switched off in
  `Magelight.json`, the pad is the game's, and the game's menu would move under the page.)
- **The mouse** does: its buttons and wheel reach the game's menu controls before the host hears of them.
  The plugin stands ahead of the game's menu controls and takes the game's name off every mouse press
  (`Click`, `Zoom In`) while the game's menu is hidden under a Lodestar page that has the keyboard. The host
  reads the press by its button's number and still hands it to the page.
- Whatever gets through all the same: the plugin looks at the game's menu once a frame, logs each change of
  its state and its selected tree, and gives the menu back to the game the moment it is in a tree
  (`MenuState::kZoomed`), which is where the game would let a perk be taken unseen.

## Legendary

The game makes a skill legendary in its menu's own code (the skill back to its start, its perks back as
points, the count up). The library's headers name no function that does it, and the plugin does not put it
together by hand. So `canLegendary` is always false, the page's control is never offered, and `legendary|`
is answered with a log line only. A player who wants a skill legendary switches "Skills and perks" off in
the Journal's Lodestar Settings (Character) and uses the game's own menu. The page and the stand-in keep the whole of it, for the
day the plugin can.

## Believed, not yet seen

Each is logged at debug level under `[skills]`.

- **Hiding the movie of `StatsMenu` does no harm.** The game still draws its sky behind the page, and still
  opens its level-up menu by itself.
- **`AddPerk` and one less in `perkCount` is all the game's menu does to the player** when a perk is taken.
  The plugin checks `HasPerk` afterwards and takes no point when the game does not say the player has the
  perk.
- **One taken parent opens a node** ("any", not "all"): from play, not from the tree's data, which does not
  say.
- **A perk's ranks** are the chain of `nextPerk` from the node's perk.
- **A perk's conditions name the perk before it** as well as the skill level, so `met` is false wherever
  `open` is. If a perk's conditions name more than its tree shows (a perk of another branch), an open perk
  says "other requirements" and cannot be taken, as in the game.
- **Positions.** `x` and `y` as above, `y` counted upward. If not, a tree is upside down or mirrored.
- **A rank's `level`** assumes a condition on a skill keeps the actor value's number as its first parameter.
  If not, every `level` is 0 and the page names no level.
- **Asking the game to hide `StatsMenu` closes it cleanly**, as its own way out does, and what follows is the
  game's: when it was opened from the Tab menu, either that closes too, or the Tab menu's page comes back.
- **Asking the game to show `LevelUp Menu`** is all it takes to offer a waiting level.
- **The game's menu knows a mouse press by the name the game's controls give it.** If not, the first click or
  turn of the wheel that moves it into a tree hands the menu back to the game.
- **`MenuControls::InBeastForm`** is true for a Vampire Lord and a werewolf.
- **Wanted and not sent yet**: what a skill does for the player in numbers, the experience a level needs in
  numbers, the Vampire Lord's and the werewolf's trees, making a skill legendary.
