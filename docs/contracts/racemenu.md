# Character (RaceMenu): message contract

The character menu is the view `racemenu`, drawn by the page `web/packages/racemenu`. It stands in front of the
engine's `RaceSex Menu` while RaceMenu (skee64) is installed: RaceMenu's own movie (`racesex_menu.swf`, the
"film") stays open under the page, unseen, and keeps doing every edit. The plugin reads what the film holds,
tells the page, and does what the page asks through the film's own callbacks and skee's Scaleform functions,
in the order the film itself would. It is a menu-shell page (`src/core/MenuShell.h`) with the pad as actions.
Until the page has mounted, RaceMenu's own menu opens. Without RaceMenu the game's own menu opens. Not on VR.

The page shows **everything RaceMenu shows for the load order**: every category the film lists (the game's,
skee's, and every one a mod adds with `AddCategory`), every entry in it (vanilla sliders, skee's morphs, every
mod slider added with `AddSlider`/`AddSliderEx`), every paint layer and every texture in the paint catalogs.
The page holds no list of known sliders or tabs. The plugin decides what kind of control each entry is
(section "Controls"); the page draws by kind.

The 3D character stays visible: the page draws on the left of the screen and along its edges, and tells the
plugin which part of the screen is free (`frame`), so the camera can centre the character there. Sculpt is the
exception: skee draws the head it sculpts into a picture of its own, and the plugin puts that picture where the
page says (`view`).

Plugin: `src/surfaces/racemenu/` (not written yet).
Stand-in: `web/packages/harness/src/menus/racemenu.js`.

Every message is text. A channel name goes one way only. In `menu` messages the parts are separated by `|`;
a part that is free text (a name, a file) is always last, so it may hold `|`.

## Where the plugin gets it (for the plugin's side)

| What | Where in the film / skee |
|---|---|
| Categories | `_root.RaceSexMenuBaseInstance.RaceSexPanelsInstance.categoryList._entryList`: `{text, flag, textFilter, priority, filterFlag}`. An entry is in a category when its `filterFlag` is undefined, `filterFlag & flag` is non-zero, or its `textFilters` holds the category's `textFilter`. `$ALL` (flag 2044) is the film's own. `filterFlag: 0` hides a category (RACE in a limited menu). |
| Entries | `…RaceSexPanelsInstance.itemList._entryList`. `type` 1 race, 2 slider, 3 war paint, 4 body, 5 hand, 6 feet, 7 face paint. Sorted by `[priority, itemIndex]`. |
| Slider kind | `callbackName`, `interval`, `sliderID`, `hasColor()`, and `CharGen.GetSliderData(sliderID, position)` (`type` 0 head part, 2 morph, 3 preset, 4 tint, 5 hair colour preset; `parts`, `subType`). |
| Head-part names | `CharGen.GetSliderPartData(sliderID)`: `{parts:[{name, index, source}]}`. |
| Paint catalogs | The film's `makeupList[0..4]`: war paint, body, hand, feet, face. |
| Sculpt | `_global.skse.plugins.CharGen`: `CreateMorphEditor`, `ReleaseMorphEditor`, `Get/SetCurrentBrush`, `GetBrushes`, `SetBrushData`, `GetMeshes`, `SetMeshData`, `DoHoverMesh`, `Begin/Do/EndPaintMesh`, `Begin/Do/End RotateMesh`, `Begin/Do/End PanMesh`, `Get/SetMeshCameraRadius`, `GoToAction`, `UndoAction`, `RedoAction`, `GetActionLimit`, `ClearSculptData`, `ExportHead`, `ImportHead`, `LoadImportedHead`, `ReleaseImportedHead`, `GetExternalFiles`. All on the UI thread. |

Mod sliders arrive at least 500 ms after the film is given its sliders (RaceMenu's `InitializeSliders` timer,
then Papyrus), and again after every race or sex change. The plugin watches the lists and sends the page a new
`model` whenever they change.

## Game to page

### `theme`

Sent by Core to every page, in answer to `core` `ready` and whenever the theme changes.

```json
{"theme":"skyrim","scale":0.8}
```

### `show`

Sent by the menu shell each time the page comes up: as the menu opens, and again after a message box of the
game's has closed over it.

| Field | Type | Meaning |
|---|---|---|
| `open` | unsigned integer | Counts the times the page has come up. The page sends it back in `painted`. |
| `keys` | object | The keyboard keys bound to each menu action (`up`, `down`, `left`, `right`, `accept`, `cancel`), each an array of key names. |
| `state` | object | The model, below. |

