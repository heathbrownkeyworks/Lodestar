#pragma once

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/Settings.h"

// Pure compatibility evaluation rules (no game headers, unit tested in tests/CompatTests.cpp).
// Detects mods that Lodestar replaces outright (real SkyUI, MCM Helper DLL, MCM Recorder) or missing
// required stand-ins so users get an immediate, clear notice instead of mysterious breakage.
namespace Lodestar::Core::Compat
{
    struct Warning
    {
        std::string id;
        std::string title;
        std::string detail;
        std::string severity;  // "error" or "warning"
    };

    struct Environment
    {
        bool skyuiStandInPlugin = false;  // SkyUI_SE.esp is active in load order
        bool skyuiFullPlugin = false;     // active SkyUI_SE.esp is full SkyUI (not Lodestar's stand-in)
        bool skyuiBsaPresent = false;     // Data\SkyUI_SE.bsa exists
        bool mcmHelperDllLoaded = false;  // MCMHelper.dll is loaded
        bool mcmRecorderPlugin = false;   // MCMRecorder.esp is active in load order
        bool looseCraftingSwf = false;    // loose Data\Interface\craftingmenu.swf exists (legacy UI overhaul)
        std::vector<std::string> looseSkyUiSwfs;  // loose SkyUI-dependent menu SWFs under Data/Interface
        bool moreHudInventoryDllLoaded = false;  // AHZmoreHUDInventory.dll is loaded
        bool trueHudDllPresent = false;   // real SKSE\Plugins\TrueHUD.dll is installed
        bool skyMessageRealDllLoaded = false;  // real SkyrimScripting.MessageBox.dll is loaded
        bool moreInformativeConsoleDllLoaded = false;  // MoreInformativeConsole.dll is loaded
    };

    // Inspects the TES4 header's CNAM (author) subrecord from a SkyUI_SE.esp byte prefix.
    // Lodestar's stand-in sets CNAM to "Lodestar" (and includes script-less stand-in quests for all
    // SkyUI FormIDs so saves stay intact), whereas full SkyUI uses "SkyUI Team..." / "schlangster".
    [[nodiscard]] inline bool IsSkyUIStandInHeader(std::span<const std::uint8_t> a_bytes) noexcept
    {
        constexpr std::size_t kRecordHeader = 24;
        if (a_bytes.size() < kRecordHeader) {
            return false;
        }
        if (a_bytes[0] != 'T' || a_bytes[1] != 'E' || a_bytes[2] != 'S' || a_bytes[3] != '4') {
            return false;
        }
        const std::uint32_t dataSize = static_cast<std::uint32_t>(a_bytes[4]) |
                                       (static_cast<std::uint32_t>(a_bytes[5]) << 8) |
                                       (static_cast<std::uint32_t>(a_bytes[6]) << 16) |
                                       (static_cast<std::uint32_t>(a_bytes[7]) << 24);
        const std::size_t end = (std::min)(a_bytes.size(), kRecordHeader + static_cast<std::size_t>(dataSize));
        std::size_t       pos = kRecordHeader;
        while (pos + 6 <= end) {
            const std::uint16_t subSize = static_cast<std::uint16_t>(a_bytes[pos + 4]) |
                                          (static_cast<std::uint16_t>(a_bytes[pos + 5]) << 8);
            const std::size_t   dataStart = pos + 6;
            if (dataStart + subSize > end) {
                break;
            }
            if (a_bytes[pos] == 'C' && a_bytes[pos + 1] == 'N' && a_bytes[pos + 2] == 'A' && a_bytes[pos + 3] == 'M') {
                std::size_t len = subSize;
                while (len > 0 && a_bytes[dataStart + len - 1] == 0) {
                    --len;
                }
                constexpr std::string_view kAuthor = "Lodestar";
                if (len != kAuthor.size()) {
                    return false;
                }
                for (std::size_t i = 0; i < len; ++i) {
                    if (std::tolower(static_cast<unsigned char>(a_bytes[dataStart + i])) !=
                        std::tolower(static_cast<unsigned char>(kAuthor[i]))) {
                        return false;
                    }
                }
                return true;
            }
            pos = dataStart + subSize;
        }
        return false;
    }

