#include "core/Settings.h"

#include <format>

namespace Lodestar::Core
{
    namespace
    {
        // A whole number may stand in for a fraction and the other way round; nothing else may change kind.
        bool SameKind(const Json& a_default, const Json& a_value)
        {
            if (a_default.is_number()) {
                return a_value.is_number();
            }
            return !a_value.is_null() && a_default.type() == a_value.type();
        }
    }

    void SettingsStore::Declare(std::string a_section, Json a_defaults)
    {
        Section section;
        section.defaults = std::move(a_defaults);
        section.settings = Resolve(a_section, section, nullptr);
        _sections.insert_or_assign(std::move(a_section), std::move(section));
    }

    void SettingsStore::Subscribe(std::string_view a_section, Listener a_listener)
    {
        if (const auto it = _sections.find(a_section); it != _sections.end()) {
            it->second.listeners.push_back(std::move(a_listener));
        }
    }

    Json SettingsStore::Get(std::string_view a_section) const
    {
        const auto it = _sections.find(a_section);
        return it != _sections.end() ? it->second.settings : Json{};
    }

    std::vector<std::string> SettingsStore::LoadBase(std::string_view a_text)
    {
        std::vector<std::string> problems;

        Json file = Json::parse(a_text, nullptr, false, true);
        if (!file.is_object()) {
            problems.emplace_back("the file is not a JSON object: the settings in use are unchanged");
            return problems;
        }
        _base = std::move(file);

        for (const auto& [name, value] : _base.items()) {
            if (!_sections.contains(name)) {
                problems.push_back(std::format("unknown section \"{}\" ignored", name));
            }
        }

        NotifyChanged(&problems, true);
        return problems;
    }

    std::vector<std::string> SettingsStore::Load(std::string_view a_text)
    {
        std::vector<std::string> problems;

        Json file = Json::parse(a_text, nullptr, false, true);
        if (!file.is_object()) {
            _rejected = true;
            problems.emplace_back("the file is not a JSON object: the settings in use are unchanged");
            return problems;
        }
        _rejected = false;
        _file = std::move(file);

        for (const auto& [name, value] : _file.items()) {
            if (!_sections.contains(name)) {
                problems.push_back(std::format("unknown section \"{}\" ignored", name));
            }
        }

        NotifyChanged(&problems, false);
        return problems;
    }

    SettingsStore::RepairResult SettingsStore::RepairUser()
    {
        RepairResult result;
        if (_rejected || !_file.is_object()) {
            return result;
        }

        Json cleaned = Json::object();
        for (const auto& [name, value] : _file.items()) {
            const auto secIt = _sections.find(name);
            if (secIt == _sections.end() || !value.is_object()) {
                ++result.removedSections;
                continue;
            }
            const Section& section = secIt->second;
            Json           kept = Json::object();
            for (const auto& [key, item] : value.items()) {
                const auto standard = section.defaults.find(key);
                if (standard == section.defaults.end() || !SameKind(*standard, item)) {
                    ++result.removedKeys;
                    continue;
                }
                Json adjusted = item;
                bool dropped = false;
                if (section.panel.is_object() && section.panel.contains("fields") && section.panel["fields"].is_array()) {
                    for (const Json& field : section.panel["fields"]) {
                        if (!field.is_object() || field.value("key", std::string{}) != key) {
                            continue;
                        }
                        if (const auto choices = field.find("choices"); choices != field.end() && choices->is_array() && !choices->empty()) {
                            const bool known = std::ranges::any_of(*choices, [&](const Json& a_choice) {
                                return a_choice.is_object() && a_choice.contains("value") && a_choice["value"] == adjusted;
                            });
                            if (!known) {
                                ++result.repairedValues;
                                dropped = true;
                            }
                        } else if (adjusted.is_number() && field.value("min", Json{}).is_number() && field.value("max", Json{}).is_number()) {
                            const double least = field["min"].get<double>();
                            const double most = field["max"].get<double>();
                            if (adjusted.get<double>() > most) {
                                adjusted = field["max"];
                                ++result.repairedValues;
                            } else if (adjusted.get<double>() < least) {
                                adjusted = field["min"];
                                ++result.repairedValues;
                            }
                        }
                        break;
                    }
                }
                if (!dropped) {
                    kept[key] = std::move(adjusted);
                }
            }
            if (!kept.empty()) {
                cleaned[name] = std::move(kept);
            } else if (!value.empty()) {
                // Every key in the section was invalid/pruned; drop the now-empty section object.
                ++result.removedSections;
            }
        }

        if (result.Changed()) {
            _file = std::move(cleaned);
            NotifyChanged(nullptr, false);
        }
        return result;
    }

