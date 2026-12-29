# Nameplates: message contract

The nameplates are the view `nameplates`, drawn by the page `web/packages/nameplates`: a small plate over
the head of every enemy, of anyone fighting, and of whoever the crosshair is on, with a name, a level and a
health bar. It is a fullscreen, click-through view on the HUD layer. The plugin shows the view while it has
at least one plate to draw. It hides the view when it has none, when the game is not drawing its HUD, when
the HUD is in a mode the game draws no meters in (a menu, dialogue, the map), while a menu pauses the game,
and when the surface is switched off.

Plugin: `src/surfaces/nameplates/Nameplates.cpp`, with the choosing and the placing in `Plates.h`
(unit tests: `tests/NameplatesTests.cpp`).
Stand-in: `web/packages/harness/src/menus/nameplates.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes, with the UI's scale
(`Core::kUiScale`, 0.8): what is drawn (type, icons, a bar's thickness) against where it stands, which keeps
its full size. The page sets it as `--ls-scale` (`shared/tokens.css`).

```json
{"theme":"skyrim","scale":0.8}
```

### `plates`

Every plate, as a JSON array, or an empty text when the plugin hides the view. The plugin places the plates
once a frame and sends them only when the text differs from what it sent last: one message a frame while
anything moves or changes, and none while everything stands still. A message is the whole state: the page
needs no message before it.

The array is never empty (no plate hides the view). It has 12 plates at most, in the order of their ids, so
the order says nothing about who is nearer. Each plate:

| Field | Type | Meaning |
|---|---|---|
| `i` | unsigned integer | The actor's id (the form id of its reference): the same for as long as the actor is there. The page keeps a plate's element by it. |
| `x` | number | Where the plate's point is, across: a share of the page's width from its left edge. Four places after the point. Can be a little under 0 or over 1 (to -0.08 and 1.08): the point is off the screen and part of the plate still shows. |
| `y` | number | The same, down: a share of the page's height from its **top** edge. 0 to 1.08. |
| `s` | number | The plate's size: 1 is its own size, 0.6 the least (far off), 1.15 the most (near). Three places. |
| `h` | number | Health, 0 to 1: the share of the most the actor can have now. Three places. |
| `t` | string | `"foe"` (someone who will attack the player: hostile to them, angry with them, or fighting them or one of their own) or `"friend"` (anyone else, and always one of the player's own). |
| `n` | string | The actor's name. Can be empty. Left out of a far plate. |
| `l` | integer | The actor's level. Left out of a far plate. |
| `a` | 1 | The crosshair is on this actor. Left out otherwise. At most one plate has it. |
| `f` | 1 | The plate is far off (more than 2000 units from the camera) and not aimed at: the bar alone. Left out otherwise. |

The plate's point is just over the actor's head. The page stands the plate on it: the middle of the plate's
foot is at the point, and the plate grows and shrinks about it.

```json
[{"h":0.773,"i":4101,"l":9,"n":"Bandit Outlaw","s":0.92,"t":"foe","x":0.31,"y":0.42},{"a":1,"h":0.48,"i":4102,"l":24,"n":"Bandit Chief","s":1.15,"t":"foe","x":0.5,"y":0.34},{"f":1,"h":0.632,"i":4104,"s":0.646,"t":"foe","x":0.76,"y":0.4}]
```

The view is shown with the message. What was sent last is sent again if the host replaces the page while the
view is shown. Bytes that are not valid UTF-8 are replaced.

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`. The page sends nothing else.

## Who has a plate

Chosen again every 150 ms, and at once when the crosshair moves to someone else. From the actors the game is
running in full (those in the loaded cells round the player), one is followed when it is alive, has its 3D
loaded, is not the player, is within 4000 units of the player, and will attack the player (a foe, `t` above), or in combat
with anyone, or under the crosshair. So a friend or a bystander has a plate only while aimed at or while
fighting. The aimed one first and then the nearest are followed, 32 at most.

Each frame, of those followed, a plate is left out when:

- the actor has died or lost its 3D since the choosing;
- its point is behind the camera, more than 0.08 of the screen past a side or the foot, or above the top;
- the game says the player cannot see the actor (only while the setting `walls` is on). The game is asked
  about two actors a frame, in turn, the one asked about longest ago first. An actor not asked about yet
  has no plate; one that was seen loses its plate after two answers of "not seen" in a row, and has it back
  at the first "seen". Whoever the crosshair is on is never asked about.

If more than 12 are left, the aimed one and the 11 nearest to the camera are sent.

