#pragma once

#include <optional>
#include <span>

// Pure rules for resolving which race is currently active in RaceMenu without letting a stale
// equipState flag on the default race (Nord) override the player's actual race. No game headers.
namespace Lodestar::RaceMenu::RaceSelectionRules
{
    struct RaceCandidate
    {
        double id = 0.0;
        bool   matchesPlayerRace = false;
        bool   isActiveEntry = false;
        bool   equipped = false;
    };

    [[nodiscard]] constexpr std::optional<double> ResolveActiveRaceId(std::span<const RaceCandidate> a_candidates)
    {
        if (a_candidates.empty()) {
            return std::nullopt;
        }
        for (const auto& candidate : a_candidates) {
            if (candidate.matchesPlayerRace) {
                return candidate.id;
            }
        }
        for (const auto& candidate : a_candidates) {
            if (candidate.isActiveEntry) {
                return candidate.id;
            }
        }
        for (const auto& candidate : a_candidates) {
            if (candidate.equipped) {
                return candidate.id;
            }
        }
        return a_candidates.front().id;
    }
}
