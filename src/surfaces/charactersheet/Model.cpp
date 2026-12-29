#include "surfaces/charactersheet/Model.h"

#include <algorithm>
#include <charconv>

#include "core/KeyNames.h"

namespace Lodestar::CharacterSheet
{
    namespace
    {
        constexpr std::array<ColumnPath, 6> kStatsColumns{ {
            { "player", "playerValuesHeader", "playerItemList" },
            { "defence", "playerDefenceHeader", "defenceItemList" },
            { "attack", "playerAttackHeader", "attackItemList" },
            { "magic", "playerPerksMagicHeader", "perksMagicItemList" },
            { "warrior", "playerPerksWarriorHeader", "perksWarriorItemList" },
            { "thief", "playerPerksThiefHeader", "perksThiefItemList" },
        } };

        constexpr std::array<ColumnPath, 3> kFactionColumns{ {
            { "faction", "factionValuesHeader", "factionItemList" },
            { "thane", "factionThanesHeader", "thaneItemList" },
            { "champion", "factionChampionHeader", "championItemList" },
        } };

        constexpr std::array<ColumnPath, 4> kPanelColumns{ {
            { "equip", "inventoryEquipHeader", "equipItemList" },
            { "armor", "inventoryArmorHeader", "armorItemList" },
            { "weapon", "inventoryWeaponHeader", "weaponItemList" },
            { "effect", "inventoryEffectHeader", "effectItemList" },
        } };

        constexpr std::array<FactPath, 6> kFacts{ {
            { "name", "name", "nameValue" },
            { "level", "level", "levelValue" },
            { "race", "race", "raceValue" },
            { "perks", "perks", "perksValue" },
            { "beast", "beast", "beastValue" },
            { "xp", "xp", "xpValue" },
        } };

        Json ColumnJson(const Column& a_column)
        {
            Json rows = Json::array();
            for (const auto& row : a_column.rows) {
                if (row.name.empty() && row.value.empty()) {
                    continue;
                }
                rows.push_back({ { "name", row.name }, { "value", row.value }, { "icon", row.icon } });
            }
            return { { "id", a_column.id }, { "title", a_column.title }, { "rows", std::move(rows) } };
        }

        // The columns that have something to draw.
        Json ColumnsJson(const std::vector<Column>& a_columns)
        {
            Json columns = Json::array();
            for (const auto& column : a_columns) {
                Json one = ColumnJson(column);
                if (!one["rows"].empty() || !column.title.empty()) {
                    columns.push_back(std::move(one));
                }
            }
            return columns;
        }
    }

    std::string_view NameOf(Screen a_screen)
    {
        return a_screen == Screen::kStats ? "stats" : "factions";
    }

    std::span<const ColumnPath> Columns(Screen a_screen)
    {
        return a_screen == Screen::kStats ? std::span<const ColumnPath>{ kStatsColumns } : std::span<const ColumnPath>{ kFactionColumns };
    }

    std::span<const ColumnPath> PanelColumns()
    {
        return kPanelColumns;
    }

    std::span<const FactPath> Facts()
    {
        return kFacts;
    }

    std::vector<std::vector<std::string>> CloseKeys(std::string_view a_inputFile)
    {
        std::vector<std::vector<std::string>> combos;
        // A BOM at the start, as the mod's own file has.
        if (a_inputFile.starts_with("\xEF\xBB\xBF")) {
            a_inputFile.remove_prefix(3);
        }
        const Json file = Json::parse(a_inputFile.begin(), a_inputFile.end(), nullptr, false);
        if (!file.is_object()) {
            return combos;
        }
        for (const char* field : { "open_key_combination", "close_key_combination" }) {
            const auto found = file.find(field);
            if (found == file.end() || !found->is_array()) {
                continue;
            }
            std::vector<std::string> combo;
            bool                     whole = !found->empty();
            for (const auto& code : *found) {
                // The mod numbers the mouse from 256 and the pad from 266, after the keyboard.
                const std::string_view name = code.is_number_unsigned() && code.get<std::uint32_t>() < 256 ? Core::KeyName(code.get<std::uint32_t>()) : "";
                if (name.empty()) {
                    whole = false;
                    break;
                }
                combo.emplace_back(name);
            }
            if (whole && std::ranges::find(combos, combo) == combos.end()) {
                combos.push_back(std::move(combo));
            }
        }
        return combos;
    }

    Json SheetState(const Reading& a_reading, std::uint32_t a_serial, const std::vector<std::vector<std::string>>& a_closeKeys)
    {
        Json facts = Json::array();
        if (a_reading.screen == Screen::kStats) {
            for (const auto& fact : a_reading.facts) {
                if (!fact.label.empty() || !fact.value.empty()) {
                    facts.push_back({ { "id", fact.id }, { "name", fact.label }, { "value", fact.value } });
                }
            }
        }
        return { { "serial", a_serial },
            { "screen", NameOf(a_reading.screen) },
            { "closeKeys", a_closeKeys },
            { "facts", std::move(facts) },
            { "columns", ColumnsJson(a_reading.columns) } };
    }

    Json PanelMessage(const std::vector<Column>& a_columns)
    {
        const bool any = std::ranges::any_of(a_columns, [](const Column& a_column) { return !a_column.rows.empty() || !a_column.title.empty(); });
        if (!any) {
            return nullptr;
        }
        return { { "columns", ColumnsJson(a_columns) } };
    }

    std::optional<ScreenRequest> ParseRequest(std::string_view a_message)
    {
        if (!a_message.starts_with("screen|")) {
            return std::nullopt;
        }
        a_message.remove_prefix(7);
        const auto bar = a_message.find('|');
        if (bar == std::string_view::npos) {
            return std::nullopt;
        }
        ScreenRequest request;
        const auto    digits = a_message.substr(0, bar);
        const auto    parsed = std::from_chars(digits.data(), digits.data() + digits.size(), request.serial);
        if (digits.empty() || parsed.ec != std::errc{} || parsed.ptr != digits.data() + digits.size()) {
            return std::nullopt;
        }
        const auto target = a_message.substr(bar + 1);
        if (target == "stats") {
            request.target = Screen::kStats;
        } else if (target == "factions") {
            request.target = Screen::kFactions;
        } else {
            return std::nullopt;
        }
        return request;
    }

    std::string_view CallbackToOther(Screen a_from)
    {
        return a_from == Screen::kStats ? "NextMenu" : "PrevMenu";
    }
}
