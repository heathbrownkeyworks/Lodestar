#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

// One mod configuration page as a mod's script builds it (docs/design/03-mcm-replacement.md): what Lodestar's
// SKI_ConfigBase natives write into, and what goes to the page. It follows SkyUI's SKI_ConfigBase to the letter:
// 128 places, a cursor that fills left to right or top to bottom, an option id that is its place plus 256 for each
// page (page 1 is the first of the mod's pages, 0 the opening page), state names for options added with one, and
// no changes to an option while the page is being built.
//
// No game headers, so it is unit tested (tests/McmPageTests.cpp). Not thread safe: the owner locks.
namespace Lodestar::Mcm
{
    using Json = nlohmann::json;

    // SkyUI's numbers for them.
    enum class Type : int
    {
        kEmpty = 0,
        kHeader = 1,
        kText = 2,
        kToggle = 3,
        kSlider = 4,
        kMenu = 5,
        kColor = 6,
        kKeyMap = 7,
        kInput = 8
    };

    namespace Flag
    {
        inline constexpr int kNone = 0;
        inline constexpr int kDisabled = 1;
        inline constexpr int kHidden = 2;
        inline constexpr int kWithUnmap = 4;
    }

    // What a mod's script is doing with the page, as SkyUI's _state.
    enum class Stage : int
    {
        kDefault = 0,
        kReset = 1,   // in OnPageReset: options may be added, not changed
        kSlider = 2,  // in an Open event: the dialog's settings may be set
        kMenu = 3,
        kColor = 4,
        kInput = 5
    };

    inline constexpr int kPlaces = 128;
    inline constexpr int kLeftToRight = 1;
    inline constexpr int kTopToBottom = 2;

    struct Option
    {
        Type        type = Type::kEmpty;
        int         flags = Flag::kNone;
        std::string text;
        std::string strValue;  // a text, menu or input option's value; a slider's format string
        float       numValue = 0.0f;  // a toggle's 1 or 0, a slider's value, a colour, a key code
        std::string state;  // the state name it was added with, or ""
        bool        added = false;  // a script added it (an empty option too); false for a place left empty
    };

    // SkyUI's name for an option's type, as MCM Recorder's McmRecorder_McmFields.GetOptionTypeName gives it.
    [[nodiscard]] std::string_view TypeName(Type a_type);

    // A key map option's key by SKSE's key code, as the page names it: a keyboard key by the browser's name for it
    // (core/KeyNames.h: "KeyG", "F1"), the mouse's buttons "Mouse1" to "Mouse8" and its wheel "WheelUp" and
    // "WheelDown", and the pad's buttons by name ("A", "LB", "DpadUp"). "" for -1, no key, or a code no key has.
    [[nodiscard]] std::string KeyNameOf(int a_code);

    // The other way: SKSE's key code for a name the page sends, or -1 for "" or a name no key has.
    [[nodiscard]] int KeyCodeOf(std::string_view a_name);

    // The settings of the dialog an option opens, as the mod sets them in its Open event.
    struct DialogSettings
    {
        Stage                    kind = Stage::kDefault;
        int                      index = -1;  // the option's place
        float                    sliderStart = 0.0f;
        float                    sliderDefault = 0.0f;
        float                    sliderMin = 0.0f;
        float                    sliderMax = 1.0f;
        float                    sliderInterval = 1.0f;
        std::vector<std::string> menuOptions;
        int                      menuStart = -1;
        int                      menuDefault = -1;
        int                      colorStart = -1;
        int                      colorDefault = -1;
        std::string              inputText;
    };

    class Page
    {
    public:
        // ---- Building: SetPage ----

        // A page starts being built (Lodestar_BeginPage): a_index is the page's place among the mod's pages,
        // -1 for the opening page. Clears every place, puts the cursor at the start and fills left to right.
        void Begin(std::string_view a_name, int a_index, std::string_view a_modName);

        // The script's OnPageReset has returned.
        void End();

        [[nodiscard]] bool Building() const { return _stage == Stage::kReset; }

        // Adds an option where the cursor is and moves the cursor on (AddOption). The option's id, or -1 when the
        // page is not being built, the page is full, or the state name is taken; a_error then says why, as
        // SkyUI's Error does.
        int Add(Type a_type, std::string_view a_text, std::string_view a_strValue, float a_numValue, int a_flags,
            std::string_view a_state, std::string* a_error = nullptr);

        // SkyUI ignores a place at or past 128, and any fill mode but its two.
        void SetCursorPosition(int a_position);
        void SetCursorFillMode(int a_mode);

        // ---- Asking ----

        [[nodiscard]] const std::string& Name() const { return _name; }
        [[nodiscard]] int                Number() const { return _number; }  // 1 + the page's index: 0 for the opening page
        [[nodiscard]] int                IdOf(int a_index) const { return a_index + _number * 256; }

        // The state name of the option at a place, or "".
        [[nodiscard]] std::string StateOf(int a_index) const;

        // The id of the option added with this state name, or -1.
        [[nodiscard]] int OptionOf(std::string_view a_state) const;

        [[nodiscard]] const Option* At(int a_index) const;

        // ---- Changing it while it is shown ----

        // Each refuses while the page is being built, as SkyUI's does, and says why in a_error. As in SkyUI, only
        // an option id's place (id % 256) is used. The place changed, or nullopt.

