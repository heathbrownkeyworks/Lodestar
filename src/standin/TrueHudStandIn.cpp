// TrueHUD.dll stand-in so third-party combat mods (Valhalla Combat Reborn, Poise, Chocolate Poise, Precision,
// etc.) can discover TrueHUD via GetModuleHandle("TrueHUD.dll") + GetProcAddress("RequestPluginAPI").
// Loaded by Lodestar from SKSE\Plugins\Lodestar during SKSEPluginLoad (src/core/TrueHud.cpp, Announce), and only
// when the real SKSE\Plugins\TrueHUD.dll is absent. All API calls are served by Lodestar.dll via the provider
// callback installed with LodestarSetTrueHUDProvider.
#define WIN32_LEAN_AND_MEAN
#include <Windows.h>

#include <atomic>
#include <cstdint>

namespace
{
    using ProviderFn = void* (*)(std::uint8_t);
    std::atomic<ProviderFn> g_provider{ nullptr };
}

extern "C" __declspec(dllexport) void LodestarSetTrueHUDProvider(ProviderFn a_fn) noexcept
{
    g_provider.store(a_fn, std::memory_order_release);
}

extern "C" __declspec(dllexport) void* RequestPluginAPI(std::uint8_t a_interfaceVersion) noexcept
{
    const auto fn = g_provider.load(std::memory_order_acquire);
    return fn ? fn(a_interfaceVersion) : nullptr;
}

BOOL APIENTRY DllMain(HMODULE, DWORD, LPVOID)
{
    return TRUE;
}
