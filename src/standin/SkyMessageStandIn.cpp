// Lightweight SKSE stand-in for SkyrimScripting.MessageBox.dll (Papyrus MessageBox).
// Installed directly into SKSE\Plugins\ so mods checking FileExists(), SKSE.GetPluginVersion(),
// or GetModuleHandle("SkyrimScripting.MessageBox.dll") detect it. All SkyMessage Papyrus native
// functions are registered and served by Lodestar.dll (src/surfaces/message/SkyMessage.cpp).
//
// Exports LodestarSkyMessageStandIn so Lodestar.dll can distinguish this stand-in from the
// upstream SkyrimScripting.MessageBox.dll.
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <cstddef>
#include <cstdint>

namespace
{
    constexpr char          kPluginName[] = "SkyrimScripting.MessageBox";
    constexpr std::uint32_t kPluginVersion = 0x01000000u;  // 1.0.0.0 packed
    constexpr std::uint32_t kNoStructUse = 1u << 0;
    constexpr std::uint32_t kAddressLibraryV5 = 1u << 1;
    constexpr std::uint32_t kAddressLibraryPostAE = 1u << 0;
    constexpr std::uint32_t kMinimumSKSE = 0x02000000u;  // 2.0.0.0 packed

    struct StandInPluginInfo
    {
        std::uint32_t infoVersion;
        const char*   name;
        std::uint32_t version;
    };

    // Binary-exact layout of SKSE::PluginVersionData (CommonLibSSE SKSE/Interfaces.h).
    struct StandInPluginVersionData
    {
        std::uint32_t dataVersion;
        std::uint32_t pluginVersion;
        char          pluginName[256];
        char          author[256];
        char          supportEmail[252];
        std::uint32_t versionIndependenceEx;
        std::uint32_t versionIndependence;
        std::uint32_t compatibleVersions[16];
        std::uint32_t xseMinimum;
    };

    static_assert(offsetof(StandInPluginVersionData, dataVersion) == 0x000);
    static_assert(offsetof(StandInPluginVersionData, pluginVersion) == 0x004);
    static_assert(offsetof(StandInPluginVersionData, pluginName) == 0x008);
    static_assert(offsetof(StandInPluginVersionData, author) == 0x108);
    static_assert(offsetof(StandInPluginVersionData, supportEmail) == 0x208);
    static_assert(offsetof(StandInPluginVersionData, versionIndependenceEx) == 0x304);
    static_assert(offsetof(StandInPluginVersionData, versionIndependence) == 0x308);
    static_assert(offsetof(StandInPluginVersionData, compatibleVersions) == 0x30C);
    static_assert(offsetof(StandInPluginVersionData, xseMinimum) == 0x34C);
    static_assert(sizeof(StandInPluginVersionData) == 0x350);
}

extern "C" __declspec(dllexport) constinit StandInPluginVersionData SKSEPlugin_Version = {
    1,
    kPluginVersion,
    "SkyrimScripting.MessageBox",
    "ColdSun",
    "",
    kNoStructUse | kAddressLibraryV5,
    kAddressLibraryPostAE,
    {},
    kMinimumSKSE,
};

extern "C" __declspec(dllexport) bool SKSEPlugin_Query(void*, StandInPluginInfo* a_info)
{
    if (!a_info) {
        return false;
    }
    a_info->infoVersion = 1;
    a_info->name = kPluginName;
    a_info->version = kPluginVersion;
    return true;
}

extern "C" __declspec(dllexport) bool SKSEPlugin_Load(void*)
{
    return true;
}

extern "C" __declspec(dllexport) bool LodestarSkyMessageStandIn()
{
    return true;
}

BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID)
{
    return TRUE;
}