#### The model

The whole character menu as the film holds it. In `show`'s `state`, and in `update` as `{"model": …}` whenever
it changes in shape (a slider added or removed, the race or sex changed, a preset loaded). A field the plugin
cannot read is left out.

| Field | Type | Meaning |
|---|---|---|
| `serial` | unsigned integer | Grows with every model sent. |
| `name` | string | The character's name now. |
| `newGame` | boolean | The menu opened at the start of a game (the name is asked for at the end). |
| `limited` | boolean | The game opened the menu without race change (`bLimitedMenu`). The race tab is left out of `tabs`. |
| `sex` | 0 or 1 | 0 male, 1 female. |
| `race` | integer | The `id` of the player's race in `races`. |
| `races` | array | `{id, name, description, art}`: the film's race entries in its order. `id` is `raceID`. `art` is a painted icon (`race-nord`, …) for the ten playable races, absent for others. |
| `tabs` | array | The categories, in the film's order (by `priority`). See below. |
| `controls` | array | Every slider entry, in the film's order. See "Controls". |
| `layers` | array | Every paint layer. See "Paint layers". |
| `catalogs` | object | How many textures each paint catalog holds: `{warpaint, body, hand, feet, face}`. The textures come with `catalog`. |
| `bodyPresets` | object | OBody's presets, when OBody is installed: `{names: [string], current: string}`. Not sent yet: OBody is set aside (`docs/design/06-character-menu-later.md`). |
| `sculpt` | object | `{available, export}`: skee's `bEnableSculpting` and `bEnableHeadExport`. |
| `stage` | object | `{light, undressed, frozen, zoomed, headTurned, compare}`, each a boolean. `undressed` is there only when RaceMenu Undress is installed (its `ChangeUndress` slider does the undressing). `frozen` is always there (Hold still). `headTurned` is true when the player has turned the head independently of the body. `compare` is not sent yet: Compare is set aside (`docs/design/06-character-menu-later.md`). The page shows a switch only for what is there. |
| `pending` | boolean | Mod sliders are still expected: the film has not yet sent `RSM_Initialized`'s answers, or a race or sex change has wiped them. The page says so; another `model` follows. |

A **tab**:

| Field | Type | Meaning |
|---|---|---|
| `id` | string | `all`, `race`, `body`, `head`, `face`, `eyes`, `brow`, `mouth`, `hair`, `extra`, `expressions`, `colors`, `makeup`, `bodypaint`, `handpaint`, `feetpaint`, `facepaint` for the film's own; `mod:<textFilter>` for one a mod added. |
| `label` | string | As the player reads it, `$` keys translated. A key with no translation is passed as it is, without its `$`. |
| `kind` | string | `all`, `race`, `controls` or `paint`. |
| `area` | string | For `paint`: `warpaint`, `body`, `hand`, `feet` or `face`. |
| `mod` | boolean | A mod added it. |

#### Controls

One per slider entry of the film (`type` 2). Common fields:

| Field | Type | Meaning |
|---|---|---|
| `id` | string | `sliderID` as text. Unique. Mod sliders are 1000 and up; Sex is `-1`. |
| `label` | string | Translated as for tabs. Two controls may share a label. |
| `tabs` | array of string | The tab `id`s it shows in, by the film's rule. May be empty: a mod slider in no category. The page's All shows every control, whatever its `tabs` (the film's own ALL leaves out mod sliders that are only in a mod's tab: Lodestar does not). |
| `kind` | string | Below. |
| `value` | number | Its position now. |
| `min`, `max`, `step` | number | Its range and step, as the film has them. |
| `source` | string | `game`, `skee` or `mod`. |

Kinds, as the plugin decides them:

