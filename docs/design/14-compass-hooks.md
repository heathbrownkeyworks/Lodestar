# 14 · Compass hooks: facts from Compass Navigation Overhaul

Reference notes for `src/surfaces/compass/Markers.h`. Every fact below comes from Compass Navigation Overhaul (CNO,
MIT, github.com/alexsylex/CompassNavigationOverhaul, branch `main`, last commit 4055b00 of 2024-04-14) or from
Lodestar's pinned CommonLib (`C:\b\lodestar-compass\vcpkg_installed\x64-windows-static\include`). `SkyrimSE.exe` is
encrypted, so nothing here was checked against the game's code. Anything marked **inferred** is our reading, not
CNO's statement.

Paths are CNO's repo paths. CNO's sources live in `source/`, not `src/`.

## 1. CommonLib and runtimes

- CNO's vcpkg port builds `alandtse/CommonLibVR` at commit `2b983f52…` (`HEAD_REF ng`) with `-DSKSE_SUPPORT_XBYAK=on`
  (`cmake/ports/commonlibsse-ng/portfile.cmake` L2-8, L25). The port calls itself `commonlibsse-ng` 4.0.0
  (`cmake/ports/commonlibsse-ng/vcpkg.json` L2-3). Lodestar pins a later version of the same lineage (v4.39.5).
- One DLL for SE, AE and VR. `CMakeLists.txt` L80-90 copies to the VR folder unless `RUNTIME_DISABLE_FLAGS` strips VR.
- Addresses use `(SE, AE)` ID pairs. The RE headers use the `RELOCATION_ID(se, ae)` macro. `include/Hooks.h` uses
  `static constexpr REL::RelocationID`. Call-site offsets use `REL::VariantOffset{ se, ae, vr }`, and the VR offset
  always equals the SE one. Lodestar's CommonLib has both (`SKSE/Impl/PCH.h` L660, `REL/Offset.h` L32).
- Runtime branches in the code: `REL::Module::IsAE()` for the player-set marker (`include/Hooks.h` L140), a version
  check against `SKSE::RUNTIME_SSE_1_6_1130` for enemies (L125-128), and `IsVR()` for the player's objectives
  (`source/Hooks.cpp` L24-26).

## 2. `RE::HUDMarkerManager` (CNO's own definition)

`include/RE/H/HUDMarkerManager.h`. Lodestar's CommonLib has no such type.

| Offset | Member (CNO name) | Notes |
|---|---|---|
| 0x0000 | `HUDMarker::ScaleformData scaleformMarkerData[49]` | 0x60 each: four `GFxValue`s `heading` 00, `alpha` 18, `icon` 30 (goto-and-stop frame), `scale` 48 (L28-35). These are the four numbers per marker in `CompassTargetDataA`. |
| 0x1260 | `NiPoint3 position[48]` | One fewer than the data slots. CNO never reads it. |
| 0x14A0 | `BSTArray<RefHandle> locationRefs` | Never read by CNO. |
| 0x14B8 | `float sqRadiusToAddLocation` | Squared radius. CNO reads it in its location hook. |
| 0x14BC | `std::uint32_t currentMarkerIndex` | Count of filled slots. Just after `AddMarker` returns true, `currentMarkerIndex - 1` is the new marker's slot. |
| 0x14C0 | `std::uint32_t unk14C0` | CNO's comment: "Related to locations". |
| size | 0x14C8 | `static_assert` L71 |

- Singleton: `REL::Relocation<HUDMarkerManager*>{ RELOCATION_ID(519611, 406154) }` (L58-62), a data ID, not a pointer to a pointer.
- `HUDMarker::FrameOffsets` (L11-26): a singleton at `RELOCATION_ID(519587, 406118)` holding the base icon frames as
  `uint32`: `quest` 00, `questDoor` 04, `playerSet` 08, `enemy` 0C, `location` 10, `undiscoveredLocation` 14.
  A location's frame is `location` (if `MapMarkerData` has `kCanTravelTo`) or `undiscoveredLocation`, plus
  `type - 1` (L37-45). So the icon number alone tells the kind. Quest vs. quest door: `IsQuestFrame` (L47-52).
- `RE::Compass` (CNO `include/RE/C/Compass.h` L22; Lodestar `RE/C/Compass.h` L24 as `compassTargetData`): a `GFxValue` at
  0x28 that holds the movie's target data array. `Compass::SetMarkers` is `RELOCATION_ID(50775, 51670)` (L18).

