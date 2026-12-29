# Centre banners: message contract

The centre banners are the view `banners`, drawn by the page `web/packages/banners`: a quest started,
completed or failed, its objectives, a skill increase, a word of power, a dragon soul, a place discovered. It
is a fullscreen, click-through view on the HUD layer. The page draws each with the shared `Banner`, centred,
236 full units down from the top of the screen (a unit is a 1080th of the screen's height; the banner
itself is drawn at the UI scale): a painted icon, the status in gold, the main words, a marked rule,
and under the rule what goes with it (a level and its meter, a word in the dragon tongue, the objectives). The plugin shows the view when the game hands its HUD
movie a banner and the page takes it. It hides the view when the page says `idle` for that banner, when the
page has not said so after 30 seconds and the game asks for the next, and when the surface is switched off.

Plugin: `src/surfaces/banners/Banners.cpp` (`g_view`). The place name in the same file is another view, with
a contract of its own (`place.md`).
Stand-in: `web/packages/harness/src/menus/banners.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `banner`

One banner, as JSON, or an empty text when the plugin hides the view. A banner is one call of the HUD movie's
`ShowNotification(text, status, sound, objectives, type, level, from, to, dragon text)` on
`_root.HUDMovieBaseInstance.QuestUpdateBaseInstance`. An argument the game leaves out, or gives with another
type, comes as an empty string or 0. All eleven fields are always present.

| Field | Type | Meaning |
|---|---|---|
| `seq` | unsigned integer | The banner's number. It starts at 1 and goes up by one with every banner the page takes. |
| `text` | string | The banner's main words: a quest's name, a skill's line, a place's name. May be empty (objectives alone). |
| `status` | string | What happened to it: "Started", "Completed", "Discovered". May be empty. |
| `sound` | string | The name of the sound the game passes with the banner. May be empty. The plugin plays it; the page reads the banner's icon from it. |
| `objectives` | array of `{ text, status }` | The quest's objectives that go with the banner, in the game's order. `text` and `status` are strings. Empty when there are none. |
| `type` | integer | 0 or none a quest (and a place discovered), 1 a skill, 2 the player's level, 3 a word of power. |
| `level` | integer | A level, for types 1 and 2. 0 when not given. |
| `from` | number | How far the player was to the next level before, 0 to 1. |
| `to` | number | How far the player is to the next level now. 1 or more when the level is gained. |
| `dragon` | string | The word of power in the dragon tongue, for type 3. |
| `levelUp` | string | The HUD movie's own words for a level gained, in the game's language, when `from` is under 1 and `to` is 1 or more. Empty otherwise. |

```json
{"dragon":"","from":0.0,"level":0,"levelUp":"","objectives":[{"status":"","text":"Retrieve the Dragonstone"},{"status":"","text":"Talk to Farengar"}],"seq":1,"sound":"UIQuestStart","status":"Started","text":"Bleak Falls Barrow","to":0.0,"type":0}
```

```json
{"dragon":"","from":0.86,"level":23,"levelUp":"LEVEL UP","objectives":[],"seq":2,"sound":"UISkillIncrease","status":"","text":"One-Handed Increased to 46","to":1.02,"type":1}
```

The icon is picked in `web/packages/banners/src/art.js`, from what does not depend on the game's language.
The type decides first: 3, or a word in `dragon`, is `word-of-power`, 2 is `level-up`, 1 is `skill-up`. For
type 0 the page reads the word in the sound's name, whatever its case, and the first of these that fits is
the one: "fail" `quest-failed`, "complet" or "finish" `quest-completed`, "discover" or "location"
`location-discovered`, "soul" `dragon-soul`, "shout" or "word" `word-of-power`, "skill" `skill-up`, "level"
`level-up`, "start" or "quest" `quest-started`. A banner none of this places is drawn with `lodestar`, the
star. The level gained after a skill is drawn with `level-up`, and every objective with `quest-marker`.

The view is shown with the message. What was sent last is sent again if the host replaces the page while the
view is shown. Bytes that are not valid UTF-8 are replaced.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`.

### `cue`: `<seq>`

Sent when the page puts the first objectives of a banner up. `<seq>` is the banner's number.

```text
1
```

If that is the banner the page has now, the plugin plays the sound `UIObjectiveNew`, as the game's movie does
when it draws objectives. Otherwise nothing.

### `idle`: `<seq>`

Sent when the banner is over and nothing of it is left on screen. `<seq>` is the banner's number.

```text
1
```

If that is the banner the page has now, the plugin marks the page free and hides the view, sending an empty
text on `banner`. The game's next question (below) then gets a yes, and the next banner comes. An `idle` for
any other number, or with no number, is ignored.

## Game events

The game keeps its own queue of banners and hands them over one at a time. Before each one it asks the movie
`CanShowNotification()`. While the page has a banner up the plugin answers no. Otherwise the movie answers for
itself.

| What happens in the game | What the plugin does |
|---|---|
| The game hands over a banner (a quest started, completed or failed; objectives new, completed or failed; a skill increase; a level; a word of power; a dragon soul; a place discovered). | Sends `banner` with the next number, shows the view, plays the banner's sound if it has one, and empties the movie's list of objectives. |
| Several banners are due. | Nothing more until `idle`: the game holds the rest. |
| The page has had a banner for more than 30 seconds and the game asks for the next. | Takes the page to be gone: hides the view and lets the next banner come. |
| The player switches the surface off. | Hides the view, sending an empty text. The game's movie draws the banners from then on. |
| The page is not ready when a banner comes. | Leaves the banner to the game's movie. |

## Notes for phase 2

- **What the game passes for each kind of banner is guessed.** The plugin forwards the arguments without
  reading them, so the code does not say which words, statuses, types and levels come with a skill increase, a
  word of power, a dragon soul or a discovery. The fixture's banners and the stand-in's events are a best guess
  and want a capture. In particular: whether `level` is the player's level (the page prints it as "Level N",
  and N + 1 with the level gained), what `status` an objective carries, and when type 2 is used at all.
- **The sounds are invented**, all but `UIObjectiveNew`, which is in the plugin. The names of the sounds the
  game passes (the fixture has `UIQuestStart`, `UISkillIncrease` and so on) want a capture. The icon of a
  quest, a place and a dragon soul hangs on them: if the game's names hold none of the words above, those
  banners are drawn with the star. The plugin logs every banner at debug (`[banners] ...`), sound and all.
- **How the game asks.** The stand-in has the game ask ten times a second and has the movie answer yes whenever
  the page is free. In the game the movie may have a banner of its own up and answer no.
- **The page's times are its own**: 3.5 seconds for the title, 2.5 for the level gained, 4 for each screen of
  three objectives. The last 0.3 seconds of each are its fading out. A skill's meter stands where the player
  was for half a second, then runs to where they are. They are not settings, so the tests move the page's clock on instead of waiting.
- **Threads.** In the game `idle` and `cue` arrive on another thread, after the call that sent the banner has
  finished. The stand-in hears them a moment late for the same effect: a banner with nothing in it, which the
  page answers at once, is still hidden properly.
- **What the page does with unkind banners** (seen in the `stress` scenario): a long text wraps inside 1400
  full units and a word longer than that is broken; markup in a text (`<font>`, `&nbsp;`) is drawn as written; an
  objective's status is drawn before its words, in gold, whatever it says, and an objective with a status and
  no text is the mark and the status alone.
- **What became of an objective has no icon of its own.** The game tells it only in the language's words
  (`status`), so every objective has the same mark, and the painted `objective-done` and `objective-failed`
  are not used here.
