# Lodestar's paper map: how the installed paper map mods do it

2026-11-24. Heath's direction: before going back to the flat map, find out how the paper map mods in the load
order do it, and use their method in Lodestar without requiring their framework. Lodestar's own first try (a
see-through sheet in its own movie, held to the map camera each frame, with the markers pinned to it; commits
95fe4e1 to 11dd58a) was taken out in 68f0a47. Built the same day; see "What was built" below.

## What is in the load order

Every paper map in `D:\Nordic Souls\mods` is built on one framework: **Flat World Map Framework** (FWMF 1.9.91,
Nexus 29932). The rest are maps for it:

| Mod | What it holds |
|---|---|
| Flat World Map Framework | `FWMF for Fantasy Paper Maps.esp`, `Lux patch for FWMF.esp`, `tamriel.32.0.0.btr`, `Tamriel_Underside.nif`, `skyrim.dds` and `back.dds`, `FlatMapMarkersSSE.dll` + `.json`, `BakaWorldMapSpeed.dll` + `.json`, an INI of `[MapMenu]` settings |
| Skyrim Paper Map by Caro Tuts for FWMF (and its "With Labels" copy, off) | the same `.btr` (byte for byte, also as `.AUT/.SPR/.SUM/.WIN` for Seasons of Skyrim) and its own `skyrim.dds` / `back.dds` |
| Blackreach, Sovngarde, Forgotten Vale, Soul Cairn, Apocrypha, Solstheim (Duncan), Wyrmstooth, Vigilant, Olenveld, Siege at Icemoth, Saints and Seducers, Bruma | for each worldspace: one `<world>.32.X.Y.btr`, its picture, a `back.dds`, and a small ESP that edits only that worldspace's record |
| NS - FWMF Patch, NS - BSHeartland Region Name Fix - Paper Map Patch | Nordic Souls' worldspace record patches |

Not paper maps: CoMAP, Atlas Map Markers, Norden UI - Map Markers (marker icons), HD Local Map and Local Map
Upgrade (local map), RUSTIC MAPS (textures for maps lying in the world as clutter).

All of these are on in the ENB and Community Shaders profiles and **off in Lodestar Test**, which today shows the
game's own 3D map.

## How FWMF does it

The world map is not redrawn at all. The game still draws its 3D world map; FWMF puts a flat picture into the
3D world above the land, raises the camera over it, points the camera straight down, and lifts the markers
onto the picture. Five parts.

### 1. The picture is a terrain LOD mesh

The world map draws terrain at LOD level 32 only (`uLockedTerrainLOD=32`; FWMF's page warns that 16 makes the
paper map disappear). FWMF replaces one LOD 32 chunk, `meshes\terrain\tamriel\tamriel.32.0.0.btr`, with a mesh
that keeps the game's own land and water for that chunk and adds three flat shapes that reach over the whole
worldspace:

| Shape | Size | Height (Z) | Texture | Job |
|---|---|---|---|---|
| `chunk:6` | 4-vertex square, ±400,000 × 0.655 = ±262,000 units (all 64 cells each way from the centre) | 180,000 | `textures\terrain\tamriel\skyrim.dds` (the map, 33 MB) | the paper; alpha-tested at 128, shader flagged Own_Emit so the weather's light does not shade it |
| `chunk:21` | 4-vertex square, ±670,000 units | 162,000 | `back.dds` | the table or background beyond the paper's edge |
| `chunk:16` | 26,366 flat vertices, ±264,000 units | 40,000 | none | a flat untextured sheet under the paper (purpose not confirmed; probably hides the land and clouds) |

Measured with a NiflySharp probe. One chunk is enough because the game draws a loaded chunk whole, and these
shapes are far bigger than the chunk. Other worldspaces do the same with the chunk name their LOD uses, for
example `blackreach.32.-23.-9.btr`, whose paper is at the same 180,000 with the square moved and scaled to
Blackreach's cells.

