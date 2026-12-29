#include "surfaces/quickloot/Model.h"

#include <algorithm>

namespace Lodestar::QuickLoot
{
    namespace
    {
        using Json = Core::Json;
        using Ordered = nlohmann::ordered_json;

        // The look keys of the section, as the page is sent them.
        constexpr const char* kLook[] = { "anchor", "offsetX", "offsetY", "scale", "opacity", "emptyOpacity", "minRows",
            "maxRows", "columns", "sort" };

        bool Flag(const Json& a_settings, const char* a_key, bool a_default)
        {
            return a_settings.is_object() && a_settings.contains(a_key) && a_settings[a_key].is_boolean() ?
                       a_settings[a_key].get<bool>() :
                       a_default;
        }

        Json Choices(std::initializer_list<std::pair<const char*, const char*>> a_choices)
        {
            Json choices = Json::array();
            for (const auto& [value, label] : a_choices) {
                choices.push_back({ { "value", value }, { "label", label } });
            }
            return choices;
        }

        Json Number(const char* a_key, const char* a_label, double a_min, double a_max, double a_step, const char* a_unit)
        {
            // Whole numbers stay whole, so the panel shows "10", not "10.0".
            const auto figure = [](double a_value) { return a_value == static_cast<long long>(a_value) ? Json(static_cast<long long>(a_value)) : Json(a_value); };
            return { { "key", a_key }, { "label", a_label }, { "min", figure(a_min) }, { "max", figure(a_max) },
                { "step", figure(a_step) }, { "unit", a_unit } };
        }

        Ordered Words(const std::vector<std::string>& a_words)
        {
            Ordered words = Ordered::array();
            for (const auto& word : a_words) {
                words.push_back(word);
            }
            return words;
        }

        Ordered ToOrdered(const Json& a_value)
        {
            switch (a_value.type()) {
            case Json::value_t::null:
                return nullptr;
            case Json::value_t::boolean:
                return a_value.get<bool>();
            case Json::value_t::number_integer:
                return a_value.get<Json::number_integer_t>();
            case Json::value_t::number_unsigned:
                return a_value.get<Json::number_unsigned_t>();
            case Json::value_t::number_float:
                return a_value.get<Json::number_float_t>();
            case Json::value_t::string:
                return a_value.get_ref<const Json::string_t&>();
            case Json::value_t::array: {
                Ordered arr = Ordered::array();
                for (const auto& elem : a_value) {
                    arr.push_back(ToOrdered(elem));
                }
                return arr;
            }
            case Json::value_t::object: {
                Ordered obj = Ordered::object();
                for (const auto& [k, v] : a_value.items()) {
                    obj[k] = ToOrdered(v);
                }
                return obj;
            }
            default:
                return nullptr;
            }
        }
    }

    Json SettingDefaults()
    {
        return { { "inCombat", true }, { "whenEmpty", false }, { "thirdPerson", true }, { "mounted", false }, { "bodies", true },
            { "animals", true }, { "dragons", true }, { "anchor", "center" }, { "offsetX", 370 }, { "offsetY", -35 },
            { "scale", 1 }, { "opacity", 100 }, { "emptyOpacity", 30 }, { "minRows", 0 }, { "maxRows", 7 },
            { "columns", "vwr" }, { "sort", "default" }, { "keyTakeAll", "KeyR" }, { "keySearch", "KeyQ" } };
    }

