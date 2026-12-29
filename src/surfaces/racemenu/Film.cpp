#include "surfaces/racemenu/Film.h"

namespace Lodestar::RaceMenu::Film
{
    RE::GPtr<RE::IMenu> Menu()
    {
        auto* ui = RE::UI::GetSingleton();
        return ui && ui->IsMenuOpen(RE::RaceSexMenu::MENU_NAME) ? ui->GetMenu(RE::RaceSexMenu::MENU_NAME) : nullptr;
    }

    RE::GFxMovieView* Movie()
    {
        const auto menu = Menu();
        return menu ? menu->uiMovie.get() : nullptr;
    }

    bool IsFilm(RE::GFxMovieView& a_movie)
    {
        RE::GFxValue panels;
        return a_movie.GetVariable(&panels, kPanels) && panels.IsObject();
    }

    RE::GFxValue Get(const char* a_path)
    {
        RE::GFxValue value;
        if (auto* movie = Movie()) {
            movie->GetVariable(&value, a_path);
        }
        return value;
    }

    RE::GFxValue Get(const std::string& a_path)
    {
        return Get(a_path.c_str());
    }

    std::vector<RE::GFxValue> Elements(const RE::GFxValue& a_array)
    {
        std::vector<RE::GFxValue> out;
        if (!a_array.IsArray()) {
            return out;
        }
        const auto count = a_array.GetArraySize();
        out.reserve(count);
        for (std::uint32_t i = 0; i < count; ++i) {
            RE::GFxValue one;
            a_array.GetElement(i, &one);
            out.push_back(one);
        }
        return out;
    }

    RE::GFxValue Member(const RE::GFxValue& a_object, const char* a_name)
    {
        RE::GFxValue value;
        if (a_object.IsObject()) {
            a_object.GetMember(a_name, &value);
        }
        return value;
    }

    double Number(const RE::GFxValue& a_object, const char* a_name, double a_else)
    {
        const auto value = Member(a_object, a_name);
        return value.IsNumber() ? value.GetNumber() : a_else;
    }

    std::string Text(const RE::GFxValue& a_object, const char* a_name)
    {
        const auto value = Member(a_object, a_name);
        return value.IsString() ? std::string{ value.GetString() } : std::string{};
    }

    bool Flag(const RE::GFxValue& a_object, const char* a_name, bool a_else)
    {
        const auto value = Member(a_object, a_name);
        return value.IsBool() ? value.GetBool() : a_else;
    }

    RE::GFxValue Call(RE::GFxValue& a_object, const char* a_function, std::span<const RE::GFxValue> a_arguments)
    {
        // No HasMember first: it may not see a native function put on an object (skee's GetSliderPartData on the
        // film's entries); Invoke fails by itself when there is nothing to call, as Lifecast calls it.
        RE::GFxValue result;
        if (a_object.IsObject()) {
            a_object.Invoke(a_function, &result, a_arguments.data(), a_arguments.size());
        }
        return result;
    }

    RE::GFxValue CharGen(const char* a_function, std::span<const RE::GFxValue> a_arguments)
    {
        auto chargen = Get(kCharGen);
        return Call(chargen, a_function, a_arguments);
    }

    bool Delegate(const char* a_callback, std::span<const RE::GFxValue> a_arguments)
    {
        const auto menu = Menu();
        if (!menu || !menu->fxDelegate || !menu->uiMovie) {
            return false;
        }
        // The first value of a call is the reply id the film sends along; none of these calls reply.
        std::vector<RE::GFxValue> values(1);
        values.insert(values.end(), a_arguments.begin(), a_arguments.end());
        menu->fxDelegate->Callback(menu->uiMovie.get(), a_callback, values.data(), static_cast<std::uint32_t>(values.size()));
        return true;
    }

    void ModEvent(const char* a_name, const std::string& a_text, float a_number)
    {
        SKSE::ModCallbackEvent event{ a_name, a_text.c_str(), a_number, nullptr };
        if (auto* source = SKSE::GetModCallbackEventSource()) {
            source->SendEvent(&event);
        }
    }

    std::string Translated(const std::string& a_text)
    {
        if (!a_text.starts_with('$')) {
            return a_text;
        }
        std::string text;
        return SKSE::Translation::Translate(a_text, text) && !text.empty() ? text : a_text.substr(1);
    }

    std::string Argb(double a_color)
    {
        const auto value = static_cast<std::uint32_t>(static_cast<std::int64_t>(a_color) & 0xFFFFFFFF);
        return std::format("#{:08X}", value);
    }

    std::uint32_t Argb(std::string_view a_text, std::uint32_t a_else)
    {
        if (a_text.starts_with('#')) {
            a_text.remove_prefix(1);
        }
        std::uint32_t value = 0;
        const auto [end, error] = std::from_chars(a_text.data(), a_text.data() + a_text.size(), value, 16);
        if (error != std::errc{} || end != a_text.data() + a_text.size()) {
            return a_else;
        }
        return a_text.size() == 6 ? (0xFF000000u | value) : value;
    }

    void OnUI(std::function<void()> a_task)
    {
        if (auto* tasks = SKSE::GetTaskInterface()) {
            tasks->AddUITask(std::move(a_task));
        }
    }

    std::vector<std::string_view> Split(std::string_view a_message, std::size_t a_most)
    {
        std::vector<std::string_view> parts;
        while (true) {
            if (parts.size() + 1 >= a_most) {
                parts.push_back(a_message);
                break;
            }
            const auto bar = a_message.find('|');
            parts.push_back(a_message.substr(0, bar));
            if (bar == std::string_view::npos) {
                break;
            }
            a_message.remove_prefix(bar + 1);
        }
        return parts;
    }

    double Number(std::string_view a_text, double a_else)
    {
        double value = 0;
        const auto [end, error] = std::from_chars(a_text.data(), a_text.data() + a_text.size(), value);
        return error == std::errc{} && end == a_text.data() + a_text.size() ? value : a_else;
    }
}
