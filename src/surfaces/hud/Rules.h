#pragma once

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <limits>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

// What the HUD parts decide with no game in hand: in which HUD modes the game shows each piece, what a bar
// is sent as, when a full bar is put away, how the game's activation text is read, and whose bar is drawn.
// No game or host headers here, so the unit tests build it on their own.
namespace Lodestar::HudRules
{
    // A piece of the game's HUD that one of the parts draws in its place.
    enum class Piece
    {
        kHealth,
        kMagicka,
        kStamina,
        kLeftCharge,
        kRightCharge,
        kArrows,
        kCrosshair,
        kStealth,
        kRollover,
        kEnemy
    };

    // Whether the game shows the piece in a HUD mode: its own movie's list of modes for the clip the piece
    // stands in for (Health, Stamina, CrosshairInstance, RolloverText, ...). No mode known counts as "All".
    [[nodiscard]] inline bool Shows(Piece a_piece, std::string_view a_mode)
    {
        using Modes = std::initializer_list<std::string_view>;
        const auto in = [a_mode](Modes a_modes) {
            return a_mode.empty() || std::ranges::find(a_modes, a_mode) != a_modes.end() || a_mode == "All";
        };
        switch (a_piece) {
        case Piece::kHealth:
        case Piece::kMagicka:
            return in({ "StealthMode", "Swimming", "HorseMode", "WarHorseMode" });
        case Piece::kStamina:
        case Piece::kRightCharge:
        case Piece::kArrows:
            return in({ "StealthMode", "Swimming", "WarHorseMode" });
        case Piece::kLeftCharge:
            return in({ "StealthMode", "Swimming" });
        case Piece::kCrosshair:
            return in({ "Favor", "Swimming", "WarHorseMode" });
        case Piece::kStealth:
            return in({ "Favor", "StealthMode" });
        case Piece::kRollover:
            return in({ "Favor", "Swimming", "StealthMode" });
        case Piece::kEnemy:
            return in({ "Favor", "StealthMode", "Swimming", "HorseMode", "WarHorseMode" });
        }
        return false;
    }

    // How much of how much, as the page is sent it.
    struct Bar
    {
        int value = 0;
        int max = 0;  // 0: there is nothing to measure, and no bar is drawn

        [[nodiscard]] bool Full() const { return value >= max; }

        friend bool operator==(const Bar&, const Bar&) = default;
    };

    // The game's own numbers as whole ones, so a bar that creeps up is not sent every frame. The value is
    // kept within the maximum, and whatever is above nothing is never rounded down to nothing: a sliver of
    // health left is not drawn as none.
    [[nodiscard]] inline Bar Rounded(float a_value, float a_max)
    {
        if (!std::isfinite(a_value) || !std::isfinite(a_max) || a_max < 0.5f) {
            return {};
        }
        const int max = static_cast<int>(std::lround((std::min)(a_max, 1.0e9f)));
        const int value = static_cast<int>(std::ceil(std::clamp(a_value, 0.0f, static_cast<float>(max))));
        return { (std::min)(value, max), max };
    }

    // Progress toward the next level, as a whole percent from 0 to 100. 0 when nothing is known or the
    // threshold is not positive; 100 only once xp reaches or passes the threshold (ready to level up),
    // while anything below stays in 0..99 so a near-full bar does not claim a level-up early.
    [[nodiscard]] inline int XpPercent(float a_xp, float a_threshold)
    {
        if (!std::isfinite(a_xp) || !std::isfinite(a_threshold) || a_threshold <= 0.0f || a_xp <= 0.0f) {
            return 0;
        }
        if (a_xp >= a_threshold) {
            return 100;
        }
        return std::clamp(static_cast<int>(std::floor((a_xp / a_threshold) * 100.0f + 0.5f)), 0, 99);
    }

    // Which player frame style is selected in settings ("frost" for Frost Aperture, "chalkline" for Chalkline).
    // Unknown or missing values fall back to "frost".
    [[nodiscard]] inline std::string PlayerStyle(std::string_view a_style)
    {
        return a_style == "chalkline" ? "chalkline" : "frost";
    }

    // A number as the prompt prints it: to a_places places at most, with no zeros trailing ("9", "0.5").
    // Empty for what is not a number.
    [[nodiscard]] inline std::string Figure(double a_value, int a_places)
    {
        if (!std::isfinite(a_value)) {
            return {};
        }
        char       text[64];
        const int  length = std::snprintf(text, sizeof(text), "%.*f", std::clamp(a_places, 0, 6), a_value);
        std::string figure(text, length > 0 ? std::min<std::size_t>(length, sizeof(text) - 1) : 0);
        if (figure.find('.') != std::string::npos) {
            figure.erase(figure.find_last_not_of('0') + 1);
            if (figure.back() == '.') {
                figure.pop_back();
            }
        }
        return figure == "-0" ? "0" : figure;
    }

    // How far open the eye is, 0 to 1 to two places, from the frame the game's own eye stands on: shut on
    // its first frame and wide on its last.
    [[nodiscard]] inline double Seen(double a_frame, double a_frames)
    {
        if (!std::isfinite(a_frame) || !std::isfinite(a_frames) || a_frames < 2.0) {
            return 0.0;
        }
        return std::round(std::clamp((a_frame - 1.0) / (a_frames - 1.0), 0.0, 1.0) * 100.0) / 100.0;
    }

    // The game's text for what the crosshair is on, taken apart.
    struct PromptText
    {
        std::string verb;  // the deed: "Take", "Talk". Empty when the text names no deed.
        std::string name;  // what, or who, it is
        std::string note;  // what the game put in brackets after the name: "Empty", a count
        bool        tinted = false;  // part of the text is in red, as the game colours a deed that is a crime