    Json SettingFields()
    {
        const auto flag = [](const char* a_key, const char* a_label) { return Json{ { "key", a_key }, { "label", a_label } }; };
        return Json::array({ flag("inCombat", "Show in combat"),
            flag("whenEmpty", "Show when empty"),
            flag("thirdPerson", "Show in third person"),
            flag("mounted", "Show on horseback"),
            flag("bodies", "Dead people"),
            flag("animals", "Dead animals and creatures"),
            flag("dragons", "Dead dragons"),
            Json{ { "key", "anchor" }, { "label", "Stands at" },
                { "choices", Choices({ { "topLeft", "Top left" }, { "top", "Top" }, { "topRight", "Top right" }, { "left", "Left" },
                                 { "center", "Middle" }, { "right", "Right" }, { "bottomLeft", "Bottom left" },
                                 { "bottom", "Bottom" }, { "bottomRight", "Bottom right" } }) } },
            Number("offsetX", "Moved across", -960, 960, 10, "px"),
            Number("offsetY", "Moved down", -540, 540, 10, "px"),
            Number("scale", "Size", 0.5, 2, 0.1, "×"),
            Number("opacity", "Opacity", 0, 100, 5, "%"),
            Number("emptyOpacity", "Opacity when empty", 0, 100, 5, "%"),
            Number("minRows", "Fewest rows", 0, 20, 1, ""),
            Number("maxRows", "Most rows", 1, 20, 1, ""),
            Json{ { "key", "columns" }, { "label", "Columns" },
                { "choices", Choices({ { "vwr", "Value, Weight, V/W" }, { "vrw", "Value, V/W, Weight" }, { "vw", "Value, Weight" },
                                 { "none", "None" } }) } },
            Json{ { "key", "sort" }, { "label", "Order" },
                { "choices", Choices({ { "default", "Gold, quest items, most valuable" }, { "value", "Most valuable" },
                                 { "ratio", "Most value per weight" }, { "weight", "Lightest" }, { "name", "Name" } }) } },
            Json{ { "key", "keyTakeAll" }, { "label", "Take All key" }, { "kind", "key" } },
            Json{ { "key", "keySearch" }, { "label", "Search key" }, { "kind", "key" } } });
    }

    bool Shows(const Facts& a_facts, const Json& a_settings)
    {
        // The stand-in's allowed(), line for line, after what the game alone rules out.
        if (a_facts.living || a_facts.blocked || a_facts.summoned || (!a_facts.container && !a_facts.body)) {
            return false;
        }
        if (!Flag(a_settings, "enabled", true) || a_facts.locked) {
            return false;
        }
        if (a_facts.body) {
            if (a_facts.dragon ? !Flag(a_settings, "dragons", true) :
                a_facts.animal ? !Flag(a_settings, "animals", true) :
                                 !Flag(a_settings, "bodies", true)) {
                return false;
            }
        }
        if (a_facts.combat && !Flag(a_settings, "inCombat", true)) {
            return false;
        }
        if (a_facts.thirdPerson && !Flag(a_settings, "thirdPerson", true)) {
            return false;
        }
        if (a_facts.mounted && !Flag(a_settings, "mounted", false)) {
            return false;
        }
        return !a_facts.empty || Flag(a_settings, "whenEmpty", false);
    }

    void Indexes::Begin(std::uint64_t a_id)
    {
        if (!_begun || a_id != _id) {
            _begun = true;
            _id = a_id;
            // The count goes on: no number of the last target is given to one of this one's.
            _of.clear();
        }
    }

    std::uint32_t Indexes::Of(std::uint32_t a_formId, std::uint32_t a_drop)
    {
        const auto [at, added] = _of.try_emplace({ a_formId, a_drop }, _next);
        if (added) {
            ++_next;
        }
        return at->second;
    }