Every map pack ships **the same mesh**; a new map is a new `skyrim.dds`. So "a paper map" is a texture plus a
mesh copied from FWMF.

### 2. The worldspace records

`FWMF for Fantasy Paper Maps.esp` edits 47 worldspaces, one weather, one image space and one game setting.

**Tamriel's map data (MNAM)**, vanilla against FWMF:

| | Vanilla | FWMF |
|---|---|---|
| Usable area (NW cell to SE cell) | (-30, 15) to (40, -40) | (-52, 50) to (52, -50) |
| Camera min height | 50,000 | 270,000 |
| Camera max height | 80,000 | 435,000 |
| Camera's starting pitch | 50° | 90° (straight down) |

The camera now flies 90,000 to 255,000 units above the paper and looks straight down at it. The usable area is
widened so the camera can pan to the paper's edges. Solstheim gets the same treatment (270,000-ish heights, 90°),
and each add-on map's ESP sets the same three numbers for its own worldspace.

**The world map offset (ONAM)** on Tamriel and on every city and dungeon worldspace that uses Tamriel's map
(WhiterunWorld, LabyrinthianWorld and so on): vanilla is scale 1.0 and offsets 0; FWMF sets scale 0 and the Z
offset to 184,072. I read the Z offset as what lifts things drawn on the map up near the paper's height; I have
not confirmed what the zero scale does.

**The map's weather** (`WorldMapWeather`, 000A6858): the fog distances are set to 0 (no fog), the cloud layers'
alphas are zeroed, the sky colours flattened, the sound removed, the four directional-ambient lights made the
same, and the four image spaces replaced by FWMF's own `ISWorldMapWeatherFWMF` (a little more saturation,
brightness and contrast). This is why the paper looks evenly lit with no clouds over it.

**One game setting**: `fFloatQuestMarkerFloatHeight` = 20.

The Lux patch and the Nordic Souls patch exist only because Lux and other mods also edit those worldspace records;
whatever wins the record decides whether the paper map works, which is why FWMF's page says to load it dead last.

### 3. The markers are lifted onto the paper

The game places each map marker at its real height on the land, which is now 150,000+ units under the paper.
`FlatMapMarkersSSE.dll` (CommonLibSSE, hooks in `MapMenu`) sets every marker's height to `markerHeight` from
`FlatMapMarkersSSE.json`: 180,000, the paper's height, for each worldspace on its whitelist (30 of them, vanilla
and modded). A worldspace not on the list keeps its markers where they were.

### 4. The camera's controls

FWMF's INI sets `[MapMenu]`: no auto zoom over mountains (`fMapWorldHeightAdjustmentForce=0`), pitch held near
straight down (`fMapWorldMinPitch=0`, `fMapWorldMaxPitch=20`), little yaw (`fMapWorldYawRange=10`), faster zoom and
pan, and depth blur that starts at 257,000 so the paper stays sharp. `BakaWorldMapSpeed.dll` sets a slower pan
speed for small worldspaces (Markarth 5,000, Skuldafn 10,000). FWMF's page also recommends Baka World Map FOV
(not installed here).

### 5. What this costs

- Load-order fragility: any later plugin that edits Tamriel's worldspace record (DynDOLOD, Lux, weathers, Seasons)
  takes the camera numbers back and the map shows a blank blue or purple ground.
- LOD fragility: a LOD 32 chunk 0,0 from xLODGen or DynDOLOD that wins over FWMF's drops the paper.
- The 3D map is still being drawn underneath, with its clouds and fog only hidden by the weather edit.

## What Lodestar would do

The same method, with the record edits made by Lodestar's C++ at run time instead of by an ESP. That also ends the
load-order fragility, because nothing can win over a value set after the game has loaded.

