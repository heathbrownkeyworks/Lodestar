#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "surfaces/mcm/Page.h"

// The MCM memory (docs/design/03-mcm-replacement.md, "MCM memory"): the options the player changes in Lodestar's
// menu, each with its last value, in named profiles, to be put back in a new game or when asked. In place of MCM
// Recorder's recordings: no list of actions to replay, only where each option is and what it was set to.
//
// No game headers, so it is unit tested (tests/McmMemoryTests.cpp). Not thread safe: the owner locks.
namespace Lodestar::Mcm::Memory
{
    using TranslateFn = std::function<std::string(std::string_view)>;

    // One option the player changed. Found again on its page by its state name when it has one, else by its label
    // and type, the nth of those on the page (with optional section disambiguation).
    struct Setting
    {
        std::string page;     // raw page name as the mod gave it, "" for opening page
        std::string section;  // optional raw nearest column-aware kHeader text, "" if none/legacy
        std::string state;    // state name the option was added with, or ""
        std::string label;    // raw text as the mod gave it
        int         nth = 0;  // among the page's options of the same label and type (stateless), when state is empty
        Type        type = Type::kEmpty;
        float       number = 0.0f;  // a toggle's 1 or 0, a slider's value, a menu's index, a colour, a key code
        std::string text;           // a text option's value, a menu's choice as shown, an input's text

        // The same option: everything but the value.
        [[nodiscard]] bool SameOption(const Setting& a_other) const;
        [[nodiscard]] bool SameOptionIgnoringPage(const Setting& a_other) const;
    };

    // A mod's settings, in the order the player first changed them: a toggle that switches others on comes before
    // them.
    struct ModMemory
    {
        std::string          name;  // ModName as the mod's script set it
        std::string          file;  // the plugin its quest is from
        std::vector<Setting> settings;
    };

    class Profile
    {
    public:
        // The option's new value: in its place if it is remembered already, else after the mod's others.
        void Remember(std::string_view a_name, std::string_view a_file, Setting a_setting);

        // Updates an existing setting matching a_updated (by SameOption) in place without inserting new entries.
        // Returns true if found and updated.
        bool UpdateIfPresent(std::string_view a_name, std::string_view a_file, const Setting& a_updated);

        // False when the profile holds nothing of the mod.
        bool Forget(std::string_view a_name, std::string_view a_file);

        // The a_index'th of the mod's settings; a mod left with none goes. False when there is no such setting.
        bool ForgetSetting(std::string_view a_name, std::string_view a_file, std::size_t a_index);

        // Removes settings of one mod matching a_pred; erases the mod if left empty. Returns count removed.
        std::size_t ForgetMatching(std::string_view a_name, std::string_view a_file,
            const std::function<bool(const Setting&)>& a_pred);

        // Removes settings across all mods matching a_pred; erases mods left empty. Returns count removed.
        std::size_t ForgetAllMatching(
            const std::function<bool(const ModMemory&, const Setting&)>& a_pred);

        // Every mod's settings.
        void Clear() { _mods.clear(); }

        // The mod's settings, or nullptr. A mod is its name and its plugin; one remembered with no plugin matches
        // any.
        [[nodiscard]] const ModMemory* Of(std::string_view a_name, std::string_view a_file) const;

        [[nodiscard]] std::size_t                   Count() const;
        [[nodiscard]] const std::vector<ModMemory>& Mods() const { return _mods; }

        // { version: 1, mods: [ { name, file, settings: [ { page, state, label, nth, type, number, text, section? } ] } ] }
        [[nodiscard]] Json ToJson() const;
        static Profile     FromJson(const Json& a_json);

    private:
        std::vector<ModMemory> _mods;
    };

    // Outcome of attempting to restore a remembered setting.
    enum class Outcome
    {
        kUnknown,
        kRestored,
        kUnavailable,
        kFailed,
    };

    // kUnknown -> "", kRestored -> "restored", kUnavailable -> "unavailable", kFailed -> "failed".
    [[nodiscard]] std::string_view OutcomeKey(Outcome a_outcome);
    [[nodiscard]] Outcome          ClassifyFailure(std::string_view a_why);

    // ---- Text, page & section normalization helpers ----

    [[nodiscard]] std::string_view Trim(std::string_view a_text);
    [[nodiscard]] bool             SameCI(std::string_view a_left, std::string_view a_right);
    [[nodiscard]] std::string_view NormalizePage(std::string_view a_page);
    [[nodiscard]] bool             SamePage(std::string_view a_left, std::string_view a_right);
    [[nodiscard]] std::string      StripMarkup(std::string_view a_text);
    [[nodiscard]] std::string      NormalizeLabel(std::string_view a_text);
    [[nodiscard]] bool             StringsMatch(std::string_view a_left, std::string_view a_right,
                                                const TranslateFn& a_translate = {});
    [[nodiscard]] std::string      SectionOf(const Page& a_page, int a_place);