    void SettingsStore::Describe(std::string_view a_section, Json a_panel)
    {
        const auto it = _sections.find(a_section);
        if (it == _sections.end()) {
            return;
        }
        if (it->second.panel.is_null()) {
            _described.emplace_back(a_section);
        }
        it->second.panel = std::move(a_panel);
    }

    Json SettingsStore::Panel() const
    {
        Json panel = Json::array();
        for (const std::string& name : _described) {
            const Section& section = _sections.find(name)->second;
            Json           group = section.panel;
            group["section"] = name;
            for (Json& field : group["fields"]) {
                const auto value = section.settings.find(field.value("key", std::string{}));
                if (value != section.settings.end()) {
                    field["value"] = *value;
                    // A legacy or unknown string outside choices (e.g. "minimal" theme) shows at the default choice.
                    if (const auto choices = field.find("choices"); choices != field.end() && choices->is_array() && !choices->empty()) {
                        const bool known = std::ranges::any_of(*choices, [&](const Json& a_choice) {
                            return a_choice.is_object() && a_choice.contains("value") && a_choice["value"] == *value;
                        });
                        if (!known) {
                            if (const auto def = section.defaults.find(field.value("key", std::string{})); def != section.defaults.end()) {
                                field["value"] = *def;
                            }
                        }
                    }
                    // A number the file holds outside the field's range shows at the range's nearest end.
                    if (value->is_number() && field.value("min", Json{}).is_number() && field.value("max", Json{}).is_number()) {
                        const double least = field["min"].get<double>();
                        const double most = field["max"].get<double>();
                        if (value->get<double>() > most) {
                            field["value"] = field["max"];
                        } else if (value->get<double>() < least) {
                            field["value"] = field["min"];
                        }
                    }
                }
            }
            panel.push_back(std::move(group));
        }
        return panel;
    }

    bool SettingsStore::Set(std::string_view a_section, std::string_view a_key, Json a_value)
    {
        const auto it = _sections.find(a_section);
        if (it == _sections.end()) {
            return false;
        }
        Section&          section = it->second;
        const std::string key{ a_key };
        const auto        standard = section.defaults.find(key);
        if (standard == section.defaults.end() || !SameKind(*standard, a_value) || section.settings[key] == a_value) {
            return false;
        }

        // Into the file's own object, so what the file holds besides this setting is written back as it was.
        Json& written = _file[std::string{ a_section }];
        if (!written.is_object()) {
            written = Json::object();
        }
        written[key] = std::move(a_value);

        section.settings = Resolve(a_section, section, nullptr);
        for (const Listener& listener : section.listeners) {
            listener(section.settings);
        }
        return true;
    }

    std::string SettingsStore::Text() const
    {
        return _file.dump(2, ' ', false, Json::error_handler_t::replace);
    }

    void SettingsStore::ApplyLayer(std::string_view a_name, const Section& a_section, const Json& a_layer, Json& a_out,
        std::vector<std::string>* a_problems) const
    {
        const auto found = a_layer.find(a_name);
        if (found == a_layer.end()) {
            return;
        }
        if (!found->is_object()) {
            if (a_problems) {
                a_problems->push_back(std::format("section \"{}\" is not an object: its defaults are used", a_name));
            }
            return;
        }

        for (const auto& [key, value] : found->items()) {
            const auto standard = a_section.defaults.find(key);
            if (standard == a_section.defaults.end()) {
                if (a_problems) {
                    a_problems->push_back(std::format("unknown setting \"{}.{}\" ignored", a_name, key));
                }
            } else if (!SameKind(*standard, value)) {
                if (a_problems) {
                    a_problems->push_back(std::format("\"{}.{}\" should be a {}, not {}: the default {} is used", a_name, key,
                        standard->type_name(), value.dump(), standard->dump()));
                }
            } else {
                a_out[key] = value;
            }
        }
    }

    Json SettingsStore::Resolve(std::string_view a_name, const Section& a_section, std::vector<std::string>* a_problems, bool a_reportBase) const
    {
        Json settings = a_section.defaults;
        ApplyLayer(a_name, a_section, _base, settings, a_reportBase ? a_problems : nullptr);
        ApplyLayer(a_name, a_section, _file, settings, a_reportBase ? nullptr : a_problems);
        return settings;
    }

    void SettingsStore::NotifyChanged(std::vector<std::string>* a_problems, bool a_reportBase)
    {
        // Every section is brought up to date before any listener runs, so a listener that reads another
        // section sees the new file there too.
        std::vector<Section*> changed;
        for (auto& [name, section] : _sections) {
            Json settings = Resolve(name, section, a_problems, a_reportBase);
            if (settings != section.settings) {
                section.settings = std::move(settings);
                changed.push_back(&section);
            }
        }
        for (const Section* section : changed) {
            for (const Listener& listener : section->listeners) {
                listener(section->settings);
            }
        }
    }
}
