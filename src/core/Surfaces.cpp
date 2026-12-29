#include "core/Surfaces.h"

#include <format>

namespace Lodestar::Core
{
    Registry::Registry(SettingsStore& a_settings, Log a_log) :
        _settings(a_settings), _log(std::move(a_log))
    {}

    void Registry::Add(std::unique_ptr<Surface> a_surface)
    {
        const std::string id{ a_surface->Id() };
        const bool        switchable = a_surface->Switchable();
        Json              defaults = a_surface->Defaults();
        if (switchable) {
            defaults["enabled"] = true;
        }
        _settings.Declare(id, std::move(defaults));

        if (Json panel = a_surface->Panel(); panel.is_object()) {
            Json fields = Json::array();
            if (switchable) {
                fields.push_back(Json{ { "key", "enabled" }, { "label", "Enabled" } });
            }
            for (Json& field : panel["fields"]) {
                fields.push_back(std::move(field));
            }
            panel["fields"] = std::move(fields);
            _settings.Describe(id, std::move(panel));
        }

        Entry* entry = _entries.emplace_back(std::make_unique<Entry>()).get();
        entry->surface = std::move(a_surface);
        _settings.Subscribe(id, [this, entry](const Json& a_settings) { Apply(*entry, a_settings); });
    }

    void Registry::Start()
    {
        _started = true;
        for (const auto& entry : _entries) {
            Apply(*entry, _settings.Get(entry->surface->Id()));
        }
    }

    bool Registry::IsOn(std::string_view a_id) const
    {
        for (const auto& entry : _entries) {
            if (entry->surface->Id() == a_id) {
                return entry->state == State::kOn;
            }
        }
        return false;
    }

    void Registry::Apply(Entry& a_entry, const Json& a_settings)
    {
        if (!_started) {
            return;
        }
        Surface&   surface = *a_entry.surface;
        const bool wanted = !surface.Switchable() || a_settings.value("enabled", true);

        if (!wanted) {
            if (a_entry.state == State::kOn) {
                surface.Disable();
                _log(std::format("surface \"{}\" is off", surface.Id()));
            }
            a_entry.state = State::kOff;
        } else if (a_entry.state == State::kOn) {
            surface.Configure(a_settings);
        } else if (a_entry.state == State::kOff) {
            if (surface.Enable(a_settings)) {
                a_entry.state = State::kOn;
                _log(std::format("surface \"{}\" is on", surface.Id()));
            } else {
                a_entry.state = State::kFailed;
                _log(std::format("surface \"{}\" could not start and stays off", surface.Id()));
            }
        }
    }
}