## 3. Hooks on the marker pipeline

All five call-site patches go through the SKSE trampoline (`include/Hooks.h` L155-164). CNO's `Hook<5>` wrapper
(`include/utils/Trampoline.h` L12-105) does no byte checks.

Function IDs (`include/Hooks.h` L31-33, L48, L57-58):

| CNO name | SE | AE | Declared type |
|---|---|---|---|
| `HUDMarkerManager::UpdateQuests` | 50826 | 51691 | `bool(const HUDMarkerManager*, TESQuest**, BSTArray<TESQuestTarget>*)` |
| `HUDMarkerManager::UpdateLocations` | 50870 | 51744 | `bool(const HUDMarkerManager*)` |
| `HUDMarkerManager::AddMarker` | 50851 | 51728 | `bool(const HUDMarkerManager*, ScaleformData*, NiPoint3*, const RefHandle&, std::int32_t)` |
| `HUDMenu::ProcessMessage` | 50718 | 51612 | `UI_MESSAGE_RESULTS(const HUDMenu*, UIMessage&)` |
| `Compass::SetMarkers` | 50775 | 51670 | `bool(Compass*)`. On AE it is inlined into `Compass::Update`. |
| `Compass::Update` | 50773 | 51668 | `void(Compass*)` (vfunc 1) |

Patches:

| # | Site (function + offset SE / AE / VR) | Kind | Replaces | CNO handler |
|---|---|---|---|---|
| Q | `UpdateQuests` + 0x114 / 0x180 / 0x114 (L72) | `write_branch<5>` to an xbyak stub (L74-91) | call to `AddMarker` (comment L69) | `UpdateQuests` |
| W1 | `UpdateLocations` + 0x139 / 0x13C / 0x139 (L101) | `write_call<5>` | call to `TESObjectREFR::GetWorldspace` (L98) | `AllowedToShowMapMarker` |
| W2 | `UpdateLocations` + 0x21C / 0x24B / 0x21C (L102) | `write_call<5>` | same | `AllowedToShowMapMarker` |
| L | `UpdateLocations` + 0x450 / 0x473 / 0x450 (L112) | `write_call<5>` | call to `AddMarker` for locations | `UpdateLocations` |
| E | `HUDMenu::ProcessMessage` + 0x15AB / AE 0x1695 below 1.6.1130, 0x1735 from 1.6.1130 / 0x15AB (L122-128) | `write_call<5>` | call to `AddMarker` for enemies | `UpdateEnemies` |
| P | AE: `Compass::Update` + 0xAE. SE/VR: `Compass::SetMarkers` + 0x8D (L139-140) | `write_call<5>` | call to `AddMarker` for the player-set marker | `UpdatePlayerSetMarker` |
| V | `VTABLE_Compass[0]` slot 1 (L61, L166) | `write_vfunc` | `Compass::Update` | `UpdateCompass` |

Handler signatures (`include/Hooks.h` L12-27). Q, L, E and P mirror `AddMarker`:
`bool X(const RE::HUDMarkerManager*, RE::HUDMarker::ScaleformData* a_markerData, RE::NiPoint3* a_pos,
const RE::RefHandle& a_refHandle, std::uint32_t a_markerGotoFrame)`. Q takes a sixth argument, `RE::TESQuestTarget* a_questTargets`.
W is `RE::TESWorldSpace* AllowedToShowMapMarker(const RE::TESObjectREFR* a_marker)`. V is `void UpdateCompass(RE::Compass*)`.

What the arguments carry and what CNO does (`source/Hooks.cpp`):
- **Q** (L9-53). The stub writes `rbx` into `[rsp+0x28]` (the sixth-argument stack slot) and calls the handler, then
  jumps to site + 5 (`include/Hooks.h` L81-87). CNO's comment says `rbx` is the `TESQuestTarget*`, but CNO reads it as a
  struct whose first qword (`unk00`) is the real `TESQuestTarget*` (L37). It then matches that pointer against
  `BGSQuestObjective::targets[j]`. **Inferred:** `rbx` is a cursor into a `BSTArray<TESQuestTarget*>` (cf. Lodestar
  `PlayerCharacter::questTargets`, `RE/P/PlayerCharacter.h` L791/L913), so read `*(TESQuestTarget**)rbx`. CNO's
  `TESQuestTarget` is 0x18 bytes (`include/RE/T/TESQuest.h` L141-158), while Lodestar's is 0x60 (`RE/T/TESQuest.h` L142-162),
  so never use Lodestar's type for it. CNO calls `AddMarker`. If it returns true, CNO resolves the ref with
  `LookupByHandle(a_refHandle)`, walks the player's `objectives` from newest to oldest, and finds the
  `BGSInstancedQuestObjective` whose objective lists that target. The quest is `objective->ownerQuest`.
