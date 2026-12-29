Scriptname SKI_ConfigManager extends SKI_QuestBase Hidden
{Lodestar's own version of SkyUI's SKI_ConfigManager, on the quest SKI_ConfigManagerInstance in Lodestar's
SkyUI_SE.esp. Lodestar's plugin keeps the list of menus and draws them; this script keeps SkyUI's list too, under
SkyUI's names, for saves made with SkyUI and for mods that read it (MCM Recorder reads ModNames and ModConfigs).

The plugin sends SKICP_configManagerReady once after each game loads, with this quest as the sender. SkyUI sent it
every few seconds instead; Lodestar's menus register themselves when they start, so nothing needs to poll.}

; SkyUI's names, kept: a save made with SkyUI holds the list under them.
SKI_ConfigBase[] _modConfigs
String[] _modNames
Int _configCount = 0

String Property JOURNAL_MENU
	String Function Get()
		Return "Journal Menu"
	EndFunction
EndProperty

String Property MENU_ROOT
	String Function Get()
		Return "_root.ConfigPanelFader.configPanel"
	EndFunction
EndProperty

; Every registered menu and its mod's name, at the same index. Not in SkyUI 6; MCM Recorder reads them.
SKI_ConfigBase[] Property ModConfigs
	SKI_ConfigBase[] Function Get()
		Return _modConfigs
	EndFunction
EndProperty

String[] Property ModNames
	String[] Function Get()
		Return _modNames
	EndFunction
EndProperty

Int Function GetVersion()
	Return 4
EndFunction

Event OnInit()
	OnGameReload()
EndEvent

Event OnGameReload()
	If !_modConfigs
		_modConfigs = new SKI_ConfigBase[128]
		_modNames = new String[128]
	EndIf
	CleanUp()
EndEvent

; A menu joins the list, or is found in it. Its place in the list, or -1 when the list is full.
Int Function RegisterMod(SKI_ConfigBase a_menu, String a_modName)
	If !a_menu
		Return -1
	EndIf
	If !_modConfigs
		OnGameReload()
	EndIf
	Int i = _modConfigs.Find(a_menu)
	If i < 0
		i = _modConfigs.Find(None)
		If i < 0
			Return -1
		EndIf
		_modConfigs[i] = a_menu
		_configCount += 1
	EndIf
	_modNames[i] = a_modName
	Return i
EndFunction

; A menu leaves the list. Its old place, or -1 when it was not in it.
Int Function UnregisterMod(SKI_ConfigBase a_menu)
	Int i = _modConfigs.Find(a_menu)
	If i >= 0
		_modConfigs[i] = None
		_modNames[i] = ""
		_configCount -= 1
	EndIf
	Return i
EndFunction

; Menus whose mod has been removed since the save was made.
Function CleanUp()
	Int i = 0
	_configCount = 0
	While i < _modConfigs.Length
		If _modConfigs[i] == None || _modConfigs[i].GetFormID() == 0
			_modConfigs[i] = None
			_modNames[i] = ""
		Else
			_configCount += 1
		EndIf
		i += 1
	EndWhile
EndFunction

; Empties the list and asks every menu to register again: SkyUI's cure for a missing menu,
; "setstage SKI_ConfigManagerInstance 1" at the console.
Function ForceReset()
	SendModEvent("SKICP_configManagerReset")
	Int i = 0
	While i < _modConfigs.Length
		_modConfigs[i] = None
		_modNames[i] = ""
		i += 1
	EndWhile
	_configCount = 0
	SendModEvent("SKICP_configManagerReady")
EndFunction

; ---------------------------------------------------------------------------------------------------------------
; SkyUI's handlers for its movie's events and its timer. Lodestar's plugin does their work; they are kept empty
; so that the script has every function SkyUI's had.
; ---------------------------------------------------------------------------------------------------------------

Event OnModSelect(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnPageSelect(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnOptionHighlight(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnOptionSelect(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnOptionDefault(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnKeymapChange(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnSliderSelect(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnSliderAccept(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnMenuSelect(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnMenuAccept(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnColorSelect(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnColorAccept(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnInputSelect(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnInputAccept(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnDialogCancel(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent
Event OnMenuOpen(String a_menuName)
EndEvent
Event OnMenuClose(String a_menuName)
EndEvent
Event OnUpdate()
EndEvent

Int Function NextID()
	Return _modConfigs.Find(None)
EndFunction

Function Log(String a_msg)
	Debug.Trace(self as String + ": " + a_msg)
EndFunction