The size falls with the cube root of the distance from the camera: 1 at 700 units, 0.79 at 1400, 0.6 from
3240 on, 1.15 nearer than 460.

## Game events

| What happens in the game | What the plugin does |
|---|---|
| An actor or the camera moves. | Sends every plate with the new places, that frame. |
| An actor is hit or healed. | Sends every plate with the new `h`, that frame. |
| An actor dies or is unloaded. | Sends the plates without it that frame, or hides the view if it was the last. |
| The crosshair moves on to someone else, or to nobody. | Chooses again at once: the new one has a plate with `a`, the old one keeps a plate only if hostile or fighting. |
| An actor turns hostile, starts or stops fighting, comes within reach or leaves it. | Follows it or lets it go at the next choosing, within 150 ms. |
| An actor goes behind a wall, or comes out. | Leaves its plate out after two looks, a few frames on; sends it again at the first look that sees it. |
| The HUD changes mode (a menu opens, dialogue starts, either ends). | Hides the view at the next frame in any mode but "All", "StealthMode", "Favor", "Swimming", "HorseMode" and "WarHorseMode"; shows the plates again on the way back. |
| A menu pauses the game. | Hides the view. Shows the plates again when the game goes on. |
| The game stops drawing its HUD (the `tm` command) or draws it again. | Hides the view, or shows the plates again, at the next frame. |
| The player changes `mode` ("Show bars", default `"default"`), `followers` ("Show followers", default on), or `walls` ("Hide behind walls", default on). | Re-evaluates tracked actors at the next frame: `"default"` (Combat & aimed) shows enemies in combat and allies/neutrals in combat or aimed; `"always"` shows every nearby living actor; `"combat"` shows only actors in combat; `"hostile"` shows only hostile enemies in combat. Turning `followers` off hides follower plates in all modes. |
| The player switches the surface off. | Hides the view. |

Hiding always sends an empty text on `plates`. The plugin plays no sound for this view. `mode`, `followers` and `walls` are the plugin's own: the page is not sent them.

## What the page does

- Keeps one element for each `i` for as long as plates with it come, and moves it with `transform` alone, to
  `x` and `y` of its own box, measured when it mounts and when the window is resized. There is no transition
  on the place: a plate stands where the last message put it.
- Fades a plate in over 0.15 s when its id first comes, and out over 0.15 s when a message comes without it;
  the element is taken out once it has faded. On an empty text every plate goes at once.
- Lays the nearer (larger) plate over the farther, and the aimed one over all.
- Draws a plate at the UI's scale (`--u`, from `theme`): a whole plate is 176 units wide at it, the bar
  alone 96, before the size sent.
- Draws the plate flat (the shared `Gauge`, as the HUD's bars): the name in small spaced capitals with the
  level after it and a small stone in the tone before it, a thin bar of health (red for a foe, green for
  anyone else). The health that was just lost stays as a pale tan trail for a moment: the bar works that out
  from one message to the next.

## Notes for phase 2

- **Nothing here has run in the game.** What the plugin believes of the game without having seen it is
  marked in `Nameplates.cpp`, each with the line in the log that settles it: where the crosshair's actor is
  kept, that the looking-at point of an actor is its head, which way the camera's screen function counts,
  how the most health is worked out, and what the game's line-of-sight test says for the player.
- **A frame late.** The plugin places the plates where the game polls its input, before the game moves the
  actors and the camera for that frame, and the host draws the page after that. A plate is a frame or two
  behind its actor when the camera turns fast. The page adds no smoothing: that would add more.
- **No effect icons.** The shared `Nameplate` can draw them; the plugin does not send them yet.
- **Plates on top of each other are not moved apart.** Two actors behind one another have their plates on
  one spot (the `overlap` scenario).
- **The stand-in's frames.** A frame of the stand-in is a sixtieth of a second and the choosing comes every
  ninth frame; the plugin's choosing goes by the clock. The stand-in's world moves only in the `moving`
  scenario and after the `move` event, for a set time, so the harness's log does not grow for ever.
- **Where the camera puts a point** is given in the fixture (`screen`, y from the bottom, as the game's
  function is believed to give it), not worked out from a world: the stand-in has no camera.
- **Without the HUD hook (VR)** the plugin cannot follow the HUD's modes and the plates stay up through
  them. The stand-in does not imitate that.
- **The actors are invented**: names, levels, health, places.
- **What the page does with unkind plates** (seen in the `stress`, `longName` and `health` scenarios): a
  name longer than 250 units is cut with an ellipsis; markup in a name is drawn as written; an actor with no
  name has its level and its bar; health past either end of the bar is drawn at that end.
