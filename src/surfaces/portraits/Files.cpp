#include "surfaces/portraits/Files.h"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <format>
#include <fstream>
#include <system_error>

#include <nlohmann/json.hpp>

#include "surfaces/portraits/Fingerprint.h"

namespace Lodestar::Portraits
{
    namespace
    {
        constexpr const char* kIndexFile = "index.json";

        bool IsHexDigit(char a_c)
        {
            return (a_c >= '0' && a_c <= '9') || (a_c >= 'a' && a_c <= 'f');
        }

        // "<key>-<16 hex>.png", exactly.
        bool IsPicture(std::string_view a_name, std::string_view a_key)
        {
            constexpr std::string_view kPng = ".png";
            if (a_name.size() != a_key.size() + 1 + 16 + kPng.size() || !a_name.starts_with(a_key) || a_name[a_key.size()] != '-' ||
                !a_name.ends_with(kPng)) {
                return false;
            }
            const auto digits = a_name.substr(a_key.size() + 1, 16);
            return std::ranges::all_of(digits, IsHexDigit);
        }

        std::optional<std::uint64_t> ParseHex(std::string_view a_hex)
        {
            if (a_hex.size() != 16 || !std::ranges::all_of(a_hex, IsHexDigit)) {
                return std::nullopt;
            }
            std::uint64_t value = 0;
            const auto [ptr, ec] = std::from_chars(a_hex.data(), a_hex.data() + a_hex.size(), value, 16);
            if (ec != std::errc{} || ptr != a_hex.data() + a_hex.size()) {
                return std::nullopt;
            }
            return value;
        }
    }

