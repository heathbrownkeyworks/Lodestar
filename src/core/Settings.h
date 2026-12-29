#pragma once

#include <functional>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

namespace Lodestar::Core
{
    using Json = nlohmann::json;

    // Lodestar's settings: one flat JSON object per section (Core's own, and one per surface), layered from
    // an optional base file (Lodestar.json) and a user overrides file (Lodestar.User.json). A section declares
    // its defaults. A value from either file replaces a default only when it is the same kind of value, so a
    // typo in a file can never hand a surface a string where it expects a number.
    //
    // Not thread-safe: Lodestar touches the store on the game thread only.
    // No game or host headers here, so the unit tests build it on its own.
    class SettingsStore
    {
    public:
        using Listener = std::function<void(const Json& a_settings)>;

        struct RepairResult
        {
            std::size_t removedSections = 0;
            std::size_t removedKeys = 0;
            std::size_t repairedValues = 0;

            [[nodiscard]] bool Changed() const noexcept
            {
                return removedSections > 0 || removedKeys > 0 || repairedValues > 0;
            }
        };

        // Adds a section and its defaults (an object of plain values).
        void Declare(std::string a_section, Json a_defaults);

        // Calls a_listener whenever a load changes what Get(a_section) returns.
        void Subscribe(std::string_view a_section, Listener a_listener);

        // The section's defaults with base and user valid values laid over them. Null for an unknown section.
        [[nodiscard]] Json Get(std::string_view a_section) const;

        // Takes the text of the base settings file (Lodestar.json; comments are allowed). Invalid text leaves
        // the base layer unchanged and does not mark the writable user file invalid.
        std::vector<std::string> LoadBase(std::string_view a_text);

        // Takes the text of the user settings file (JSON; comments are allowed) in place of the last one.
        // Returns one line per problem found. Text that is not a JSON object changes nothing.
        std::vector<std::string> Load(std::string_view a_text);

        // Prunes unknown sections/settings and invalid or out-of-range values from the user layer so schema
        // changes across upgrades can be resaved cleanly. Does nothing if the user file failed to parse.
        RepairResult RepairUser();

        // Says how the settings panel offers a declared section: a title, and one field for each setting the
        // player may change there.
        //   { "title": "Notifications", "fields": [ { "key": "holdMs", "label": "A line stays" } ] }
        // A field for a number also has "min", "max", "step" and "unit"; one for a choice has
        // "choices": [ { "value": "skyrim", "label": "Skyrim" } ]. A true-or-false setting needs no more.
        void Describe(std::string_view a_section, Json a_panel);

        // Every described section, in the order described, each field with its "value" now:
        //   [ { "section": "notifications", "title": ..., "fields": [ ... ] } ]
        [[nodiscard]] Json Panel() const;

        // Changes one setting in the user layer, as the same change made in the file would. True when the
        // settings changed: the section's listeners have been called, and Text() is what the user file should
        // now hold. False for a setting that does not exist, a value of the wrong kind, and the value the
        // setting already has.
        bool Set(std::string_view a_section, std::string_view a_key, Json a_value);

        // The user settings file as it should read now: what the last Load took, with every Set since laid over it.
        // JSON without comments.
        [[nodiscard]] std::string Text() const;

        // True when the user layer holds at least one section or setting.
        [[nodiscard]] bool HasUserOverrides() const noexcept { return _file.is_object() && !_file.empty(); }

        // False when the most recent Load rejected unparseable / non-object text. Writing Text() back to disk
        // while this is false would wipe whatever the player had in the file.
        [[nodiscard]] bool FileValid() const noexcept { return !_rejected; }

    private:
        struct Section
        {
            Json                  defaults;
            Json                  settings;
            Json                  panel;
            std::vector<Listener> listeners;
        };

        void ApplyLayer(std::string_view a_name, const Section& a_section, const Json& a_layer, Json& a_out,
            std::vector<std::string>* a_problems) const;
        Json Resolve(std::string_view a_name, const Section& a_section, std::vector<std::string>* a_problems,
            bool a_reportBase = false) const;
        void NotifyChanged(std::vector<std::string>* a_problems, bool a_reportBase);

        std::map<std::string, Section, std::less<>> _sections;
        std::vector<std::string>                    _described;  // the sections with a panel, in order
        Json                                        _base = Json::object();
        Json                                        _file = Json::object();
        bool                                        _rejected = false;
    };
}
