#include "surfaces/widgets/Skins.h"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>

namespace Lodestar::Widgets
{
    namespace
    {
        using Json = nlohmann::json;

        std::string Lower(std::string_view a_text)
        {
            std::string lower{ a_text };
            std::ranges::transform(lower, lower.begin(), [](unsigned char a_c) { return static_cast<char>(std::tolower(a_c)); });
            return lower;
        }

        std::optional<int> IntOf(std::string_view a_text)
        {
            while (!a_text.empty() && a_text.front() == ' ') {
                a_text.remove_prefix(1);
            }
            while (!a_text.empty() && a_text.back() == ' ') {
                a_text.remove_suffix(1);
            }
            int value = 0;
            const auto [end, error] = std::from_chars(a_text.data(), a_text.data() + a_text.size(), value);
            if (error != std::errc{} || end != a_text.data() + a_text.size()) {
                return std::nullopt;
            }
            return value;
        }

        // "7" or "4-18". The dash after the first character, so "-1" is a number.
        std::optional<std::pair<int, int>> RangeOf(std::string_view a_key)
        {
            if (const auto one = IntOf(a_key)) {
                return std::pair{ *one, *one };
            }
            const auto dash = a_key.find('-', 1);
            if (dash == std::string_view::npos) {
                return std::nullopt;
            }
            const auto from = IntOf(a_key.substr(0, dash));
            const auto to = IntOf(a_key.substr(dash + 1));
            if (!from || !to || *to < *from) {
                return std::nullopt;
            }
            return std::pair{ *from, *to };
        }

        int ColorOf(const Value& a_value)
        {
            if (!a_value.number && a_value.text.empty()) {
                return -1;
            }
            const double number = a_value.amount;
            if (!std::isfinite(number) || number < 0.0) {
                return -1;
            }
            return static_cast<int>(static_cast<std::int64_t>(number) & 0xFFFFFF);
        }

        template <class T>
        bool Set(T& a_field, T a_value)
        {
            if (a_field == a_value) {
                return false;
            }
            a_field = std::move(a_value);
            return true;
        }
    }

    std::optional<Part> PartNamed(std::string_view a_name)
    {
        constexpr std::pair<std::string_view, Part> kParts[]{
            { "fill", Part::kFill },
            { "color", Part::kColor },
            { "color2", Part::kColor2 },
            { "colors", Part::kColors },
            { "direction", Part::kDirection },
            { "flash", Part::kFlash },
            { "text", Part::kText },
            { "icon", Part::kIcon },
        };
        for (const auto& [name, part] : kParts) {
            if (name == a_name) {
                return part;
            }
        }
        return std::nullopt;
    }

    std::string MovieKey(std::string_view a_movie)
    {
        std::string key = Lower(a_movie);
        std::ranges::replace(key, '\\', '/');
        return key;
    }

    std::string Skin::IconFor(double a_number) const
    {
        if (!std::isfinite(a_number)) {
            return {};
        }
        const auto number = static_cast<std::int64_t>(std::floor(a_number + 0.5));
        for (const auto& range : icons) {
            if (number >= range.from && number <= range.to) {
                return range.name;
            }
        }
        return {};
    }

