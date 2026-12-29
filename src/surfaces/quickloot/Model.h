#pragma once

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/Settings.h"

// Quick loot's parts that need no game: its settings, when the panel shows, the items' fixed numbers, which keys
// a rebinding refuses, which keys it takes from the game, and the message the page is sent
// (docs/contracts/quickloot.md). The stand-in web/packages/harness/src/menus/quickloot.js does the same.
//
// No game or host headers, so it is unit tested (tests/QuickLootTests.cpp).
namespace Lodestar::QuickLoot
{
    // The section's settings and their defaults, without the registry's "enabled".
    [[nodiscard]] Core::Json SettingDefaults();

    // The settings panel's fields (SettingsStore::Describe), in the order shown. The two keys are of the kind
    // "key": Accept on one waits for a press.
    [[nodiscard]] Core::Json SettingFields();

    // What the crosshair is on, and the player.
    struct Facts
    {
        bool container = false;  // a container: a chest, a barrel, a sack
        bool body = false;       // a dead actor
        bool locked = false;
        bool blocked = false;   // the game blocks activating it
        bool summoned = false;  // a summoned creature's body
        bool animal = false;    // a body of an animal or a creature
        bool dragon = false;    // a dragon's body
        bool combat = false;    // the player is in combat
        bool thirdPerson = false;
        bool mounted = false;
        bool empty = false;   // it holds nothing the panel would list
        bool living = false;  // a living actor
    };

    // Whether the panel shows for it, under the section's settings.
    [[nodiscard]] bool Shows(const Facts& a_facts, const Core::Json& a_settings);

    // The number each of a target's items is named by. Fixed for an object while the target's id is the same,
    // and never given to another object under that id.
    class Indexes
    {
    public:
        // Before each read of a target: a new id forgets every number, and numbers its objects on from the
        // last one given, so a number the page names for one target never names another's.
        void Begin(std::uint64_t a_id);

        // The object's number: the one it had under this id, or the next unused one. a_drop is the native handle
        // of a dropped reference (ExtraDroppedItemList), or 0 for an inventory stack, so two dropped items of the
        // same form keep distinct numbers.
        [[nodiscard]] std::uint32_t Of(std::uint32_t a_formId, std::uint32_t a_drop = 0);

    private:
        std::uint64_t                                          _id = 0;
        bool                                                   _begun = false;
        std::uint32_t                                          _next = 0;
        std::map<std::pair<std::uint32_t, std::uint32_t>, std::uint32_t> _of;
    };

    // What the player has equipped where an item would go (items/Equipped.h), for the compare line: its name,
    // icon and colour, and its figures as the item's own are given.
    struct Versus
    {
        std::string           text;
        std::string           art;   // left out when empty
        std::string           tint;  // left out when empty
        double                stat = 0;
        std::optional<double> weight;
        std::int32_t          value = 0;
    };

    // One of the target's items, as the page is sent it.
    struct Item
    {
        std::uint32_t         index = 0;
        std::uint32_t         form = 0;  // the object's form id, for Take: not sent
        std::uint32_t         drop = 0;  // native ObjectRefHandle when held in ExtraDroppedItemList (0 for inventory): not sent
        std::uint32_t         count = 0;
        std::uint32_t         type = 0;  // RE::FormType
        std::int32_t          value = 0;
        std::optional<double> weight;  // left out of the message when unknown
        std::string           text;
        std::string           art;  // left out of the message when empty
        bool                  stolen = false;
        bool                  quest = false;
        bool                  gold = false;
        int                   enchanted = 0;  // 0 none, 1 unknown to the player, 2 known
        std::string           book;           // "", "read" or "unread"
        bool                  readableBook = false;  // non-spell book that Shift+E opens read-only
        std::string           tint;           // "", "enchanted" or "consumable" (HudArt::Tint): left out when empty
        std::optional<double> stat;           // a weapon's damage or armor's rating, as the player would have it
        std::optional<Versus> versus;         // what the player has equipped where it would go
    };

    // The whole of what the panel shows.
    struct State
    {
        std::uint64_t            id = 0;
        std::string              title;
        bool                     steal = false;
        bool                     stealBlocked = false;
        std::vector<Item>        items;
        double                   carryNow = 0;
        double                   carryMost = 0;
        bool                     pad = false;  // a pad is in use
        std::vector<std::string> take, takeAll, search;  // key names, as a page names them
        Core::Json               settings;                 // the section; only its look keys are sent
    };

    // The state as the page is sent it on "quickloot", in the contract's order.
    [[nodiscard]] std::string Message(const State& a_state);

    // The form of the item the page selected, from the listed (index, form) pairs. None when it is no longer
    // listed: Take then takes nothing.
    [[nodiscard]] std::optional<std::uint32_t> FormAt(const std::vector<std::pair<std::uint32_t, std::uint32_t>>& a_indexToForm, std::uint32_t a_selected);

    // The listed item the page selected, or null when it is no longer listed.
    [[nodiscard]] const Item* ItemAt(const std::vector<Item>& a_items, std::uint32_t a_selected);

    // Whether a rebinding refuses a_key: no key, Escape, one of Activate's or the other key setting's.
    [[nodiscard]] bool Refused(std::string_view a_key, const std::vector<std::string>& a_activate, std::string_view a_otherKey);

    // The control group bit quick loot puts on the mappings it takes: the lowest above the game's named groups
    // (bits 0 to 11) that none of a_groups carries, from 12 to 30. a_groups are the mappings' group flags; one
    // with the top bit (the game's "no group") carries none. Whether the game has a bit switched on says nothing:
    // it switches on only the groups it names.
    [[nodiscard]] std::optional<std::uint32_t> FreeGroupBit(const std::vector<std::uint32_t>& a_groups);

    // The device codes quick loot takes from the game while the panel shows items.
    struct KeyPlan
    {
        std::vector<std::uint32_t> keyboard;  // DirectInput scan codes
        std::vector<std::uint32_t> mouse;     // RE::BSWin32MouseDevice::Key
        std::vector<std::uint32_t> pad;       // RE::BSWin32GamepadDevice::Key
    };

    // Activate's, Take All's and Search's keyboard keys, the arrows up and down, the wheel, and the pad's A, X,
    // Back and its up and down. A key the game has not mapped (0 or 0xFF) is left out.
    [[nodiscard]] KeyPlan Plan(std::uint32_t a_activateKb, std::uint32_t a_takeAllKb, std::uint32_t a_searchKb);
}
