# Active effects: message contract

The active effects are the view `effects`, drawn by the page `web/packages/effects`: the timed magic effects
on the player, each with the time it has left, and above them the survival needs that hold the player back and
any disease they have (see "Survival rows"). It is a fullscreen, click-through view on the HUD layer. The
page draws them down from the upper right corner, 56 full units in and 56 down (a unit is a 1080th of the screen's height; the rows themselves are
drawn at the UI scale), each as the shared `Effect`: the
name, the time left, a line that runs down with it, and a painted icon in a ring. The plugin shows the view while it has at least one effect to draw. It hides the view when it has none, when the
game is not drawing its HUD, when the HUD is in a mode the game draws no meters in (a menu, dialogue, the
map), and when the surface is switched off.

Plugin: `src/surfaces/effects/Effects.cpp`, with the survival rows in `Survival.cpp` and the rules and known
spells in `SurvivalRules.cpp`.
Stand-in: `web/packages/harness/src/menus/effects.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `effects`

The whole list, as a JSON array, or an empty text when the plugin hides the view. The plugin reads the
player's effects once a second and sends the list only when it differs from what it sent last: about once a
second while a time is running, and not at all while the game is paused. The page keeps no clock of its own.

The array is never empty (an empty list hides the view). It has 6 rows at most, so the column stays clear of the quest tracker under it: the survival rows first, then the timed ones, the soonest to end first.
A timed row:

| Field | Type | Meaning |
|---|---|---|
| `id` | unsigned integer | The effect's own number in the game, the same for as long as the effect lasts. |
| `name` | string | The effect's name, or the name of the spell or potion that cast it when the effect has none. Never empty. |
| `left` | integer | Seconds left, rounded up. 1 or more. |
| `total` | integer | The effect's whole time in seconds, rounded up. |
| `harm` | boolean | The effect is a harmful one. |
| `from` | integer | What cast it: the spell type of its spell, potion or poison, the game's own number (`MagicSystem::SpellType`: 0 a spell, 1 a disease, 5 a poison, 7 a potion). -1 when the effect has no spell. |
| `arch` | integer | The effect's archetype, the game's own number (`EffectArchetypes::ArchetypeID`). -1 when it has none. |
| `resist` | integer | The actor value that resists it (`ActorValue`). -1 when none. |
| `av` | integer | The actor value it works on (`ActorValue`). -1 when none. |
| `school` | integer | The skill it belongs to, a school of magic for a spell (`ActorValue`). -1 when none. |

```json
[{"arch":0,"av":24,"from":5,"harm":true,"id":4101,"left":7,"name":"Lingering Damage Health","resist":40,"school":-1,"total":10},{"arch":34,"av":39,"from":0,"harm":false,"id":4102,"left":19,"name":"Oakflesh","resist":-1,"school":18,"total":60}]
```

The last five are for the icon and nothing else. None of them depends on the game's language. The page
picks the icon in `web/packages/effects/src/art.js`, and the first of these that names one decides:

1. `from` 1 is `disease`, 5 is `poison`.
2. `arch`: a summoned or bound thing or a raised body `summon`; invisibility, night eye, detect life `eye`;
   a light `torch`; beast form `werewolf`; vampire lord `vampire`; slow time `wait`.
3. `resist`, then `av`, then `school`, each read the same way: health and its regeneration `health`, magicka
   `magicka`, stamina `stamina`, carry weight `carry`, the damage values `damage`, armour and the magic and
   ward values `ward`, the resistances to fire, frost, shock, poison and disease by their own icons, and any
   of the eighteen skills, its modifier, its rate of advance or its power by that skill's icon.
4. Otherwise `debuff` for a harmful effect and `buff` for any other.

### Survival rows

A survival row is a constant effect on the player (an ability or a disease, no time) that
the game shows in its own interface (not hide-in-UI) and calls harmful (detrimental), one row for each spell
however many of its effects show. That rule lets each mod's own data say what is bad: a stage a mod calls good
or neutral (Well Fed, Quenched, Clean, Starfrost's hidden "Neutral State") is never drawn. It is one of:

- a spell in the plugin's table of known survival spells (`SurvivalRules.cpp`), drawn only while Survival Mode's
  own switch (CC `Survival_ModeEnabled`, `ccQDRSSE001-SurvivalMode.esl` 0x826) is 1 or more: CC Survival Mode's
  hunger, cold and fatigue stages, freezing water and afflictions (with SMI's and Starfrost's records over
  them), Starfrost's own hunger, Tears of Kyne's thirst, Bathing in Skyrim's dirt, Stress and Fear's combat
  stress and phobias. A mod that is not loaded is skipped.
- any spell of the disease type, from any mod, whatever Survival Mode says.

The setting `survival` (default true, "Survival needs and diseases") off sends no survival row at all.

| Field | Type | Meaning |
|---|---|---|
| `id` | unsigned integer | The spell's FormID. |
| `name` | string | The spell's name (the stage: "Hungry", "Thirst: Parched"), or its effect's when it has none. Never empty. |
| `need` | string | `hunger`, `cold`, `water` (freezing water), `fatigue`, `thirst`, `dirt`, `stress`, `fear`, `affliction` or `disease`. |
| `stage` | integer | How bad it is, 5 the worst of its ladder (6 for freezing water); 0 for an affliction, disease or phobia. |
| `part` | number | How far the need has gone from the start of its stage toward the next, in hundredths, 0 to 1; -1 when the need keeps no value Lodestar can read (thirst, Starfrost's hunger, a disease, cold and fatigue without SMI). |
| `warming` | true | Only on a `cold` row, while the cold value last fell (a fire, a warm room). Left out otherwise. |

```json
[{"id":4261419009,"name":"Thirst: Parched","need":"thirst","part":-1.0,"stage":4},{"id":83888257,"name":"Hungry","need":"hunger","part":0.4,"stage":3}]
```

The order: the needs worst stage first (hunger, cold, freezing water, fatigue, thirst, dirt, stress for the same
stage), then afflictions, diseases and phobias; then the timed rows. The bars read these globals: hunger CC's
value and stages (0x81A, 0x806 and 0x802 to 0x805, most 0x80C); cold and fatigue CC's values and maxima with SMI's
stages (`SurvivalModeImproved.esp` 0xD20 to 0xD24, 0xA17 to 0xA1B); dirt Bathing in Skyrim's 0xDA8 and tiers;
stress Stress and Fear's 0x801 against 25, 45, 65 and 85 of 100.

The page draws a survival row as the shared `Effect` in ruby: the stage's name without its need's word in front
("Parched"), the need's word where a timed row has its time ("Thirst", or "Warming up" in gold), the line grown to
`part` (none at -1), and the need's icon (`web/packages/effects/src/survival.js`). A ladder's row keeps its place
through its stages; when its stage rises its setting flares red once.

### Times

The page writes a time as minutes and seconds ("2:32"), and with its hours from an hour up ("7:40:00").

What is left out of the timed rows before the list is cut to 6: an effect with no time (an ability, a standing stone), one
that is over, switched off or dispelled, one the game hides from its interface, one with no name of its own
or of its spell, and, unless the setting `showBelow` is 0, one with more than `showBelow` seconds left.

The view is shown with the message. What was sent last is sent again if the host replaces the page while the
view is shown. Bytes that are not valid UTF-8 are replaced.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`. The page sends nothing else.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| A second passes while a timed effect runs. | Sends the list with the new times, at its next read. |
| The player gains an effect (a potion, a spell, a poison). | Sends the list with it, at its next read, if the effect is one that is drawn. |
| An effect runs out or is dispelled. | Sends the list without it, or hides the view if it was the last. |
| The game is paused. | Nothing: the list does not change. |
| The HUD changes mode (a menu opens, dialogue starts, either ends). | Reads again at once. Hides the view in any mode but "All", "StealthMode", "Favor", "Swimming", "HorseMode" and "WarHorseMode"; shows the list again on the way back. |
| The game stops drawing its HUD (the `tm` command) or draws it again. | Hides the view, or shows the list again, at its next read. |
| The player changes `showBelow` (0 to 3600 seconds, default 180; 0 draws an effect for its whole time). | Reads again at once with the new value. |
| A survival mod changes a stage, or the player catches or is cured of a disease. | Sends the list with the new survival rows, at its next read. |
| Survival Mode is switched off or on. | Sends the list without the needs (a disease stays), or with them, at its next read. |
| The player changes `survival`. | Reads again at once: no survival row while it is off. |
| The player switches the surface off. | Hides the view. |

