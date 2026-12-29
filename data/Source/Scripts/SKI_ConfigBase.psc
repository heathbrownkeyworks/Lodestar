Scriptname SKI_ConfigBase extends SKI_QuestBase
{Lodestar's own version of SkyUI's SKI_ConfigBase: the base of every mod configuration menu.

Mods are built against SkyUI's names, so every function, property and event here keeps SkyUI's name and
parameters. What they do is Lodestar's: the functions marked native are in Lodestar's SKSE plugin, which holds
the page, sends it to Lodestar's menu and calls the mod's events when the player acts. Papyrus is left only where
it must be: the events a mod overrides, the constants, and the few functions that put the script in an option's
state (GotoState) before calling that state's event.

Functions named Lodestar_ are Lodestar's own and not part of SkyUI's API.}

; ---------------------------------------------------------------------------------------------------------------
; Properties
; ---------------------------------------------------------------------------------------------------------------

; SkyUI's name for it, kept: a save made with SkyUI holds it under this name, so a menu that has run its
; OnConfigInit does not run it again (which would reset the mod's settings).
SKI_ConfigManager _configManager
Bool _initialized = false
Bool _lodestarOpen = false
Bool _lodestarResetting = false

; Set by the mod, usually in OnConfigInit.
String Property ModName Auto
String[] Property Pages Auto

; The page being drawn or shown: "" for the mod's opening page.
String Property CurrentPage
	String Function Get()
		Return Lodestar_CurrentPage()
	EndFunction
EndProperty

; MCM Recorder's additions to SkyUI's script (it ships its own SKI_ConfigBase): the page's name with a stand-in
; for the opening page, the options of the last list dialog, and the option whose dialog is open.
String Property PageNameOrDefault
	String Function Get()
		String page = Lodestar_CurrentPage()
		If page
			Return page
		EndIf
		Return "SKYUI_DEFAULT_PAGE"
	EndFunction
EndProperty
String[] Property MostRecentlyConfiguredMenuDialogOptions Auto
Int Property _activeOption = -1 Auto

; SkyUI's movie, which Lodestar does not use. Kept for mods that read them.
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

Int Property STATE_DEFAULT
	Int Function Get()
		Return 0
	EndFunction
EndProperty
Int Property STATE_RESET
	Int Function Get()
		Return 1
	EndFunction
EndProperty
Int Property STATE_SLIDER
	Int Function Get()
		Return 2
	EndFunction
EndProperty
Int Property STATE_MENU
	Int Function Get()
		Return 3
	EndFunction
EndProperty
Int Property STATE_COLOR
	Int Function Get()
		Return 4
	EndFunction
EndProperty
Int Property STATE_INPUT
	Int Function Get()
		Return 5
	EndFunction
EndProperty

Int Property OPTION_TYPE_EMPTY
	Int Function Get()
		Return 0
	EndFunction
EndProperty
Int Property OPTION_TYPE_HEADER
	Int Function Get()
		Return 1
	EndFunction
EndProperty
Int Property OPTION_TYPE_TEXT
	Int Function Get()
		Return 2
	EndFunction
EndProperty
Int Property OPTION_TYPE_TOGGLE
	Int Function Get()
		Return 3
	EndFunction
EndProperty
Int Property OPTION_TYPE_SLIDER
	Int Function Get()
		Return 4
	EndFunction
EndProperty
Int Property OPTION_TYPE_MENU
	Int Function Get()
		Return 5
	EndFunction
EndProperty
Int Property OPTION_TYPE_COLOR
	Int Function Get()
		Return 6
	EndFunction
EndProperty
Int Property OPTION_TYPE_KEYMAP
	Int Function Get()
		Return 7
	EndFunction
EndProperty
Int Property OPTION_TYPE_INPUT
	Int Function Get()
		Return 8
	EndFunction
EndProperty

Int Property OPTION_FLAG_NONE
	Int Function Get()
		Return 0
	EndFunction
EndProperty
Int Property OPTION_FLAG_DISABLED
	Int Function Get()
		Return 1
	EndFunction
EndProperty
Int Property OPTION_FLAG_HIDDEN
	Int Function Get()
		Return 2
	EndFunction
EndProperty
Int Property OPTION_FLAG_WITH_UNMAP
	Int Function Get()
		Return 4
	EndFunction
EndProperty

Int Property LEFT_TO_RIGHT
	Int Function Get()
		Return 1
	EndFunction
EndProperty
Int Property TOP_TO_BOTTOM
	Int Function Get()
		Return 2
	EndFunction
EndProperty

; ---------------------------------------------------------------------------------------------------------------
; Events a mod overrides
; ---------------------------------------------------------------------------------------------------------------

Event OnConfigInit()
EndEvent

Event OnConfigRegister()
EndEvent

Event OnConfigOpen()
EndEvent

Event OnConfigClose()
EndEvent

Event OnPageReset(String a_page)
EndEvent

Event OnOptionHighlight(Int a_option)
EndEvent

Event OnOptionSelect(Int a_option)
EndEvent

Event OnOptionDefault(Int a_option)
EndEvent

Event OnOptionSliderOpen(Int a_option)
EndEvent

Event OnOptionSliderAccept(Int a_option, Float a_value)
EndEvent

Event OnOptionMenuOpen(Int a_option)
EndEvent

Event OnOptionMenuAccept(Int a_option, Int a_index)
EndEvent

Event OnOptionColorOpen(Int a_option)
EndEvent

Event OnOptionColorAccept(Int a_option, Int a_color)
EndEvent

Event OnOptionKeyMapChange(Int a_option, Int a_keyCode, String a_conflictControl, String a_conflictName)
EndEvent

Event OnOptionInputOpen(Int a_option)
EndEvent

Event OnOptionInputAccept(Int a_option, String a_input)
EndEvent

; The same, for an option added with a state name: called with the script in that state.
Event OnSelectST()
EndEvent

Event OnHighlightST()
EndEvent

Event OnDefaultST()
EndEvent

Event OnSliderOpenST()
EndEvent

Event OnSliderAcceptST(Float a_value)
EndEvent

Event OnMenuOpenST()
EndEvent

Event OnMenuAcceptST(Int a_index)
EndEvent

Event OnColorOpenST()
EndEvent

Event OnColorAcceptST(Int a_color)
EndEvent

Event OnKeyMapChangeST(Int a_keyCode, String a_conflictControl, String a_conflictName)
EndEvent

Event OnInputOpenST()
EndEvent

Event OnInputAcceptST(String a_input)
EndEvent

; The name of what a mod uses the key for, or "": asked before another mod's menu takes the key.
String Function GetCustomControl(Int a_keyCode)
	Return ""
EndFunction

Int Function GetVersion()
	Return 1
EndFunction

Event OnVersionUpdate(Int a_version)
EndEvent

; ---------------------------------------------------------------------------------------------------------------
; Building a page: only inside OnPageReset
; ---------------------------------------------------------------------------------------------------------------

Function SetCursorFillMode(Int a_fillMode) Native
Function SetCursorPosition(Int a_position) Native

Int Function AddEmptyOption() Native
Int Function AddHeaderOption(String a_text, Int a_flags = 0) Native
Int Function AddTextOption(String a_text, String a_value, Int a_flags = 0) Native
Int Function AddToggleOption(String a_text, Bool a_checked, Int a_flags = 0) Native
Int Function AddSliderOption(String a_text, Float a_value, String a_formatString = "{0}", Int a_flags = 0) Native
Int Function AddMenuOption(String a_text, String a_value, Int a_flags = 0) Native
Int Function AddColorOption(String a_text, Int a_color, Int a_flags = 0) Native
Int Function AddKeyMapOption(String a_text, Int a_keyCode, Int a_flags = 0) Native
Int Function AddInputOption(String a_text, String a_value, Int a_flags = 0) Native

Function AddTextOptionST(String a_stateName, String a_text, String a_value, Int a_flags = 0) Native
Function AddToggleOptionST(String a_stateName, String a_text, Bool a_checked, Int a_flags = 0) Native
Function AddSliderOptionST(String a_stateName, String a_text, Float a_value, String a_formatString = "{0}", Int a_flags = 0) Native
Function AddMenuOptionST(String a_stateName, String a_text, String a_value, Int a_flags = 0) Native
Function AddColorOptionST(String a_stateName, String a_text, Int a_color, Int a_flags = 0) Native
Function AddKeyMapOptionST(String a_stateName, String a_text, Int a_keyCode, Int a_flags = 0) Native
Function AddInputOptionST(String a_stateName, String a_text, String a_value, Int a_flags = 0) Native

Int Function AddOption(Int a_optionType, String a_text, String a_strValue, Float a_numValue, Int a_flags) Native
Function AddOptionST(String a_stateName, Int a_optionType, String a_text, String a_strValue, Float a_numValue, Int a_flags) Native

; A logo or picture in place of the options: a .dds or .swf under Interface\, at x, y.
Function LoadCustomContent(String a_source, Float a_x = 0.0, Float a_y = 0.0) Native
Function UnloadCustomContent() Native

; ---------------------------------------------------------------------------------------------------------------
; Changing the page while it is shown: not inside OnPageReset
; ---------------------------------------------------------------------------------------------------------------

Function SetTitleText(String a_text) Native
Function SetInfoText(String a_text) Native
; Draws the page again. While Lodestar's menu does not show this mod, only a script that opened the config
; (MCM memory or MCM Recorder) is working its page: rebuild the current page in place without firing
; OnConfigClose/OnConfigOpen, and never run during gameplay or recursively from OnConfigClose.
Function ForcePageReset()
	If Lodestar_MenuOpen()
		Lodestar_ForcePageReset()
	ElseIf _lodestarOpen && !_lodestarResetting
		_lodestarResetting = true
		String page = CurrentPage
		SetPage(page, Pages.Find(page))
		_lodestarResetting = false
	EndIf
EndFunction

Function SetOptionFlags(Int a_option, Int a_flags, Bool a_noUpdate = false) Native
Function SetTextOptionValue(Int a_option, String a_value, Bool a_noUpdate = false) Native
Function SetToggleOptionValue(Int a_option, Bool a_checked, Bool a_noUpdate = false) Native
Function SetSliderOptionValue(Int a_option, Float a_value, String a_formatString = "{0}", Bool a_noUpdate = false) Native
Function SetMenuOptionValue(Int a_option, String a_value, Bool a_noUpdate = false) Native
Function SetColorOptionValue(Int a_option, Int a_color, Bool a_noUpdate = false) Native
Function SetKeyMapOptionValue(Int a_option, Int a_keyCode, Bool a_noUpdate = false) Native
Function SetInputOptionValue(Int a_option, String a_value, Bool a_noUpdate = false) Native

Function SetOptionValues(Int a_index, String a_strValue, Float a_numValue, Bool a_noUpdate = false) Native
Function SetOptionStrValue(Int a_index, String a_strValue, Bool a_noUpdate = false) Native
Function SetOptionNumValue(Int a_index, Float a_numValue, Bool a_noUpdate = false) Native

; The same, for an option added with a state name. With no state name, the state the script is in.
Function SetOptionFlagsST(Int a_flags, Bool a_noUpdate = false, String a_stateName = "")
	SetOptionFlags(Lodestar_OptionOfState(Lodestar_StateNamed(a_stateName)), a_flags, a_noUpdate)
EndFunction

Function SetTextOptionValueST(String a_value, Bool a_noUpdate = false, String a_stateName = "")
	SetTextOptionValue(Lodestar_OptionOfState(Lodestar_StateNamed(a_stateName)), a_value, a_noUpdate)
EndFunction

Function SetToggleOptionValueST(Bool a_checked, Bool a_noUpdate = false, String a_stateName = "")
	SetToggleOptionValue(Lodestar_OptionOfState(Lodestar_StateNamed(a_stateName)), a_checked, a_noUpdate)
EndFunction

Function SetSliderOptionValueST(Float a_value, String a_formatString = "{0}", Bool a_noUpdate = false, String a_stateName = "")
	SetSliderOptionValue(Lodestar_OptionOfState(Lodestar_StateNamed(a_stateName)), a_value, a_formatString, a_noUpdate)
EndFunction

Function SetMenuOptionValueST(String a_value, Bool a_noUpdate = false, String a_stateName = "")
	SetMenuOptionValue(Lodestar_OptionOfState(Lodestar_StateNamed(a_stateName)), a_value, a_noUpdate)
EndFunction

Function SetColorOptionValueST(Int a_color, Bool a_noUpdate = false, String a_stateName = "")
	SetColorOptionValue(Lodestar_OptionOfState(Lodestar_StateNamed(a_stateName)), a_color, a_noUpdate)
EndFunction

Function SetKeyMapOptionValueST(Int a_keyCode, Bool a_noUpdate = false, String a_stateName = "")
	SetKeyMapOptionValue(Lodestar_OptionOfState(Lodestar_StateNamed(a_stateName)), a_keyCode, a_noUpdate)
EndFunction

Function SetInputOptionValueST(String a_value, Bool a_noUpdate = false, String a_stateName = "")
	SetInputOptionValue(Lodestar_OptionOfState(Lodestar_StateNamed(a_stateName)), a_value, a_noUpdate)
EndFunction

; Where an option added with a state name stands on the page, or -1.
Int Function GetStateOptionIndex(String a_stateName)
	Int option = Lodestar_OptionOfState(Lodestar_StateNamed(a_stateName))
	If option < 0
		Return -1
	EndIf
	Return option % 256
EndFunction

; ---------------------------------------------------------------------------------------------------------------
; Dialogs: inside the matching Open event
; ---------------------------------------------------------------------------------------------------------------

Function SetSliderDialogStartValue(Float a_value) Native
Function SetSliderDialogDefaultValue(Float a_value) Native
Function SetSliderDialogRange(Float a_minValue, Float a_maxValue) Native
Function SetSliderDialogInterval(Float a_value) Native

Function SetMenuDialogOptions(String[] a_options)
	MostRecentlyConfiguredMenuDialogOptions = a_options
	Lodestar_SetMenuDialogOptions(a_options)
EndFunction
Function SetMenuDialogStartIndex(Int a_value) Native
Function SetMenuDialogDefaultIndex(Int a_value) Native

Function SetColorDialogStartColor(Int a_color) Native
Function SetColorDialogDefaultColor(Int a_color) Native

Function SetInputDialogStartText(String a_text) Native

; A question over the menu. The script waits until the player answers: true for accept.
Bool Function ShowMessage(String a_message, Bool a_withCancel = true, String a_acceptLabel = "$Accept", String a_cancelLabel = "$Cancel")
	; With the menu not showing this mod there is no one to ask: a script is working the page (MCM Recorder playing
	; a recording), and the answer is yes, as MCM Recorder's own version of this script gives.
	If !Lodestar_MenuOpen()
		Return true
	EndIf
	If !Lodestar_OpenMessage(a_message, a_withCancel, a_acceptLabel, a_cancelLabel)
		Error("Called ShowMessage() while another message was already open")
		Return false
	EndIf
	While Lodestar_MessageOpen()
		Utility.WaitMenuMode(0.1)
	EndWhile
	Return Lodestar_MessageResult()
EndFunction

; ---------------------------------------------------------------------------------------------------------------
; Called by Lodestar's plugin. SkyUI's names, kept because mods call some of them (VioLens calls SetPage).
; ---------------------------------------------------------------------------------------------------------------

Event OnInit()
	OnGameReload()
EndEvent

Event OnGameReload()
	If !_initialized
		_initialized = true
		OnConfigInit()
		Debug.Trace(self as String + " INITIALIZED")
	EndIf
	RegisterForModEvent("SKICP_configManagerReady", "OnConfigManagerReady")
	RegisterForModEvent("SKICP_configManagerReset", "OnConfigManagerReset")
	CheckVersion()
	Lodestar_Register()
EndEvent

; The manager has started, after a game has loaded: the menu goes into its list.
Event OnConfigManagerReady(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
	SKI_ConfigManager manager = a_sender as SKI_ConfigManager
	If manager && _configManager != manager
		If manager.RegisterMod(self, ModName) >= 0
			_configManager = manager
			OnConfigRegister()
			Debug.Trace(self as String + ": Registered " + ModName + " at MCM.")
		EndIf
	EndIf
	Lodestar_Register()
EndEvent

Event OnConfigManagerReset(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
	_configManager = None
EndEvent

Function OpenConfig()
	_lodestarOpen = true
	OnConfigOpen()
	SetPage("", -1)
EndFunction

Function CloseConfig()
	_lodestarOpen = false
	OnConfigClose()
	ClearOptionBuffers()
EndFunction

Function SetPage(String a_page, Int a_index)
	Lodestar_BeginPage(a_page, a_index)
	OnPageReset(a_page)
	Lodestar_EndPage()
EndFunction

Function ClearOptionBuffers() Native
Function WriteOptionBuffers() Native

Function SelectOption(Int a_index)
	String optionState = Lodestar_StateOfIndex(a_index)
	If optionState != ""
		String oldState = GetState()
		GotoState(optionState)
		OnSelectST()
		GotoState(oldState)
	Else
		OnOptionSelect(a_index + Lodestar_PageNumber() * 256)
	EndIf
EndFunction

Function HighlightOption(Int a_index)
	Lodestar_BeginHighlight()
	If a_index != -1
		String optionState = Lodestar_StateOfIndex(a_index)
		If optionState != ""
			String oldState = GetState()
			GotoState(optionState)
			OnHighlightST()
			GotoState(oldState)
		Else
			OnOptionHighlight(a_index + Lodestar_PageNumber() * 256)
		EndIf
	EndIf
	Lodestar_EndHighlight()
EndFunction

Function ResetOption(Int a_index)
	String optionState = Lodestar_StateOfIndex(a_index)
	If optionState != ""
		String oldState = GetState()
		GotoState(optionState)
		OnDefaultST()
		GotoState(oldState)
	Else
		OnOptionDefault(a_index + Lodestar_PageNumber() * 256)
	EndIf
EndFunction

Function RemapKey(Int a_index, Int a_keyCode, String a_conflictControl, String a_conflictName)
	String optionState = Lodestar_StateOfIndex(a_index)
	If optionState != ""
		String oldState = GetState()
		GotoState(optionState)
		OnKeyMapChangeST(a_keyCode, a_conflictControl, a_conflictName)
		GotoState(oldState)
	Else
		OnOptionKeyMapChange(a_index + Lodestar_PageNumber() * 256, a_keyCode, a_conflictControl, a_conflictName)
	EndIf
EndFunction

; A dialog is about to open: the mod sets its range, its options, its colour or its text.
Function RequestSliderDialogData(Int a_index)
	_activeOption = a_index + Lodestar_PageNumber() * 256
	Lodestar_BeginDialog(STATE_SLIDER, a_index)
	String optionState = Lodestar_StateOfIndex(a_index)
	If optionState != ""
		String oldState = GetState()
		GotoState(optionState)
		OnSliderOpenST()
		GotoState(oldState)
	Else
		OnOptionSliderOpen(a_index + Lodestar_PageNumber() * 256)
	EndIf
	Lodestar_EndDialog()
EndFunction

Function RequestMenuDialogData(Int a_index)
	_activeOption = a_index + Lodestar_PageNumber() * 256
	Lodestar_BeginDialog(STATE_MENU, a_index)
	String optionState = Lodestar_StateOfIndex(a_index)
	If optionState != ""
		String oldState = GetState()
		GotoState(optionState)
		OnMenuOpenST()
		GotoState(oldState)
	Else
		OnOptionMenuOpen(a_index + Lodestar_PageNumber() * 256)
	EndIf
	Lodestar_EndDialog()
EndFunction

Function RequestColorDialogData(Int a_index)
	_activeOption = a_index + Lodestar_PageNumber() * 256
	Lodestar_BeginDialog(STATE_COLOR, a_index)
	String optionState = Lodestar_StateOfIndex(a_index)
	If optionState != ""
		String oldState = GetState()
		GotoState(optionState)
		OnColorOpenST()
		GotoState(oldState)
	Else
		OnOptionColorOpen(a_index + Lodestar_PageNumber() * 256)
	EndIf
	Lodestar_EndDialog()
EndFunction

Function RequestInputDialogData(Int a_index)
	_activeOption = a_index + Lodestar_PageNumber() * 256
	Lodestar_BeginDialog(STATE_INPUT, a_index)
	String optionState = Lodestar_StateOfIndex(a_index)
	If optionState != ""
		String oldState = GetState()
		GotoState(optionState)
		OnInputOpenST()
		GotoState(oldState)
	Else
		OnOptionInputOpen(a_index + Lodestar_PageNumber() * 256)
	EndIf
	Lodestar_EndDialog()
EndFunction

; The player accepted a dialog: the mod hears the value.
Function SetSliderValue(Float a_value)
	If _activeOption < 0
		Return
	EndIf
	Int index = _activeOption % 256
	String optionState = Lodestar_StateOfIndex(index)
	If optionState != ""
		String oldState = GetState()
		GotoState(optionState)
		OnSliderAcceptST(a_value)
		GotoState(oldState)
	Else
		OnOptionSliderAccept(_activeOption, a_value)
	EndIf
	_activeOption = -1
EndFunction

Function SetMenuIndex(Int a_index)
	If _activeOption < 0
		Return
	EndIf
	Int index = _activeOption % 256
	String optionState = Lodestar_StateOfIndex(index)
	If optionState != ""
		String oldState = GetState()
		GotoState(optionState)
		OnMenuAcceptST(a_index)
		GotoState(oldState)
	Else
		OnOptionMenuAccept(_activeOption, a_index)
	EndIf
	_activeOption = -1
EndFunction

Function SetColorValue(Int a_color)
	If _activeOption < 0
		Return
	EndIf
	Int index = _activeOption % 256
	String optionState = Lodestar_StateOfIndex(index)
	If optionState != ""
		String oldState = GetState()
		GotoState(optionState)
		OnColorAcceptST(a_color)
		GotoState(oldState)
	Else
		OnOptionColorAccept(_activeOption, a_color)
	EndIf
	_activeOption = -1
EndFunction

Function SetInputText(String a_text)
	If _activeOption < 0
		Return
	EndIf
	Int index = _activeOption % 256
	String optionState = Lodestar_StateOfIndex(index)
	If optionState != ""
		String oldState = GetState()
		GotoState(optionState)
		OnInputAcceptST(a_text)
		GotoState(oldState)
	Else
		OnOptionInputAccept(_activeOption, a_text)
	EndIf
	_activeOption = -1
EndFunction

; Kept from SkyUI, where the movie answered ShowMessage through a mod event. Lodestar answers through its plugin.
Event OnMessageDialogClose(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
EndEvent

Function Error(String a_msg)
	Debug.Trace(self as String + " ERROR: " + a_msg)
EndFunction

; ---------------------------------------------------------------------------------------------------------------
; Lodestar's own: the plugin's side of the functions above
; ---------------------------------------------------------------------------------------------------------------

; The state name an ST function means: the one given, or else the state the script is in.
String Function Lodestar_StateNamed(String a_stateName)
	If a_stateName == ""
		Return GetState()
	EndIf
	Return a_stateName
EndFunction

Function Lodestar_Register() Native
Bool Function Lodestar_MenuOpen() Native
Function Lodestar_ForcePageReset() Native
String Function Lodestar_CurrentPage() Native
Int Function Lodestar_PageNumber() Native
Function Lodestar_BeginPage(String a_page, Int a_index) Native
Function Lodestar_EndPage() Native
String Function Lodestar_StateOfIndex(Int a_index) Native
Int Function Lodestar_OptionOfState(String a_stateName) Native
Function Lodestar_BeginHighlight() Native
Function Lodestar_EndHighlight() Native
Function Lodestar_BeginDialog(Int a_kind, Int a_index) Native
Function Lodestar_EndDialog() Native
Function Lodestar_SetMenuDialogOptions(String[] a_options) Native
Bool Function Lodestar_OpenMessage(String a_message, Bool a_withCancel, String a_acceptLabel, String a_cancelLabel) Native
Bool Function Lodestar_MessageOpen() Native
Bool Function Lodestar_MessageResult() Native