    // True when a live page option may be recorded (added, rememberable type, enabled, visible, identifiable).
    [[nodiscard]] bool CanRemember(const Option& a_option);

    // The setting for the option at a place of a built page: its value now. Nothing for an option that cannot be
    // remembered (empty, header, disabled, hidden, anonymous, or none at the place).
    [[nodiscard]] std::optional<Setting> SettingAt(const Page& a_page, int a_place);

    // The place of the option a setting names on a built page of its mod, or -1.
    [[nodiscard]] int Find(const Page& a_page, const Setting& a_setting, bool a_checkPage = true);

    // ---- Color, slider, menu & value comparison helpers ----

    [[nodiscard]] std::uint32_t MaskColor(float a_value);
    [[nodiscard]] std::uint32_t MaskColorInt(std::int32_t a_value);
    [[nodiscard]] std::optional<std::int32_t> SafeRoundInt32(float a_value);
    [[nodiscard]] float         NormalizeSliderValue(float a_value, float a_min, float a_max, float a_interval);
    [[nodiscard]] bool          SliderValuesMatch(float a_left, float a_right, float a_interval = 0.0f);
    [[nodiscard]] int           ResolveMenuIndex(const std::vector<std::string>& a_options, const Setting& a_setting,
                                                 const TranslateFn& a_translate = {});
    [[nodiscard]] bool          BackfillMenuText(Setting& a_setting, int a_index, std::string_view a_optionText,
                                                 std::string_view a_shownText);

    // The option at the place shows the remembered value already.
    [[nodiscard]] bool AsRemembered(const Option& a_option, const Setting& a_setting);
    [[nodiscard]] bool AsRemembered(const Option& a_option, const Setting& a_setting,
                                    const TranslateFn& a_translate, float a_sliderInterval = 0.0f);

    // A profile's name: 1 to 40 characters, none of <>:"/\|?*, no control characters, not only dots and spaces.
    [[nodiscard]] bool ValidProfileName(std::string_view a_name);

    // When MCM memory restores settings automatically.
    enum class AutoRestore
    {
        kBoth,     // new game and save load
        kNewGame,  // new game only
        kManual,   // only when asked in the menu
    };

    [[nodiscard]] AutoRestore      AutoRestoreOf(std::string_view a_key);
    [[nodiscard]] std::string_view AutoRestoreKey(AutoRestore a_mode);

    // Why a mod is excluded from MCM memory (never recorded or restored).
    enum class ExclusionKind
    {
        kNone,
        kDefault,  // from shipped default-exclusions.ini
        kUser,     // from user exclusions.ini
    };

    // Per-mod exclusions from MCM memory: a shipped default list (default-exclusions.ini) layered under user
    // overrides (exclusions.ini, with [Exclude] and optional [Include] sections). Matches either the plugin
    // filename (e.g. SomeMod.esp) or the mod's MCM display name, without regard to case.
    class Exclusions
    {
    public:
        void LoadDefaults(std::string_view a_ini);
        void LoadUser(std::string_view a_ini);

        [[nodiscard]] ExclusionKind KindOf(std::string_view a_name, std::string_view a_file) const;
        [[nodiscard]] bool          IsExcluded(std::string_view a_name, std::string_view a_file) const
        {
            return KindOf(a_name, a_file) != ExclusionKind::kNone;
        }

        // True when the user lists changed and exclusions.ini should be saved.
        bool Exclude(std::string_view a_name, std::string_view a_file);
        bool Include(std::string_view a_name, std::string_view a_file);

        [[nodiscard]] std::string FormatUserIni() const;
        [[nodiscard]] std::size_t DefaultCount() const { return _defaultExclude.size(); }
        [[nodiscard]] std::size_t UserExcludeCount() const { return _userExclude.size(); }
        [[nodiscard]] std::size_t UserIncludeCount() const { return _userInclude.size(); }

    private:
        std::vector<std::string> _defaultExclude;
        std::vector<std::string> _userExclude;
        std::vector<std::string> _userInclude;
    };

    // The name of a type as the files have it ("toggle", "slider"...), and back (kEmpty for none).
    [[nodiscard]] std::string_view TypeKey(Type a_type);
    [[nodiscard]] Type             TypeOfKey(std::string_view a_key);
}
