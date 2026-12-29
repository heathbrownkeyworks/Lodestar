#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

// Widget skins (docs/design/08-widget-skins.md, docs/contracts/widgets.md): what a widget's movie functions mean,
// so Lodestar's page can draw the widget in its own style, and what a widget shows as the mod's calls come in.
// No game headers here, so the unit tests build it on its own.
namespace Lodestar::Widgets
{
    // The parts of a meter a movie function can set.
    enum class Part
    {
        kFill,       // a number: 0 to 1, or 0 to 100 when the skin's percentScale is 100
        kColor,      // 0xRRGGBB
        kColor2,     // 0xRRGGBB
        kColors,     // up to three numbers: color, color2 and the flash colour, as SkyUI's setColors
        kDirection,  // "left", "right" or "both"
        kFlash,      // no value: the bar flashes once
        kText,       // a string
        kIcon        // a number, named by the skin's icons
    };

    // The part a skin's name for it stands for; nullopt for a name that is none.
    [[nodiscard]] std::optional<Part> PartNamed(std::string_view a_name);

    // A movie's path as a skin and a widget script name it, made comparable: lower case, forward slashes.
    [[nodiscard]] std::string MovieKey(std::string_view a_movie);

    struct Skin
    {
        struct Icons
        {
            int         from;
            int         to;
            std::string name;
        };

        std::string                              movie;  // as the file gives it
        std::string                              name;
        std::string                              kind;   // "meter"
        std::vector<std::pair<std::string, Part>> calls;  // the movie's function, and the part it sets
        double                                   percentScale = 1.0;
        std::vector<Icons>                       icons;

        // The Lodestar icon for one of the movie's icon numbers; empty when the skin names none.
        [[nodiscard]] std::string IconFor(double a_number) const;
    };

    // A skin file's text. Nullopt, with a_problem saying why, when it cannot be used. Calls that name a part
    // that is none, and icon keys that are not a number or a range, are left out and said in a_notes.
    [[nodiscard]] std::optional<Skin> ParseSkin(std::string_view a_text, std::string& a_problem, std::vector<std::string>* a_notes = nullptr);

    // One value a mod passed a movie function, as the plugin read it.
    struct Value
    {
        bool        number = false;  // it was a number (or a boolean)
        double      amount = 0.0;    // the number, or the text read as one
        std::string text;            // the text, or the number written out
    };

    // What a meter shows, as the mod's calls left it.
    struct Meter
    {
        double      fill = 0.0;
        int         color = -1;  // -1: the mod has not set it
        int         color2 = -1;
        std::string direction = "right";
        int         flash = 0;  // counts the mod's flashes
        std::string text;
        std::string icon;

        bool operator==(const Meter&) const = default;
    };

    // a_meter after the movie function that sets a_part was called with a_values. False when it did not change.
    bool Apply(const Skin& a_skin, Meter& a_meter, Part a_part, const std::vector<Value>& a_values);

    // The name of a setter SKI_WidgetBase sends (setAlpha, fadeTo, ...) as the movie spells it. Papyrus keeps one
    // casing for a string across the game, so the base script's "setAlpha" arrives as "SetAlpha" (the casing of
    // ObjectReference.SetAlpha); ActionScript's names are case-sensitive. A name that is none of them is kept.
    [[nodiscard]] std::string SetterName(std::string_view a_name);

    // Whether a widget with a_modes (setModes' names) shows in the HUD mode a_mode. SkyUI's names are compared
    // without regard to case. An empty a_mode (not yet known) is taken for "All".
    [[nodiscard]] bool ShowsIn(const std::vector<std::string>& a_modes, std::string_view a_mode);

    // A fade from one alpha to another, as SkyUI's fadeTo ran it: linear over its time.
    struct Fade
    {
        double from = 1.0;
        double to = 1.0;
        double start = 0.0;     // seconds, on the caller's clock
        double duration = 0.0;  // seconds; 0 is at once

        [[nodiscard]] double At(double a_now) const;
        [[nodiscard]] bool   Done(double a_now) const { return a_now >= start + duration; }
    };
}
