Scriptname SKI_QuestBase extends Quest
{Lodestar's own version of SkyUI's SKI_QuestBase. The base of quests that want to know when a game has loaded
and when their version changes. Kept by name and signature for the mods built against SkyUI.}

Int Property CurrentVersion Auto Hidden

; A save has loaded. SKI_PlayerLoadGameAlias calls it, and Lodestar's plugin calls it on every mod menu.
Event OnGameReload()
EndEvent

; The script's version went up since the save was made.
Event OnVersionUpdate(Int a_version)
EndEvent

Function CheckVersion()
	Int version = GetVersion()
	If CurrentVersion < version
		OnVersionUpdateBase(version)
		OnVersionUpdate(version)
		CurrentVersion = version
	EndIf
EndFunction

Int Function GetVersion()
	Return 1
EndFunction

Function OnVersionUpdateBase(Int a_version)
EndFunction
