# Map overlay: message contract

The map overlay is the view `map`, drawn by the page `web/packages/map`: the bar along the bottom of the map,
with the name of the map that is up, the date and the key hints. The map itself, the box that describes a marker and the local map
stay the game's own, and so do the mouse and the keys. The world map's markers stay the
movie's too, but the plugin paints each with Lodestar's icon inside the movie (see "The world map's markers"
below): no message goes to the page for them. The location search is Lodestar's while the movie is in it, on a
second view of the same page that takes the keys and the mouse (see "The location search" below). The view is fullscreen and
click-through, on the HUD layer. The plugin shows it as the map opens, once it has made the bar of the game's
own map movie unseen. It hides it as the map closes, while the movie hides its own bar (the Journal is over
the map), and when the surface is switched off.

Plugin: `src/surfaces/map/Map.cpp`, and `Finder.cpp` and `Places.h` for the location search.
Stand-in: `web/packages/harness/src/menus/map.js`.

Every message is text. A channel name goes one way only.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim"}
```

### `map`

What the game's bar would show now, as JSON, or an empty text when the plugin hides the view. Sent as the map
opens, and again after the game tells the map's movie something (`SetDateString`, `ShowJournal`,
`SetPlatform`, `setState`; in the game's own movie `LocalMap.Show` in place of `setState`) or Lodestar's location
search comes or goes, if the bar differs from what was sent last. All six fields are always present.

Two map movies are known: SkyUI's and the movies made from it (Untarnished UI, Dear Diary), and the game's own
(`Interface/map.swf` in `Skyrim - Interface.bsa`), which a game without SkyUI or a reskin of it has. The paths
below are SkyUI's, then the game's own.

| Field | Type | Meaning |
|---|---|---|
| `date` | string | The date and time, as the game wrote it in the movie's bar (`_root.bottomBar.DateText.text`; `_root.Bottom.DateText.text`). |
| `mode` | integer | 0 the world map, 1 the local map, 2 the location search (`_root.localMapFader.MapClip._state`; in the game's own, 1 while `_root.Bottom.RightButton` is hidden, else 0: it has no search). |
| `pad` | boolean | A pad is in use (`_root.WorldMap._platform`; `_root.WorldMap.iPlatform`: not 0). |
| `search` | boolean | Lodestar's location search is up in place of the movie's: the keys are its own, and the bar's hints are for them. False in the movie's own search. |
| `find` | boolean | The map has a location search, opened with F. False in the game's own movie, which has none: the page leaves out the Find location hint. |
| `keys` | object | The keyboard keys the player has bound, each an array of key names as a page names them (`"KeyL"`, `"BracketLeft"`), empty when the action has no usable key. |
| `keys.localMap` | array of strings | Local map and back, in the map's own controls. |
| `keys.playerPosition` | array of strings | Centre on the player, in the map's own controls. |
| `keys.journal` | array of strings | The Journal, in the gameplay controls. |

```json
{"date":"Fredas, 8:17 PM, 21st of Last Seed, 4E 201","find":true,"keys":{"journal":["KeyJ"],"localMap":["KeyL"],"playerPosition":["KeyE"]},"mode":0,"pad":false,"search":false}
```

The view is shown with the message. What was sent last is sent again if the host replaces the page while the
view is shown. Bytes that are not valid UTF-8 are replaced.

## Page to game

### `core`: `ready`

Sent once the page can draw, by each of the two views. Core answers with `theme`. The bar's view sends nothing
else: it takes no input. What the search's view sends is under "The location search".

## Game events

| What happens in the game | What the plugin does |
|---|---|
| The map opens. | Makes the movie's bar unseen (`_alpha` 0) and puts its buttons out of the mouse's reach, then sends `map`. If the page is not ready or the movie is not one it knows, it leaves the game's bar as it is and sends nothing. |
| The map closes. | Hides the view. |
| The player goes to the local map, back to the world map, or into the location search. | Sends `map` with the new `mode`. |
| The player takes up a pad, or goes back to keyboard and mouse. | Sends `map` with the new `pad`. |
| The game sets the date again. | Sends `map` with the new `date`. |
| The Journal opens over the map (the movie hides its own bar). | Hides the view. |
| The Journal closes. | Sends `map` again. |
| The player switches the surface off with the map open. | Puts the game's bar back in view and hides the view. |
| The player switches the surface on with the map open. | Nothing: the bar is taken as the map next opens. |

Hiding always sends an empty text on `map`. The plugin plays no sound for this view. Moving and zooming the
map send nothing.

## The world map's markers

Painted by the plugin inside the map's movie, not drawn by the page, so that they keep the movie's own sizes,
its scaling with the zoom, its hover and its layering. Believed, not seen: the names are SkyUI's
(`src/MapMenu/Map/MapMenu.as`, `MapMarker.as`); the movie Lodestar was tested with has its marker clips under
`_root.MarkerClips`.

The game's own movie (read from its bytecode, not yet seen in game) makes its markers into the same
`_root.MarkerClips.Marker<i>`, from the same `MarkerData` (a name, a type and whether it is undiscovered, in
threes), numbering the types as SkyUI's does (`Map.MapMarker.IconTypes`). It keeps neither the type nor whether
it is undiscovered on the marker, and makes each type from a symbol of its own whose picture is `IconClip`
(`Icon` for the player's marker), with `UndiscoveredIcon` put in `IconClip` for a place not found yet. So the
plugin stamps each of its markers, as it is made, with the `markerType` and `isUndiscovered` SkyUI's keeps
(the type from `_root.WorldMap.MarkerData`, only while the data's name for it is the marker's own label), puts
its `lodestar` clip in the marker itself, and hides `IconClip` (or `Icon`) in place of `iconHolder.icon`.
Everything below then holds for both movies.

| What happens in the game | What the plugin does |
|---|---|
| The game starts and the surface is switched on. | Hooks the map menu's `AdvanceMovie` (`MapMenu` vtable slot 5), once. The movie's own functions are left as they are: standing in for `SetNumMarkers` and `RefreshMarkers` made the movie lose its markers. Not on VR. |
| The movie makes a new set of markers (`SetNumMarkers` makes `_root.MarkerClips` anew). | Marks the new container (`lodestarSet`) and forgets which are painted. |
| Every frame after the movie's own (`AdvanceMovie`). | Paints each marker the movie has set up that is not painted yet, shown or not, so that the movie's icon is never seen (set up: `configUI` has put its `icon` on the marker's `iconFrame` and sized it): in `_root.MarkerClips.Marker<i>.IconClip.iconHolder` it makes a clip `lodestar` holding the icon for the marker's `markerType` (`src/surfaces/map/MarkerArt.h`), loaded from `Lodestar/markers/<icon>.dds` (Data/Interface), placed and sized to the bounds of the movie's `icon`, which it hides. A place not found yet (`isUndiscovered`) is drawn at 55% alpha. The quests' targets and the player, whose clips the movie may make anew as they blink, are painted again if their `lodestar` clip is gone. |
| The map closes, or the surface is switched off with it open. | Removes each `lodestar` clip and shows the movie's `icon` again. |

The icon files are cut by `tools/icons/dds.py` from the masters, at 128 pixels, as DXT5 `.dds` with every
mip level: the game draws a marker at about a quarter of the file's size, and a file with one level loaded but
drew nothing. The local map's
markers (`_root.localMapFader.MapClip.MarkerClips`) are left as the movie draws them.

## The found place's glow

A place found on the world map glows until the map moves or closes: one the player picks in Lodestar's location
search, or a quest's target the Journal's Show on map opens the map on (`docs/contracts/journal.md`,
`quests|map`). Drawn by the plugin inside the movie (`src/surfaces/map/Glow.cpp`), not by the page: no message
goes to the page for it. It is a clip of its own, `_root.lodestarFound`, at the first free depth under
`_root.MarkerClips`, so every marker is drawn over it, and it is put on the marker's icon every frame. It is not
inside the marker: the movie makes a quest target's icon clip anew as it blinks, and every marker anew as it
leaves its search, and either took a glow inside the marker away (the search's glow was first there and never
lit; seen 2026-11-29).

| What happens in the game | What the plugin does |
|---|---|
| The search picks a place (`pick\|<index>`) and the movie takes it. | Chooses marker `<index>`, by its `markerType` and name. A glow still on the map goes at once. |
| The Journal's Show on map, before the map opens. | Looks, at most every quarter second for up to 8 s, once the map's camera (`MapMenu` camera root) has stood still a quarter second (after moving, or 0.6 s on), among the quests' targets (`markerType` 62 to 64) for the one nearest the middle of the screen (`GetVisibleFrameRect`), within 30% of the screen's height of it. The one nearest two looks running, standing still, is chosen. None: no glow. A glow still on the map goes at once. |
| Every frame after the movie's own (`AdvanceMovie`), with a marker chosen. | Reads the marker's `_x` and `_y`, and its icon's bounds in `_root` (Lodestar's `lodestar` clip, or the movie's `icon` where Lodestar did not paint it). Once the marker has stood still for a quarter second after moving (or, if it never moved, 0.6 s after it was chosen: the camera was there already; or 4 s after at the latest), makes the glow, centred on the icon and out of the mouse's reach (`hitTestDisable`): a halo, two ripples and a star, each loaded from `Lodestar/map/found-<part>.dds` (Data/Interface). They light up over 0.7 s: the halo rises and falls, the ripples go out from the place one after another, the star turns slowly. |
| The marker moves more than 4 of the movie's units from where it came to rest: the player moved the map. | The glow fades as it grows a little, over 0.45 s, and its clip is removed. Nothing brings it back. One exception: a glow lit before the marker ever moved that moves within 1.5 s was the camera setting out late, so the clip is removed and the plugin waits for the marker to come to rest again. |
| The movie makes a new set of markers (it does as it goes back from its search to the world map, and again a second later, a few markers a frame), or the marker is not there. | The chosen marker is looked for again by its type and name (its `_label`, without the spaces round it): at its number, or among the whole set at most every quarter second. A glow not lit yet waits up to 6 s for it; a lit one stays where it was meanwhile, and goes if the marker is not back in 6 s. While a quest target's icon is being made anew as it blinks, the glow stays where the icon was last. |
| The map closes, or the surface is switched off with it open. | Removes the glow's clip if the movie is still there, and forgets it: the map opens next without it. |

The pictures are painted by `tools/icons/glow.py` at 256 pixels, as DXT5 `.dds` with every mip level, in the
theme's silver with the markers' dark contour so that they read on a paper map as on the game's own. Their
sizes are set from the side of the marker's icon. A pick in the movie's own search, which stays when
Lodestar's cannot come up, and the game's own Journal's Show on map do not glow. Show on map is believed, not
seen: that the camera comes to rest with the target near the middle is to be checked in the game.

## The location search

The movie's own search (SkyUI's `Map.LocationFinder`, opened with F or the bar's Find Location) is replaced,
while the movie is in it, by Lodestar's: a second view of the page `web/packages/map`, named `mapfind`, on the
panel layer, fullscreen and not click-through, which asks the host for the keys and the mouse (UI mode) while
it is up and has the pad typed as keys (the d-pad and left stick the arrows, A Enter, B Escape). What the
player does there is carried out by the movie's own functions, so the game does what its own search would.
The page draws the search from `Finder.svelte`; the bar's view never hears `places`, and the search's never
hears `map`. Believed, not seen: the names are SkyUI's (`src/MapMenu/Map/LocationFinder.as`, `MapMenu.as`,
`LocalMap.as`).

### Game to page: `places`

The places the movie's search lists, as JSON, each time Lodestar's search comes up and again while the movie
is still making its markers; an empty text when the plugin takes the search down.

The channel is not `find`: the host calls `window[channel](text)` when the page's window has a function by
that name, and hands the text to the page's listeners only when it has none. On `find` WebKit's own
`window.find` ran in the game, the page never heard the places, and the search never came up.

| Field | Type | Meaning |
|---|---|---|
| `places` | array | The places, in order of their names whatever the case (as the movie's own list), two of one name by `index`. |
| `places[].index` | integer | The marker's number in the movie (`_root.MarkerClips.Marker<index>`), and what a pick names. |
| `places[].name` | string | Its `_label`, without the spaces round it. Never empty. |
| `places[].type` | integer | Its `markerType`, 1 to 59 (the places' icons, `@lodestar/ui/places`). |
| `places[].found` | boolean | False for a place seen but not yet discovered (`isUndiscovered`). |
| `loading` | boolean | The movie is still making its markers (its search's `loadIcon` is shown): more places may come. |

```json
{"loading":false,"places":[{"found":true,"index":3,"name":"Bleak Falls Barrow","type":7},{"found":false,"index":36,"name":"Ustengrav","type":7}]}
```

The entries of the movie's search are the world map's marker clips (`_root.locationFinderFader.locationFinder.list.entryList`).
Of those only types 1 to 59 with a name are sent: doors, quest targets and the player are never in the movie's
list either.

### Page to game: `finder`

| Text | What the plugin does |
|---|---|
| `pick\|<index>` | Finds the marker `<index>` among the movie's search's entries, with the name it was sent, and calls the search's `onLocationListPress({ entry })`, as a click on its row would: the movie marks the marker and has SKSE show it on the map (`skse.ShowOnMap(index)`), and the game goes back to the world map. If the marker is no longer there (the movie made its markers anew), the places are sent again. If the movie will not pick it, the movie's own search is shown for the rest of this one. |
| `close` | Calls the world map's `OnLocalButtonClick` (`ToggleMapCallback`), as the bar's World Map button does in the search: the game goes back to the world map. If it will not, the movie's own search is shown for the rest of this one. |

The search is taken down as the game leaves the movie's search, not when the page asks: the page hears the
empty `places`.

### Game events

| What happens in the game | What the plugin does |
|---|---|
| The movie goes into its search (`setState` 2) with the bar taken. | Makes the movie's search unseen (`_root.locationFinderFader._visible` false), sends `places`, shows the view and asks for UI mode, then sends `map` with `search` true. If the page is not up, the movie has no search as Lodestar knows it, or the host will not give the keys, the movie's own search stays for the rest of this one, and `search` stays false. |
| The movie is still making its markers. | Reads the places again every quarter second, and sends `places` when there are more or the movie has made them all. |
| The game leaves the search (`setState` 0 or 1): a place was picked, the page asked to go back, or the player otherwise left. | Takes the search down: an empty `places`, the view hidden, UI mode given back. Puts the movie's search back as the movie left it (`locationFinder.hide(true)`, `_visible` true). Sends `map` with `search` false. |
| UI mode ends other than by the plugin: Escape or B while the page does not hold Escape, a load screen, the host refusing it. | Takes the search down and shows the movie's own search for the rest of this one. Sends `map` with `search` false. |
| The map closes, or the surface is switched off, with the search up. | Takes the search down and puts the movie's search back. |

### What the page does on its own

None of this is the game's, and none of it changes a message:

- The field takes the keys as soon as the search is up: typing narrows the list at once, and Backspace takes
  the last letter off. It is not a native text field: the page draws what was typed from the keys it is sent,
  a key's letter being its `key` when that is one character and else read from its code. A place is listed
  when its name holds every word typed, anywhere, whatever the case. Names that begin with what was typed come
  first, then those with a word that begins with the first word typed, then the rest; each in the order sent.
  The best match is chosen. Every place in a name where a word typed stands is lit in gold.
- Up and Down (the d-pad) choose, going round at the ends; Page Up and Page Down a window at a time; Enter (A)
  shows the chosen place on the map. Escape (B) clears the field, keeping the chosen place chosen, and with
  nothing typed goes back to the map; Tab goes back whatever is typed. The page holds Escape while the search is
  up (`__escapecapture`). The Find key types its letter: it is a letter of many names.
- The mouse chooses the row under it, a click shows it on the map, and a click beside the plate goes back.
- The search opens on the place picked or chosen last, with nothing typed, until the game quits.
- After a pick or a going back the page hears nothing more; if the search has not been taken down two seconds
  on, the player can go on in it.
- Under each name is what kind of place it is, from `type`, and "Not yet discovered" for a place not `found`,
  whose icon and name are faint.
- With nothing found it says so; with no places at all, that places found or seen are marked on the map; with
  `loading` and nothing yet, a waiting mark.
- While `search` is true the bar's hints are the search's: Choose (Up, Down; the d-pad), Show on map (Enter; A),
  Back (Esc; B).
- The page's own words are English: the heading, the kinds of place, the hints and what it says when it has
  nothing to show.

## Notes for phase 2

- **The game's own bar is not on the stage.** The stand-in notes when the plugin would make it unseen and
  bring it back, and draws nothing for it. The map behind the page is the stage's backdrop.
- **The movie is SkyUI's map movie, one made from it, or the game's own.** With another movie the plugin sends
  nothing. The stand-in always has SkyUI's.
- **`keys` are read when a message is built**, not when the player rebinds. A key rebound with the map open
  shows at the next change of the bar.
- **`keys` with no members.** If the game's list of control names is missing, `keys` is an empty object. That
  should not happen in a running game, and the stand-in always sends the three arrays.
- **The hints are the page's.** The plugin sends no hint text. Which hints go with each mode, the fixed keys
  (F to find a location, Space to search, the wheel, the click) and the pad's buttons are written in the page
  from the game's own bar.
- **The location search is believed, not seen.** That a pick through `onLocationListPress` shows the place and
  takes the game back to the world map, as SkyUI's comment says, and that the movie's search is quiet while it is
  unseen and the host has the keys, are to be checked in the game. So is how the pad reaches the movie's search:
  SkyUI gives the pad no way into it, so with a pad Lodestar's search comes up only if the movie is put in its
  search some other way. Here one page stands for both views, and the stand-in's places are invented.
- **The date's format is invented** in the fixture ("Fredas, 8:17 PM, 21st of Last Seed, 4E 201").
- **What the page does on its own.** None of this is the game's, and none of it changes a message:
  - At the left end the bar names the map that is up, with a painted icon: "World map", "Local map" or
    "Find a location", from `mode`. A `mode` the page does not know is drawn as the world map.
  - The foot of the map is darkened behind the bar, so that it reads over snow as over a forest.
  - `pad` alone says which hints are drawn. The page has no input of its own, so it does not go by which
    device the host saw last.
  - A hint with nothing to press on the device in hand is left out: one whose key is unbound, and on a pad
    "Find location" and "Search", which the game's bar gives the pad no button for.
  - The zoom on a pad is two caps, LT and RT. The mouse's part is written on caps as "Wheel" and "Click".
  - With no date, the name of the map stands alone.
  - The page's own words are English: the three names, the hints, "Wheel" and "Click".
- **What the page does with unkind bars** (seen in the `stress` and `empty` scenarios): a long date is cut
  with an ellipsis and never pushes a hint off; markup in the date is drawn as written; a key is named by its
  code where it has no short name ("BracketLeft", "NumpadSubtract"); of several keys on one action only the
  first is shown; hints too long for one line go on to a second, and the bar grows upward.
