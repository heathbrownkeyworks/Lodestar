# Compass: message contract

The compass is the view `compass`, drawn by the page `web/packages/compass` with the shared component
`web/packages/ui/src/components/Compass.svelte`: the strip along the top of the HUD, what lies each way, and
under it the line of the shout coming back. It is a click-through view on the HUD layer, and not the whole
screen: 840 by 168 units of a 1080-line screen, at the top of the screen and in its middle (at 1920 by 1080:
840 by 168 pixels at 540, 0). The strip's top stands 18 full units down the view when the clock header is
hidden, or 14 down with the Split Wings clock, date and season row above it (`.north` in the page). The
plugin works the pixels out once, from the screen's size, when the surface is first switched on. The page
measures itself against the view: a full unit (`--uf`) is a 168th of the view's height. Where the strip stands
and its length (760 full units, the shout's line 260) are in full units; what is drawn on it (letters, ticks,
icons, the header and the strip's height) is at the UI's scale (`--u`, `theme` below).

Everything the page draws comes from what the game tells its own HUD movie. The plugin reads those calls and
lets them through: `SetCompassAngle`, `SetCompassMarkers` (with the movie's `CompassTargetDataA`),
`SetShoutMeterPercent` and `FlashShoutMeter`. Once the first `SetCompassAngle` has come and the page can
draw, the game's own compass and shout meter (`CompassShoutMeterHolder`) are made clear. If the call never
comes, because another mod draws the compass, the page stays empty, the game's HUD is left alone, and the
log says so once.

The plugin shows the view while the game would draw its compass or its shout meter. It hides the view when
the game is not drawing its HUD, when the HUD is in a mode without a compass (a menu, the map), when the game
shows no compass and the shout is back, and when the surface is switched off.

What each marker is (its name, how far, how high) comes from hooks on the game's HUD marker manager
(`Markers.cpp`, below), which also let a walled city's places in while the player is outside it.

Plugin: `src/surfaces/compass/Compass.cpp`, `Marks.h` for what is sent, `Markers.cpp` for the hooks.
Stand-in: `web/packages/harness/src/menus/compass.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes, with the UI's scale
(`Core::kUiScale`, 0.8): what is drawn (type, icons, a bar's thickness) against where it stands, which keeps
its full size. The page sets it as `--ls-scale` (`shared/tokens.css`).

```json
{"theme":"skyrim","scale":0.8}
```

### `compass`

The whole compass as a JSON object, or an empty text when the plugin hides the view. The plugin looks once a
frame at what the game last said and sends only when it differs from what the page has: every frame while the
player turns, and not at all while he stands still and nothing around him moves. The first five fields are
always present; `still` only while it holds.

| Field | Type | Meaning |
|---|---|---|
| `heading` | number | The way the strip faces, in degrees: 0 north, 90 east. 0 or more and under 360, to a tenth of a degree. The game's `aCompassAngle`. |
| `strip` | boolean | The game shows its compass (`abShowCompass`). `false`: only the shout's line is drawn, and `marks` is empty. |
| `shout` | number | How far the shout has come back: 0 just used, 1 ready. In hundredths. The game's shout meter percent over 100. Always 1 while the HUD's shout cooldown gauge (`shout`, `docs/contracts/hud.md`) is on: it shows the voice instead, and the compass draws no line (`Marks.h` `LeaveVoice`). |
| `flash` | unsigned integer | How many times the game has flashed its shout meter (the player called on a shout that is not back) since the surface was switched on. The page blinks the line when the number changes while the compass is up. Always 0 while the shout cooldown gauge is on. |
| `marks` | array | The markers, in the game's order. 64 at most, the first the game lists. |
| `still` | boolean | Only while the player stands still (below), and then `true`: the page fades the compass away, and brings it back when a message comes without it. |
| `focus` | object | Only while the player faces a marker (below): what the label under the strip says of it. |
| `clock` | object | Only when `strip` is true and the `clock` setting is on: `{ gameTime, date, season, realTime, night }` drawn as Split Wings above the strip (`season` is `"winter"`, `"spring"`, `"summer"` or `"autumn"`). |
| `opacity` | integer, 0 to 100 | Overall compass opacity in percent. Omitted at the default `100`. |

Each marker:

| Field | Type | Meaning |
|---|---|---|
| `bearing` | number | Where it lies, in degrees on the same scale as `heading`, to a tenth. |
| `alpha` | number | How strongly the game draws it: over 0, up to 1, in twentieths. The game fades what is far off. A marker the game has faded right out is not sent. |
| `kind` | string | `quest`; `door` (the door on the way to a quest's target); `player` (the marker the player put on the map); `foe`; `place` (a place the player has found); `undiscovered` (one not found yet); `other` (the plugin could not tell). |
| `type` | integer | Only with `place` and `undiscovered`: the game's map marker type (`RE::MARKER_TYPE`: 1 a city, 2 a town, 4 a cave, 6 a fort, 12 a dragon lair, ...). The page chooses the icon (`web/packages/compass/src/marks.js`). |
| `unknown` | boolean | Only with `undiscovered`, and then `true`, while the setting draws places not yet found as "?". |

The faced marker, `focus`:

| Field | Type | Meaning |
|---|---|---|
| `mark` | integer | Its place in `marks`. |
| `name` | string | A place's or a person's name; for a quest and its door the objective's words or who or where it points to, by the setting. Left out for a place not yet found. |
| `feet` | integer | How far, in feet (128 game units are 6 ft): to 5 under 1,000, to 10 from 1,000. |
| `rise` | integer | How far up (less than 0: down), in feet to 5. Only when it is 30 ft or more either way and the setting is on. |

```json
{"flash":0,"heading":24.0,"marks":[{"alpha":1.0,"bearing":320.0,"kind":"place","type":6},{"alpha":1.0,"bearing":40.0,"kind":"quest"},{"alpha":0.45,"bearing":104.0,"kind":"undiscovered","type":12},{"alpha":1.0,"bearing":30.0,"kind":"foe"}],"shout":0.62,"strip":true}
```

```json
{"flash":0,"focus":{"feet":1240,"mark":0,"name":"Fort Greymoor"},"heading":24.0,"marks":[{"alpha":1.0,"bearing":26.0,"kind":"place","type":6},{"alpha":0.45,"bearing":104.0,"kind":"undiscovered","type":12,"unknown":true}],"shout":1.0,"strip":true}
```

How the page draws a marker: a `quest` and a `door` are lit and larger, and stay at the nearer end of the
strip while they lie outside the 180 degrees it shows; a `foe` is a red stone; a `place` is its icon; an
`undiscovered` place is its icon, faint and unlit; `player` is the custom marker's icon; `other` is a faint
landmark. Places fade out towards the ends of the strip, and one outside it is not drawn.

The view is shown with the message. What was sent last is sent again if the host replaces the page while the
view is shown.

### Standing still

While the player stands still the compass and the crosshair fade away, for a clear screen, and they come
back at the first step or turn of the camera. A Magelight page hears no gameplay input, so the plugin watches
(`src/core/Stillness.h` for the rule, unit tested in `tests/StillnessTests.cpp`; `Stillness.cpp` reads the
game) and adds `"still":true` to the `compass` message and the HUD's `crosshair` (`docs/contracts/hud.md`) while it holds. The field is left out
otherwise, so a message is as it always was while the player moves. The page does the fading; the view stays
up, so nothing else changes.

- **What counts as still.** Once a frame of play the plugin reads where the player stands and the camera's
  rotation in the world (its root node, so a free turn of the third-person camera around a player standing
  still counts as a turn, as does a mouse or right-stick look in first person). The player is still once
  neither has moved for 4 seconds: no more than 8 units from where the stillness began, and the camera no
  more than 1.5 degrees off. It is measured from where the stillness began, so a breath or a sway that comes
  back never ends it, and a slow drift adds up to a step. The first step or turn past that ends it at once.
- **What keeps them up.** The player is never still while in combat, sneaking (the eye is the crosshair then,
  and hiding is standing still), or with a weapon or a spell out (a bow drawn, a spell readied, fists up).
  The 4 seconds start when that ends.
- **What does not.** An active quest marker, a shout coming back, and the crosshair being on something that
  can be used do not keep them up: the prompt's window stays for what the crosshair is on, and the first turn
  brings the compass back with its marker.
- **Paused.** While a menu holds the game still no time is counted, and play goes on from where it was: a
  player who was still is still when the menu closes, unless the camera came back elsewhere. A frame after a
  load screen or a hitch counts for a quarter of a second at most; a load that moved the player is a step.
- **How the page fades.** Out slowly: 1.6 seconds, the compass lifting 10 full units and the crosshair
  shrinking to 70%. Back at once: the opacity in 0.34 seconds (`--ls-t3`) and the compass settling down into
  place, the crosshair springing out to its size, in 0.62 (`--ls-t4`).

The log (debug level, tagged `[stillness]`) says each time the player stands still or moves again.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`. The page sends nothing else.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The player turns. | Sends `compass` with the new `heading` at the next frame, each frame the angle is a tenth of a degree or more from what was sent. |
| The player stands still for 4 seconds, out of combat, not sneaking, nothing drawn. | Sends `compass` with `still` true. |
| The player takes a step or turns the camera, a fight starts, the player crouches or draws a weapon or spell. | Sends `compass` without `still`, at the next frame. |
| A marker comes, goes, or its bearing or fade changes (the player moves, an enemy is seen or lost, a quest is tracked). | Sends `compass` with the new `marks` at the next frame. |
| The player shouts, and the shout comes back. | Sends `compass` with the new `shout`, each hundredth of the way. |
| The player calls on a shout that is not back. | Sends `compass` with `flash` one higher. |
| The game stops showing its compass (`abShowCompass` false). | Sends `compass` with `strip` false and no marks while the shout is coming back; hides the view once it is back. |
| The HUD changes mode (a menu opens, dialogue starts, either ends). | Hides the view in any mode but "All", "Favor", "Swimming", "HorseMode", "WarHorseMode" and "StealthMode", at the next frame; shows the compass again on the way back. |
| The Dialogue Menu or the character's making (RaceSex Menu) is open, whatever the HUD's mode. | Hides the view at the next frame; shows the compass again when it closes. |
| The game stops drawing its HUD (the `tm` command) or draws it again. | Hides the view, or shows the compass again, at the next frame. |
| The game never calls `SetCompassAngle` (another mod draws the compass). | Nothing is sent and the game's HUD is left alone. After 600 frames with the HUD up the log says so, once. |
| The game rebuilds its HUD movie. | Reads the new movie's calls as before, and logs its first calls again. |
| The player switches the surface off. | Hides the view. The game's own compass shows again at the next HUD message. |

Hiding always sends an empty text on `compass`. The plugin plays no sound for this view.

### The marker faced

The page draws a label under the shout's line, under the marker the player faces: its name on one line, cut
short before it leaves the strip, and under it the distance and, when it is worth saying, an arrow up or down
with the height. It fades with the compass while the player stands still. Which marker is faced (`Marks.h`
`Facing`, unit tested in `tests/CompassTests.cpp`): the one nearest the strip's middle within 10 degrees, once it
has been the nearest for 0.07 seconds; it stays faced until it is 35 degrees away or goes, unless another comes
nearer the middle by more than a degree and stays so for 0.07 seconds. A marker is faced only when the hooks
said what it is.

### Settings

The "compass" section, offered on the Compass section of Lodestar Settings:

| Key | Label | Kind | Default | What it does |
|---|---|---|---|---|
| `details` | Show what you face | on/off | on | The label under the strip. |
| `height` | Height arrow | on/off | on | The height in the label. |
| `questLabel` | Quest marker shows | `objective`, `target` | `objective` | A quest's label: the objective's words, or who or where it points to (a door: where it leads). The other when the one asked for is empty. |
| `undiscovered` | Undiscovered places | `shown`, `unknown`, `hidden` | `shown` | Places not yet found: as the game draws them, as "?", or not at all. |
| `foes` | Enemy markers | on/off | on | Enemies on the strip. |
| `inside` | City places from outside | on/off | on | A walled city's places while the player is in the open world it stands in. |
| `clock` | Clock and date | on/off | on | The Split Wings header along the top of the compass: Skyrim season, Tamrielic date, in-game time, and real-world time. |
| `opacity` | Opacity | 0–100% (step 5) | 100 | How solid the compass is drawn. |

Hiding foes and undiscovered places needs no hooks: it works on every runtime. The label and a city's places
need them.

## What the plugin reads, and what is believed of it

None of this has been seen running. The log (debug level, tagged `[compass]`) records what the game sends:
the first `SetCompassAngle` and `SetShoutMeterPercent` of each HUD movie, the marker frame numbers of each
movie, and every ten seconds the first eight markers as the game left them.

- `SetCompassAngle(aPlayerAngle, aCompassAngle, abShowCompass)`: degrees. The movie places its strip by the
  compass angle and its markers about the player angle. The page has one angle, so a marker's `bearing` is
  its heading less the player angle plus the compass angle: the same place on the strip. While the two
  angles agree that is the marker's heading as the game gave it.
- `SetCompassMarkers()`: the movie's `CompassTargetDataA` holds four numbers for each marker: heading, alpha
  (0 to 100), the frame of its icon, scale (percent). The scale is not sent: the page sizes a marker by its
  kind.
- The frame of each special kind is read from members of the HUD movie: `CompassMarkerQuest`,
  `CompassMarkerQuestDoor`, `CompassMarkerPlayerSet`, `CompassMarkerEnemy`, `CompassMarkerLocations`,
  `CompassMarkerUndiscovered`. A frame that is none of the first four belongs to the run of places that
  starts nearest below it, and its `type` is the frame less that run's first frame. A movie that names none
  of them gives every marker the kind `other`.
- `SetShoutMeterPercent(aPercent, abForce)`: 0 to 100, 100 when the shout is ready.

## The hooks, and what is believed of them

`Markers.cpp`, from Compass Navigation Overhaul's facts (MIT; `docs/design/14-compass-hooks.md` says where each
comes from). None of this has been seen running.

- **Where.** Skyrim AE 1.6.1130 to 1.6.1170 only. The calls to `HUDMarkerManager::AddMarker` (AE 51728) from the
  quests' update (51691 + 0x180, a branch to a stub that hands on the quest target the game holds in rbx), the
  places' update (51744 + 0x473), the HUD's messages for enemies (51612 + 0x1735) and the compass's update for the
  custom marker (51668 + 0xAE); and the places' update's two calls to `GetWorldspace` (51744 + 0x13C, + 0x24B).
- **Checked first.** Each call must be a call (`E8`) to `AddMarker`, the two worldspace calls to one function, and
  Compass Navigation Overhaul must not be loaded. If any is not so, nothing is patched, the log says which, and the
  compass works as before with no label and no city places.
- **Pairing.** The game fills one slot of its marker manager for each marker and gives the movie the slots in
  order. Each detail is kept against the slot the marker took (the manager's count before and after the add); a
  marker the game already had takes no slot. The movie's `CompassTargetDataA` and the details are paired by place
  only when their counts agree.
- **A walled city's places.** While the player is in a worldspace with no parent, a map marker of a worldspace
  whose parent it is (Whiterun in Tamriel) is answered as the player's, so the game adds it like any place; it is
  held to the game's radius, measured with each worldspace's map offset.
- **Names.** A place: its map marker's name. Someone: their display name. The custom marker: "Custom marker". A
  quest: the objective whose targets hold the quest target, its words filled as the tracker fills them
  (`core/QuestWords.h`); who or where: the target's name, or for a door the cell beyond it.
- **Distance and height** are from the player to the marker's reference, each placed on its worldspace's map.

The log (debug level) samples the pairing every ten seconds, with the sample of the markers:
`[compass] N markers, M details, as [movie hook]: [quest quest] [place place] ...`. A pair that differs means the
pairing is wrong.

## Notes for phase 2

- **The stand-in's events are followed by a frame at once.** The plugin sends at the game's next frame.
- **The stand-in's frame numbers are invented** (quest 1, quest door 2, the player's 3, enemy 4, places from
  5, undiscovered from 70), and so is every angle and marker.
- **The view's size is fixed when the surface is first switched on.** A game whose resolution changes after
  that keeps the old view until the game is started again. The stand-in works its view out when the stage
  loads.
- **Without the HUD hook (VR)** the surface cannot be switched on.
- **What the page does with unkind data** (the `stress` scenario): markers on one bearing lie over each
  other, a quest on top, then a foe, then a place; a type with no icon of its own is drawn as a landmark.
