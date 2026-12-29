Scriptname SKI_WidgetManager extends SKI_QuestBase
{Lodestar's own version of SkyUI's SKI_WidgetManager. Kept by name, variables and functions because SKI_WidgetBase's
saved variable _widgetManager has its type and widget scripts call it. No quest runs it: Lodestar's stand-in
SkyUI_SE.esp has only the config manager's quest, so no widget is given an ID yet.}

; ---- Variables: SkyUI's, so a save made with SkyUI loads them ----

SKI_WidgetBase[] _widgets
String[] _widgetSources
Int _curWidgetID = 0
Int _widgetCount = 0

String Property HUD_MENU = "HUD Menu" AutoReadOnly

Event OnInit()
	_widgets = new SKI_WidgetBase[128]
	_widgetSources = new String[128]
EndEvent

Event OnGameReload()
	CleanUp()
EndEvent

Event OnMenuOpen(String a_menuName)
EndEvent

Event OnWidgetLoad(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent

Event OnWidgetError(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent

Function InitWidgetLoader()
EndFunction

; No widget is drawn yet: no ID is given.
Int Function RequestWidgetID(SKI_WidgetBase a_client)
	Return -1
EndFunction

Function CreateWidget(Int a_widgetID, String a_widgetSource)
EndFunction

SKI_WidgetBase[] Function GetWidgets()
	SKI_WidgetBase[] widgetsCopy = new SKI_WidgetBase[128]
	Int i = 0
	While _widgets && i < _widgets.Length
		widgetsCopy[i] = _widgets[i]
		i += 1
	EndWhile
	Return widgetsCopy
EndFunction

Function CleanUp()
	_widgetCount = 0
	Int i = 0
	While _widgets && i < _widgets.Length
		If _widgets[i] == None || _widgets[i].GetFormID() == 0
			_widgets[i] = None
			_widgetSources[i] = ""
		Else
			_widgetCount += 1
		EndIf
		i += 1
	EndWhile
EndFunction

Int Function NextWidgetID()
	Return -1
EndFunction
