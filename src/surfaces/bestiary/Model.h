#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

// The Dragonborn's Bestiary as Lodestar reads it (docs/design/11-bestiary.md): the string its DLL hands its movie,
// the creatures' files, and what goes to the page (docs/contracts/bestiary.md).
//
// No game headers, so it is unit tested (tests/BestiaryTests.cpp).
namespace Lodestar::Bestiary
{
    using Json = nlohmann::json;
    using OrderedJson = nlohmann::ordered_json;

    // A file's text as the Bestiary's movie reads it with Flash's parser, which lets a comma stand before a closing
    // bracket. Nullopt when it will not read even so. A UTF-8 byte order mark is passed over.
    [[nodiscard]] std::optional<OrderedJson> ParseLoose(std::string_view a_text);

    // One variant in the DLL's list, with its counters.
    struct Listed
    {
        std::string id;  // in capitals, as the DLL names it: the variant's .json file's name
        int         kills = 0;
        int         summons = 0;
        int         transforms = 0;
        bool        unread = false;
    };

    struct ListedCreature
    {
        std::string         category;  // its folder, in lower case
        std::string         creature;  // its folder, in lower case
        std::vector<Listed> variants;
    };

    struct List
    {
        std::vector<ListedCreature> creatures;
        bool                        marks = false;  // version 1.6's fifth field, unread, is there
    };

    // What the DLL hands getAllCreaturesLists:
    // category:creature_VARIANT#kills#summons#transforms[#unread]@VARIANT#...,creature_...&category:...
    [[nodiscard]] List ParseList(std::string_view a_text);

    // What the DLL hands getLastEntry, "CATEGORY,CREATURE NAME,CREATURE ID,variant", as the page takes it:
    // { category, creature, variant } in lower case, or null.
    [[nodiscard]] Json LastOf(std::string_view a_text);

    // A file under Interface\creatures, by its path there in lower case with forward slashes
    // ("beasts/bear/cave bear_loot.json"): its text, or nullopt when the game has no such file.
    using ReadFile = std::function<std::optional<std::string>(const std::string& a_path)>;

    // What the page draws from (the contract's state): the categories in categories.json's order, each listed
    // creature with what its files say, a creature's own variant first. a_resistance is what the DLL hands
    // getResistanceMod, a_hotkey the page's name for the Bestiary's key.
    [[nodiscard]] Json Book(const List& a_list, std::string_view a_resistance, std::string_view a_lastEntry, std::string_view a_hotkey,
        const ReadFile& a_read);

    // What the page says.
    struct Answer
    {
        enum class Kind
        {
            kPicture,  // picture|<category>/<creature>/<variant>
            kRead,     // read|<VARIANT>
            kClose     // close|<entry in the Bestiary's form>, or close| with nothing shown
        };
        Kind        kind;
        std::string value;
    };

    // Nullopt for anything else, and for a picture whose path could climb out of Interface\creatures.
    [[nodiscard]] std::optional<Answer> ParseAnswer(std::string_view a_message);

    // The Bestiary's key from its INI's text (iKeycode under [General]): a DirectInput scan code. 37 (K), its
    // default, when the INI does not say.
    [[nodiscard]] std::uint32_t HotkeyOf(std::string_view a_ini);

    // Formats a BestiaryWidget unlock ("Bestiary Entry Added", "HAGRAVEN") as a single notification line
    // ("Bestiary Entry Added: Hagraven"), applying the same title-casing rules as the Bestiary page.
    [[nodiscard]] std::string FormatEntryNotice(std::string_view a_header, std::string_view a_label);

    // How Lodestar handles a freshly constructed BestiaryMenu before the engine opens it.
    // DragonbornsBestiary.dll does not null-check menu->uiMovie in its MenuOpenCloseEvent handler: when
    // bestiarymenu.swf fails to load (for example because SkyUI's skyui/buttonart.swf import is absent),
    // leaving uiMovie null causes an immediate CTD.
    enum class HostAction
    {
        kPassThrough,     // Flash movie loaded and Lodestar is not taking it over: leave untouched
        kShadowMovie,     // Flash movie loaded and Lodestar takes over: hide movie and wrap its functions
        kMountSynthetic,  // Flash movie failed to load, Lodestar takes over: mount empty carrier + C++ handlers
        kGuardAndClose    // Flash movie failed to load, Lodestar cannot show page: mount dummy carrier and close safely
    };

    [[nodiscard]] constexpr HostAction DecideHost(bool a_hasMovie, bool a_surfaceEnabled, bool a_shellReady) noexcept
    {
        if (a_surfaceEnabled && a_shellReady) {
            return a_hasMovie ? HostAction::kShadowMovie : HostAction::kMountSynthetic;
        }
        return a_hasMovie ? HostAction::kPassThrough : HostAction::kGuardAndClose;
    }

    // What GiveBack must do when Lodestar stops driving an open BestiaryMenu.
    enum class GiveBackAction
    {
        kRevealMovie,  // A real bestiarymenu.swf sits underneath: reveal it
        kCloseMenu     // Only an empty synthetic carrier sits underneath: close the menu so the player is not trapped
    };

    [[nodiscard]] constexpr GiveBackAction DecideGiveBack(bool a_synthetic) noexcept
    {
        return a_synthetic ? GiveBackAction::kCloseMenu : GiveBackAction::kRevealMovie;
    }
}