        friend bool operator==(const PromptText&, const PromptText&) = default;
    };

    // Reads the text the game hands its own movie for the crosshair's target: the deed on the first line and
    // the name on the lines after, in the movie's markup (a font tag with a colour round a crime, <br> or a
    // line feed between the lines). A text of one line, and any text the game shows with no deed
    // (a_nameOnly: a door's destination), is all name. Markup is dropped and its text kept; what cannot be
    // read as markup is kept as written, so a text this does not understand is shown whole, as the name.
    // A font tag's colour is red as a crime is: its red well above its green and blue. Other colours are not
    // crimes: mods colour every deed ("Talk" green, "Open" blue). A colour that cannot be read is not red.
    [[nodiscard]] inline bool CrimeRed(std::string_view a_attributes)
    {
        const auto hash = a_attributes.find('#');
        if (hash == std::string_view::npos || hash + 7 > a_attributes.size()) {
            return false;
        }
        int channels[3]{};
        for (int i = 0; i < 3; ++i) {
            const auto digits = a_attributes.substr(hash + 1 + i * 2, 2);
            if (std::from_chars(digits.data(), digits.data() + 2, channels[i], 16).ec != std::errc{} || !std::isxdigit(static_cast<unsigned char>(digits[1]))) {
                return false;
            }
        }
        const auto [red, green, blue] = channels;
        return red >= 0x99 && red >= 2 * green && red >= 2 * blue;
    }

    [[nodiscard]] inline PromptText SplitPrompt(std::string_view a_text, bool a_nameOnly)
    {
        PromptText               prompt;
        std::vector<std::string> lines(1);

        const auto lower = [](std::string_view a_word) {
            std::string word{ a_word };
            std::ranges::transform(word, word.begin(), [](unsigned char a_letter) { return static_cast<char>(std::tolower(a_letter)); });
            return word;
        };

        for (std::size_t at = 0; at < a_text.size();) {
            const char letter = a_text[at];
            if (letter == '<') {
                // A tag: a name of letters right after the bracket, or after a slash, and a closing bracket.
                const std::size_t end = a_text.find('>', at);
                std::size_t       word = at + 1 < a_text.size() && a_text[at + 1] == '/' ? at + 2 : at + 1;
                std::size_t       wordEnd = word;
                while (wordEnd < a_text.size() && std::isalpha(static_cast<unsigned char>(a_text[wordEnd]))) {
                    ++wordEnd;
                }
                if (end != std::string_view::npos && wordEnd > word) {
                    const std::string name = lower(a_text.substr(word, wordEnd - word));
                    if (name == "br") {
                        lines.emplace_back();
                    } else if (name == "font" && lower(a_text.substr(wordEnd, end - wordEnd)).find("color") != std::string::npos &&
                               CrimeRed(a_text.substr(wordEnd, end - wordEnd))) {
                        prompt.tinted = true;
                    }
                    at = end + 1;
                    continue;
                }
            } else if (letter == '&') {
                static constexpr std::pair<std::string_view, char> kNamed[] = {
                    { "&lt;", '<' }, { "&gt;", '>' }, { "&amp;", '&' }, { "&quot;", '"' }, { "&apos;", '\'' }, { "&nbsp;", ' ' }
                };
                const auto named = std::ranges::find_if(kNamed, [&](const auto& a_one) { return a_text.substr(at).starts_with(a_one.first); });
                if (named != std::end(kNamed)) {
                    lines.back() += named->second;
                    at += named->first.size();
                    continue;
                }
            } else if (letter == '\n') {
                lines.emplace_back();
                ++at;
                continue;
            } else if (letter == '\r') {
                ++at;
                continue;
            }
            lines.back() += letter;
            ++at;
        }

        const auto trim = [](std::string& a_line) {
            const auto first = a_line.find_first_not_of(" \t");
            const auto last = a_line.find_last_not_of(" \t");
            a_line = first == std::string::npos ? std::string{} : a_line.substr(first, last - first + 1);
        };
        for (std::string& line : lines) {
            trim(line);
        }
        std::erase_if(lines, [](const std::string& a_line) { return a_line.empty(); });
        if (lines.empty()) {
            return prompt;
        }

        std::size_t from = 0;
        if (!a_nameOnly && lines.size() > 1) {
            prompt.verb = lines[0];
            from = 1;
        }
        for (std::size_t i = from; i < lines.size(); ++i) {
            prompt.name += (i > from ? " " : "") + lines[i];
        }

        // "Barrel (Empty)", "Iron Arrow (12)": what is in brackets at the end is said more quietly.
        if (prompt.name.size() > 3 && prompt.name.back() == ')') {
            const auto open = prompt.name.rfind(" (");
            if (open != std::string::npos && open > 0 && open + 3 < prompt.name.size()) {
                prompt.note = prompt.name.substr(open + 2, prompt.name.size() - open - 3);
                prompt.name.erase(open);
                trim(prompt.name);
            }
        }
        return prompt;
    }

    // Whose bar the target part draws.
    enum class Who
    {
        kNobody,
        kAimed,  // whoever the crosshair is on
        kFought  // whoever the player struck last
    };

    // A foe under the crosshair comes first, then the foe struck last, then anyone else under the crosshair,
    // unless the activation prompt names them already (a_aimedIsNamed: they are what the crosshair would
    // activate).
    [[nodiscard]] constexpr Who Choose(bool a_aimed, bool a_aimedIsFoe, bool a_aimedIsNamed, bool a_fought)
    {
        if (a_aimed && a_aimedIsFoe) {
            return Who::kAimed;
        }
        if (a_fought) {
            return Who::kFought;
        }
        return a_aimed && !a_aimedIsNamed ? Who::kAimed : Who::kNobody;
    }
}
