#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

// Skyrim Character Sheet's menus as the plugin reads them back from the mod's movies (docs/design/12-character-sheet.md),
// and what goes to the page (docs/contracts/charactersheet.md). No game headers, so it is unit tested
// (tests/CharacterSheetTests.cpp).
namespace Lodestar::CharacterSheet
{
    using Json = nlohmann::json;

    // The mod's two full-screen menus, and the panel it opens beside the inventory.
    enum class Screen
    {
        kStats,    // ShowStats
        kFactions  // ShowFactions
    };

    // "stats" or "factions", as the page names them.
    [[nodiscard]] std::string_view NameOf(Screen a_screen);

    // Where a column lives in a movie: the text field that heads it and the list that holds its rows, both
    // under _root.rootObj, and the id the page knows it by.
    struct ColumnPath
    {
        std::string_view id;
        std::string_view header;
        std::string_view list;
    };

    // In the movie's order, left to right.
    [[nodiscard]] std::span<const ColumnPath> Columns(Screen a_screen);
    [[nodiscard]] std::span<const ColumnPath> PanelColumns();

    // The six lines under the stats columns: each a text field for its label and one for its value.
    struct FactPath
    {
        std::string_view id;
        std::string_view label;
        std::string_view value;
    };

    [[nodiscard]] std::span<const FactPath> Facts();

    // One element of a list's dataProvider, as the mod wrote it: { displayName, displayValue, iconKey }.
    struct Element
    {
        std::string name;
        std::string value;
        std::string icon;
    };

    struct Column
    {
        std::string          id;
        std::string          title;  // the heading field's text
        std::vector<Element> rows;
    };

    struct Fact
    {
        std::string id;
        std::string label;
        std::string value;
    };

    // What one movie holds. columns has every column of the screen, in order, with what was read (nothing for a
    // list the movie did not have).
    struct Reading
    {
        Screen              screen = Screen::kStats;
        std::vector<Column> columns;
        std::vector<Fact>   facts;
    };

    // The mod's open and close key combinations (SkyrimCharacterSheet_Input.json: open_key_combination,
    // close_key_combination) as key names, each once. A combination with a key that has no name (a mouse or pad
    // button: the mod numbers those from 256) is left out. Empty for text that is not that file.
    [[nodiscard]] std::vector<std::vector<std::string>> CloseKeys(std::string_view a_inputFile);

    // The state the page draws from, for the screen the reading is of: `show`'s state and `update`.
    // A row with no name and no value is left out, a fact with no label and no value, and a column with no
    // rows and no heading.
    [[nodiscard]] Json SheetState(const Reading& a_reading, std::uint32_t a_serial, const std::vector<std::vector<std::string>>& a_closeKeys);

    // The panel's `panel` message; null when nothing was read (the movie has no lists).
    [[nodiscard]] Json PanelMessage(const std::vector<Column>& a_columns);

    // The page's request for the other screen: "screen|<serial>|<target>".
    struct ScreenRequest
    {
        std::uint32_t serial = 0;
        Screen        target = Screen::kStats;
    };

    [[nodiscard]] std::optional<ScreenRequest> ParseRequest(std::string_view a_message);

    // The callback of the open screen's movie that leads to the other one: NextMenu from the stats, PrevMenu from
    // the factions.
    [[nodiscard]] std::string_view CallbackToOther(Screen a_from);
}
