Scriptname SKI_WidgetBase extends SKI_QuestBase
{Lodestar's own version of SkyUI's SKI_WidgetBase, the base of HUD widget scripts. Kept by name, variables,
properties and functions for the mods built against SkyUI, so their widget scripts link and a save made with SkyUI
loads their saved state. The functions marked native are in Lodestar's SKSE plugin (src/surfaces/widgets), which
does what SkyUI's widget manager and loader movie did: it gives the widget an ID, loads its movie into the HUD's
_root.WidgetContainer, and calls OnWidgetLoad once the movie is there (docs/design/04-hud-widgets.md).}

; ---- Variables: SkyUI's, with its names, types and defaults, so a save made with SkyUI loads them ----

SKI_WidgetManager _widgetManager
Bool _ready = false
Bool _initialized = false
Int _widgetID = -1
String _widgetRoot = ""
String[] _modes
String _hAnchor = "left"
String _vAnchor = "top"
Float _x = 0.0
Float _y = 0.0
Float _alpha = 100.0

; ---- Properties ----

String Property HUD_MENU = "HUD Menu" AutoReadOnly

String Property WidgetName = "I-forgot-to-set-the-widget name" Auto
{Name of the widget. Used to identify it in the user interface.}

Bool Property RequireExtend = true Auto
{Require extending the widget type instead of using it directly.}

Int Property WidgetID
{Unique ID of the widget. ReadOnly}
	Int Function Get()
		Return _widgetID
	EndFunction
EndProperty

Bool Property Ready
{True once the widget has registered. ReadOnly}
	Bool Function Get()
		Return _initialized
	EndFunction
EndProperty

String Property WidgetRoot
{Path to the root of the widget from _root of HudMenu. ReadOnly}
	String Function Get()
		Return _widgetRoot
	EndFunction
EndProperty

String[] Property Modes
{HUDModes in which the widget is visible}
	String[] Function Get()
		Return _modes
	EndFunction
	Function Set(String[] a_val)
		_modes = a_val
		If Ready
			UpdateWidgetModes()
		EndIf
	EndFunction
EndProperty

String Property HAnchor
{Horizontal anchor point of the widget ["left", "center", "right"]. Default: "left"}
	String Function Get()
		Return _hAnchor
	EndFunction
	Function Set(String a_val)
		_hAnchor = a_val
		If Ready
			UpdateWidgetHAnchor()
		EndIf
	EndFunction
EndProperty

String Property VAnchor
{Vertical anchor point of the widget ["top", "center", "bottom"]. Default: "top"}
	String Function Get()
		Return _vAnchor
	EndFunction
	Function Set(String a_val)
		_vAnchor = a_val
		If Ready
			UpdateWidgetVAnchor()
		EndIf
	EndFunction
EndProperty

Float Property X
{Horizontal position of the widget in pixels at a resolution of 1280x720 [0.0, 1280.0]. Default: 0.0}
	Float Function Get()
		Return _x
	EndFunction
	Function Set(Float a_val)
		_x = a_val
		If Ready
			UpdateWidgetPositionX()
		EndIf
	EndFunction
EndProperty

Float Property Y
{Vertical position of the widget in pixels at a resolution of 1280x720 [0.0, 720.0]. Default: 0.0}
	Float Function Get()
		Return _y
	EndFunction
	Function Set(Float a_val)
		_y = a_val
		If Ready
			UpdateWidgetPositionY()
		EndIf
	EndFunction
EndProperty

Float Property Alpha
{Opacity of the widget [0.0, 100.0]. Default: 0.0}
	Float Function Get()
		Return _alpha
	EndFunction
	Function Set(Float a_val)
		_alpha = a_val
		If Ready
			UpdateWidgetAlpha()
		EndIf
	EndFunction
EndProperty

; ---- Events ----

Event OnInit()
	OnGameReload()
EndEvent