        // Set<Kind>OptionValue: the option at the place must be of a_expected's type.
        std::optional<int> SetValue(int a_option, Type a_expected, std::optional<std::string_view> a_strValue,
            std::optional<float> a_numValue, std::string* a_error = nullptr);

        // SetOptionValues, SetOptionStrValue, SetOptionNumValue: whatever the option at the place is.
        std::optional<int> SetRaw(int a_index, std::optional<std::string_view> a_strValue, std::optional<float> a_numValue,
            std::string* a_error = nullptr);

        // SetOptionFlags.
        std::optional<int> SetFlags(int a_option, int a_flags, std::string* a_error = nullptr);

        void SetTitle(std::string_view a_text) { _title = a_text; }
        void SetInfo(std::string_view a_text) { _info = a_text; }
        [[nodiscard]] const std::string& Info() const { return _info; }

        // A picture in place of the options (LoadCustomContent), and none.
        void LoadContent(std::string_view a_source, float a_x, float a_y);
        void UnloadContent() { _content.reset(); }

        // ---- Dialogs ----

        // An option's Open event is about to run: the dialog's settings start as SkyUI's do.
        void BeginDialog(Stage a_kind, int a_index);
        void EndDialog() { _stage = Stage::kDefault; }
        [[nodiscard]] DialogSettings&       Dialog() { return _dialog; }
        [[nodiscard]] const DialogSettings& Dialog() const { return _dialog; }

        // A dialog setter is only heard in its own dialog's Open event.
        [[nodiscard]] bool In(Stage a_kind) const { return _stage == a_kind; }

        // ---- For the page ----

        // { name, number, title, content?, options: [ { index, type, text, value, number, flags } ] } up to the last
        // place that holds an option, empty places as { index, type: 0 }. a_translate turns the game's "$" keys
        // into the player's language.
        template <class Translate>
        [[nodiscard]] Json ToJson(Translate&& a_translate) const;

        [[nodiscard]] static Json OptionJson(int a_index, const Option& a_option, const auto& a_translate);
        [[nodiscard]] Json        DialogJson(const auto& a_translate) const;

    private:
        std::array<Option, kPlaces> _options{};
        std::string                 _name;
        std::string                 _title;
        std::string                 _info;
        int                         _number = 0;
        int                         _cursor = 0;
        int                         _fill = kLeftToRight;
        Stage                       _stage = Stage::kDefault;
        DialogSettings              _dialog;

        struct Content
        {
            std::string source;
            float       x = 0.0f;
            float       y = 0.0f;
        };
        std::optional<Content> _content;
    };

    // ---- What goes to the page ----

    Json Page::OptionJson(int a_index, const Option& a_option, const auto& a_translate)
    {
        Json json{ { "index", a_index }, { "type", static_cast<int>(a_option.type) } };
        if (a_option.type == Type::kEmpty) {
            return json;
        }
        json["text"] = a_translate(a_option.text);
        // A slider's format string is translated as it is shown, with the value in it, on the page.
        json["value"] = a_option.type == Type::kSlider ? a_option.strValue : a_translate(a_option.strValue);
        json["number"] = a_option.numValue;
        json["flags"] = a_option.flags;
        if (a_option.type == Type::kKeyMap) {
            json["key"] = KeyNameOf(static_cast<int>(a_option.numValue));
        }
        return json;
    }

    template <class Translate>
    Json Page::ToJson(Translate&& a_translate) const
    {
        int last = -1;
        for (int i = 0; i < kPlaces; ++i) {
            if (_options[i].type != Type::kEmpty) {
                last = i;
            }
        }
        Json options = Json::array();
        for (int i = 0; i <= last; ++i) {
            options.push_back(OptionJson(i, _options[i], a_translate));
        }
        Json json{ { "name", a_translate(_name) }, { "number", _number }, { "title", a_translate(_title) }, { "options", std::move(options) } };
        if (_content) {
            json["content"] = { { "source", _content->source }, { "x", _content->x }, { "y", _content->y } };
        }
        return json;
    }

    Json Page::DialogJson(const auto& a_translate) const
    {
        Json json{ { "index", _dialog.index } };
        switch (_dialog.kind) {
        case Stage::kSlider:
            json["kind"] = "slider";
            json["start"] = _dialog.sliderStart;
            json["default"] = _dialog.sliderDefault;
            json["min"] = _dialog.sliderMin;
            json["max"] = _dialog.sliderMax;
            json["interval"] = _dialog.sliderInterval;
            break;
        case Stage::kMenu:
            {
                json["kind"] = "menu";
                Json options = Json::array();
                for (const auto& option : _dialog.menuOptions) {
                    options.push_back(a_translate(option));
                }
                json["options"] = std::move(options);
                json["start"] = _dialog.menuStart;
                json["default"] = _dialog.menuDefault;
                break;
            }
        case Stage::kColor:
            json["kind"] = "color";
            json["start"] = _dialog.colorStart;
            json["default"] = _dialog.colorDefault;
            break;
        case Stage::kInput:
            json["kind"] = "input";
            json["text"] = _dialog.inputText;
            break;
        default:
            json["kind"] = "none";
            break;
        }
        return json;
    }
}
