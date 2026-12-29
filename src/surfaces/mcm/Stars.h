#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "core/Settings.h"

// Persistent Gold / Silver / Bronze star organization for MCM mods.
// Engine-free so it is unit tested directly (tests/McmStarsTests.cpp). Not thread safe: the owner locks.
namespace Lodestar::Mcm::Stars
{
    using Core::Json;

    enum class Tier : std::uint8_t
    {
        kNone = 0,
        kBronze = 1,
        kSilver = 2,
        kGold = 3,
    };

    [[nodiscard]] Tier             TierFromInt(int a_value) noexcept;
    [[nodiscard]] std::string_view TierName(Tier a_tier) noexcept;
    [[nodiscard]] Tier             TierFromName(std::string_view a_text) noexcept;

    struct ModStar
    {
        std::string name;  // ModName as the mod's script set it
        std::string file;  // the plugin its quest is from
        Tier        tier = Tier::kNone;
    };

    class Store
    {
    public:
        // Returns the mod's star tier, or kNone. Matches name and plugin without regard to case;
        // an entry stored with no plugin matches any plugin with that name.
        [[nodiscard]] Tier Of(std::string_view a_name, std::string_view a_file) const;

        // Sets the mod's star tier (kNone removes it). Returns true if the store changed.
        bool Set(std::string_view a_name, std::string_view a_file, Tier a_tier);

        void Clear() { _mods.clear(); }

        [[nodiscard]] std::size_t                 Count() const noexcept { return _mods.size(); }
        [[nodiscard]] const std::vector<ModStar>& Mods() const noexcept { return _mods; }

        // { "version": 1, "mods": [ { "name": ..., "file": ..., "tier": "gold" | "silver" | "bronze" } ] }
        [[nodiscard]] Json ToJson() const;
        static Store       FromJson(const Json& a_json);

    private:
        std::vector<ModStar> _mods;
    };
}
