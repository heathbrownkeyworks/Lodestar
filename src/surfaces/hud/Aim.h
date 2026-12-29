#pragma once

#include <optional>
#include <string>

// What the game tells its HUD movie about the crosshair: whether there is something to activate, and the
// text, key and numbers of its rollover (the activation prompt). The crosshair part and the prompt part both
// need it, so they share this one tap on the movie's SetCrosshairTarget, SetLoadDoorInfo and
// SetCrosshairEnabled.
//
// The movie's SetCrosshairTarget draws two things at once: the crosshair's frame ("Target", "NoTarget",
// "Favor") and the rollover text. So the tap never withholds the call. While the prompt part is on, the
// movie's own function is run with the text, the key and the numbers left out: the movie keeps drawing its
// crosshair as the game means it, and draws no rollover. While only the crosshair part is on, the call goes
// through as it came, and the game's rollover shows. Either way the crosshair part's veil is laid again
// right after, in case the movie's function touched the crosshair's _alpha.
namespace Lodestar::HudAim
{
    enum class User
    {
        kCrosshair,
        kPrompt
    };

    // The last the game told its movie.
    struct Told
    {
        bool activate = false;       // there is something to activate: the game's crosshair is on its "Target" frame
        bool showCrosshair = true;   // false when the game asked for no crosshair with this target
        bool enabled = true;         // the game's own switch for the crosshair (SetCrosshairEnabled)

        bool        text = false;    // a rollover text is up
        bool        nameOnly = false;  // it is shown with no deed and no key: a door's destination
        bool        button = false;  // the activate key is shown with it
        std::string words;           // the game's own text, in its movie's markup
        std::optional<double> weight;
        std::optional<double> cost;
        std::optional<double> fieldValue;  // one more number the game shows, under fieldLabel: armour, damage
        std::string           fieldLabel;
        RE::ObjectRefHandle   reference;   // what the HUD message that brought the text was about; may be empty

        friend bool operator==(const Told&, const Told&) = default;
    };

    // A part starts or stops using the tap: it goes in with the first and comes off with the last. False
    // when Core has no HUD hook to give. Game thread.
    bool Use(User a_user);
    void Unuse(User a_user);

    // Goes up whenever the game told its movie something new. Any thread.
    [[nodiscard]] std::uint64_t Serial();

    // Any thread.
    [[nodiscard]] Told Read();

    // Clears cached crosshair/prompt state on save load or new game. Game thread.
    void Reset();
}
