# HUD in play: message contract

The HUD in play is the view `hud`, drawn by the page `web/packages/hud`: the player's health, magicka and
stamina with the charge of their weapons and their arrows, the crosshair with the stealth eye, the activation
prompt's window (what the crosshair is on, what is worth knowing of it, and the key), the bar of whoever
the player fights or aims at, and the follower frame (a round portrait for each follower at the left edge). It is
a fullscreen, click-through view on the HUD layer. Where each part stands, and the length of the bars, are in full units of a 1080-line screen (`--uf`);
what is drawn there is at the UI's scale (`--u`, `theme` below).

The view is shared by six surfaces, each with a switch of its own (`enabled` in its section of
`Lodestar.json`, on by default) and a channel of its own:

| Surface and channel | Name in the settings | Plugin | Draws | In place of the game's |
|---|---|---|---|---|
| `vitals` | Health, magicka and stamina | `src/surfaces/hud/Vitals.cpp` | The player at the lower left: one slab with the portrait, name and level, and the three bars stacked; under it each charge as an icon and a share, and the arrows | `Health`, `Magica`, `Stamina`, `LeftChargeMeterAnim`, `RightChargeMeterAnim`, `ArrowInfoInstance` |
| `crosshair` | Crosshair and stealth | `src/surfaces/hud/Crosshair.cpp` | The crosshair, or the eye while sneaking | `CrosshairInstance`, `CrosshairAlert`, `StealthMeterInstance` |
| `prompt`, on the channel `rollover` | Activation prompt | `src/surfaces/hud/Prompt.cpp`, `Look.cpp` | A small window locked centered directly below the crosshair: the name, the numbers, a few lines about the thing, and the key and the deed once it is within reach | The rollover text (`RolloverText`, `RolloverInfoText`, the button, the grey bar) |
| `target` | Target bar | `src/surfaces/hud/Target.cpp` | A name, and for a foe or a follower their health | `EnemyHealth_mc` |
| `followers`, on the channel `party` | Follower frame | `src/surfaces/hud/Followers.cpp` | Up to four follower unit frames at the left edge: a small card with a dim steel edge, a square portrait of 76 over a health bar and a slimmer magicka bar, no name; the edge gold while that follower talks, with the player or a line of their own | Nothing (the game has no such frame) |
| `shout` | Shout cooldown | `src/surfaces/hud/Shout.cpp` | The seconds until the player's voice is back, a gold bar draining into the map's dragon, in the middle of the screen at the height of the player's slab; the dragon flares when the voice is back | The shout line under the compass: while the gauge is on the compass surface draws none (`docs/contracts/compass.md`, `shout`), and switched off, the line is back |

Shared by the five: `src/surfaces/hud/Stage.cpp` (the view and what each channel has), `Aim.cpp` (the tap on
the game's HUD movie that the crosshair and the prompt share), `Rules.h` (the logic with no game in it, tested
by `tests/HudRulesTests.cpp`), `Art.h` (the icon for a kind of thing). The prompt's window has `Look.cpp` (the
plugin's own look ray, and what it reads of a thing) and `Facts.h` (the window's lines, with no game in it,
tested by `tests/HudFactsTests.cpp`).
Stand-in: `web/packages/harness/src/menus/hud.js`.

Every message is text. A channel name goes one way only.

The prompt's channel is `rollover`, not its surface's name: Magelight calls `window[channel](text)` when the
page's window has a function of that name, and the page's listeners then hear nothing. Every browser has
`window.prompt`, so a message on `prompt` would go to it. No channel may be named as a function of the window
(`prompt`, `find`, `open`, `close`, `print`, `alert`, `confirm`, `stop`, `focus`, `blur`, `scroll`);
`tests/hud.spec.js` checks every channel the page is sent.

## How the five share the view

Each surface reads the game once a frame, on the game thread, and hands the stage the whole of what it draws
as JSON, or an empty text when it has nothing to draw. The stage sends a channel only when its text differs
from what the page has. The view is shown while any channel has text and hidden while none has.

- A part is absent on the page until its first message, and whenever its message is an empty text.
- Each time the page has mounted (the first time, and whenever the host replaces it) every channel that has
  text is sent again.
