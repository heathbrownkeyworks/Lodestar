Scriptname MCM_ConfigBase extends SKI_ConfigBase
{Lodestar's own version of MCM Helper's MCM_ConfigBase: the base of a mod configuration menu described in
MCM\Config\<folder>\config.json instead of written in Papyrus. Mods built against MCM Helper call these functions
and override its events, so every one keeps MCM Helper's name and parameters. What they do is Lodestar's: the
functions marked native are in Lodestar's SKSE plugin (src/surfaces/mcm/HelperNatives.cpp), which reads the mod's
config and settings and builds its pages.}

; ---------------------------------------------------------------------------------------------------------------
; Events a mod overrides
; ---------------------------------------------------------------------------------------------------------------

; A page of the mod's was opened.
Event OnPageSelect(String a_page)
EndEvent

; The player changed a setting (by its id, "bName:Section").
Event OnSettingChange(String a_ID)
EndEvent

; ---------------------------------------------------------------------------------------------------------------
; The mod's settings: by MCM Helper's id for them, "<name>:<section>"
; ---------------------------------------------------------------------------------------------------------------

Int Function GetModSettingInt(String a_settingName) Native
Bool Function GetModSettingBool(String a_settingName) Native
Float Function GetModSettingFloat(String a_settingName) Native
String Function GetModSettingString(String a_settingName) Native

Function SetModSettingInt(String a_settingName, Int a_value) Native
Function SetModSettingBool(String a_settingName, Bool a_value) Native
Function SetModSettingFloat(String a_settingName, Float a_value) Native
Function SetModSettingString(String a_settingName, String a_value) Native

; The options a menu control offers, set by the script in place of its config's.
Function SetMenuOptions(String a_ID, String[] a_options, String[] a_shortNames) Native

; Builds the page that is shown again.
Function RefreshMenu() Native

; Reads the mod's config and settings. Lodestar's plugin also does it as the menu registers.
Function LoadConfig() Native

; ---------------------------------------------------------------------------------------------------------------
; SkyUI's events, answered from the config by the plugin
; ---------------------------------------------------------------------------------------------------------------

Event OnConfigManagerReady(String a_eventName, String a_strArg, Float a_numArg, Form a_sender)
	parent.OnConfigManagerReady(a_eventName, a_strArg, a_numArg, a_sender)
EndEvent

Function OnPageReset(String a_page) Native
Function OnOptionHighlight(Int a_option) Native
Function OnOptionSelect(Int a_option) Native
Function OnOptionDefault(Int a_option) Native
Function OnOptionSliderOpen(Int a_option) Native
Function OnOptionSliderAccept(Int a_option, Float a_value) Native
Function OnOptionMenuOpen(Int a_option) Native
Function OnOptionMenuAccept(Int a_option, Int a_index) Native
Function OnOptionColorOpen(Int a_option) Native
Function OnOptionColorAccept(Int a_option, Int a_color) Native
Function OnOptionKeyMapChange(Int a_option, Int a_keyCode, String a_conflictControl, String a_conflictName) Native
Function OnOptionInputOpen(Int a_option) Native
Function OnOptionInputAccept(Int a_option, String a_input) Native
String Function GetCustomControl(Int a_keyCode) Native