    std::string Message(const State& a_state)
    {
        Ordered items = Ordered::array();
        for (const Item& item : a_state.items) {
            Ordered entry;
            entry["index"] = item.index;
            entry["text"] = item.text;
            entry["count"] = item.count;
            entry["type"] = item.type;
            entry["value"] = item.value;
            if (item.weight) {
                entry["weight"] = *item.weight;
            }
            if (!item.art.empty()) {
                entry["art"] = item.art;
            }
            entry["stolen"] = item.stolen;
            entry["enchanted"] = item.enchanted;
            entry["book"] = item.book;
            if (item.readableBook) {
                entry["readableBook"] = true;
            }
            if (!item.tint.empty()) {
                entry["tint"] = item.tint;
            }
            if (item.stat) {
                entry["stat"] = *item.stat;
            }
            if (item.versus) {
                const Versus& on = *item.versus;
                Ordered       vs;
                vs["text"] = on.text;
                if (!on.art.empty()) {
                    vs["art"] = on.art;
                }
                if (!on.tint.empty()) {
                    vs["tint"] = on.tint;
                }
                vs["stat"] = on.stat;
                if (on.weight) {
                    vs["weight"] = *on.weight;
                }
                vs["value"] = on.value;
                entry["vs"] = std::move(vs);
            }
            entry["quest"] = item.quest;
            entry["gold"] = item.gold;
            items.push_back(std::move(entry));
        }

        Ordered           look = Ordered::object();
        static const Json defaults = SettingDefaults();
        for (const char* key : kLook) {
            const bool has = a_state.settings.is_object() && a_state.settings.contains(key);
            look[key] = ToOrdered(has ? a_state.settings[key] : defaults[key]);
        }

        Ordered message;
        message["id"] = a_state.id;
        message["title"] = a_state.title;
        message["steal"] = a_state.steal;
        if (a_state.stealBlocked) {
            message["stealBlocked"] = true;
        }
        message["empty"] = a_state.items.empty();
        message["items"] = std::move(items);
        message["carry"] = Ordered{ { "now", a_state.carryNow }, { "most", a_state.carryMost } };
        message["device"] = a_state.pad ? "pad" : "keys";
        message["keys"] = Ordered{ { "take", Words(a_state.take) }, { "takeAll", Words(a_state.takeAll) }, { "search", Words(a_state.search) } };
        message["pad"] = Ordered{ { "take", "A" }, { "takeAll", "X" }, { "search", "Back" } };
        message["settings"] = std::move(look);
        return message.dump(-1, ' ', false, Ordered::error_handler_t::replace);
    }

    std::optional<std::uint32_t> FormAt(const std::vector<std::pair<std::uint32_t, std::uint32_t>>& a_indexToForm, std::uint32_t a_selected)
    {
        for (const auto& [index, form] : a_indexToForm) {
            if (index == a_selected) {
                return form;
            }
        }
        return std::nullopt;
    }

    const Item* ItemAt(const std::vector<Item>& a_items, std::uint32_t a_selected)
    {
        for (const Item& item : a_items) {
            if (item.index == a_selected) {
                return &item;
            }
        }
        return nullptr;
    }

    bool Refused(std::string_view a_key, const std::vector<std::string>& a_activate, std::string_view a_otherKey)
    {
        return a_key.empty() || a_key == "Escape" || a_key == a_otherKey ||
               std::ranges::find(a_activate, a_key) != a_activate.end();
    }

    std::optional<std::uint32_t> FreeGroupBit(const std::vector<std::uint32_t>& a_groups)
    {
        constexpr std::uint32_t kNoGroup = 1u << 31;
        std::uint32_t           used = 0;
        for (const std::uint32_t groups : a_groups) {
            if ((groups & kNoGroup) == 0) {
                used |= groups;
            }
        }
        for (std::uint32_t bit = 12; bit < 31; ++bit) {
            if ((used & (1u << bit)) == 0) {
                return 1u << bit;
            }
        }
        return std::nullopt;
    }

    KeyPlan Plan(std::uint32_t a_activateKb, std::uint32_t a_takeAllKb, std::uint32_t a_searchKb)
    {
        KeyPlan plan;
        for (const std::uint32_t key : { a_activateKb, a_takeAllKb, a_searchKb }) {
            if (key != 0 && key != 0xFF) {
                plan.keyboard.push_back(key);
            }
        }
        plan.keyboard.push_back(200);  // DIK_UP
        plan.keyboard.push_back(208);  // DIK_DOWN
        plan.mouse = { 8, 9 };         // the wheel, up and down
        plan.pad = { 0x1000, 0x4000, 0x0020, 0x0001, 0x0002 };  // A, X, Back, up, down
        return plan;
    }
}