- A surface switched off sends an empty text on its channel, and the game draws its own again.
- Nothing is drawn while the game is paused or is not drawing its HUD: every channel is sent an empty text.
- Each piece is drawn only in the HUD modes the game shows its own in (below). No mode known counts as "All".

| Piece | HUD modes besides "All" |
|---|---|
| Health, magicka | StealthMode, Swimming, HorseMode, WarHorseMode |
| Stamina, the right hand's charge, the arrows | StealthMode, Swimming, WarHorseMode |
| The left hand's charge | StealthMode, Swimming |
| The crosshair | Favor, Swimming, WarHorseMode |
| The stealth eye | Favor, StealthMode |
| The activation prompt | Favor, Swimming, StealthMode |
| The target's bar | Favor, StealthMode, Swimming, HorseMode, WarHorseMode |

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes, with the UI's scale
(`Core::kUiScale`, 0.8). The page sets the scale as `--ls-scale` (`shared/tokens.css`).

### `vitals`

An object with a key for each piece that is drawn now, and who the player is, or an empty text when no piece
is drawn.

| Key | Value | Present |
|---|---|---|
| `health`, `magicka`, `stamina` | `{ "value", "max" }` | Always, in the HUD modes that show the bar (below): full or not, in a fight or out of one. |
| `left`, `right` | `{ "value", "max", "art" }` | While a weapon is out and the weapon in that hand is enchanted. A weapon held in both hands is `right` alone. `art` is the icon of the weapon's kind: `sword`, `greatsword`, `war-axe`, `battleaxe`, `mace`, `warhammer`, `dagger`, `bow`, `crossbow`, `staff`; empty when the plugin cannot tell (the page draws the enchanting icon). |
| `ammo` | `{ "name", "count" }` | While a bow or crossbow is out and has ammunition. |
| `raceId` | string | With any of the above: the player's race's editor ID (`NordRace`, `NordRaceVampire`), from which the page picks the race's icon as the loading screen does (`@lodestar/ui/races`). A race it has no icon for is a person. |
| `level` | integer | With any of the above: the player's level. |
| `name` | string | With any of the above: the player's name, for the plate under their portrait. |
| `file` | string | With any of the above: the player's portrait, `Lodestar/portraits/<key>-<fingerprint>.png` under `Data\Magelight` (`Portraits::PlayerPortrait`), as a follower's `file` on `party`; empty before the first picture (the page draws a silhouette). The player's picture is kept up whether or not the follower frame is shown. |
| `still` | boolean | Only while the player stands still, and then `true`: the page fades the player's bars away, and brings them back when a message comes without it. The rule of the compass and the crosshair ("Standing still", `docs/contracts/compass.md`). |

`value` and `max` are whole numbers, `max` 1 or more and `value` from 0 to `max`. The game's numbers are
rounded for this: the maximum to the nearest, the value up, so that a sliver left is never sent as 0. An
attribute or a charge whose maximum is under 0.5 (or is not a number) has no key. `max` is the attribute's
maximum with every bonus on it. `count` is 0 or more.

```json
{"health":{"max":260,"value":149},"level":27,"magicka":{"max":160,"value":97},"raceId":"NordRace","right":{"art":"sword","max":3000,"value":1811},"stamina":{"max":190,"value":131}}
```

What the page does with it (`web/packages/hud/src/App.svelte`, the bars drawn by the shared `Gauge`):

- The player is one unit at the lower left, 56 full units in from the left and up from the foot: their frame
  (`PlayerFrame`), made as the followers' unit frames are ("Slab"). One slab of dark stone
  in a dim steel edge: their portrait, square, 100 units at the UI's scale, and beside it their name, whole (a long one widens the slab), with their level in gold at the end of
  its line, then under a steel rule health, magicka and stamina stacked, each 210 full units long (health the
  thickest), with its numbers after it (`149 / 260`). Under the bars a drawer of the same stone holds each
  charge as its weapon's icon and the share left (`64%`, red under 20%), and the arrows (icon, name cut short
  to keep the drawer within the slab, count); its room is kept while it is empty, so the slab never moves. A
  soft shade from the screen's corner lies behind the unit.
