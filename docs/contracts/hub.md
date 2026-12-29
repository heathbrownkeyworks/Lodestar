# Tab menu (hub): message contract

The Tab menu is the view `hub`, drawn by the page `web/packages/hub`. It stands in front of the engine's
`TweenMenu`: the compass of the game's four menus (Skills, Magic, Items, Map), the date and the player's level.
Behind the star in the middle it also holds what is Lodestar's own: the notification history. Lodestar's
settings are in the Journal (System, Lodestar Settings: `docs/contracts/journal.md`). It is a menu-shell page
(`src/core/MenuShell.h`) with the pad typed as keys: the d-pad and the left stick are the arrows, A is Enter,
B is Escape. Until the page has mounted, the game's own menu opens.

Plugin: `src/surfaces/hub/Hub.cpp`. The history comes from `src/surfaces/notifications/History.cpp`.
Stand-in: `web/packages/harness/src/menus/hub.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `show`

Sent by the menu shell each time the page comes up, with all it needs to draw from nothing.

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | The keyboard keys bound to each menu action: `up`, `down`, `left`, `right`, `accept`, `cancel`, each an array of key names as a page names them. An action with no usable key is left out. |
| `state` | object | What the vanilla menu shows besides its four entries, below. |

`state`:

| Field | Type | Meaning |
|---|---|---|
| `level` | integer | The player's level. |
| `progress` | number, 0 to 1 | How far the next level is: the player's experience over what the level needs, kept within 0 and 1. 0 when the level needs nothing. Left out when the game has no skill data for the player. |
| `levelUp` | boolean | A level is waiting to be taken: the experience has reached what the level needs. Left out with `progress`. |
| `date` | string | The time and date as the game writes them (`Calendar::GetTimeDateString`, with the flag set). Left out when the game has no calendar. |
| `cheats` | boolean | Enable Cheats (`core.cheats`) is on. The star's list has the two Cheat Menu rows (`Cheat Menu - Mod Search`, `Cheat Menu - Item Search`) only while it is. |

`state` is `{}` when there is no player.

```json
{"open":1,"keys":{"up":["KeyW","ArrowUp"],"down":["KeyS","ArrowDown"],"left":["KeyA","ArrowLeft"],"right":["KeyD","ArrowRight"],"accept":["KeyE","Enter"],"cancel":["Tab"]},"state":{"date":"Morndas, 9:42 AM, 17th of Last Seed, 4E 201","level":14,"levelUp":false,"progress":0.6188,"cheats":true}}
```

### `update`: `{ "history": [...] }`

The answer to `history`: the notifications of this session, the newest first, at most 200.

| Field | Type | Meaning |
|---|---|---|
| `text` | string | The line as the game showed it. Never empty. |
| `when` | string | The game's own date and time when the line came. |

```json
{"history":[{"text":"Lockpick (3) Added","when":"Morndas, 9:41 AM, 17th of Last Seed"},{"text":"Iron Sword Removed","when":"Morndas, 9:38 AM, 17th of Last Seed"}]}
```

An update is dropped when the page is not up.

### `update`: `{ "character": {...} }`

The answer to `character`: the Character Sheet, behind the star. Everything is Lodestar's own reading of the
game, in C++ (`src/surfaces/hub/Character.cpp`, its rules in `CharacterModel.cpp`); no other mod is needed. The
rules for what counts (a rank, a thane title, a Daedric prince's favour) were taken from Skyrim Character Sheet
(Nexus 56069, `SkyrimCharacterSheet_Faction.json`, `_Thane.json`, `_Champion.json` and its C++), so the two agree.
Numbers are numbers: the page rounds and formats them. A text is the game's own words where the game has them
(the player's name, the race's, a skill's, a weapon's) and English otherwise.

`character`:

| Field | Type | Meaning |
|---|---|---|
| `name` | string | The player's name. |
| `race` | string | The race's name (`Wood Elf`). |
| `raceId` | string | The race's editor ID (`WoodElfRace`), for its painted icon. |
| `file` | string | The player's portrait, `Lodestar/portraits/...png` under `Data\Magelight` (`Portraits::PlayerPortrait`), which the medallion holds; `""` before the first picture, or with the portraits surface off, when the medallion holds the race's icon. |
| `sex` | string | `"male"` or `"female"`. |
| `level` | integer | The player's level. |
| `xp`, `xpNeeded` | number | The experience toward the next level, and what the level needs. |
| `perks` | integer | Perk points not yet spent. |
| `dragonSouls` | integer | Dragon souls held (actor value `DragonSouls`). |
| `beast` | string | `"vampire"`, `"werewolf"` or `""`. A vampire has `VampirePerks` above 0 (the mod's rule) or the `Vampire` keyword (0xA82BB) on the race; a werewolf has `WerewolfPerks` above 0 (the mod's rule) or the Beast Form power (`WerewolfChange`, 0x92C48). |
| `trainings` | object | `{ used, max }`: skill trainings bought this level (`player->GetInfoRuntimeData().skillTrainingsThisLevel`) and the most a level allows (`iTrainingNumAllowedPerLevel`). |
| `vitals` | array | Three, always in this order: `health`, `magicka`, `stamina`. Each `{ id, value, max, base, rate }`: `value` now (after damage), `max` the most now (permanent value and temporary modifiers: fortify effects), `base` the permanent value (`GetPermanentActorValue`), `rate` what it regenerates in percent of `max` a second (`HealRate` times `HealRateMult` / 100; `MagickaRate`, `StaminaRate` likewise). |
| `burden` | object | `{ carried, capacity }`: `InventoryWeight` and `CarryWeight`. |
| `movement` | object | `{ speed, noise, shoutRecovery }`, each in percent: `SpeedMult`; `MovementNoiseMult` × 100; `ShoutRecoveryMult` × 100. |
| `defence` | object | Below. |
| `offence` | object | Below. |
| `skills` | array | The eighteen skills, below. |
| `factions` | object | Below. |

`defence`:

| Field | Type | Meaning |
|---|---|---|
| `armor` | number | The armor rating (`DamageResist`, actor value 39). |
| `damageResist` | object | `{ value, cap }` in percent: the physical damage the armor takes off before the cap (the mod's `max_handling: armor` rule), and the cap (`fMaxArmorRating`, 80 in vanilla). The page shows `min(value, cap)` and says when it is over. |
| `resists` | array | `fire`, `frost`, `shock`, `poison`, `magic`, `disease`, always all six, in this order: `{ id, value, cap }` in percent. `cap` is `fPlayerMaxResistance` (85) for the first five and 100 for disease. |

`offence`:

| Field | Type | Meaning |
|---|---|---|
| `hands` | array | The weapons drawn, `right` first: `{ hand, name, kind, damage, speed, reach, stagger }`. `name` is the weapon's name, `kind` one of `sword`, `greatsword`, `war-axe`, `battleaxe`, `mace`, `warhammer`, `dagger`, `bow`, `crossbow`, `staff`, or `unarmed` (no weapon in either hand: one row, `name` "Unarmed", `damage` the `UnarmedDamage` value). A hand holding a spell, a shield or a torch is left out, and a weapon that holds both hands (greatsword, battleaxe, warhammer, bow, crossbow) is the `right` row alone. `damage` is what the inventory shows for it (the mod's `damage`, `damage_left`), `speed` the weapon's speed times `WeaponSpeedMult` (or `LeftWeaponSpeedMultiply`; a multiplier of 0, the player's to begin with, counts as 1), `reach` and `stagger` the weapon's own. Unarmed takes its speed, reach and stagger from the game's `Unarmed` weapon (0x1F4). |
| `arrow` | object or null | `{ name, damage }`: the equipped ammunition and its own damage (the ammo record's, as the mod's `arrow_damage` reads it; perks are not in it). `null` with none. |
| `critChance` | number | `CriticalChance`, percent. |

A skill:

| Field | Type | Meaning |
|---|---|---|
| `id` | string | `one-handed`, `two-handed`, `archery`, `block`, `smithing`, `heavy-armor`, `light-armor`, `sneak`, `lockpicking`, `pickpocket`, `speech`, `alchemy`, `alteration`, `conjuration`, `destruction`, `illusion`, `restoration`, `enchanting`: with `skill-` before it, the painted icon. |
| `name` | string | The skill's name as the game has it (`ActorValueInfo`'s full name), so a mod that renames one (Hand to Hand) shows. |
| `group` | string | `warrior`, `mage` or `thief`, as the game's skills menu groups them. |
| `level` | number | The skill's level now (`GetActorValue`), fortify effects included. |
| `base` | number | The skill's base level (`GetBaseActorValue`). |
| `progress` | number, 0 to 1 | How far the next level of the skill is (`PlayerSkills::Data::skills[i]`: `xp` over `levelThreshold`). |
| `legendary` | integer | Times the skill was made legendary. |
| `mod` | number | The fortify on its use, percent (`OneHandedModifier` ... `EnchantingModifier`, actor values 96 to 113). 0 for none. |

`factions`:

| Field | Type | Meaning |
|---|---|---|
| `guilds` | array | The factions the player belongs to, in the mod's order: `{ id, name, rank }`. `id` is `companions`, `dark-brotherhood`, `college`, `orc-friend`, `thieves-guild`, `imperial-legion`, `stormcloaks`, `greybeards`, `volkihar`, `dawnguard`, `telvanni` or `bards-college`; `name` English ("The Companions"); `rank` the title reached ("Harbinger", "Legate"), or `""` for none. Only those joined. |
| `thanes` | array | The nine holds, always all nine, in the order `eastmarch`, `falkreath`, `haafingar`, `hjaalmarch`, `pale`, `reach`, `rift`, `whiterun`, `winterhold`: `{ id, hold, city, earned }`. `hold` "The Pale", `city` "Dawnstar". |
| `champions` | array | The sixteen Daedric princes of the main game, always all sixteen, alphabetical: `{ id, name, earned }`. `earned` is the mod's rule: one of the quest's favour stages, or its alternate ones, is done. |

```json
{"character":{"name":"Lana","race":"Wood Elf","raceId":"WoodElfRace","sex":"female","level":63,"xp":258.4,"xpNeeded":1650,"perks":12,"dragonSouls":37,"beast":"","trainings":{"used":0,"max":5},"vitals":[{"id":"health","value":415,"max":415,"base":415,"rate":1.47}],"burden":{"carried":132,"capacity":684.1},"movement":{"speed":120,"noise":0,"shoutRecovery":30},"defence":{"armor":608.59,"damageResist":{"value":85.03,"cap":80},"resists":[{"id":"fire","value":83,"cap":85}]},"offence":{"hands":[{"hand":"right","name":"Daedric Bow","kind":"bow","damage":190.37,"speed":0.81,"reach":0.7,"stagger":0.09}],"arrow":{"name":"Daedric Arrow","damage":20},"critChance":0},"skills":[{"id":"archery","name":"Archery","group":"warrior","level":20,"base":20,"progress":0.4,"legendary":1,"mod":70}],"factions":{"guilds":[{"id":"thieves-guild","name":"Thieves Guild","rank":"Guild Master"}],"thanes":[{"id":"whiterun","hold":"Whiterun Hold","city":"Whiterun","earned":true}],"champions":[{"id":"azura","name":"Azura","earned":true}]}}}
```

### `update`: `{ "followers": [...] }`

The answer to `followers`: Follower Character Sheets, behind the star. A sheet for each of those following the
player, by the loading screen's rule (`Portraits::Look::JoinsParty`: a teammate of the player among the actors
the game runs in full, not summoned or raised, not a horse, not dead), sorted by name. `[]` when no one follows.
Read by the same code as the player's (`src/surfaces/hub/Character.cpp`, `ReadFollowers`).

Each is a `character` object as above, with these differences:

| Field | Type | Meaning |
|---|---|---|
| `follower` | boolean | Always `true`. The player's sheet has no such field. |
| `form` | unsigned integer | Their reference's form ID, which tells two followers of one name apart. |
| `file` | string | Their portrait (`Portraits::PartyPortraits`), as the HUD's `party` has it; `""` before their first picture (the page draws a silhouette). |
| `name` | string | Their name as the game shows it (`GetDisplayFullName`), so a renamed follower shows their new name. |
| `xp`, `xpNeeded`, `perks`, `dragonSouls`, `trainings` | | Left out: the player's alone. |
| a skill's `progress`, `legendary` | | Left out: the game keeps skill experience for the player alone. |
| `offence.hands[].damage` | number | The weapon's own damage (`TESObjectWEAP::GetAttackDamage`): the game has no inventory figure for anyone but the player, so skill, perks and tempering are not in it. |
| `factions` | | Left out: the player's alone. |
| `spells` | array | What they can cast, in place of the player's factions (their second tab): `{ name, school, tier, cost, perSecond }`, sorted from Novice to Master and by name. Their base's spell list (the NPC record) and the spells given them since (`addedSpells`), each once. `school` is `alteration`, `conjuration`, `destruction`, `illusion` or `restoration` (the spell's skill), or `power` for a power or lesser power. `tier` is `novice`, `apprentice`, `adept`, `expert` or `master` by the least skill the costliest effect asks for (under 25, 50, 75, 100, or 100 and over), `""` for a power. `cost` is the magicka the follower pays (`CalculateMagickaCost`), 0 for a power; `perSecond` is true for a concentration spell, whose cost is a second's. Abilities, diseases, shouts, a spell of no school and anything with no name are left out. |
| `defence.resists[].cap` | number | The player's cap (`fPlayerMaxResistance`), as for the player. |

```json
{"followers":[{"follower":true,"form":667796,"file":"Lodestar/portraits/lydia-389fd227ec349de0.png","name":"Lydia","race":"Nord","raceId":"NordRace","sex":"female","level":14,"beast":"","vitals":[{"id":"health","value":200,"max":200,"base":200,"rate":0.7}],"burden":{"carried":40,"capacity":300},"movement":{"speed":100,"noise":100,"shoutRecovery":100},"defence":{"armor":120,"damageResist":{"value":36.9,"cap":80},"resists":[{"id":"fire","value":0,"cap":85}]},"offence":{"hands":[{"hand":"right","name":"Steel Sword","kind":"sword","damage":8,"speed":1,"reach":1,"stagger":0.75}],"arrow":null,"critChance":0},"skills":[{"id":"one-handed","name":"One-Handed","group":"warrior","level":40,"base":40,"mod":0}],"spells":[{"name":"Healing","school":"restoration","tier":"novice","cost":13,"perSecond":true},{"name":"Battle Cry","school":"power","tier":"","cost":0,"perSecond":false}]}]}
```

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the shell with `show` if the menu is open.

### `menu`: `painted|<open>`

Sent two frames after each `show`, with the `open` of that show. The shell then lets the page be seen.

```text
painted|1
```

### `menu`: `close`

The player pressed cancel on the compass. The plugin closes the engine menu (`TweenMenu::CloseTweenMenu`).

### `menu`: `open|<id>`

The player picked one of the game's four menus. `<id>` is `skills`, `magic`, `items` or `map`. Sent when a
direction is pressed on the compass, or an entry is clicked.

```text
open|skills
```

The page steps aside, and the plugin asks the game's menu as its own movie does: `HighlightMenu(n)`, then
`OpenHighlightedMenu(n)`, with n 1 for skills, 2 for magic, 3 for items, 4 for the map. Leaving the menu that
opens closes the Tab menu too, so the page never comes back from one. Any other id is ignored.

### `menu`: `history`

Sent as the history screen opens. The plugin answers with `update` `{ "history": [...] }`.

### `menu`: `character`

Sent as the Character Sheet opens. The plugin reads the player and answers with `update` `{ "character": {...} }`.
Both of the sheet's tabs (Statistics, Factions) are in the one answer.

### `menu`: `followers`

Sent as Follower Character Sheets opens. The plugin reads everyone following the player and answers with
`update` `{ "followers": [...] }`, both tabs of each (Statistics, Spells) in the one answer.

### `menu`: `racemenu`

The player picked RaceMenu behind the star. The plugin closes the Tab menu (`TweenMenu::CloseTweenMenu`) and,
once it is closed, opens the race menu as the console's `showracemenu` does (a compiled `Script` run on the
player). With RaceMenu installed, Lodestar's character menu (`docs/contracts/racemenu.md`) stands in front of it.
The page steps aside at once.

### `menu`: `cheats|mod` and `cheats|item`

The player picked `Cheat Menu - Mod Search` or `Cheat Menu - Item Search` behind the star. The plugin closes the
Tab menu (`TweenMenu::CloseTweenMenu`) and, once it is closed (the same wait of three seconds at most as for
`racemenu`), opens the Cheat Menu (`docs/contracts/cheats.md`) on Mod Search or on Item Search. The page steps aside at
once. Ignored when Enable Cheats is off.

### `__escapecapture`: `1` or `0`

To the host, not the plugin. `1` while the page is behind the star (its own list, the history):
Escape and the pad's B then come to the page as `back`, and step back one screen. `0` on the compass: Escape
and B end the menu in the host, and the plugin closes the engine menu.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The Tab menu opens. | Sends `show`. If the page has not mounted, the game's own menu opens instead. |
| The player ends the menu from the host (Escape or B on the compass), or a load screen takes the keyboard. | Closes the engine menu. |
| One of the four menus opens above (after `open|`). | The page is already down. It does not come back. |
| No menu opens within two seconds of `open|`. | The page comes back, with a new `show`. |
| A follower joins or leaves. | Nothing to an open page. The next `followers` has them, or not. |
| A notification comes. | Nothing to this page. It is in the history the next time the page asks. |
| The player earns enough for a level. | Nothing to this page. `levelUp` is true in the next `show`. |
| Enable Cheats is switched off. | Nothing to an open page. The two rows are gone on the next show (`state.cheats` is false). |
| The theme changes (in the Journal's Lodestar Settings, or the file). | Core sends `theme` to every page. |
| The surface is switched off with the menu open. | The page goes and the game's own menu comes into view. |

Nothing is sent to the page unasked but `show` and `theme`.

## Notes for phase 2

- **The four menus are not on the stage.** The stand-in notes which one the game would open and closes the
  page. It cannot show the page coming back when no menu opens within two seconds.
- **The texts of `date` and `when` are guessed.** Both come from `Calendar::GetTimeDateString`, with the flag
  set for `date` and clear for `when`. The fixtures take the flag to mean "with the year". That wants a capture.
- **The stand-in's events** (`notification`, `levelReady`) change what the plugin holds and
  send nothing, as in the plugin. The page shows them only when it next asks or is next shown.
- **What the page does on its own.** None of this is the game's, and none of it changes a message:
  - The compass is a rose round the star, with each of the four menus as its painted icon. A menu's key
    stands by its name; a pad has no key there, and a hint for the d-pad in the bar instead.
  - The date and the level are in the bar at the foot, on every screen of the page. How far the next level
    is, is a groove and a whole percentage, rounded down; a level that waits fills it in gold and says
    "Ready". Without `progress` there is the level alone, and without `date` no date.
  - A level is written with its thousands grouped ("65,535").
  - The mouse does all the keys do: a menu, the star, a row of the list, and each hint in the bar.
  - Follower Character Sheets has a row of the followers over the sheet, the one shown lit in gold: up to six
    as cards with their portrait, name and level, more (a framework may give twenty) as their portraits alone,
    with which of how many it is ("3 of 20") beside them, the row keeping the one shown in sight. Left and right
    (the d-pad's, as keys) and a click go from follower to follower, round from the last to the first; up and
    down, Q and E and a tab go between Statistics and Spells, and the tab stays as the follower changes.
  - A follower's medallion holds their portrait, with no way to the next level, no perk points, dragon souls or
    trainings. Under each of their skills is its level out of 100, and their three best skills are lit in gold.
  - Spells is a column for each of the five schools (their painted skill icons, how many), and Powers when they
    have any; in each the spells with their tier and cost ("13 a second" for one held). A long column scrolls
    with the wheel. A school with none says so; with no spells at all the tab says so.
  - The player's medallion holds their portrait inside the ring of the way to the next level; until it is taken,
    the race's icon.
  - With no one following it says so.
  - The history is read, not chosen from: up and down move it 120 units at the UI scale (as its lines are) and run on while held, PageUp and
    PageDown most of a window, and the wheel moves it too. The newest line is the lit one.
  - The page's own words are English: the four menus' names, "Level up", "Level", "Ready", the row of the
    list and what is under it, the count of lines, what an empty screen says, and the hints.
- **What the page does with unkind data** (seen in the `stress` and `empty` scenarios):
  - Markup, `&nbsp;` and `$` tokens are drawn as written in a notification.
  - A long date is cut with an ellipsis in the bar, and never pushes a hint off.
  - A notification's long line goes on to more lines, and a word longer than the line is broken. A line
    with no `when` has none.
  - With no notifications the screen says "No notifications yet.".