| FWMF part | Lodestar |
|---|---|
| `tamriel.32.0.0.btr` with the paper squares | Lodestar ships its own mesh built the same way (NiflySharp can write it), or reads the one already installed by a map pack. The mesh is the only asset Lodestar must own; the picture can be any FWMF map. |
| `skyrim.dds` | Lodestar needs a default picture of its own. FWMF map packs' pictures are other authors' art: Lodestar can use them when they are installed, but cannot ship them. |
| MNAM camera heights and pitch, usable area | `RE::TESWorldSpace::worldMapData` (`cameraData.minHeight / maxHeight / initialPitch`, the NW and SE cells), set on `kDataLoaded` for each worldspace that has a paper map |
| ONAM offset on Tamriel and its child worldspaces | `RE::TESWorldSpace::worldMapOffsetData` (`mapOffsetZ`) |
| `WorldMapWeather` and its image space | the weather's fog, cloud alphas, lights and image space set on `kDataLoaded`, or Lodestar's own small ESP if some fields cannot be reached at run time |
| `FlatMapMarkersSSE.dll` | Lodestar already handles the map's markers (`SetNumMarkers` / `RefreshMarkers`); it sets their height to the paper's height there |
| `BakaWorldMapSpeed.dll` and the `[MapMenu]` INI values | set through the game's INI settings collection at start-up, per worldspace where needed |
| `uLockedTerrainLOD=32` | checked at start-up, logged if it is not 32 |

A worldspace with no paper mesh keeps the 3D map, as with FWMF.

If FWMF itself is installed, Lodestar should see it (`FlatMapMarkersSSE.dll` loaded or its ESP active) and leave
the map to it, so the two never fight over the same values.

## What was built (2026-11-24)

Heath's answer: use every map FWMF uses in this load order for the test, with the main Skyrim map copied out of
FWMF's folder so FWMF itself is not needed; he will have new maps made for Lodestar once it works.

`src/surfaces/map/Paper.cpp`, started at `kDataLoaded` before the surfaces (it needs no page):

- **Which worldspaces are paper:** those with `textures\terrain\<editor ID>\back.dds`. Every FWMF map ships
  one and lays its picture at 180,000 (measured in all 13 packs' meshes).
- **Camera and offset:** `src/surfaces/map/PaperTable.h`, written by `tools/paper-map/table.py` from FWMF's
  plugin and every pack's: 66 worldspaces. A pack's numbers stand before FWMF's own, since each pack's were
  made for its own mesh. A row is set when its worldspace's map has paper, or when its pack's plugin is active.
  Found on the way: in the ENB profile `DynDOLOD.esp` loads after the packs' plugins and puts the vanilla
  numbers back, and FWMF's plugin, loaded after it, leaves Blackreach, Sovngarde, Forgotten Vale and Soul
  Cairn at their vanilla camera. Lodestar sets them after everything has loaded, so the load order no
  longer matters.
- **Weather and image space:** FWMF's cloud colours and alphas, sky colours, fog and ambient light copied into
  `WorldMapWeather`, and a new image space made with FWMF's numbers. Since 2026-11-30 its colour is neutral
  (saturation, brightness and contrast 1, no tint): FWMF's own (1.15, 1.52, 1.08 and a red tint) washed the paper
  out under Community Shaders in Lumina, whose own patch of FWMF zeroes them; ENB had hidden it in Nordic Souls.
  The weather's volumetric lighting (its four god rays, `HNAM`) and sun lens flare are cleared too (2026-12-01),
  as FWMF's weather has none: with FWMF off, Lumina's map weather is its weather patch's (NAT's), which links
  volumetric lighting for every time of day.
