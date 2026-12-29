#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <vector>

// The portraits' file names: one file a
// character and look, "<key>-<fingerprint>.png", in Data\Magelight\Lodestar\portraits, plus a persistent
// index.json recording each character's last saved fingerprint and lock state across save reloads.
//
// No game headers, so it is unit tested (tests/PortraitsTests.cpp).
namespace Lodestar::Portraits
{
    // A follower from a plugin: the plugin's name in lower case, anything but [a-z0-9._-] as '_', then the form's
    // id within its plugin as six hex digits.
    [[nodiscard]] std::string FollowerKey(std::string_view a_plugin, std::uint32_t a_localId);

    // A follower made while playing (an FF form), kept by its whole id.
    [[nodiscard]] std::string RuntimeKey(std::uint32_t a_formId);

    // Deterministic 64-bit player id derived from character identity (name, race, sex) when a save has no
    // co-save id yet, so reloading the same save resolves to the exact same player portrait key. Never 0.
    [[nodiscard]] std::uint64_t PlayerIdFrom(std::string_view a_name, std::string_view a_race, int a_sex);

    // The player, by the character id Lodestar keeps for this character.
    [[nodiscard]] std::string PlayerKey(std::uint64_t a_characterId);

    [[nodiscard]] std::string FileName(std::string_view a_key, std::uint64_t a_fingerprint);

    // The key's pictures in a_dir other than a_keep: files named exactly "<key>-<16 hex>.png". Empty when the
    // folder is missing or can't be read. Never throws.
    [[nodiscard]] std::vector<std::filesystem::path> Stale(const std::filesystem::path& a_dir, std::string_view a_key, std::string_view a_keep);

    // Fingerprint of the most recently modified "<key>-<16 hex>.png" in a_dir, if any exist. Never throws.
    [[nodiscard]] std::optional<std::uint64_t> LatestOnDisk(const std::filesystem::path& a_dir, std::string_view a_key);

    struct SavedPortrait
    {
        std::uint64_t fingerprint = 0;
        bool          locked = false;
        bool          custom = false;
        std::uint64_t look = 0;  // appearance-only hash (without retake counters) so reloads don't spuriously re-queue

        bool operator==(const SavedPortrait&) const = default;
    };

    // Persistent sidecar manifest (index.json) stored alongside portrait PNGs so saved portraits and lock
    // states survive game restarts and reloading the same or an earlier save without re-capturing.
    class PortraitIndex
    {
    public:
        void                               Load(const std::filesystem::path& a_dir);
        bool                               Save(const std::filesystem::path& a_dir) const;
        [[nodiscard]] std::optional<SavedPortrait> Find(std::string_view a_key) const;
        void                               Set(std::string_view a_key, std::uint64_t a_fingerprint, bool a_locked, bool a_custom = false,
                                               std::uint64_t a_look = 0);
        void                               SetLocked(std::string_view a_key, bool a_locked);
        void                               Clear() { _entries.clear(); }
        [[nodiscard]] std::size_t          Size() const { return _entries.size(); }

    private:
        std::unordered_map<std::string, SavedPortrait> _entries;
    };

    // Single-pass disk snapshot loaded on a worker thread (index.json + existing PNG filenames + latest per key).
    struct DiskScan
    {
        PortraitIndex                                  index;
        std::unordered_set<std::string>                files;
        std::unordered_map<std::string, std::uint64_t> latest;
    };

    // Loads index.json and scans a_dir once for all "<key>-<16 hex>.png" files. Never throws.
    [[nodiscard]] DiskScan ScanDisk(const std::filesystem::path& a_dir);
}