- **W** (L55-75): see §6.
- **L** (L77-105). The ref is the map-marker reference. CNO computes the squared distance between the "real" positions
  (§5) of player and marker. It adds the marker only if that distance is below `sqRadiusToAddLocation`, and only if
  `bShowUndiscoveredLocationMarkers` is on or `mapData->flags` has `kVisible`. Then it calls `AddMarker` and
  `ProcessLocationMarker`.
- **E** (L107-123). If `bShowEnemyMarkers` is off, CNO returns false without calling `AddMarker`, so the marker is dropped.
  Otherwise it calls `AddMarker` and resolves the ref as `RE::Character`.
- **P** (L125-138). Calls `AddMarker` and resolves the ref (the player-set marker reference).
- **V** (L140-145). Calls the original through the ID (`hooks::Compass::Update`, not a saved vtable pointer), then
  `SetMarkersExtraInfo()`.

The detail is recorded only when `AddMarker` returns true. The index is always `hudMarkerManager->currentMarkerIndex - 1`
(`source/HUDMarkerManager.cpp` L58-60, L108-110, L129-131, L142-144).

## 4. Order: is pairing by index sound?

What CNO relies on:
- The detail's slot in `scaleformMarkerData` (`currentMarkerIndex - 1` right after `AddMarker`) equals the marker's
  position in `CompassTargetDataA` (stride 4). CNO's movie replaces `HUDMenu.SetCompassMarkers`
  (`swf/Compass.as` L54-56) and rebuilds `MarkerList` from `CompassTargetDataA` in the array's order, entry i → `MarkerList[i]`
  (L131-161). `SetFocusedMarkerInfo(..., a_markerIndex)` then picks `MarkerList[a_markerIndex]` (L64-68) using the slot
  index from C++ (`include/Compass.h` L63-68, `source/HUDMarkerManager.cpp` L199-200).
- Strong evidence that slots become the array in slot order: CNO's undiscovered-location trick writes
  `scaleformMarkerData[currentMarkerIndex-1].icon.SetNumber(0)` after `AddMarker` (`source/HUDMarkerManager.cpp` L114-117).
  The movie then shows that marker as "Unknown Location" (icon 0, `swf/Compass.as` L22, L143-151). So the game copies
  the slots into `CompassTargetDataA` after all `AddMarker` calls, with no re-sort.
- Every `AddMarker` call for this update happens before `Compass::Update` writes the array. CNO clears its per-update
  lists only after the original `Compass::Update` returns (§7). The player-set marker is added inside
  `SetMarkers`/`Update` itself (P), before the movie call.

What is uncertain:
- **Dedup.** CNO's comment (`source/Hooks.cpp` L13-17): when several quest targets point at the same ref,
  `AddMarker` "returns the previously-created marker" (via the handle). CNO still takes `currentMarkerIndex - 1`,
  which is only right if that marker was the last one added. Lodestar should read `currentMarkerIndex` before and
  after each call. If it grew by one, the new slot is `before`. If it did not grow but the call returned true, merge into
  the existing entry for that handle (look it up by ref) and add no new row. (**Inferred**, not tested by CNO.)
- **Cap.** There are 49 data slots and 48 positions. CNO never checks for a full manager. **Inferred:** `AddMarker`
  returns false when full and the marker is not written. Recording only on true and keying by slot stays sound.
- **Drops** happen before the slot exists: CNO's own E (setting off) and L (radius, undiscovered) return false.
  Vanilla filters inside `UpdateQuests`/`UpdateLocations` are invisible to us but also happen before `AddMarker`.
- Which caller runs `UpdateQuests`/`UpdateLocations`, and in what order relative to the enemy loop in
  `HUDMenu::ProcessMessage`, is not stated by CNO. Pairing by slot index makes this order irrelevant.