- **Community Shaders (2026-12-01):** the real cause of Lumina's milky map. Community Shaders and Bottled
  Shaders keep Effects11 (an ENB preset run through CS: Lumina's NAT.ENB grade), their post-processing and
  linear lighting off the world map only when `FlatMapMarkersSSE.dll` is loaded at SKSE's PostPostLoad, which
  FWMF's DLL is. Lodestar loads an empty stand-in of that name (`src/standin/FlatMapMarkers.cpp`, shipped in
  `SKSE\Plugins\Lodestar`) while it loads, when a paper map is installed loose and FWMF's DLL is not. Hardening
  for other lists: the image space has sunlight scale 0 (the paper lights itself); FWMF's switched-off cloud
  layers (`NAM1`) are copied with its cloud colours; the weather is put back each time the map opens (CS's
  editor writes a list's saved weather after the data has loaded); and the paper's tangents are zero, as the
  packs' are (NiflySharp worked them out from the UVs).
- **The layers' material is matte** (glossiness 1, no rim or soft light, as the packs' layers are; since
  2026-12-01). The mesh tool had left NiflySharp's defaults (glossiness 80, rim light 2, soft light 0.3), and
  Community Shaders' image-based light and GGX Fresnel lit that polished sheet as a white glare over the whole
  map in Lumina; ENB had hidden it in Nordic Souls.