    [[nodiscard]] inline std::vector<Warning> Evaluate(const Environment& a_env)
    {
        std::vector<Warning> out;

        if (a_env.skyuiFullPlugin && a_env.skyuiBsaPresent) {
            out.push_back({
                "skyui",
                "SkyUI is still enabled",
                "Full SkyUI_SE.esp and SkyUI_SE.bsa are active. Lodestar replaces SkyUI outright and ships its own stand-in SkyUI_SE.esp — disable SkyUI in your mod manager.",
                "error",
            });
        } else if (a_env.skyuiFullPlugin) {
            out.push_back({
                "skyui",
                "SkyUI is still enabled",
                "Full SkyUI_SE.esp is active instead of Lodestar's stand-in. Lodestar replaces SkyUI outright — disable SkyUI in your mod manager.",
                "error",
            });
        } else if (a_env.skyuiBsaPresent) {
            out.push_back({
                "skyui",
                "SkyUI archive is still enabled",
                "SkyUI_SE.bsa is present in Data. Lodestar replaces SkyUI outright — disable SkyUI in your mod manager so its Flash menus do not conflict.",
                "error",
            });
        } else if (!a_env.skyuiStandInPlugin) {
            out.push_back({
                "skyui-missing",
                "Lodestar's SkyUI_SE.esp stand-in is disabled",
                "SkyUI_SE.esp is not active in your load order. Enable Lodestar's stand-in SkyUI_SE.esp so mods with MCMs can register normally.",
                "warning",
            });
        }

        if (a_env.mcmHelperDllLoaded) {
            out.push_back({
                "mcmhelper",
                "MCM Helper is still enabled",
                "MCMHelper.dll is loaded. Lodestar includes native MCM Helper support — disable MCM Helper in your mod manager.",
                "error",
            });
        }

        if (a_env.mcmRecorderPlugin) {
            out.push_back({
                "mcmrecorder",
                "MCM Recorder is still enabled",
                "MCMRecorder.esp is active. Lodestar replaces MCM Recorder with built-in MCM Memory — disable MCM Recorder in your mod manager.",
                "warning",
            });
        }

        if (a_env.looseCraftingSwf) {
            out.push_back({
                "crafting-swf",
                "Legacy craftingmenu.swf detected",
                "A loose Interface\\craftingmenu.swf is present in Data (typically left over from Nordic UI, Dear Diary, Untarnished UI, or SkyUI). Without SkyUI_SE.bsa it can prevent crafting stations from opening — disable the legacy UI mod or hide that file. In MO2, check the right-pane Data tab under Interface to see which mod provides it.",
                "warning",
            });
        }

        if (!a_env.looseSkyUiSwfs.empty()) {
            std::string files;
            for (std::size_t i = 0; i < a_env.looseSkyUiSwfs.size(); ++i) {
                if (i > 0) {
                    files += ", ";
                }
                files += a_env.looseSkyUiSwfs[i];
            }
            out.push_back({
                "skyui-swfs",
                "Legacy SkyUI menu SWF(s) detected",
                "Loose SkyUI-dependent menu SWF(s) found in Data\\Interface (" + files + "). Without SkyUI_SE.bsa these can crash when opening Inventory, Magic, Container, Barter, or Gift menus. In MO2, check the right-pane Data tab under Interface to find which mod provides them and disable that legacy UI mod or hide those files.",
                "error",
            });
        }

        if (a_env.moreHudInventoryDllLoaded) {
            out.push_back({
                "morehud-inventory",
                "moreHUD Inventory Edition is still enabled",
                "AHZmoreHUDInventory.dll is loaded. It hooks SkyUI's inventorymenu.swf and is replaced by Lodestar's inventory preview cards — disable moreHUD Inventory Edition in your mod manager to prevent inventory crashes.",
                "warning",
            });
        }

        if (a_env.trueHudDllPresent) {
            out.push_back({
                "truehud",
                "TrueHUD is still enabled",
                "TrueHUD.dll is installed. Lodestar now provides native TrueHUD API compatibility for combat mods (Valhalla Combat, Poise, etc.) — disable TrueHUD in your mod manager to avoid overlapping bars.",
                "warning",
            });
        }

        if (a_env.skyMessageRealDllLoaded) {
            out.push_back({
                "skymessage",
                "Papyrus MessageBox is still enabled",
                "SkyrimScripting.MessageBox.dll from Papyrus MessageBox is loaded. Lodestar includes native SkyMessage support — disable Papyrus MessageBox in your mod manager.",
                "warning",
            });
        }

        if (a_env.moreInformativeConsoleDllLoaded) {
            out.push_back({
                "mic",
                "More Informative Console is still enabled",
                "MoreInformativeConsole.dll is loaded. Lodestar includes a built-in reference inspector and console — disable More Informative Console in your mod manager to prevent click-through selection conflicts.",
                "warning",
            });
        }

        return out;
    }

    [[nodiscard]] inline Json ToJson(const std::vector<Warning>& a_warnings)
    {
        Json list = Json::array();
        for (const auto& w : a_warnings) {
            list.push_back({
                { "id", w.id },
                { "title", w.title },
                { "detail", w.detail },
                { "severity", w.severity },
            });
        }
        return list;
    }
}