    std::string FollowerKey(std::string_view a_plugin, std::uint32_t a_localId)
    {
        std::string key;
        key.reserve(a_plugin.size() + 7);
        for (const char c : a_plugin) {
            const char lower = (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
            const bool safe = (lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9') || lower == '.' || lower == '_' || lower == '-';
            key.push_back(safe ? lower : '_');
        }
        return std::format("{}-{:06x}", key, a_localId & 0xFFFFFF);
    }

    std::string RuntimeKey(std::uint32_t a_formId)
    {
        return std::format("runtime-{:08x}", a_formId);
    }

    std::uint64_t PlayerIdFrom(std::string_view a_name, std::string_view a_race, int a_sex)
    {
        std::uint64_t hash = 0xCBF29CE484222325ull;
        const auto    mix = [&](std::uint8_t a_byte) {
            hash ^= a_byte;
            hash *= 0x100000001B3ull;
        };
        const auto mixLower = [&](std::string_view a_text) {
            for (const unsigned char c : a_text) {
                mix(static_cast<std::uint8_t>(std::tolower(c)));
            }
            mix(0x1F);
        };
        mixLower(a_name);
        mixLower(a_race);
        mix(static_cast<std::uint8_t>(a_sex ? '1' : '0'));
        return hash ? hash : 1;
    }

    std::string PlayerKey(std::uint64_t a_characterId)
    {
        return "player-" + Hex(a_characterId);
    }

    std::string FileName(std::string_view a_key, std::uint64_t a_fingerprint)
    {
        return std::format("{}-{}.png", a_key, Hex(a_fingerprint));
    }

    std::vector<std::filesystem::path> Stale(const std::filesystem::path& a_dir, std::string_view a_key, std::string_view a_keep)
    {
        std::vector<std::filesystem::path> stale;
        std::error_code                    error;
        std::filesystem::directory_iterator files{ a_dir, error };
        if (error) {
            return stale;
        }
        // Stepped by hand: the range-for's step throws on an error.
        for (; files != std::filesystem::directory_iterator{}; files.increment(error)) {
            if (error) {
                break;
            }
            const auto             utf8 = files->path().filename().u8string();
            const std::string_view name{ reinterpret_cast<const char*>(utf8.data()), utf8.size() };
            if (name != a_keep && IsPicture(name, a_key) && files->is_regular_file(error)) {
                stale.push_back(files->path());
            }
        }
        return stale;
    }

    std::optional<std::uint64_t> LatestOnDisk(const std::filesystem::path& a_dir, std::string_view a_key)
    {
        std::error_code                     error;
        std::filesystem::directory_iterator files{ a_dir, error };
        if (error) {
            return std::nullopt;
        }
        std::optional<std::uint64_t>    best;
        std::filesystem::file_time_type bestTime{};
        for (; files != std::filesystem::directory_iterator{}; files.increment(error)) {
            if (error) {
                break;
            }
            const auto             utf8 = files->path().filename().u8string();
            const std::string_view name{ reinterpret_cast<const char*>(utf8.data()), utf8.size() };
            if (!IsPicture(name, a_key) || !files->is_regular_file(error)) {
                continue;
            }
            const auto fp = ParseHex(name.substr(a_key.size() + 1, 16));
            if (!fp || *fp == 0) {
                continue;
            }
            std::error_code timeErr;
            const auto      written = files->last_write_time(timeErr);
            if (!best || (!timeErr && written > bestTime)) {
                best = *fp;
                bestTime = written;
            }
        }
        return best;
    }

    void PortraitIndex::Load(const std::filesystem::path& a_dir)
    {
        _entries.clear();
        std::ifstream file(a_dir / kIndexFile, std::ios::binary);
        if (!file) {
            return;
        }
        const auto doc = nlohmann::json::parse(file, nullptr, false);
        if (doc.is_discarded() || !doc.is_object()) {
            return;
        }
        const auto eit = doc.find("entries");
        if (eit == doc.end() || !eit->is_object()) {
            return;
        }
        for (const auto& [key, val] : eit->items()) {
            if (!val.is_object()) {
                continue;
            }
            SavedPortrait saved;
            if (const auto fit = val.find("fingerprint"); fit != val.end() && fit->is_string()) {
                if (const auto parsed = ParseHex(fit->get_ref<const std::string&>())) {
                    saved.fingerprint = *parsed;
                }
            }
            if (const auto lit = val.find("locked"); lit != val.end() && lit->is_boolean()) {
                saved.locked = lit->get<bool>();
            }
            if (const auto cit = val.find("custom"); cit != val.end() && cit->is_boolean()) {
                saved.custom = cit->get<bool>();
            }
            if (const auto lkit = val.find("look"); lkit != val.end() && lkit->is_string()) {
                if (const auto parsed = ParseHex(lkit->get_ref<const std::string&>())) {
                    saved.look = *parsed;
                }
            }
            if (saved.fingerprint != 0 || saved.locked) {
                _entries.emplace(key, saved);
            }
        }
    }

    bool PortraitIndex::Save(const std::filesystem::path& a_dir) const
    {
        std::error_code error;
        std::filesystem::create_directories(a_dir, error);
        if (error) {
            return false;
        }
        nlohmann::json entries = nlohmann::json::object();
        for (const auto& [key, saved] : _entries) {
            if (saved.fingerprint == 0 && !saved.locked) {
                continue;
            }
            nlohmann::json item{
                { "fingerprint", saved.fingerprint ? Hex(saved.fingerprint) : "" },
                { "locked", saved.locked },
            };
            if (saved.custom) {
                item["custom"] = true;
            }
            if (saved.look != 0) {
                item["look"] = Hex(saved.look);
            }
            entries[key] = std::move(item);
        }
        const nlohmann::json doc{ { "version", 1 }, { "entries", std::move(entries) } };
        const auto           target = a_dir / kIndexFile;
        const auto           temp = a_dir / (std::string{ kIndexFile } + ".tmp");
        {
            std::ofstream out(temp, std::ios::binary | std::ios::trunc);
            if (!out) {
                return false;
            }
            const std::string text = doc.dump(2);
            out.write(text.data(), static_cast<std::streamsize>(text.size()));
            if (!out.good()) {
                return false;
            }
        }
        std::filesystem::rename(temp, target, error);
        if (error) {
            std::error_code rmErr;
            std::filesystem::remove(target, rmErr);
            error.clear();
            std::filesystem::rename(temp, target, error);
            if (error) {
                std::filesystem::remove(temp, rmErr);
                return false;
            }
        }
        return true;
    }

    std::optional<SavedPortrait> PortraitIndex::Find(std::string_view a_key) const
    {
        const auto it = _entries.find(std::string{ a_key });
        return it == _entries.end() ? std::nullopt : std::optional<SavedPortrait>{ it->second };
    }

    void PortraitIndex::Set(std::string_view a_key, std::uint64_t a_fingerprint, bool a_locked, bool a_custom, std::uint64_t a_look)
    {
        _entries[std::string{ a_key }] = SavedPortrait{ a_fingerprint, a_locked, a_custom, a_look };
    }

    void PortraitIndex::SetLocked(std::string_view a_key, bool a_locked)
    {
        auto& entry = _entries[std::string{ a_key }];
        entry.locked = a_locked;
        if (!a_locked) {
            entry.custom = false;
        }
    }

    DiskScan ScanDisk(const std::filesystem::path& a_dir)
    {
        DiskScan scan;
        scan.index.Load(a_dir);

        std::error_code                     error;
        std::filesystem::directory_iterator files{ a_dir, error };
        if (error) {
            return scan;
        }

        std::unordered_map<std::string, std::filesystem::file_time_type> latestTime;
        constexpr std::string_view                                       kPng = ".png";
        constexpr std::size_t                                            kSuffixLen = 1 + 16 + kPng.size();

        for (; files != std::filesystem::directory_iterator{}; files.increment(error)) {
            if (error) {
                break;
            }
            std::error_code regErr;
            if (!files->is_regular_file(regErr) || regErr) {
                continue;
            }
            const auto             utf8 = files->path().filename().u8string();
            const std::string_view name{ reinterpret_cast<const char*>(utf8.data()), utf8.size() };
            if (name.size() <= kSuffixLen || !name.ends_with(kPng)) {
                continue;
            }
            const std::size_t dashPos = name.size() - kSuffixLen;
            if (name[dashPos] != '-') {
                continue;
            }
            const auto fp = ParseHex(name.substr(dashPos + 1, 16));
            if (!fp || *fp == 0) {
                continue;
            }
            std::string key{ name.substr(0, dashPos) };
            scan.files.emplace(name);
            std::error_code timeErr;
            const auto      written = files->last_write_time(timeErr);
            const auto      it = latestTime.find(key);
            if (it == latestTime.end() || (!timeErr && written > it->second)) {
                scan.latest[key] = *fp;
                latestTime[std::move(key)] = written;
            }
        }
        return scan;
    }
}