    std::optional<Skin> ParseSkin(std::string_view a_text, std::string& a_problem, std::vector<std::string>* a_notes)
    {
        const Json file = Json::parse(a_text, nullptr, false, true);
        if (!file.is_object()) {
            a_problem = "it is not a JSON object";
            return std::nullopt;
        }
        const auto stringOf = [](const Json& a_obj, const char* a_key, std::string a_default = {}) {
            const auto it = a_obj.find(a_key);
            return it != a_obj.end() && it->is_string() ? it->get<std::string>() : std::move(a_default);
        };
        Skin skin;
        skin.movie = stringOf(file, "movie");
        if (skin.movie.empty()) {
            a_problem = "it names no movie";
            return std::nullopt;
        }
        skin.kind = stringOf(file, "kind", "meter");
        if (skin.kind != "meter") {
            a_problem = std::format("its kind \"{}\" is not one Lodestar draws (only \"meter\")", skin.kind);
            return std::nullopt;
        }
        skin.name = stringOf(file, "name");

        if (const auto scale = file.find("percentScale"); scale != file.end()) {
            if (scale->is_number() && (scale->get<double>() == 1.0 || scale->get<double>() == 100.0)) {
                skin.percentScale = scale->get<double>();
            } else if (a_notes) {
                a_notes->push_back(std::format("percentScale {} is neither 1 nor 100: 1 is used", scale->dump()));
            }
        }

        if (const auto calls = file.find("calls"); calls != file.end() && calls->is_object()) {
            for (const auto& [function, part] : calls->items()) {
                const auto named = part.is_string() ? PartNamed(part.get<std::string>()) : std::nullopt;
                if (named) {
                    skin.calls.emplace_back(function, *named);
                } else if (a_notes) {
                    a_notes->push_back(std::format("{} is passed to the movie only: {} is not a part of a meter", function, part.dump()));
                }
            }
        }
        if (skin.calls.empty()) {
            a_problem = "it names no function of the movie's as a part of the meter";
            return std::nullopt;
        }

        if (const auto icons = file.find("icons"); icons != file.end() && icons->is_object()) {
            for (const auto& [key, name] : icons->items()) {
                const auto range = RangeOf(key);
                if (range && name.is_string()) {
                    skin.icons.push_back({ range->first, range->second, name.get<std::string>() });
                } else if (a_notes) {
                    a_notes->push_back(std::format("the icon \"{}\": {} is left out", key, name.dump()));
                }
            }
        }
        return skin;
    }

    bool Apply(const Skin& a_skin, Meter& a_meter, Part a_part, const std::vector<Value>& a_values)
    {
        const Value none;
        const Value& first = a_values.empty() ? none : a_values.front();
        switch (a_part) {
        case Part::kFill:
            {
                double fill = std::isfinite(first.amount) ? first.amount / a_skin.percentScale : 0.0;
                return Set(a_meter.fill, std::clamp(fill, 0.0, 1.0));
            }
        case Part::kColor:
            return Set(a_meter.color, ColorOf(first));
        case Part::kColor2:
            return Set(a_meter.color2, ColorOf(first));
        case Part::kColors:
            {
                // As SkyUI's setColors: a second colour that is missing or below 0 is the first's.
                const int color = ColorOf(first);
                const int color2 = a_values.size() > 1 && ColorOf(a_values[1]) >= 0 ? ColorOf(a_values[1]) : color;
                const bool changed = Set(a_meter.color, color);
                return Set(a_meter.color2, color2) || changed;
            }
        case Part::kDirection:
            {
                const std::string direction = Lower(first.text);
                if (direction != "left" && direction != "right" && direction != "both") {
                    return false;
                }
                return Set(a_meter.direction, direction);
            }
        case Part::kFlash:
            ++a_meter.flash;
            return true;
        case Part::kText:
            return Set(a_meter.text, first.text);
        case Part::kIcon:
            return Set(a_meter.icon, a_values.empty() ? std::string{} : a_skin.IconFor(first.amount));
        }
        return false;
    }

    std::string SetterName(std::string_view a_name)
    {
        static constexpr std::string_view kNames[]{ "setAlpha", "fadeTo", "tweenTo", "setModes", "setHAnchor", "setVAnchor",
            "setPositionX", "setPositionY", "setClientInfo" };
        const std::string lower = Lower(a_name);
        for (const std::string_view name : kNames) {
            if (Lower(name) == lower) {
                return std::string{ name };
            }
        }
        return std::string{ a_name };
    }

    bool ShowsIn(const std::vector<std::string>& a_modes, std::string_view a_mode)
    {
        const std::string mode = a_mode.empty() ? std::string{ "all" } : Lower(a_mode);
        return std::ranges::any_of(a_modes, [&](const std::string& a_name) { return Lower(a_name) == mode; });
    }

    double Fade::At(double a_now) const
    {
        if (duration <= 0.0 || a_now >= start + duration) {
            return to;
        }
        if (a_now <= start) {
            return from;
        }
        return from + (to - from) * (a_now - start) / duration;
    }
}