Verdict: pairing by slot index (`currentMarkerIndex - 1` after a true return, with the before/after check) is sound
by CNO's evidence. Pairing by "n-th hook call" is not, because of dedup.

## 5. Names, objective text, distance, height

- **Location name:** `marker->extraList.GetByType<RE::ExtraMapMarker>()->mapData->locationName.GetFullName()`
  (`source/HUDMarkerManager.cpp` L106). Discovered = `mapData->flags` has `kVisible` (L99). Lodestar's `RE/E/ExtraMapMarker.h`
  L81-123 has the same fields (`locationName` 0x00, `flags` 0x10, `type` 0x12, `mapData` at 0x10 of the extra).
- **Actor name:** `NND::NPCNameProvider::GetName(actor)` (L127). It asks NPC Names Distributor for the
  `kEnemyHUD` context and falls back to `actor->GetDisplayFullName()` (`source/NND/NPCNameProvider.cpp` L7-15).
- **Objective text:** `BGSInstancedQuestObjective::GetDisplayTextWithReplacedTags()` is a call to
  `RELOCATION_ID(23229, 23684)` with type `void(const BGSInstancedQuestObjective*, BSString&)`
  (`include/RE/B/BGSInstancedQuestObjective.h` L15-23). Lodestar's header lacks it, and its members are named
  `Objective`/`InstanceState`. The objectives are `player->GetPlayerRuntimeData().objectives` (VR: `GetVRPlayerRuntimeData()`),
  oldest first (`source/Hooks.cpp` L24-31).
  Quest title: `quest->GetFullName()` passed through `ReplaceTagsInQuestText(BSString*, const TESQuest*, uint32 instanceID)` =
  `RELOCATION_ID(23429, 23897)` with `quest->currentInstanceID` (`source/HUDMarkerManager.cpp` L79-80;
  `source/RE/T/TESQuest.cpp` L134-140).
  With `bShowObjectiveAsTarget` off, a quest door's label is the linked door's parent cell name, falling back to its
  worldspace name (`GetTeleportLinkedDoor()`). An actor's label is its NND name (L27-55).
- **Distance and height** (`include/utils/Geometry.h` L61-91, used in `include/Compass.h` L23-24):
  "real position" = `GetPosition()` + (worldspace ONAM `mapOffsetX/Y/Z`) × `mapScale`. Distance is the 3D distance
  between the real positions of player and marker ref. Height is `marker.z - player.z` on the real positions. The units are game units, and
  the movie converts them (`SetUnits`). For a quest door, CNO measures to the **ref the game passed**, i.e. the door
  marker itself, not the linked door. CNO never uses `a_pos`. Facing angle uses the raw `GetPosition()` plus the camera yaw
  (`Geometry.h` L29-59), and a detail is kept only within 10° (35° once focused) (`include/Settings.h` L25-26).

## 6. `bShowInteriorMarkers` (walled cities)

It does **not** add interior-cell markers, despite the name. It patches the two `GetWorldspace` calls in the game's
`UpdateLocations` (W1, W2) with `AllowedToShowMapMarker` (`source/Hooks.cpp` L55-75):

- `markerWs = a_marker->GetWorldspace()`, `playerWs = player->GetWorldspace()`.
- If the setting is on, both are non-null and different, `playerWs->parentWorld == nullptr` (the player is in a root
  worldspace such as Tamriel) and `markerWs->parentWorld == playerWs` (e.g. WhiterunWorld), then **return playerWs**.
- Otherwise return `markerWs`.

