Scriptname MCM Hidden
{Lodestar's own version of MCM Helper's global MCM script: allows any mod to check whether MCM Helper's
API is available and read or write another mod's INI settings without MCM Helper installed. Every function
keeps MCM Helper's name and parameters and is implemented in src/surfaces/mcm/HelperNatives.cpp.}

Bool Function IsInstalled() Global Native
Int Function GetVersionCode() Global Native

Bool Function GetModSettingBool(String a_modName, String a_settingName) Global Native
Int Function GetModSettingInt(String a_modName, String a_settingName) Global Native
Float Function GetModSettingFloat(String a_modName, String a_settingName) Global Native
String Function GetModSettingString(String a_modName, String a_settingName) Global Native

Function SetModSettingBool(String a_modName, String a_settingName, Bool a_value) Global Native
Function SetModSettingInt(String a_modName, String a_settingName, Int a_value) Global Native
Function SetModSettingFloat(String a_modName, String a_settingName, Float a_value) Global Native
Function SetModSettingString(String a_modName, String a_settingName, String a_value) Global Native