- **Settings:** FWMF's `[MapMenu]` values while a paper map is open, and the game's own back as it closes or when
  the map shows a worldspace without paper (first guessed from the player's worldspace as the map opens, then
  from the map's own at its first marker); `uLockedTerrainLOD` held at 32, `fFloatQuestMarkerFloatHeight` 20.
- **Markers:** FlatMapMarkersSSE's method, read from its DLL (its source is not published): it rewrites one
  call in the map menu's marker update (AE ID 53111, +0x21F), the call to the map camera's
  `WorldPtToScreenPt3` (which calls ID 70640, CommonLib's static `NiCamera::WorldPtToScreenPt3`), and sets the
  point's height to the paper's before it is projected. Lodestar writes the same call, checking first that a
  call is there, and lifts the markers only while the open map's worldspace is paper. AE only: FlatMapMarkersSSE
  has no SE address either (its DLL holds AE ID 53111 alone), and no 1.5.97 executable is on this machine to find
  one. Where the markers cannot be lifted (SE, VR, or an AE whose code is not as Lodestar knows it) they would lie
  hidden under the paper, so there Lodestar changes nothing and the world map is the game's own.
- If `FlatMapMarkersSSE.dll` is loaded or FWMF's plugin is active, Lodestar leaves the map alone.

Baka World Map Speed is not needed: it slows FWMF's pan in Markarth's and Skuldafn's own maps, which FWMF's
settings reach because FWMF sets them for every map. Lodestar sets them only for paper maps.

**In game, 2026-11-24 (Lodestar Test, AE, FWMF off, Caro Tuts' Skyrim map copied into its own mod):** Heath
opened the map on a new game. The paper showed, and the markers sat on it. Not checked yet: the add-on
worldspaces (Solstheim, Blackreach and the others) and SE.

## Lodestar's own maps (2026-11-24)

Heath's answer to which pictures Lodestar ships: new maps for every worldspace, painted with Fable, unique to
Lodestar. Two tools make that possible without anything from FWMF.

**The layout** (`tools/paper-map/layout.py` writes `layout.json`): each pack's mesh measured with
`tools/paper-map/mesh` (NiflySharp). What was found:

- Every pack places its own squares: the picture's centre and size differ per worldspace, and so does the chunk
  the paper is put in (`blackreach.32.-23.-9`, `sovngarde.32.8.0`, `dlc01soulcairn.32.12.13`). Positions are in
  the chunk's own units (its south-west corner is 0, 0): checked against each worldspace's camera range.
- The picture is always at 180,000; the back at 162,000 or 178,000; only Tamriel has FWMF's flat sheet at 40,000.
- The picture is north up (the square's +Y edge is the picture's top).
- Two picture styles: lit by itself at 78% and alpha-tested (FWMF, Solstheim, Bruma, Saints and Seducers,
  Olenveld, Vigilant), or the back's plain style (Blackreach, Sovngarde, Forgotten Vale, Soul Cairn, Apocrypha,
  Wyrmstooth, Icemoth). The layout keeps each pack's, so the test looks as it does today.
- Every picture is square DXT1 without mipmaps, 8192 (Caro Tuts' Skyrim 16384, Blackreach 4096).
- The chunk's root culls with `CULL_ALLPASS`, so its bounding box does not hide the paper; FWMF grows Tamriel's
  box anyway, and Lodestar's builder grows every one to hold the layers.

**The meshes** (`tools/paper-map/build.py`): for each worldspace, the game's own LOD 32 chunk (from the archive
that ships it: Skyrim's, Bruma's, Wyrmstooth's and so on) with Lodestar's three layers added, written by
`PaperMesh build`, then measured back and compared with the layout. Pictures go to
`textures\terrain\<world>\paper.dds` and `back.dds`, so a Lodestar mesh never shows an FWMF pack's picture and
`back.dds` still tells Lodestar the map is paper. A PNG delivery becomes BC1 with mipmaps (the packs ship none;
not yet seen in game). Until the new pictures exist, the build borrows each pack's picture and writes
`NOT FOR RELEASE.txt` listing them. The land is the copy the worldspace's author shipped: from its archive, or
from the lowest-priority mod that has it loose (Vigilant ships its LOD loose; Nordic Souls' xLODGen output
overrides it and is not taken).

**The kit for Fable** (`tools/paper-map/kit.py`, written to `build/paper-map/kit`): `BRIEF.md` (what to paint, the
rules a picture must keep, and every worldspace's square, camera range and heights, and a suggested size), and per
worldspace `land.png` (the game's terrain LOD stitched and cropped to the square), `markers.png` and
`markers.csv` (every map marker of the load order, read from the Lodestar Test profile's plugins, placed on the
picture), and the pack's picture for comparison. Checked by eye: Solstheim's, Tamriel's and Wyrmstooth's markers
sit on their places in the pack pictures.

**In game, 2026-11-24:** Lodestar Test switched to the built mod ("Lodestar Paper Maps (test)", above the packs),
with the twelve packs, their plugins and the Skyrim test copy off. Heath: everything with the map works.

## The other twelve maps (2026-12-01)

The first paintings of the other worldspaces (2026-11-25, by a script never committed) were in the right squares, but
the image model had redrawn each world's land where it liked: Wyrmstooth shrunk and shifted, Forgotten Vale's lake
moved. The markers sat on the game's land, off the painting's. The squares and meshes were right; the paintings were
not. `tools/paper-map/worlds.py --world <World>` paints them again in the Skyrim map's style and holds them to the
game: the truth is the water of the plugin that makes the world (`terrain.py`), its terrain LOD beyond the land
records (`lod.py`, Bruma's Cyrodiil) or its object LOD (`objects.py`, Apocrypha); each painting is fitted as a whole
(affine), then locally, then held to the truth (painted sea or land filled in wherever it still differs), sharpened in
tiles put back in place, and lettered beside the markers. Each world's quirks are options in its `WORLDS` entry.
Every coast is within about a pixel of the game's at full size; previews with the markers drawn on are in
`build/paper-map/preview/<folder>`, and Heath checked each. Installed as BC1 with mipmaps (8192; Blackreach and
Sovngarde 4096) in "Lodestar Paper Maps (test)" in both Nordic Souls and Lumina.

**Four more (2026-12-01):** the worldspaces whose FWMF packs only Lumina has: Skuldafn, Dayspring Canyon
(`DLC1HunterHQWorld`), Deepwood Vale (`DeepwoodRedoubtWorld`) and The Frozen Heart (`ksws07World`, a quest mod). The tools
read `D:\Lumina` as a second source (`gamefiles.Source`: a world's plugins, land and markers from the list that has
it; a Lumina pack's picture is never taken). Their layout and meshes are measured from the packs, and `PaperTable.h`
takes each pack's camera and offset (The Frozen Heart's five dungeon worldspaces are left out). Painted and checked the
same way, installed in both lists with the DLL that carries the new rows.

## Left before release

- Roads are not drawn on the other twelve (Tamriel's are).
- SE: the world map stays the game's own until the marker update's SE address is found, which needs a 1.5.97
  `SkyrimSE.exe`.