- The bars are the unit frames' (FollowerFrame's): the fill in its colour shaded top to bottom as a lit band,
  with no caps. What was just lost stays as a pale tan trail for a moment and then runs down after the fill.
- A place is as tall as its bar whether or not the bar is drawn (a HUD mode without it), so the others stay
  where they are. A piece whose key has gone keeps its last numbers for the length of its fade.
- Standing still: the unit fades out slowly (1.6 s) as it drifts 10 full units towards its corner, and comes
  back at once, as the compass and the crosshair.

### `crosshair`

An object, or an empty text when neither the crosshair nor the eye is drawn.

| Field | Type | Meaning |
|---|---|---|
| `on` | boolean | The crosshair is on something that can be used (the game's `SetCrosshairTarget` with its first argument true). |
| `sneak` | boolean | The player is sneaking in a HUD mode that shows the stealth meter: the eye is drawn in place of the ticks. |
| `seen` | number, 0 to 1, two places | How far open the game's own eye is: the frame its clip stands on, from the first (0) to the last (1). 0 when `sneak` is false. |
| `word` | string | The word the game shows under its eye, in the game's language ("Hidden", "Detected"). Empty when `sneak` is false or the game shows none. |
| `still` | boolean | Only while the player stands still, and then `true`: the page fades the crosshair away, and brings it back when a message comes without it. Never with `sneak`. See "Standing still" in `docs/contracts/compass.md`, which the compass shares. |
| `opacity` | integer, 0 to 100 | How solid the crosshair is, in percent (default 70). |

The message is sent while the game would draw its crosshair (a mode that shows it, the game has not called
`SetCrosshairEnabled(false)`, and its last `SetCrosshairTarget` did not ask for the crosshair to be hidden), or
`sneak` is true.

```json
{"on":false,"seen":0.37,"sneak":true,"word":"Hidden"}
```

### `rollover`

The prompt's window. An object, or an empty text when there is no window. The window is the game's rollover when the game has
one up (the thing is within the game's activation reach), and otherwise the plugin's own for what the
crosshair is on past that reach and within twice it (below).

| Field | Type | Meaning |
|---|---|---|
| `verb` | string | The deed: the first line of the game's text ("Take", "Talk"). Empty when the text is one line, is a door's destination, or the thing is past the game's reach. |
| `name` | string | The rest of the game's text, its lines joined by a space; past the reach, the thing's own name (a load door's: where it leads). Never empty. |
| `note` | string | What the game put in brackets at the end of the name ("Empty", a count); past the reach, the count of a pile of more than one. Empty when there is none. |
| `art` | string | The icon of the kind of thing (`Art.h`). Empty for a kind with none. |
| `crime` | boolean | Using it is a crime: the game says so of the reference, or coloured part of the text. |
| `stats` | array of `{ "art", "text" }` | In this order, each only when known: a damage (`damage`) or an armour's rating (`armor-rating`), or the game's own labelled number with no icon and the game's label before it, the weight (`weight`, one place at most), the value (`value`). Within reach they are the game's numbers for the rollover; past it, an item's or a book's own (damage, rating, weight and value of the form, with no perk in them). |
| `facts` | array of `{ "art", "text", "tone" }` | The window's lines about the thing (below), four at most. `art` is an icon or empty; `tone` is `""`, `"foe"`, `"friend"`, `"warn"` (a lock, a grudge), `"crime"` (whose it is), `"good"` or `"mute"`. |
| `keys` | array of strings | The keyboard keys on the game's Activate, as a page names them (`KeyE`). Empty when the game shows no button, past the reach, and while quick loot's panel shows the target's items (docs/contracts/quickloot.md): the panel's hints say what the keys do. |
| `pad` | array of strings | The pad's control on Activate, as a key cap is labelled (`A`). Empty when the game shows no button, the control is one a cap has no label for, past the reach, and while quick loot's panel shows the target's items. |
| `device` | `"keys"` or `"pad"` | Which of the two the game would show: `"pad"` while a pad is in use. |
| `opacity` | integer, 0 to 100 | How solid the prompt window's background plate is, in percent (default 30). Only the plate changes opacity; the text and icons inside it stay at full opacity. |

```json
{"art":"chest","crime":true,"device":"keys","facts":[{"art":"locked","text":"Locked · Expert","tone":"warn"},{"art":"stolen","text":"Owned by Belethor","tone":"crime"}],"keys":["KeyE"],"name":"Chest","note":"","pad":["A"],"stats":[],"verb":"Unlock"}
```

```json
{"art":"person","crime":false,"device":"keys","facts":[{"art":"level","text":"Level 30 · Nord","tone":""},{"art":"merchant","text":"Blacksmith","tone":""},{"art":"trainer","text":"Trains Smithing up to 90","tone":""}],"keys":[],"name":"Eorlund Gray-Mane","note":"","pad":[],"stats":[],"verb":""}
```

What the page does with it (`web/packages/hud/src/App.svelte`, the words drawn by `Prompt.svelte`):

- The window stands locked centered directly below the crosshair (`left: 50%`, `top: calc(50% + var(--u) * 56)`),
  removed from Arrange HUD so it always sits under what the crosshair aims at. Held by its top middle, it grows
  symmetrically outward and downward with what it says.
- When it comes, it rises slightly into place as it fades in (0.38 s), and its lines settle into place one after
  another, the rule under the name drawing out from the left.
- A message for the same thing (the same `name` and `art`) changes the words in place: a line that comes
  (the key, as the player walks up) settles in, and the plate grows or shrinks to the new size about its top middle.
- A message for another thing keeps the window: the last words fade out centered where they were (0.12 s) while
  the new ones settle in, a moment later, over the same plate, which grows or shrinks to them by a transform.
  At most two sets of words fade at once; through a fast run of things only the last is shown.
- An empty text makes the window drift slightly down as it fades (0.22 s) with its last words; it is then
  taken out, and the next message brings in a window anew. A message that comes before it has gone turns it
  back where it is, with no new entrance.

The game's text is the one the game hands its own movie (`SetCrosshairTarget`'s second argument, or
`SetLoadDoorInfo`'s for a door that loads another place). `Rules.h` `SplitPrompt` takes it apart: tags are
dropped and their text kept, `<br>` and a line feed part the lines, a font tag with a colour marks a crime,
the entities `&lt; &gt; &amp; &quot; &apos; &nbsp;` are read. What it does not understand it keeps as written,
so an unknown text is shown whole as the name. A text with nothing but space sends no rollover.

#### Past the game's reach

The game's own pick reaches only as far as the player can activate (`fActivatePickLength`, read from the
game's settings once the surface comes on; 180 when it cannot be read). The window reaches twice as far, so a
lock or a level can be read before the player walks up:

- Ten times a second at most, and only while a window could be drawn, the plugin casts a ray of its own from
  the camera along its view (`HudLook::Now`): as long as the way from the camera to the player's head, and
  twice the reach beyond. What the ray meets is the thing; when it meets no reference, the actor the game's
  pick holds under the crosshair is. A thing further from the player's head than twice the reach is none.
- With no rollover up from the game, the window is for that thing, when it is of a kind below with a name.
- The window is read again whenever the game tells its movie something, the ray meets something else, the
  device changes, and every half second while it is up (a lock picked, a plant harvested, a friend turned
  hostile). It is sent only when its text differs.

#### The lines, by kind

`Facts.h` `Lines` makes them from what `Look.cpp` reads of the reference, the same within the reach and past
it. Four at most, in this order, each only when there is something to say:

| Kind | Lines |
|---|---|
| Someone (an actor with the NPC keyword, alive) and a creature (any other actor, alive) | "Level N · race" (the race left out when it is their name; a follower's class after it). Then one of: "Hostile" (`foe`), "Spouse" or "Follower" (`friend`), or how they stand with the player: "Lover", "Ally", "Confidant", "Friend" (`friend`), "Rival", "Enemy" (`warn`). Their trades, two at most ("Blacksmith · Merchant": the job factions of Skyrim.esm, or "Merchant" for anyone in a vendor faction). "Trains Skill up to N" for a trainer. "Essential" or "Protected" (`mute`) for a follower. |
| A corpse | "Dead" (`mute`). |
| A door | "Locked · Novice" … "Locked · Master", or "Locked · Requires a key" (`warn`); "You have the key" (`good`); "Private" or "Owned by X" (`crime`) when using it is a crime. A load door is named by where it leads. |
| A container | The lock as a door's; "Owned by X", or "Owned: taking is stealing" (`crime`). Whether it is empty is said only by the game's own note, within reach. |
| An item (weapon, armour, ammunition, potion, ingredient, food, key, soul gem, scroll, a torch that can be carried, anything else that can be taken) | "Enchanted"; the owner as a container's. |
| A book | "Teaches Spell" and "Already known" (`mute`) for a spell tome; "Skill book · Skill" (`good`) while a skill book is unread; "Read" (`mute`) or "Unread" (`good`); the owner. |
| A plant (a flora or a tree that yields something) | "Yields Ingredient"; "Harvested" (`mute`); "Owned: picking is stealing". |
| A crafting station | What it is for ("Make weapons and armor", "Smelt ore into ingots", "Make leather and strips", "Cook food", "Improve weapons", "Improve armor", "Enchant items, learn enchantments", "Mix potions and poisons", "Craft here"); the owner. |
| A bed | "Sleep or wait"; "Owned: sleeping is a crime", or the owner's name. |
| An activator with a name (a lever, a shrine, an ore vein) | The owner only. |

Anything else (a chair, a static, a trigger, a marker, anything with no name) has no window past the reach,
and no lines within it. The window says nothing of health: the target's bar and the nameplates do.

### `target`

An object, or an empty text when there is nobody to draw.

The page draws it under the compass, flat: the name in spaced capitals with the level small after it and a
stone in the tone before it, a bar 400 full units long (green for a friend, red otherwise), and the numbers
(`312 / 450`) under its right end. Someone whose health is not sent is drawn by name alone.

| Field | Type | Meaning |
|---|---|---|
| `name` | string | Their name as the game displays it. Never empty. |
| `tone` | `"foe"`, `"friend"` or `"calm"` | A foe is hostile to the player; a friend is a teammate; anyone else is calm. |
| `art` | string | The icon of the kind of actor (`Art.h`). Empty for a creature. |
| `level` | integer | Their level. The page draws it small after the name when it is above 0. |
| `value`, `max` | integers | Their health, rounded as the player's. Present only for a foe or a friend, and only with a maximum of 1 or more. |

```json
{"art":"","level":24,"max":450,"name":"Draugr Wight","tone":"foe","value":312}
```

Whose bar it is, in this order: a foe the crosshair is on; the foe the player struck last, for 5 seconds
after the blow; anyone else the crosshair is on, unless they are what the crosshair would activate or the
prompt's window describes them (the prompt names them already). The dead, and whoever has no name, have no
bar.

### `party`

The follower frame. An object, or an empty text when no frame is drawn. The message is built by
`FollowerRules::Message` (`src/surfaces/hud/FollowerRules.h`, tested by `tests/FollowerRulesTests.cpp`) from
the party list of the portraits service (`Portraits::PartyPortraits`): the player is left out and the first four
followers kept, in the order they joined.

| Field | Type | Meaning |
|---|---|---|
| `members` | array of objects | One per follower drawn, at most four, in order. |
| `still` | boolean | Only while the player stands still, and then `true`: the page fades the frame as it fades the vitals. |

Each follower is a unit frame (`FollowerFrame`): a card with their square portrait, 76, over their health and
then their magicka, and no name drawn (it is the card's name for a reader of the page). There is no other way
to draw them: the Unit frames choice (portraits or simple rows) went on 2026-12-02, and hiding the frame is its
switch, `followers` (for a weaker graphics card). While it is off, no follower's picture is
taken or kept up (`Portraits::FollowerPictures`); a `portraits` section's `frames` left in a settings file is
ignored.

A member:

| Field | Type | Meaning |
|---|---|---|
| `id` | integer | The follower's form ID. |
| `name` | string | Their name. |
| `file` | string | Their portrait, relative to `Data\Magelight` (`Lodestar/portraits/...png`; the page reaches it with `portraitUrl`, `web/packages/ui/src/paths.js`); empty before the first picture is taken. |
| `near` | boolean | The follower is loaded: `hp` and `mp` are present only when true. A follower who is away keeps their frame, its bars empty. |
| `hp`, `mp` | number, 0 to 1, two places | Health and magicka left, of the most they can be now. A value above zero is never sent as 0. |
| `beast` | boolean | The follower's race lacks the `ActorTypeNPC` keyword (a dog): it picks the silhouette the page draws while there is no picture, a beast's head instead of a person's, and the page draws an animal no magicka bar (its health takes both bars' room). Right for every member, near or away: it is read from the race, which needs no loaded actor. |
| `raceId` | string | The follower's race's editor ID (`BretonRace`, `NordRaceVampire`), near or away. |
| `talking` | boolean | Only on a follower who is talking, and then `true`: the one the player is in conversation with (`MenuTopicManager::IsCurrentSpeaker`), and any who is speaking a line of their own, an idle or a comment, while it lasts (a line in the game's `SubtitleManager` list with them as its speaker). The page lights the edge of their unit frame gold. |

The text is empty when there are no followers, the surface (`followers`) is off, the HUD is not in play (a menu
pauses the game, or the game does not draw its HUD), or the HUD's mode does not show health (the same modes as the player's health bar, above) and is not `DialogueMode`: the frame stays through a conversation, so the one the player talks with can be lit (`FollowerRules::Shown`).

What the page does with it (`web/packages/hud`): it sends the room it needs to Core as the layout box
`Follower frame` (the `layout` function in `web/packages/hud/src/App.svelte`), at the UI's scale 0.8
`{ x: 48, y: 424, w: 78.4, h: 344 }` (four unit frames of 92 and their gaps of 14; sent in whole units, rounded
outward: `w: 79`), and stacks the frames in it.

### `shout`

The shout's cooldown. An object, or an empty text when nothing is drawn. Built by `ShoutRules::Step`
(`src/surfaces/hud/ShoutRules.h`, tested by `tests/ShoutRulesTests.cpp`) once a frame from the player's voice
recovery time (`AIProcess::GetVoiceRecoveryTime`, the number the game's own shout meter is drawn from).

| Field | Type | Meaning |
|---|---|---|
| `left` | number, one place | Seconds until the player can shout again; never 0 while the wait runs. `0` for two seconds once the voice is back (`ShoutRules::kReadyFor`): the page flares the dragon and fades the gauge out, and is then sent an empty text. |
| `total` | number, one place | The seconds the wait began with: the longest it has been since it began. A wait that grows from one frame to the next (a new shout) begins anew. |
| `flash` | integer | How many times the player has pressed Shout during this wait (the key or button mapped to the game's `Shout` control, heard by an input sink): each new one shakes the gauge and flushes its seconds red. 0 when a wait begins. |

The text is empty while the voice is back (past the two seconds), when the surface (`shout`) is off, the HUD is
not in play, or the HUD's mode is not one in which the game shows its own shout meter (`ShoutRules::Shown`: the
compass's modes but `DialogueMode`). The wait is followed whether or not the gauge shows; after a load screen
(a second without a frame) it starts over, with no flare.

What the page does with it (`web/packages/hud/src/shout/ShoutGauge.svelte`): the seconds, rounded up, at the
slab's left; the bar as `left / total`, draining to the right into the dragon (`map-dragon-lair`), whose gold
comes back from the foot up by as much. Its room is the layout box `Shout`: 344 by 72 at the UI's scale, its
middle on the screen's and on the player's slab's.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the stage sends every channel that has text. The
page sends nothing else.

## What the plugin does to the game's own HUD

- **The clips.** While a surface is on, the clips in the table at the top are made clear (`Core::HudVeil`) and
  are given back when it goes off.
- **`SetCrosshairTarget`.** While `crosshair` or `prompt` is on, the plugin stands in for this function of the
  HUD movie (`Core::MovieTap`) and always runs the movie's own itself. With `prompt` on it runs it with the
  name blank and no button, so the movie draws its crosshair's frame and no rollover; with `prompt` off it
  runs it unchanged, so the game's rollover shows. With `crosshair` on it makes the crosshair's clips clear
  again afterwards.
- **`SetLoadDoorInfo`.** The door's text is taken for the prompt. With `prompt` on the movie's own is run with
  an empty text.
- **`SetCrosshairEnabled`.** Heard and never taken.

So: `crosshair` on and `prompt` off draws the page's crosshair over the game's rollover text; `prompt` on and
`crosshair` off draws the page's prompt under the game's crosshair.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| An attribute, a charge or the arrows change by a whole number. | Sends `vitals` at its next frame. |
| The player stands still for 4 seconds, out of combat, not sneaking, nothing drawn; or moves again. | Sends `vitals` with `still` true; or without it, at the next frame. |
| The player levels up. | Sends `vitals` with the new `level`. |
| A fight starts or ends, a bar fills. | Nothing of the bars changes: they are always drawn. |
| A weapon is drawn or put away. | Adds or drops `left`, `right` and `ammo`. |
| The crosshair comes onto something, or leaves it. | Sends `rollover` (or an empty text) and `crosshair` with `on`. |
| The crosshair comes onto something within twice the reach, or the player walks up to it or backs away. | Sends `rollover` with the window for it, with the key once it is within the game's reach, or an empty text. |
| A lock is picked, a plant harvested, someone turns hostile while the window is up. | Sends `rollover` again at its next read, within half a second. |
| The player crouches or stands. | Sends `crosshair` with `sneak`, and `seen` and `word` as the game's meter has them, each frame they change. |
| The player stands still for 4 seconds, out of combat, not sneaking, nothing drawn. | Sends `crosshair` with `still` true; the page fades it out over 1.6 seconds. |
| The player takes a step or turns the camera, a fight starts, the player crouches or draws a weapon or spell. | Sends `crosshair` without `still` at the next frame; the page brings it back at once. |
| A pad is taken up or put down. | Sends `rollover` with the other `device`. |
| The player strikes a foe, aims at someone, or stops. | Sends `target`, or an empty text. |
| The HUD changes mode, a menu pauses the game, the game stops drawing its HUD. | Sends an empty text on each channel whose piece the game would not show; sends it again on the way back. |
| The player switches a surface off. | Sends an empty text on its channel and gives the game's own back. |

The plugin plays no sound for this view.

## Notes for phase 2

- **Nothing here has been seen in the game.** Each belief is marked in the code where it is used, and the log
  (debug level) has what settles it: `[hud] SetCrosshairTarget(...)`, `[prompt] ...`, `[crosshair] the game's
  eye: ...`, `[vitals] charge: ...`, `[target] ...`.
- **Switching `prompt` while the crosshair is on something.** The game's rollover (or its absence) stays as
  it was until the game next tells its movie of the target. With `crosshair` and `prompt` both off the tap
  comes out, and what the game had said is forgotten: the first of them to come back draws nothing of the
  target until the game speaks again. The stand-in does the same.
- **The stand-in's events are followed at once**, where the plugin follows them at its next frame. Its
  things carry a `distance` and the `facts` the plugin would read; "The player walks up" and "backs away"
  move the thing the crosshair is on within the game's reach or past twice it. Its
  "Three seconds pass" moves its clock on; the plugin's clock is the machine's.
- **The window's beliefs**, each marked in `Look.cpp`, and the log line that settles it:
  - the camera looks along the first column of its world rotation, so the ray goes where the crosshair is
    (`[prompt] looking at ... the game's pick holds ...`: within arm's length the two should be the same);
  - a ray in the player's collision group on the item-pick layer passes through the player and meets people,
    doors, chests and things on the ground (the same line gives the layer met);
  - `fActivatePickLength` is a game setting, or else in `[Interface]` of Skyrim.ini (`[prompt] the activation
    reach is ...`);
  - how someone stands with the player is the relationship between their two NPC records, made in play or
    not; the spouse is in `PlayerMarriedFaction`; a trainer is in `JobTrainerFaction` and teaches their
    class's skill to its training level.
- **Words.** The window's lines are English, made in the plugin (`Facts.h`); the game's own words (names,
  races, skills, the rollover's text) are the game's.
- **Left out.** Whether a container is empty before the player is near (the game's note says it within
  reach), who a horse belongs to, and health in the window. The page's fade of the last bar is cut short when
  the view is hidden with it.