; As SkyUI: the widget's defaults and its OnWidgetInit, once. Then, as SkyUI's manager did once it was ready,
; the widget is given an ID (the one it had, where it is free) and its movie is loaded.
Event OnGameReload()
	_ready = false
	; Keep listening for SKIWF_widgetManagerReady: mods whose widget quests omit SKI_PlayerLoadGameAlias
	; (such as OStim Standalone's three OSexBar quests) rely on this event to re-register after a save load.
	RegisterForModEvent("SKIWF_widgetManagerReady", "OnWidgetManagerReady")
	If !_initialized
		_initialized = true
		If !_modes
			_modes = new String[6]
			_modes[0] = "All"
			_modes[1] = "StealthMode"
			_modes[2] = "Favor"
			_modes[3] = "Swimming"
			_modes[4] = "HorseMode"
			_modes[5] = "WarHorseMode"
		EndIf
		OnWidgetInit()
	EndIf
	CheckVersion()
	_widgetID = Lodestar_RegisterWidget(_widgetID, GetWidgetSource(), self as String)
	If _widgetID != -1
		_widgetRoot = "_root.WidgetContainer." + _widgetID + ".widget"
	Else
		_widgetRoot = ""
	EndIf
EndEvent

; Fired by Lodestar after every load (kPostLoadGame / kNewGame). Widget quests that omit
; SKI_PlayerLoadGameAlias (such as OStim's DomBar/SubBar/ThirdBar) re-register here; quests that already
; ran OnGameReload via OnInit or SKI_PlayerLoadGameAlias skip the duplicate call.
Event OnWidgetManagerReady(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
	If !Lodestar_IsRegistered()
		OnGameReload()
	EndIf
EndEvent

; Handles any custom widget initialization.
Event OnWidgetInit()
EndEvent

Event OnWidgetLoad()
	_ready = true
	OnWidgetReset()
	UpdateWidgetModes()
EndEvent

Event OnWidgetReset()
	UpdateWidgetClientInfo()
	UpdateWidgetHAnchor()
	UpdateWidgetVAnchor()
	UpdateWidgetPositionX()
	UpdateWidgetPositionY()
	UpdateWidgetAlpha()
EndEvent

; ---- What a widget script overrides ----

String Function GetWidgetSource()
	Return ""
EndFunction

String Function GetWidgetType()
	Return ""
EndFunction

; The dimensions of the widget (width, height).
Float[] Function GetDimensions()
	Float[] dim = new Float[2]
	Return dim
EndFunction

; ---- Drawing: calls on the widget's movie, made by the plugin; dropped while the movie is not loaded ----

Function FadeTo(Float a_alpha, Float a_duration)
{Fades the widget to a new alpha over time}
	Float[] args = new Float[2]
	args[0] = a_alpha
	args[1] = a_duration
	Lodestar_SendFloats(_widgetID, "fadeTo", args)
EndFunction

Function TweenTo(Float a_x, Float a_y, Float a_duration)
{Moves the widget to a new x, y position over time}
	Float[] args = new Float[3]
	args[0] = a_x
	args[1] = a_y
	args[2] = a_duration
	Lodestar_SendFloats(_widgetID, "tweenTo", args)
EndFunction

Function TweenToX(Float a_x, Float a_duration)
	TweenTo(a_x, _y, a_duration)
EndFunction

Function TweenToY(Float a_y, Float a_duration)
	TweenTo(_x, a_y, a_duration)
EndFunction

Bool Function IsExtending()
	Return true
EndFunction

Function UpdateWidgetClientInfo()
	Lodestar_SendString(_widgetID, "setClientInfo", self as String)
EndFunction

Function UpdateWidgetAlpha()
	Lodestar_SendFloat(_widgetID, "setAlpha", Alpha)
EndFunction

Function UpdateWidgetHAnchor()
	Lodestar_SendString(_widgetID, "setHAnchor", HAnchor)
EndFunction

Function UpdateWidgetVAnchor()
	Lodestar_SendString(_widgetID, "setVAnchor", VAnchor)
EndFunction

Function UpdateWidgetPositionX()
	Lodestar_SendFloat(_widgetID, "setPositionX", X)
EndFunction

Function UpdateWidgetPositionY()
	Lodestar_SendFloat(_widgetID, "setPositionY", Y)
EndFunction

Function UpdateWidgetModes()
	Lodestar_SendStrings(_widgetID, "setModes", Modes)
EndFunction

; ---- Lodestar's own: in the plugin ----

; True when this widget quest is already registered in the current load generation.
Bool Function Lodestar_IsRegistered() Native

; The widget's ID: a_savedID where it is free, so WidgetRoot stays the same from one load to the next, or else the
; first free one; -1 when all 128 are taken or the widget has no movie. Its movie is loaded at once, and
; OnWidgetLoad called once it is there.
Int Function Lodestar_RegisterWidget(Int a_savedID, String a_source, String a_client) Native

; Calls a_function on the widget's movie with the arguments given. Nothing happens while the movie is not loaded.
Function Lodestar_SendFloat(Int a_widgetID, String a_function, Float a_value) Native
Function Lodestar_SendFloats(Int a_widgetID, String a_function, Float[] a_values) Native
Function Lodestar_SendString(Int a_widgetID, String a_function, String a_value) Native
Function Lodestar_SendStrings(Int a_widgetID, String a_function, String[] a_values) Native
