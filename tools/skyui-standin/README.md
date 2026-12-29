# SkyUI_SE.esp stand-in

Lodestar ships `data/SkyUI_SE.esp` in place of SkyUI's plugin. It holds the active quest
`SKI_ConfigManagerInstance` (`000802:SkyUI_SE.esp`) plus six script-less `QUST` stand-in records for SkyUI's other
FormIDs — keeping their `DNAM` (`0x0111`: Start Game Enabled + Run Once) and `PlayerAlias` (`ALFR 0x00000014`) slots —
so that:

- plugins with `SkyUI_SE.esp` as a master still load (`MCMHelper.esp`, `b612.esp`, `FSMPM - The FSMP MCM.esp`,
  `TKDodgeAddon.esp` in "Nordic Souls - ENB"; none of them points at any record in it, they only need the file);
- Lodestar's `SKI_ConfigManager` runs on the quest SkyUI's ran on (MCM Recorder, saves made with SkyUI, and
  `SKICP_configManagerReady` senders all expect that FormID);
- scripts calling `Game.GetFormFromFile(0x00000814, "SkyUI_SE.esp")` (or any other SkyUI quest FormID) to check
  whether SkyUI is installed get a valid `Quest` form back without running any SkyUI scripts;
- existing saves made with real SkyUI keep all 6 `PlayerAlias` entries attached in `PlayerRef`'s
  `ExtraAliasInstanceArray` — preventing permanent detachment of `SKI_WidgetManager` (and SkyUI's other 5 quests) if a
  user saves under Lodestar and later switches back to real `SkyUI_SE.esp`.

`project/` is a RacerESP native project (the source). Rebuild and check:

```
racer-esp project build tools\skyui-standin\project -o data\SkyUI_SE.esp
racer-esp validate data\SkyUI_SE.esp --references --xedit-strict
racer-esp verify data\SkyUI_SE.esp
```

## What is in it

| Record | Content |
|---|---|
| TES4 (`project/raw/records/TES4/TES4.00000000.bin`) | Flags `0x200` (ESL), as SkyUI's own plugin. HEDR 1.7, 8 records (the QUST GRUP and 7 quests), next object ID `0x831` (SkyUI's). Author `Lodestar`, master `Skyrim.esm`. Written by hand; if it changes, keep `records/TES4/TES4.00000000.jsonc` `header.data_size` equal to the body length. |
| QUST `01000802` `SKI_ConfigManagerInstance` | The record from SkyUI 6.11's plugin, unchanged: Start Game Enabled (DNAM `0x0119`); script `SKI_ConfigManager` (no properties); alias 0 `PlayerRef` forced to the player with `SKI_PlayerLoadGameAlias`; stage 1 runs `SKI_QF_ConfigManagerInstance.Fragment_0` (`ForceReset()` on the manager), whose script has the property `Alias_PlayerRef`. |
| QUST `0100080A` `SKI_SettingsManagerInstance` | Script-less stand-in matching SkyUI (`DNAM 0x0111`, `ANAM 2`, alias 1 `PlayerAlias` forced to `0x14`, no `VMAD`) so `GetFormFromFile` works and `PlayerRef` keeps its alias across SkyUI ↔ Lodestar swaps. |
| QUST `01000814` `SKI_MainInstance` | Script-less stand-in matching SkyUI (`DNAM 0x0111`, `ANAM 1`, alias 0 `PlayerAlias` forced to `0x14`, no `VMAD`). |
| QUST `01000820` `SKI_ConfigMenuInstance` | Script-less stand-in matching SkyUI (`DNAM 0x0111`, `ANAM 1`, alias 0 `PlayerAlias` forced to `0x14`, no `VMAD`). |
| QUST `01000822` `SKI_ActiveEffectsWidgetInstance` | Script-less stand-in matching SkyUI (`DNAM 0x0111`, `ANAM 1`, alias 0 `PlayerAlias` forced to `0x14`, no `VMAD`). |
| QUST `01000824` `SKI_WidgetManagerInstance` | Script-less stand-in matching SkyUI (`DNAM 0x0111`, `ANAM 1`, alias 0 `PlayerAlias` forced to `0x14`, no `VMAD`). |
| QUST `0100082A` `SKI_FavoritesManagerInstance` | Script-less stand-in matching SkyUI (`DNAM 0x0111`, `ANAM 1`, alias 0 `PlayerAlias` forced to `0x14`, no `VMAD`). |

## Why ESL-flagged

SkyUI's `SkyUI_SE.esp` is an ESL-flagged ESP, and the stand-in keeps the same flag so the game places it the same
way and `0x802` resolves the same. A plugin stores a master's FormIDs relative to its master list, not to the
master's flag, so the four plugins resolve against either; keeping SkyUI's flag avoids any difference.

## The fragment script

`data/Source/Scripts/SKI_QF_ConfigManagerInstance.psc`, compiled to `data/Scripts/` with the same command as the
other `SKI_` scripts (`docs/design/03-mcm-replacement.md`, "Step 1 done").

## Clean-room `skyui/buttonart.swf`

Third-party Scaleform menus built against SkyUI's SWF SDK (Screen Archer Menu, The Dragonborn's Bestiary,
SkyInteract, Biggie Traits' `HomeownerPapers.swf`, Character Suggestor, Player Name Randomizer, QuickLoot IE)
declare an SWF `ImportAssets2` dependency on `skyui/buttonart.swf` (`ButtonArt`). When SkyUI is disabled in favor
of Lodestar, `BSScaleformManager::LoadMovieEx` fails to load those movies — Screen Archer Menu (`samrim.dll`)
responds to `LoadMovieEx` returning `false` by calling `SKSE::stl::report_and_fail("SkyUI SE must be installed.")`,
showing a modal Windows error box and terminating the game.

Lodestar ships a clean-room `data/Interface/skyui/buttonart.swf` built from scratch by `tools/skyui-standin/build_buttonart.py`
using Lodestar's OFL-licensed Jost font outlines and original vector keycaps (zero external SWF imports, 323 frames,
`stop()` on frame 1, exporting `ButtonArt` with the standard `Keyboard`/`Mouse`/`Gamepad`/`Reserved`/`Unused`/`PS3`
frame layout):

```
python tools/skyui-standin/build_buttonart.py
```
