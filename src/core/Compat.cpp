#include "core/Compat.h"
#include "core/TrueHud.h"
#include "surfaces/message/SkyMessage.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <mutex>

namespace Lodestar::Core::Compat
{
    namespace
    {
        std::mutex           g_lock;
        std::vector<Warning> g_warnings;

        const RE::TESFile* LookupLoadedPlugin(RE::TESDataHandler* a_data, std::string_view a_name)
        {
            if (!a_data) {
                return nullptr;
            }
            if (const auto* full = a_data->LookupLoadedModByName(a_name)) {
                return full;
            }
            return a_data->LookupLoadedLightModByName(a_name);
        }

        bool IsPluginActive(RE::TESDataHandler* a_data, std::string_view a_name)
        {
            return LookupLoadedPlugin(a_data, a_name) != nullptr;
        }

        std::filesystem::path DataFolder()
        {
            wchar_t exe[MAX_PATH]{};
            REX::W32::GetModuleFileNameW(nullptr, exe, MAX_PATH);
            return std::filesystem::path(exe).parent_path() / L"Data";
        }

        bool IsFullSkyUIPlugin(const std::filesystem::path& a_pluginPath, const RE::TESFile* a_file)
        {
            std::ifstream stream{ a_pluginPath, std::ios::binary };
            if (stream) {
                std::array<std::uint8_t, 4096> header{};
                stream.read(reinterpret_cast<char*>(header.data()), static_cast<std::streamsize>(header.size()));
                const auto got = static_cast<std::size_t>(stream.gcount());
                if (got >= 24) {
                    return !IsSkyUIStandInHeader(std::span<const std::uint8_t>{ header.data(), got });
                }
            }
            if (a_file && !a_file->createdBy.empty()) {
                return _stricmp(a_file->createdBy.c_str(), "Lodestar") != 0;
            }
            return false;
        }
    }

    void Check()
    {
        auto*       data = RE::TESDataHandler::GetSingleton();
        Environment env;

        const auto  dataDir = DataFolder();
        const auto* skyuiFile = LookupLoadedPlugin(data, "SkyUI_SE.esp");
        env.skyuiStandInPlugin = skyuiFile != nullptr;
        if (skyuiFile) {
            env.skyuiFullPlugin = IsFullSkyUIPlugin(dataDir / L"SkyUI_SE.esp", skyuiFile);
        }

        std::error_code ec;
        env.skyuiBsaPresent = std::filesystem::exists(dataDir / L"SkyUI_SE.bsa", ec);
        env.mcmHelperDllLoaded = REX::W32::GetModuleHandleW(L"MCMHelper.dll") != nullptr;
        env.mcmRecorderPlugin = IsPluginActive(data, "MCMRecorder.esp");
        env.looseCraftingSwf = std::filesystem::exists(dataDir / L"Interface" / L"craftingmenu.swf", ec);
        static constexpr std::array<const char*, 5> kSkyUiMenuSwfs{
            "inventorymenu.swf",
            "magicmenu.swf",
            "containermenu.swf",
            "bartermenu.swf",
            "giftmenu.swf",
        };
        for (const char* swf : kSkyUiMenuSwfs) {
            if (std::filesystem::exists(dataDir / L"Interface" / swf, ec)) {
                env.looseSkyUiSwfs.emplace_back(swf);
            }
        }
        env.moreHudInventoryDllLoaded = REX::W32::GetModuleHandleW(L"AHZmoreHUDInventory.dll") != nullptr;
        env.trueHudDllPresent = Core::TrueHud::RealDllPresent();
        env.skyMessageRealDllLoaded = Message::SkyMessage::RealDllLoaded();
        env.moreInformativeConsoleDllLoaded = REX::W32::GetModuleHandleW(L"MoreInformativeConsole.dll") != nullptr;
        if (std::filesystem::exists(dataDir / L"Interface" / L"constructibleobjectmenu.swf", ec)) {
            const bool cocksDll = REX::W32::GetModuleHandleW(L"CraftingCategories.dll") != nullptr;
            SKSE::log::info("[compat] loose Interface\\constructibleobjectmenu.swf present (CraftingCategories.dll loaded={})", cocksDll);
        }

        auto warnings = Evaluate(env);
        if (warnings.empty()) {
            SKSE::log::info("[compat] startup check: no conflicting mods detected");
        } else {
            SKSE::log::warn("[compat] startup check: {} compatibility issue(s) detected:", warnings.size());
            for (const auto& w : warnings) {
                SKSE::log::warn("[compat] [{}] {} — {}", w.severity, w.title, w.detail);
            }
        }

        const std::scoped_lock lock{ g_lock };
        g_warnings = std::move(warnings);
    }

    std::vector<Warning> Warnings()
    {
        const std::scoped_lock lock{ g_lock };
        return g_warnings;
    }

    Json WarningsJson()
    {
        const std::scoped_lock lock{ g_lock };
        return ToJson(g_warnings);
    }
}
