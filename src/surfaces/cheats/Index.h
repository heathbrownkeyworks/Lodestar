#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

#include "core/Settings.h"
#include "surfaces/cheats/Model.h"

// The Cheat Menu's game side: every item form of the loaded plugins read into the catalog once, the mod list's
// entries and the item lists as the page's JSON, adding items to the player, and the clipboard
// Game thread.
namespace Lodestar::Cheats::Index
{
    // Every loaded plugin, full and light, and every item form, read the first time it is asked for and kept until
    // the game quits; the time it took is logged.
    const Model::Catalog& Catalog();

    // The mod list's rows: [{ id, plugin, category?, light, count }]. id is "<plugin index>", or
    // "<plugin index>:<category id>" for one category of a plugin, and plugin is its file name.
    Core::Json Entries(Model::Order a_order, const std::vector<Model::Entry>& a_entries);

    // The items at these indices of Catalog().items: [{ formId, name, text, category, plugin?, weight, value,
    // damage?, armor?, type, art?, armorClass?, consumableClass?, tint?, filter }]. plugin, the file name, only with a_withPlugin;
    // damage for weapons and ammo, armor and armorClass for armor, consumableClass for alchemy items. text, type, art, armorClass,
    // consumableClass, tint and filter as an inventory row has them (docs/contracts/items-shared.md), read from the form.
    Core::Json Items(const std::vector<std::size_t>& a_indices, bool a_withPlugin);

    // The game's own card for one of the item, and the Currently Equipped comparison: { of, card, equipped }
    // (docs/contracts/cheats.md, "update: { card }"). Null for a form that is not an item the player can hold.
    // The card is made on the HUD menu's movie, the cheat menu having none of its own.
    Core::Json Card(std::uint32_t a_formId);

    // Puts a_count of the form in the player's inventory with its pick-up sound and the "added" line. False, logged,
    // for a count outside 1 to 9,999 or a form that is not an item the player can hold.
    bool Add(std::uint32_t a_formId, std::int32_t a_count);

    // Puts a_count of each form in the player's inventory, 250 forms a frame, with one pick-up sound and one
    // "<n> items added" line at the end, then calls a_done with how many forms were added. A batch already running
    // is ended where it is first, without its a_done.
    void AddAll(std::vector<std::uint32_t> a_formIds, std::int32_t a_count, std::function<void(std::size_t)> a_done);

    // Ends a running batch where it is, without calling its a_done: the menu has closed. Nothing when none runs.
    void StopAdding();

    // The clipboard's text as UTF-8, empty when it holds none.
    std::string Clipboard();

    // Puts a_text, UTF-8, on the clipboard. False, logged, when the clipboard cannot be had.
    bool SetClipboard(std::string_view a_text);
}