The game's own location loop then treats the child-worldspace marker as if it were in the player's worldspace. It
passes the marker to `AddMarker` (through hook L, with CNO's radius check on real positions) with the game's own heading.
There is no extra list and no extra call: the game already iterates those markers and only the worldspace test
rejected them. Not covered: the reverse case (player inside the city, Tamriel's markers), since `playerWs->parentWorld`
is non-null there. Also not covered: grandchild worldspaces. Lodestar needs `TESWorldSpace::parentWorld` (0x158) and
`worldMapOffsetData` (0x1A4, ONAM), both in its `RE/T/TESWorldSpace.h` L216, L224.
**Uncertain:** CNO does not adjust `a_pos`/heading for ONAM offsets. It relies on the cities sharing Tamriel's coordinates,
which their ONAM values should show (check with racer-esp).

## 7. Knowing an update started

CNO has no start-of-update hook. It appends details during the `AddMarker` hooks and clears `facedMarkers`,
`questItems` and `miscQuestItem` at the end of `SetMarkersExtraInfo()` (`source/HUDMarkerManager.cpp` L267-269). That
function runs from the V hook right after the original `Compass::Update`, i.e. after the movie received the
markers. For Lodestar: `Take()` in the `SetCompassMarkers` tap empties the list for the next update. A
`currentMarkerIndex` that is lower than the last recorded slot is a second, cheap "new update" signal (**inferred**:
the game resets it to 0 per update, since slot indices start at 0 in the movie).

## 8. Byte checks before patching

- **Q, L, E, P (AddMarker call sites):** the byte at site must be `0xE8`, and site + 5 + `rel32` (bytes 1-4) must equal
  `AddMarker` (AE ID 51728) or point outside `SkyrimSE.exe`'s image bounds (an earlier SKSE plugin's `write_call<5>`
  trampoline, such as `ScrabsPapyrusExtender.dll` on `UpdateQuests + 0x180`). Each call site saves and chains to its
  prior target; `0xE9` branch hooks (such as CNO) and mismatched in-image calls are still refused.
  Q is patched with a 5-byte jmp (CNO uses `write_branch`). Lodestar's stub must then perform the call and return to
  site + 5 itself, as CNO's does.
- **W1, W2:** `0xE8` at both. Both targets must be the same function (both call `GetWorldspace`). Lodestar's
  CommonLib implements `GetWorldspace` in C++, so it has no address to compare against.
- **Q extra:** the `rbx` argument depends on register allocation in that build. No byte check proves it. As a sanity check,
  the first qword at `rbx` must be one of the matched objective's `targets[]`. CNO silently skips it otherwise (`source/Hooks.cpp` L35-46).
- **V:** before `write_vfunc`, slot 1 of `VTABLE_Compass[0]` should equal `Compass::Update` (AE 51668). If not, another
  mod got there first. CNO's own V does not chain (it calls the ID), so with CNO installed both cannot coexist: refuse if
  `CompassNavigationOverhaul.dll` is loaded.

## 9. Risks

- CNO's last commit (2024-04-14) predates 1.7.x. Lodestar's CommonLib knows `RUNTIME_SSE_1_7_104`. Disassembly of
  `SkyrimSE.exe` 1.7.104.0 (with `versionlib-1-7-104-0.bin`) verified that all seven AE IDs (`51728`, `51691`,
  `51744`, `51612`, `51668`, `406154`, `406118`), all six call-site offsets (`0x180`, `0x13C`, `0x24B`, `0x473`,
  `0x1735`, `0xAE`), the `rbx` `TESQuestTarget**` cursor in `UpdateQuests`, `HUDMarkerManager` offsets (`0x14B8`
  `sqRadiusToAddLocation`, `0x14BC` `currentMarkerIndex`), and `IconFrames` (`+0x00/+0x04/+0x08/+0x0C`) are
  identical to 1.6.1130–1.6.1170. Gate on 1.6.1130–1.7.104 plus the existing call-site byte checks.
- E (`HUDMenu::ProcessMessage` + 0x1735) is the most fragile. Its offset already moved once (1.6.640 → 1.6.1130), and it sits deep in a big function.
- P on AE patches inside `Compass::Update`, the same function Lodestar's movie tap runs under. Order is fine (the add
  comes before the movie call), but any other mod patching `Compass::Update` collides.
- Uncertain in CNO: `AddMarker` dedup behaviour, the cap (49 vs 48), `unk14C0`, `locationRefs`, `position[]`, the
  real type behind `rbx` in Q, and who calls `UpdateQuests`/`UpdateLocations`.
- Every ID CNO uses has both SE and AE values. There is no AE-only or SE-only ID, but P uses a different function per runtime
  (SE `SetMarkers` 50775 + 0x8D vs AE `Update` 51668 + 0xAE), and VR offsets are assumed equal to SE.
- CNO waits 6 s in `SKSEPluginLoad` and installs hooks there (`source/main.cpp` L15, L37). That is irrelevant to Lodestar, but it is why
  CNO's patches are already in place by the time other plugins load.
