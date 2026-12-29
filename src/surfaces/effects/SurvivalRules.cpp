#include "surfaces/effects/SurvivalRules.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Lodestar::Effects::Survival
{
    namespace
    {
        // The plugins, as the game names them (matched whatever their case).
        constexpr std::string_view kSurvival = "ccQDRSSE001-SurvivalMode.esl";  // CC Survival Mode
        constexpr std::string_view kSmi = "SurvivalModeImproved.esp";            // Survival Mode Improved - SKSE
        constexpr std::string_view kStarfrost = "Starfrost.esp";
        constexpr std::string_view kKyne = "Tears of Kyne.esp";
        constexpr std::string_view kBathing = "Bathing in Skyrim.esp";
        constexpr std::string_view kStress = "Stress and Fear.esp";

        // Read from the plugins (Nordic Souls and Lumina, 2026-12-02). CC's stage spells keep their FormIDs
        // under SMI's and Starfrost's records, which rename them and decide which are shown and harmful.
        constexpr std::array kKnown{
            // CC hunger: Well Fed, Satisfied (SMI: Fed), Peckish, Hungry, Famished, Starving.
            Known{ { kSurvival, 0x876 }, Need::kHunger, 0, true },
            Known{ { kSurvival, 0x87E }, Need::kHunger, 1, true },
            Known{ { kSurvival, 0x880 }, Need::kHunger, 2, true },
            Known{ { kSurvival, 0x881 }, Need::kHunger, 3, true },
            Known{ { kSurvival, 0x886 }, Need::kHunger, 4, true },
            Known{ { kSurvival, 0x885 }, Need::kHunger, 5, true },
            // Starfrost's own hunger, which keeps no value: Hungry, Very Hungry, Famished.
            Known{ { kStarfrost, 0x84E }, Need::kHunger, 3, false },
            Known{ { kStarfrost, 0x856 }, Need::kHunger, 4, false },
            Known{ { kStarfrost, 0x857 }, Need::kHunger, 5, false },
            // CC cold: Warm, Comfortable, Chilly, Very Cold, Freezing, Numb.
            Known{ { kSurvival, 0x890 }, Need::kCold, 0, true },
            Known{ { kSurvival, 0x86E }, Need::kCold, 1, true },
            Known{ { kSurvival, 0x891 }, Need::kCold, 2, true },
            Known{ { kSurvival, 0x86D }, Need::kCold, 3, true },
            Known{ { kSurvival, 0x870 }, Need::kCold, 4, true },
            Known{ { kSurvival, 0x871 }, Need::kCold, 5, true },
            // CC fatigue: Refreshed, Drained (SMI: Slightly Tired), Tired, Weary, Debilitated.
            Known{ { kSurvival, 0x878 }, Need::kFatigue, 1, true },
            Known{ { kSurvival, 0x879 }, Need::kFatigue, 2, true },
            Known{ { kSurvival, 0x87A }, Need::kFatigue, 3, true },
            Known{ { kSurvival, 0x87B }, Need::kFatigue, 4, true },
            Known{ { kSurvival, 0x87D }, Need::kFatigue, 5, true },
            // In freezing water: above the worst stage, it hurts at once.
            Known{ { kSurvival, 0x882 }, Need::kWater, 6, false },
            // Afflictions: Weakened, Addled, Frostbitten.
            Known{ { kSurvival, 0x910 }, Need::kAffliction, 0, false },
            Known{ { kSurvival, 0x911 }, Need::kAffliction, 0, false },
            Known{ { kSurvival, 0x913 }, Need::kAffliction, 0, false },
            // Tears of Kyne: Quenched, Sated, Thirsty, Parched, Dehydrated. The value is the DLL's own.
            Known{ { kKyne, 0x90C }, Need::kThirst, 0, false },
            Known{ { kKyne, 0x018 }, Need::kThirst, 1, false },
            Known{ { kKyne, 0x019 }, Need::kThirst, 3, false },
            Known{ { kKyne, 0x801 }, Need::kThirst, 4, false },
            Known{ { kKyne, 0x805 }, Need::kThirst, 5, false },
            // Bathing in Skyrim: Clean, Not Dirty, Slightly Dirty, Quite Dirty, Filthy.
            Known{ { kBathing, 0x043 }, Need::kDirt, 0, true },
            Known{ { kBathing, 0x044 }, Need::kDirt, 1, true },
            Known{ { kBathing, 0x045 }, Need::kDirt, 3, true },
            Known{ { kBathing, 0x046 }, Need::kDirt, 4, true },
            Known{ { kBathing, 0x06D }, Need::kDirt, 5, true },
            // Stress and Fear: combat stress, a stamina and a magicka one per stage.
            Known{ { kStress, 0x89B }, Need::kStress, 2, true },
            Known{ { kStress, 0x89C }, Need::kStress, 3, true },
            Known{ { kStress, 0x89D }, Need::kStress, 4, true },
            Known{ { kStress, 0x89E }, Need::kStress, 5, true },
            Known{ { kStress, 0xBDA }, Need::kStress, 2, true },
            Known{ { kStress, 0xBDB }, Need::kStress, 3, true },
            Known{ { kStress, 0xBDC }, Need::kStress, 4, true },
            Known{ { kStress, 0xBDD }, Need::kStress, 5, true },
            // Its phobias: undead, wolves, dragons, vampires, mages, Thalmor, bandits, Falmer, Forsworn,
            // hagravens, ghosts, bears, spiders, chaurus, sabre cats, ice wraiths, trolls, dremora, atronachs,
            // Dwemer machines, giants, spriggans, wispmothers, werewolves.
            Known{ { kStress, 0x839 }, Need::kFear }, Known{ { kStress, 0x817 }, Need::kFear },
            Known{ { kStress, 0x824 }, Need::kFear }, Known{ { kStress, 0x82F }, Need::kFear },
            Known{ { kStress, 0x833 }, Need::kFear }, Known{ { kStress, 0x857 }, Need::kFear },
            Known{ { kStress, 0x83E }, Need::kFear }, Known{ { kStress, 0x843 }, Need::kFear },
            Known{ { kStress, 0x848 }, Need::kFear }, Known{ { kStress, 0x84D }, Need::kFear },
            Known{ { kStress, 0x852 }, Need::kFear }, Known{ { kStress, 0x85C }, Need::kFear },
            Known{ { kStress, 0x861 }, Need::kFear }, Known{ { kStress, 0x866 }, Need::kFear },
            Known{ { kStress, 0x86B }, Need::kFear }, Known{ { kStress, 0x870 }, Need::kFear },
            Known{ { kStress, 0x878 }, Need::kFear }, Known{ { kStress, 0x87E }, Need::kFear },
            Known{ { kStress, 0x883 }, Need::kFear }, Known{ { kStress, 0x888 }, Need::kFear },
            Known{ { kStress, 0x88D }, Need::kFear }, Known{ { kStress, 0x892 }, Need::kFear },
            Known{ { kStress, 0x897 }, Need::kFear }, Known{ { kStress, 0x898 }, Need::kFear },
        };

        constexpr Number Global(std::string_view a_file, std::uint32_t a_local) { return { { a_file, a_local }, 0 }; }
        constexpr Number Constant(float a_value) { return { {}, a_value }; }

        // CC keeps hunger's stages; SMI adds cold's and fatigue's (CC alone has none, so those rows have no bar).
        constexpr std::array kHungerStarts{ Global(kSurvival, 0x806), Global(kSurvival, 0x802), Global(kSurvival, 0x803),
            Global(kSurvival, 0x804), Global(kSurvival, 0x805) };
        constexpr std::array kColdStarts{ Global(kSmi, 0xD20), Global(kSmi, 0xD21), Global(kSmi, 0xD22), Global(kSmi, 0xD23),
            Global(kSmi, 0xD24) };
        constexpr std::array kFatigueStarts{ Global(kSmi, 0xA17), Global(kSmi, 0xA18), Global(kSmi, 0xA19), Global(kSmi, 0xA1A),
            Global(kSmi, 0xA1B) };
        // Bathing in Skyrim: dirt 0..1, its tiers 1 to 4 (tier 0 is 0).
        constexpr std::array kDirtStarts{ Global(kBathing, 0xDAA), Global(kBathing, 0xDAB), Global(kBathing, 0xDAC),
            Global(kBathing, 0x06F) };
        // Stress and Fear: stress 0..100, its stages kept in the conditions of its spells.
        constexpr std::array kStressStarts{ Constant(25), Constant(45), Constant(65), Constant(85) };

        constexpr std::array kLadders{
            Ladder{ Need::kHunger, Global(kSurvival, 0x81A), kHungerStarts, Global(kSurvival, 0x80C) },
            Ladder{ Need::kCold, Global(kSurvival, 0x81B), kColdStarts, Global(kSurvival, 0x84B) },
            Ladder{ Need::kFatigue, Global(kSurvival, 0x816), kFatigueStarts, Global(kSurvival, 0x84A) },
            Ladder{ Need::kDirt, Global(kBathing, 0xDA8), kDirtStarts, Constant(1) },
            Ladder{ Need::kStress, Global(kStress, 0x801), kStressStarts, Constant(100) },
        };

        // Survival rows by group: the needs, then afflictions, diseases and phobias.
        int Group(Need a_need)
        {
            switch (a_need) {
            case Need::kAffliction:
                return 1;
            case Need::kDisease:
                return 2;
            case Need::kFear:
                return 3;
            default:
                return 0;
            }
        }
    }

    std::string_view NameOf(Need a_need)
    {
        switch (a_need) {
        case Need::kHunger:
            return "hunger";
        case Need::kCold:
            return "cold";
        case Need::kWater:
            return "water";
        case Need::kFatigue:
            return "fatigue";
        case Need::kThirst:
            return "thirst";
        case Need::kDirt:
            return "dirt";
        case Need::kStress:
            return "stress";
        case Need::kFear:
            return "fear";
        case Need::kAffliction:
            return "affliction";
        case Need::kDisease:
            return "disease";
        }
        return "";
    }

    std::span<const Known> KnownSpells()
    {
        return kKnown;
    }

    std::span<const Ladder> Ladders()
    {
        return kLadders;
    }

    Form ModeSwitch()
    {
        return { kSurvival, 0x826 };
    }

    Form ModeToggle()
    {
        return { kSurvival, 0x828 };
    }

    std::optional<float> Part(float a_value, std::span<const float> a_starts, float a_most)
    {
        if (a_starts.empty() || !std::isfinite(a_value)) {
            return std::nullopt;
        }
        float from = 0;
        float to = a_starts.front();
        for (std::size_t i = 0; i < a_starts.size() && a_value >= a_starts[i]; ++i) {
            from = a_starts[i];
            to = i + 1 < a_starts.size() ? a_starts[i + 1] : a_most;
        }
        if (!(to > from)) {
            return 1.0f;
        }
        return std::clamp((a_value - from) / (to - from), 0.0f, 1.0f);
    }

    void Trend::See(float a_value)
    {
        if (_last && a_value != *_last) {
            _falling = a_value < *_last;
        }
        _last = a_value;
    }

    bool Sooner(const Place& a_one, const Place& a_other)
    {
        if (a_one.lasting != a_other.lasting) {
            return a_one.lasting;
        }
        if (!a_one.lasting) {
            return a_one.left < a_other.left;
        }
        if (Group(a_one.need) != Group(a_other.need)) {
            return Group(a_one.need) < Group(a_other.need);
        }
        if (a_one.stage != a_other.stage) {
            return a_one.stage > a_other.stage;
        }
        return a_one.need < a_other.need;
    }
}
