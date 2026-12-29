#include "core/SceneDirector.h"

#include <array>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>

#include "core/SceneDirectorRules.h"

namespace Lodestar::Core::SceneDirector
{
    namespace
    {
        struct Stamp
        {
            bool                            exists = false;
            std::filesystem::file_time_type written{};
            std::uintmax_t                  size = 0;

            bool operator==(const Stamp&) const = default;
        };

        using Clock = std::chrono::steady_clock;

        constexpr auto kIniPollInterval = std::chrono::seconds(2);
        constexpr auto kFilmPollInterval = std::chrono::milliseconds(100);

        std::mutex           g_lock;
        bool                 g_hasCache = false;
        Clock::time_point    g_lastStat{};
        std::array<Stamp, 3> g_stamps{};
        double               g_cachedFraction = 0.0;
        bool                 g_logged = false;

        std::mutex        g_filmLock;
        Clock::time_point g_lastFilmCheck{};
        bool              g_hasFilmCheck = false;
        bool              g_cachedFilming = false;
        bool              g_photoModeLookedUp = false;
        RE::TESGlobal*    g_photoModeGlobal = nullptr;

        std::filesystem::path DataRoot()
        {
            wchar_t exe[1024]{};
            REX::W32::GetModuleFileNameW(nullptr, exe, static_cast<std::uint32_t>(std::size(exe)));
            return std::filesystem::path(exe).parent_path() / L"Data";
        }

        // In SceneDirector's precedence order (lowest to highest):
        //   SD.ini -> SD_user.ini -> Data/MCM/Settings/SceneDirector.ini
        const std::array<std::filesystem::path, 3>& IniPaths()
        {
            static const std::array<std::filesystem::path, 3> paths = [] {
                const std::filesystem::path data = DataRoot();
                return std::array<std::filesystem::path, 3>{
                    data / L"SKSE" / L"Plugins" / L"SD.ini",
                    data / L"SKSE" / L"Plugins" / L"SD_user.ini",
                    data / L"MCM" / L"Settings" / L"SceneDirector.ini",
                };
            }();
            return paths;
        }

        Stamp Look(const std::filesystem::path& a_path)
        {
            std::error_code ec;
            Stamp           stamp;
            stamp.written = std::filesystem::last_write_time(a_path, ec);
            if (ec) {
                return {};
            }
            stamp.size = std::filesystem::file_size(a_path, ec);
            if (ec) {
                return {};
            }
            stamp.exists = true;
            return stamp;
        }

        void ReadInto(const std::filesystem::path& a_path, SceneDirectorRules::Config& a_config)
        {
            std::ifstream file(a_path, std::ios::binary);
            if (!file) {
                return;
            }
            const std::string text{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
            SceneDirectorRules::ApplyIni(a_config, text);
        }
    }

    bool Loaded()
    {
        static const bool loaded = REX::W32::GetModuleHandleW(L"SceneDirector.dll") != nullptr;
        return loaded;
    }

    double LetterboxFraction()
    {
        if (!Loaded()) {
            return 0.0;
        }

        const std::scoped_lock lock{ g_lock };
        const auto             nowTime = Clock::now();
        if (g_hasCache && (nowTime - g_lastStat) < kIniPollInterval) {
            return g_cachedFraction;
        }
        g_lastStat = nowTime;

        const auto&                paths = IniPaths();
        const std::array<Stamp, 3> now{ Look(paths[0]), Look(paths[1]), Look(paths[2]) };
        if (g_hasCache && now == g_stamps) {
            return g_cachedFraction;
        }

        SceneDirectorRules::Config config;
        for (std::size_t i = 0; i < paths.size(); ++i) {
            if (now[i].exists) {
                ReadInto(paths[i], config);
            }
        }

        const double fraction = SceneDirectorRules::LetterboxFraction(config);
        const bool   changed = !g_hasCache || fraction != g_cachedFraction;
        g_stamps = now;
        g_cachedFraction = fraction;
        g_hasCache = true;

        if (!g_logged || changed) {
            g_logged = true;
            if (fraction > 0.0) {
                SKSE::log::info("[compat] Cinematic Conversation Camera (SceneDirector.dll) letterbox active ({:.1f}%): lifting dialogue clear of the black bars",
                    fraction * 100.0);
            } else {
                SKSE::log::info("[compat] Cinematic Conversation Camera (SceneDirector.dll) letterbox off (enabled={}, letterbox={}, height={})",
                    config.enabled, config.letterbox, config.heightThousandths);
            }
        }
        return fraction;
    }

    bool IsFilmingScene()
    {
        if (!Loaded()) {
            return false;
        }

        const std::scoped_lock lock{ g_filmLock };
        const auto             now = Clock::now();
        if (g_hasFilmCheck && (now - g_lastFilmCheck) < kFilmPollInterval) {
            return g_cachedFilming;
        }
        g_lastFilmCheck = now;
        g_hasFilmCheck = true;

        if (!g_photoModeLookedUp) {
            g_photoModeGlobal = RE::TESForm::LookupByEditorID<RE::TESGlobal>("PhotoMode_IsActive");
            g_photoModeLookedUp = true;
        }
        g_cachedFilming = g_photoModeGlobal && g_photoModeGlobal->value >= 1.0f;
        return g_cachedFilming;
    }
}