Hiding always sends an empty text on `effects`. The plugin plays no sound for this view. `showBelow` is the
plugin's own: the page is not sent it.

## Notes for phase 2

- **The survival rows are not seen in game yet.** The FormIDs were read from the plugins of Nordic Souls (CC
  Survival Mode, SMI, Starfrost) and Lumina (Tears of Kyne, Bathing in Skyrim, Stress and Fear) on 2026-12-02;
  the harmful and hide-in-UI flags that decide what shows are each mod's. The plugin logs how many known spells
  it found at the first read (`[effects] survival: ...`).
- **Warming is the cold value falling**, not a test for a fire: SMI's own near-heat check is inside its DLL. It
  holds between SMI's updates and turns at the next one after the player walks away.
- **Oregon's symptom abilities** ("Dysentery Symptoms (Mild)") are not in the table: its diseases show as
  diseases, its symptoms do not.

- **The stand-in's events read at once.** The plugin reads once a second and after a HUD mode change. The
  stand-in's events (an effect added, one running out, the HUD going off) send the new list straight away
  instead of up to a second later.
- **Time in the stand-in.** A second of the stand-in's clock is a second of game time unless the game is
  paused. The game's own time scale (slow time, waiting) is not imitated.
- **HUD modes are from one play session's log** (`src/core/HudModes.h`), not from the game's code. The
  stand-in's menu and dialogue events use "TweenMode" and "DialogueMode"; which mode each of the game's menus
  enters wants a capture.
- **Rows with the same time left.** The plugin's sort does not keep the game's order among them, so two such
  rows may swap from one message to the next. The stand-in keeps the order.
- **Without the HUD hook (VR)** the plugin cannot follow the HUD's modes and the list stays up through them.
  The stand-in does not imitate that.
- **The effects are invented**: names, times, which are harmful, and the five numbers each has for its icon.
- **The icon's numbers are not seen in the game.** The plugin reads them from the effect's base effect and
  from the spell that cast it, as CommonLib names those members; the page's tables are the same headers'
  numbers. Whether the game fills them as the names say (a potion of fire resistance working on the fire
  resistance value, a poison's spell being of the poison type) wants a capture. The plugin logs every list
  at debug (`[effects] up: ...`). A number the page has no icon for costs nothing: the effect is drawn as a
  buff or a debuff.
- **What has no icon of its own.** A blessing, a standing stone's gift and Well Rested are told apart from
  other spells only by their names, which are the language's, so they are drawn as buffs although there are
  painted icons for a blessing and for rest.
- **What the page does with unkind lists** (seen in the `stress` and `always` scenarios): three days less an
  hour is "71:00:00"; a name longer than 380 full units is cut with an ellipsis; markup in a name is drawn as
  written.
