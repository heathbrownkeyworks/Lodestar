#pragma once

#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/Settings.h"

namespace Lodestar::Core
{
    // One piece of the interface that Lodestar can take over: the notification window, later the Tab menu,
    // the inventory and so on (docs/design/01-surface-map.md). A surface that is off has no hooks installed and
    // shows nothing, so the game or another mod draws that piece exactly as it would without Lodestar.
    class Surface
    {
    public:
        virtual ~Surface() = default;

        // The surface's name, which is also its section in the settings file.
        [[nodiscard]] virtual std::string_view Id() const = 0;

        // Its settings and their defaults. The registry adds the on/off switch, "enabled".
        [[nodiscard]] virtual Json Defaults() const = 0;

        // False for a surface that is always on: the registry gives it no "enabled", in the file or the panel,
        // and starts it whatever the file says.
        [[nodiscard]] virtual bool Switchable() const { return true; }

        // How the settings panel offers the surface: a title and the fields the player may change
        // (SettingsStore::Describe). The registry adds the on/off switch. Null keeps the surface, switch and
        // all, out of the panel.
        [[nodiscard]] virtual Json Panel() const { return nullptr; }

        // Installs hooks and creates views. False when it could not: the surface then stays off, and should
        // log why.
        virtual bool Enable(const Json& a_settings) = 0;

        // Removes hooks, hides views and hands the surface back.
        virtual void Disable() = 0;

        // The settings changed while the surface is on.
        virtual void Configure(const Json& a_settings) = 0;
    };

    // Holds every surface and keeps each one in step with its "enabled" setting.
    // Game thread only, like the settings store. No game or host headers here either.
    class Registry
    {
    public:
        using Log = std::function<void(std::string_view a_line)>;

        Registry(SettingsStore& a_settings, Log a_log);

        void Add(std::unique_ptr<Surface> a_surface);

        // Call once the host is up: turns on every surface whose switch is on. Until then, and for good when
        // the host is missing, every surface stays off whatever the file says.
        void Start();

        [[nodiscard]] bool IsOn(std::string_view a_id) const;

    private:
        enum class State
        {
            kOff,
            kOn,
            kFailed  // Enable() refused. Not tried again until the switch goes off and on.
        };

        struct Entry
        {
            std::unique_ptr<Surface> surface;
            State                    state = State::kOff;
        };

        void Apply(Entry& a_entry, const Json& a_settings);

        SettingsStore&                      _settings;
        Log                                 _log;
        std::vector<std::unique_ptr<Entry>> _entries;
        bool                                _started = false;
    };
}
