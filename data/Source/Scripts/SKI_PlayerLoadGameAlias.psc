Scriptname SKI_PlayerLoadGameAlias extends ReferenceAlias
{Lodestar's own version of SkyUI's SKI_PlayerLoadGameAlias. Mods put it on a player alias of their quest so the
quest hears when a game has loaded. Kept by name, since 39 plugins in a typical load order attach it.}

Event OnPlayerLoadGame()
	SKI_QuestBase owner = GetOwningQuest() as SKI_QuestBase
	If owner
		owner.OnGameReload()
	EndIf
EndEvent
