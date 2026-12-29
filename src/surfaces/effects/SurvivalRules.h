#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

// What the active effects decide about survival with no game in hand: which spells of the
// survival mods are needs, how far a need has gone toward its next stage, whether the player is warming, and
// the order of the list. No game or host headers here, so the unit tests build it on their own.
//
// A survival row is a constant effect (an ability or a disease) on the player that the game shows in its own
// interface and calls harmful: each mod's data decides what is bad, so a stage a mod calls neutral (Starfrost's
// "Neutral State", which it hides) or good (Well Fed, Quenched, Clean) is never drawn.
namespace Lodestar::Effects::Survival
{
    // What a survival row is about. The page names each and picks its icon by it.
    enum class Need
    {
        kHunger,
        kCold,
        kWater,  // freezing water
        kFatigue,
        kThirst,
        kDirt,
        kStress,
        kFear,  // Stress and Fear's phobias
        kAffliction,
        kDisease,  // any spell of the disease type, from whatever mod
    };

    // As the page reads it: "hunger", "cold", "water", "fatigue", "thirst", "dirt", "stress", "fear",
    // "affliction", "disease".
    std::string_view NameOf(Need a_need);

    // A form of one plugin: its FormID within the plugin and the plugin's file name.
    struct Form
    {
        std::string_view file;
        std::uint32_t    local = 0;
    };

    // One spell a survival mod puts on the player for a stage of a need. stage ranks how bad it is, 5 the worst
    // of its ladder; ladder: the need's value and stages (Ladders) measure this spell's stages, so its row has
    // a bar. Spells of mods that are not loaded are skipped.
    struct Known
    {
        Form  spell;
        Need  need;
        int   stage = 0;
        bool  ladder = false;
    };

    // Every known spell: CC Survival Mode (with SMI's and Starfrost's records over it), Starfrost's own hunger,
    // Tears of Kyne's thirst, Bathing in Skyrim's dirt, Stress and Fear's stress and phobias.
    std::span<const Known> KnownSpells();

    // A number a ladder reads: a global of a plugin, or a constant where the mod keeps it in conditions.
    struct Number
    {
        Form  global;  // file empty: the constant
        float constant = 0;
    };

    // How a need is measured: its value, the values its stages start at (rising), and its maximum.
    struct Ladder
    {
        Need                    need;
        Number                  value;
        std::span<const Number> starts;
        Number                  most;
    };

    std::span<const Ladder> Ladders();

    // Survival Mode's own switches (CC, Survival_ModeEnabled 0x826 and Survival_ModeToggle 0x828):
    // survival rows are drawn only while survival is active (or SMI is loaded and applying active stage spells).
    // Diseases are drawn whatever it says.
    Form ModeSwitch();
    Form ModeToggle();

    [[nodiscard]] constexpr bool CcSurvivalActive(bool a_modeEnabled, bool a_modeToggle, bool a_smiLoaded) noexcept
    {
        return a_modeEnabled || a_modeToggle || a_smiLoaded;
    }

    // How far the value has gone from the start of its stage toward the start of the next, or toward the
    // maximum past the last: 0..1. Below the first start it is the way from 0 to it. A stage with no room
    // (the next start at or under this one) is full. No starts: nullopt, no bar.
    std::optional<float> Part(float a_value, std::span<const float> a_starts, float a_most);

    // The way the cold value last moved: falling, the player is warming (a fire, a warm room). It holds
    // between the survival mod's updates, which change the value every few seconds.
    class Trend
    {
    public:
        void See(float a_value);
        bool Falling() const { return _falling; }

    private:
        std::optional<float> _last;
        bool                 _falling = false;
    };

    // Where a row stands in the list. Survival rows come first: the needs worst stage first (in the order of
    // Need for the same stage), then afflictions, diseases and phobias; then the timed effects, the soonest to
    // end first.
    struct Place
    {
        bool  lasting = false;  // a survival row
        Need  need = Need::kHunger;
        int   stage = 0;
        float left = 0;  // a timed row's seconds left
    };

    bool Sooner(const Place& a_one, const Place& a_other);
}