| `kind` | Is | Extra fields | Decided by |
|---|---|---|---|
| `sex` | Male or female | none (`value` 0 or 1) | `callbackName` `ChangeSex` |
| `slider` | A number along a range | none | any other, with a `step` under 1 |
| `steps` | A whole number: a preset, a type | `none` (boolean): its lowest value means "none" | `step` 1, no part data, not a tint |
| `part` | A head part from a list | `part` (string): the chosen part's name, when known | `GetSliderData` type 0, or skee's head-part subtype |
| `tint` | One of the race's preset colours, and a colour of the player's own | `color` (string `#AARRGGBB`), `tint` (tint type: 128 hair, 0–14 the game's) | `hasColor()`: `ChangeTintingMask`, `ChangeMaskColor`, `ChangeHairColorPreset` |

#### Paint layers

One per war paint and overlay slot the film has (`type` 3–7): the player's tint masks of type 7, and skee's
`iNumOverlays` slots for each body area.

| Field | Type | Meaning |
|---|---|---|
| `id` | string | `<area>:<slot>`: `body:0`. |
| `area` | string | `warpaint`, `body`, `hand`, `feet` or `face`. |
| `slot` | integer | From 0. |
| `texture` | integer | Its texture's place in the area's catalog, or -1 when it is not in the catalog. The plugin matches the layer's texture path to the catalog's without regard to case or a leading `textures\`. An overlay on skee's `Default.dds` is none. |
| `textureName` | string | The texture's name, `$` translated: the catalog's name, or, for a texture the catalog does not hold (most of a race's own war-paint tint masks), its file name. Absent for none. |
| `color` | string | `#AARRGGBB`. Alpha is how strong the layer is. |
| `glow` | string | `#RRGGBB`, overlays only (not `warpaint`). |
| `glowStrength` | number | 0 to 25.5, overlays only: the emissive multiple, kept by the film as the glow's alpha divided by 10. |

### `update`

Sent while the page is up, each a JSON object told apart by its one member. Dropped while the page is not up.

| Member | Sent | Holds |
|---|---|---|
| `model` | The model changed in shape (above). | The whole model. |
| `values` | The game changed values without the page asking: a race preset applied, a colour clamped, `SetSliderParameters` from a mod. | `{"<id>": value}` for every control that changed, and `"<id>.color": "#AARRGGBB"` for a tint's colour. |
| `layers` | A layer changed without the page asking. | The changed layers, whole. |
| `parts` | Answer to `parts`. | `{id, items: [{name, editorId, plugin}]}` in the slider's order: the value is the place in `items`. A head part slider of skee's has the race's own part first (its value 0), as skee counts its parts from 1. |
| `catalog` | Answer to `catalog`. | `{area, items: [{name, texture}]}`: `name` translated, `texture` the file under `textures\`. |
| `presets` | Answer to `presets`, and after a save. | `{items: [{file, name, modified}]}`: every `.jslot` in `Data\SKSE\Plugins\CharGen\Presets`. `modified` is seconds since 1970. Newest first. |
| `preset` | Answer to `preset`. | `{file, race, sex, parts, tints, morphs, sculpt, mods}`, read without loading it: `race` the race's name (string) and `sex` 0 or 1, each left out when the file does not tell (a `.jslot` holds neither: the plugin judges them from the head parts), `parts` the head parts' names (array of string), `tints` and `morphs` how many of each (integers), `sculpt` whether it holds sculpt (boolean), `mods` `[{name, loaded}]` the plugins it needs, `loaded` false for one the load order lacks. |
| `loaded` | A preset load ended. | `{file, ok, why}`. A new `model` comes before it. |
| `saved` | A save ended. | `{file, ok, why}`; `why` is `exists` when a file of that name is there and `overwrite` was 0. |
| `stage` | The light, the undress, the freeze, the zoom or the compare changed. | The model's `stage`, whole. |
| `finish` | Answer to `finish` when the menu does not close. | `{ok: false, why}`: `name` (the name is empty or the game refused it). |
| `sculpt` | Answer to `sculpt`, and whenever the editor changes outside a stroke. | Below. |
| `history` | After a stroke, an undo, a redo, a jump, a clear or an import. | `{at, limit, items}` as in `sculpt`. |
| `hit` | Answer to `paint|begin`. | `true` when the brush met the mesh, `false` when it did not (no stroke was begun). |
| `exported` | Answer to `export`. | `{ok, path}`: the `.nif` written, under `Data\`. |
| `importFiles` | Answer to `importFiles`. | `[{path, name}]`: the `.nif` files under `Data\SKSE\Plugins\CharGen\`. |
| `importing` | Answer to `import`. | `{path, shapes: [{index, name, vertices}], meshes: [{index, match}]}`: the file's shapes, and for each sculptable mesh the shape skee would pair it with by vertex count (`match` -1 for none). |

`sculpt`:

| Field | Type | Meaning |
|---|---|---|
| `on` | boolean | The editor is made. |
| `width`, `height` | integer | The size in pixels of skee's head picture. |
| `brush` | integer | The brush in hand: skee's brush type. |
| `brushes` | array | `{type, radius, strength, falloff, mirror}`. `radius`, `strength` and `falloff` are each `{value, min, max, step}`; a property with `max` 0 is not used by that brush (the mask brushes have no strength or falloff). `mirror` boolean. Types: 0 add mask, 1 remove mask, 2 inflate, 3 deflate, 4 move, 5 smooth. |
| `meshes` | array | `{index, name, visible, wireframe, locked, morphable, vertices}`. `locked`: the brush passes through it. `morphable` false: sculpting it changes only the picture, never the game's head. |
| `history` | object | `{at, limit, items: [{brush, vertices, mirror, part, kind}]}`. `at` is the place of the last applied item, -1 before the first. `kind` `stroke`, `mask`, `clear` or `import`. Items past `at` can be redone. |

## Page to game

### `core`: `ready`

Sent once the page can draw. Core answers with `theme`, and the shell with `show` if the menu is open.

### `menu`: `painted|<open>`

Two frames after each `show`, with that show's `open`. The shell then lets the page be seen.

### `menu`: the character

| Message | Does |
|---|---|
| `set|<id>|<value>|<final>` | Moves a control: `slider`, `steps`, `part`, `tint` (its preset), `sex`. `final` is `1` at the end of a gesture (a release, a step, a pick) and `0` while dragging. The page sends at most one `0` every 50 ms. The plugin calls the film's `GameDelegate` callback with `[value, sliderID]`, sets the entry's `position`, and sends `RSM_SliderChange` as the film does (at most every 100 ms, always on `final`). |
| `color|<id>|<#AARRGGBB>|<final>` | A tint's own colour, or a layer's colour and strength (`id` `<area>:<slot>`). |
| `glow|<id>|<#RRGGBB>|<strength>|<final>` | A layer's glow and its strength, 0 to 25. |
| `texture|<id>|<index>` | A layer's texture: its place in the area's catalog, -1 for none. |
| `race|<id>` | Changes race (the film's `ChangeRace`). A new `model` follows. |
| `parts|<id>` | Asks for a `part` control's list. |
| `catalog|<area>` | Asks for an area's textures. |
| `body|<name>` | Applies an OBody preset. |
| `finish|<name>` | Names the character and ends the menu: `RaceSexMenu::ChangeName`, the camera's sideways pan and the player's turn put back, then the menu hidden (`kHide`), as Lifecast measured works. A player who opened the menu in first person is put back in first person cleanly once it closes (third, then first, as the view key does). Refused with `finish` `{ok:false}` while the name is empty or a preset is loading or saving. |

### `menu`: presets

| Message | Does |
|---|---|
| `presets` | Asks for the list. |
| `preset|<file>` | Asks what a file holds (`CharGen.ReadPreset`). |
| `load|<file>` | Loads it through the film's preset editor (it clears skin overrides first). A `model` then `loaded` follow. |
| `save|<overwrite>|<name>` | Saves as `<name>.jslot`. `overwrite` `1` replaces a file of that name. `saved` follows. |

### `menu`: the stage

| Message | Does |
|---|---|
| `frame|<left>|<right>` | The part of the screen the page leaves free for the character, as fractions of the screen's width. Sent on show and whenever the page's layout changes (including Sculpt's Split and Preview modes). The camera centres the character there. |
| `turn|<degrees>` | Turns the character by that much (`SetPlayerRotation`). The page sends at most one every 16 ms. Available in Sculpt's Split and Preview modes. |
| `look|<dx>|<dy>` | Turns the character's head independently of the body by mouse delta pixels (native `AIProcess::SetHeadtrackTarget` normally, direct neck/head bone rotation under Hold still). The page sends at most one every 16 ms. Available in Sculpt's Split and Preview modes. |
| `look|reset` | Centers the head back to neutral and clears the headtrack target. |
| `zoom|<0 or 1>` | RaceMenu's two camera places: 1 the face, 0 the body. Sent by the Face/Body switch, the wheel over the character, and a change of tab: HEAD, FACE, EYES, BROW, MOUTH, HAIR and SCULPT bring the camera to the face, every other tab takes it back to the body. Sent only when the place changes. |
| `light|<0 or 1>` | RaceMenu's light. Available in Sculpt's Split and Preview modes. |
| `undress|<0 or 1>` | Unequips what the player wears, and puts it back. |
| `freeze|<0 or 1>` | Hold still: the animation graph stops updating, the AI is off, the character controller unpushable, and the face's blink timer pinned; off puts back only what it changed. Let go at Finish and when the menu closes. Available in Sculpt's Split and Preview modes. |
| `compare|<0 or 1>` | A copy of the character as it was when the menu opened stands beside it. |

### `menu`: sculpt

| Message | Does |
|---|---|
| `sculpt|<0 or 1>` | Makes skee's editor (`CreateMorphEditor`) or releases it. Releasing loses the history, and the plugin stops drawing the head picture. The page releases it before a race, sex, preset or slider change and makes it again after. `sculpt` follows. |
| `view|<left>|<top>|<width>|<height>` | Where on the screen, in pixels, the page leaves room for the head picture. The plugin fills that rect with the canvas colour (`#07080a`), so the 3D character does not show through the picture's clear background, and draws skee's `img://headMesh` over it, fitted and centred. |
| `sculptVisible|<0 or 1>` | Hides (`0`) or shows (`1`) `wireframeDisplay` without releasing skee's morph editor or losing undo/redo history, so Preview mode can display the full live 3D face and return directly to Sculpt. |
| `hover|<x>|<y>` | The pointer is over the picture, at `x`, `y` as fractions of it from the top left (`DoHoverMesh`). |
| `paint|begin|<x>|<y>`, `paint|move|<x>|<y>`, `paint|end` | A stroke. `hit` answers `begin`. The page sends at most one `move` a frame: inflate, deflate and smooth act once per call. `end` writes the stroke to the game's head and answers with `history`. |
| `orbit|begin|<x>|<y>`, `orbit|move|<x>|<y>`, `orbit|end` | Turns skee's camera round the head (`Begin/Do/EndRotateMesh`). A drag that leaves the picture goes on: `x` and `y` may then be under 0 or over 1 (`hover` and `paint` are always inside). |
| `pan|begin|<x>|<y>`, `pan|move|<x>|<y>`, `pan|end` | Moves it sideways (`Begin/Do/EndPanMesh`). |
| `distance|<delta>` | Nearer (negative) or farther: `SetMeshCameraRadius(GetMeshCameraRadius() + delta)`, never under 1. |
| `brush|<type>` | Takes up a brush. |
| `brushData|<type>|<radius>|<strength>|<falloff>|<mirror>` | Sets all four of a brush's properties. |
| `mesh|<index>|<visible>|<wireframe>|<locked>` | Each `0` or `1`. |
| `history|<at>` | Undoes or redoes until the item at `at` is the last applied (-1: before the first). |
| `undo`, `redo` | One step. |
| `clear` | Clears the sculpt of every mesh that is not locked (masked vertices keep theirs). Undoable. |
| `export` | Writes the head as `Data\SKSE\Plugins\CharGen\Head_<date>.nif` and `.dds`. |
| `importFiles` | Asks for the files that can be imported. |
| `import|<path>` | Reads a `.nif` and answers with `importing`. |
| `importMatch|<shape for mesh 1>|<shape for mesh 2>|…` | One part per sculptable mesh, in `importing.meshes` order: a shape `index`, or -1 to leave that mesh. skee pairs by vertex count, so the page offers only shapes with the mesh's own count. Undoable. |
| `importCancel` | Lets the read file go. |

### `__escapecapture`: `1`

To the host. The page holds Escape from its first show: Escape and the pad's B close what is open on the page
(a picker, the search) and never end the menu. The menu ends with `finish` only, as the game's own does.

## Keys and the pad

| Action | Does |
|---|---|
| `up`, `down` | The row. |
| `left`, `right` | The row's value, one step. A held key repeats. |
| `accept` | Opens the row's picker (part, colour, texture), switches sex, applies a race. |
| `secondary` (X) | Puts the row back as it was when the menu opened. |
| `tertiary` (Y) | Finish. |
| `previousTab`, `nextTab` (LB, RB) | The tab. |
| `pageUp`, `pageDown` (LT, RT) | Turn the character while held. |
| `back` | Closes the picker, then clears the search. |

The keyboard also has Ctrl+Z and Ctrl+Y (undo and redo the page's own history), and the page's typing filter
(any letter filters the open tab, `filter.svelte.js`).

## Game events

| Event | The plugin sends |
|---|---|
| A mod adds sliders late, or `SetSliderParameters` changes one | `model` |
| The race or sex changed (the film rebuilds its sliders) | `model` (`pending` true), then `model` again once the mod sliders are back |
| A race preset was applied | `values` |
