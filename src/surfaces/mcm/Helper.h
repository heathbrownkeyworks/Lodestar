#pragma once

#include <functional>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "surfaces/mcm/Page.h"

// MCM Helper's menus, done by Lodestar (docs/design/03-mcm-replacement.md, "MCM Helper, done by Lodestar"). A mod
// that uses MCM Helper describes its menu in MCM\Config\<folder>\config.json and keeps its settings' defaults in
// MCM\Config\<folder>\settings.ini; the player's own values go to MCM\Settings\<folder>.ini. This is the part with
// no game in it: the settings, the conditions that disable a control, and a config page laid out on a Page.
// Unit tested (tests/McmHelperTests.cpp). The game's side is HelperNatives.cpp.
namespace Lodestar::Mcm::Helper
{
    // A mod's settings by MCM Helper's id for them, "<name>:<section>" ("bEnableBossBars:General"), the first
    // letter of the name its kind: b yes or no, i and u a whole number, f a number, s a text. Ids are matched
    // without regard to case, as the game's INI files are.
    class Settings
    {
    public:
        // An INI file's [Section] name = value lines. The defaults, then the player's file over them.
        void LoadDefaults(std::string_view a_ini);
        void LoadUser(std::string_view a_ini);

        // The value, as the file holds it ("1", "0.75", "Torso"), or nullopt for an id it has none for.
        [[nodiscard]] std::optional<std::string> Get(std::string_view a_id) const;
        [[nodiscard]] std::optional<std::string> Default(std::string_view a_id) const;

        // Sets the player's value. True when it changed.
        bool Set(std::string_view a_id, std::string a_value);

        // The player's file: every value they set, by section.
        [[nodiscard]] std::string UserIni() const;

        [[nodiscard]] static bool   AsBool(std::string_view a_value);
        [[nodiscard]] static int    AsInt(std::string_view a_value);
        [[nodiscard]] static float  AsFloat(std::string_view a_value);
        [[nodiscard]] static std::string FromFloat(float a_value);

    private:
        static std::string Key(std::string_view a_id);
        static void        Parse(std::string_view a_ini, std::map<std::string, std::string>& a_into, std::map<std::string, std::string>* a_names);

        std::map<std::string, std::string> _defaults;  // by Key
        std::map<std::string, std::string> _user;      // by Key
        std::map<std::string, std::string> _names;     // Key: the id as a file spells it
    };

    // MCM Helper's groupCondition: a group's number (its control is on), an array of them (all on), or
    // { "AND": [...] }, { "OR": [...] }, { "NOT": ... }. a_group says whether a group's control is on; a group no
    // control declares holds.
    [[nodiscard]] bool Holds(const Json& a_condition, const std::function<bool(int)>& a_group);

    // What a control shows: its value as the page has it (a text, or a number) and its default.
    struct Shown
    {
        std::string text;
        float       number = 0.0f;
    };

    // How the game's side reads a control's value: by its valueOptions (a mod setting, a global, a script's
    // property, or a value written in the config).
    using ValueOf = std::function<std::optional<Shown>(const Json& a_control)>;

    // The config's page by its name (pageDisplayName), or the config itself for a menu with no pages. Null when
    // there is no such page.
    [[nodiscard]] const Json* PageOf(const Json& a_config, std::string_view a_name);

    // Every control of the config, in every page, for the groups and the keys.
    void EachControl(const Json& a_config, const std::function<void(const Json&)>& a_do);

    // Lays a config page out on a_page, which is being built (Page::Begin): its fill mode, its picture, and each
    // control as the option of its kind, at the place its "position" names or where the cursor is. A control
    // whose condition fails is disabled, hidden or left out (its groupBehavior); a hiddenToggle is never shown.
    // a_menus: options a script set for a control (SetMenuOptions), by its id. Returns the control at each place.
    std::map<int, const Json*> Build(Page& a_page, const Json& a_config, const Json& a_pageJson, const ValueOf& a_value,
        const std::function<bool(int)>& a_group, const std::map<std::string, std::vector<std::string>>& a_menus);

    // The options a menu, enum or stepper control offers: those a script set for it, or its config's.
    [[nodiscard]] std::vector<std::string> OptionsOf(const Json& a_control, const std::map<std::string, std::vector<std::string>>& a_menus);

    // The control's id, as it names its setting: "" for one with none (a header, a text with an action).
    [[nodiscard]] std::string IdOf(const Json& a_control);

    // Reads a float from a JSON object without throwing on missing or mistyped values (accepts numeric strings).
    [[nodiscard]] float FloatOf(const Json& a_json, const char* a_key, float a_default = 0.0f);

    // The plugin's filename without its .esp/.esm/.esl extension (e.g. "Crafting Grants XP.esp" -> "Crafting Grants XP"):
    // MCM Helper uses this as the config folder name when a quest leaves its ModName property unset.
    [[nodiscard]] std::string PluginStem(std::string_view a_filename);

    // The menu's display title from its config: displayName, else modName, else a_fallback.
    [[nodiscard]] std::string DisplayNameOf(const Json& a_config, std::string_view a_fallback);
}
