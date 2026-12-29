#include "surfaces/mcm/Page.h"

#include "core/KeyNames.h"

#include <algorithm>
#include <cctype>
#include <format>

namespace Lodestar::Mcm
{
    namespace
    {
        // SKSE's key codes from 266 on: the pad's buttons, in its order.
        constexpr std::string_view kPad[] = { "DpadUp", "DpadDown", "DpadLeft", "DpadRight", "Start", "Back", "LeftStick", "RightStick",
            "LB", "RB", "A", "B", "X", "Y", "LT", "RT" };
        constexpr int kMouse = 256;
        constexpr int kWheelUp = 264;
        constexpr int kWheelDown = 265;
        constexpr int kPadFirst = 266;

        constexpr std::string_view kTypeNames[] = { "empty", "header", "text", "toggle", "slider", "menu", "color", "keymap", "input" };

        void Say(std::string* a_error, std::string a_text)
        {
            if (a_error) {
                *a_error = std::move(a_text);
            }
        }

        // Papyrus's % keeps the sign of the left side: -1 % 256 is -1.
        int PlaceOf(int a_option)
        {
            return a_option % 256;
        }
    }

    std::string_view TypeName(Type a_type)
    {
        const auto i = static_cast<std::size_t>(a_type);
        return i < std::size(kTypeNames) ? kTypeNames[i] : "unknown";
    }

    std::string KeyNameOf(int a_code)
    {
        if (a_code < 0) {
            return {};
        }
        if (a_code < kMouse) {
            return std::string{ Core::KeyName(static_cast<std::uint32_t>(a_code)) };
        }
        if (a_code < kWheelUp) {
            return std::format("Mouse{}", a_code - kMouse + 1);
        }
        if (a_code == kWheelUp) {
            return "WheelUp";
        }
        if (a_code == kWheelDown) {
            return "WheelDown";
        }
        const auto pad = static_cast<std::size_t>(a_code - kPadFirst);
        return pad < std::size(kPad) ? std::string{ kPad[pad] } : std::string{};
    }

    int KeyCodeOf(std::string_view a_name)
    {
        if (a_name.empty()) {
            return -1;
        }
        if (const auto code = Core::KeyCode(a_name)) {
            return static_cast<int>(code);
        }
        if (a_name.size() == 6 && a_name.starts_with("Mouse") && a_name[5] >= '1' && a_name[5] <= '8') {
            return kMouse + (a_name[5] - '1');
        }
        if (a_name == "WheelUp") {
            return kWheelUp;
        }
        if (a_name == "WheelDown") {
            return kWheelDown;
        }
        for (std::size_t i = 0; i < std::size(kPad); ++i) {
            if (kPad[i] == a_name) {
                return kPadFirst + static_cast<int>(i);
            }
        }
        return -1;
    }

    void Page::Begin(std::string_view a_name, int a_index, std::string_view a_modName)
    {
        _name = a_name;
        _number = 1 + a_index;
        _title = a_name.empty() ? a_modName : a_name;
        _options.fill(Option{});
        _cursor = 0;
        _fill = kLeftToRight;
        _content.reset();
        _stage = Stage::kReset;
    }

    void Page::End()
    {
        _stage = Stage::kDefault;
    }

    int Page::Add(Type a_type, std::string_view a_text, std::string_view a_strValue, float a_numValue, int a_flags,
        std::string_view a_state, std::string* a_error)
    {
        if (_stage != Stage::kReset) {
            Say(a_error, std::format("Cannot add option {} outside of OnPageReset()", a_text));
            return -1;
        }
        if (!a_state.empty() && OptionOf(a_state) != -1) {
            Say(a_error, std::format("State option name {} is already in use", a_state));
            return -1;
        }
        const int place = _cursor;
        if (place < 0 || place >= kPlaces) {
            return -1;
        }
        auto& option = _options[place];
        option = Option{ a_type, a_flags, std::string{ a_text }, std::string{ a_strValue }, a_numValue, std::string{ a_state }, true };
        _cursor += _fill;
        if (_cursor >= kPlaces) {
            _cursor = -1;
        }
        return IdOf(place);
    }

    void Page::SetCursorPosition(int a_position)
    {
        if (a_position < kPlaces) {
            _cursor = a_position;
        }
    }

    void Page::SetCursorFillMode(int a_mode)
    {
        if (a_mode == kLeftToRight || a_mode == kTopToBottom) {
            _fill = a_mode;
        }
    }

    std::string Page::StateOf(int a_index) const
    {
        const auto* option = At(a_index);
        return option ? option->state : std::string{};
    }

    int Page::OptionOf(std::string_view a_state) const
    {
        if (a_state.empty()) {
            return -1;
        }
        // Papyrus compares strings without regard to case.
        const auto same = [&](const std::string& a_other) {
            return a_other.size() == a_state.size() && std::equal(a_other.begin(), a_other.end(), a_state.begin(), [](char a, char b) {
                return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
            });
        };
        for (int i = 0; i < kPlaces; ++i) {
            if (same(_options[i].state)) {
                return IdOf(i);
            }
        }
        return -1;
    }

    const Option* Page::At(int a_index) const
    {
        return a_index >= 0 && a_index < kPlaces ? &_options[a_index] : nullptr;
    }

    std::optional<int> Page::SetValue(int a_option, Type a_expected, std::optional<std::string_view> a_strValue,
        std::optional<float> a_numValue, std::string* a_error)
    {
        const int   place = PlaceOf(a_option);
        const auto* option = At(place);
        if (!option || option->type != a_expected) {
            Say(a_error, std::format("Option type mismatch. Expected {} option, page index {}, index {}", TypeName(a_expected), a_option / 256 - 1, place));
            return std::nullopt;
        }
        return SetRaw(place, a_strValue, a_numValue, a_error);
    }

    std::optional<int> Page::SetRaw(int a_index, std::optional<std::string_view> a_strValue, std::optional<float> a_numValue, std::string* a_error)
    {
        if (_stage == Stage::kReset) {
            Say(a_error, "Cannot modify option data while in OnPageReset()");
            return std::nullopt;
        }
        if (a_index < 0 || a_index >= kPlaces) {
            return std::nullopt;
        }
        auto& option = _options[a_index];
        if (a_strValue) {
            option.strValue = *a_strValue;
        }
        if (a_numValue) {
            option.numValue = *a_numValue;
        }
        return a_index;
    }

    std::optional<int> Page::SetFlags(int a_option, int a_flags, std::string* a_error)
    {
        if (_stage == Stage::kReset) {
            Say(a_error, "Cannot set option flags while in OnPageReset(). Pass flags to AddOption instead");
            return std::nullopt;
        }
        const int place = PlaceOf(a_option);
        if (place < 0 || place >= kPlaces) {
            return std::nullopt;
        }
        _options[place].flags = a_flags;
        return place;
    }

    void Page::LoadContent(std::string_view a_source, float a_x, float a_y)
    {
        _content = Content{ std::string{ a_source }, a_x, a_y };
    }

    void Page::BeginDialog(Stage a_kind, int a_index)
    {
        _dialog = DialogSettings{};
        _dialog.kind = a_kind;
        _dialog.index = a_index;
        _stage = a_kind;
    }
}
