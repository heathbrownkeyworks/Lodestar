// FlatMapMarkersSSE.dll, as a name only. Community Shaders (and Bottled Shaders, its fork) treats the world map as
// flat art when a module of this name is loaded at SKSE's PostPostLoad: Flat World Map Framework's marker DLL is
// how it knows a paper map is drawn there, and then it keeps its post-processing (Effects11 with an ENB preset's
// grade, its own post-processing, linear lighting, height fog, screen-space GI) off the map. Lodestar draws a
// paper map without FWMF, so it loads this module from SKSE\Plugins\Lodestar while it loads itself
// (src/surfaces/map/Paper.cpp, Announce), and only when FWMF's own DLL is not loaded. It does nothing else.
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID)
{
    return TRUE;
}
