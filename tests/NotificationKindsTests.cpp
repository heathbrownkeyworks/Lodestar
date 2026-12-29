#include <catch2/catch_test_macros.hpp>

#include "surfaces/mcm/Translate.h"
#include "surfaces/notifications/Kinds.h"

using Lodestar::Mcm::TranslateText;
using Lodestar::Notifications::KindOf;
using Lodestar::Notifications::Words;

TEST_CASE("a line that ends with the game's word for an item added or removed is told by it")
{
    const Words words{ "Added", "Removed" };
    CHECK(KindOf("Iron Sword Added", words) == "added");
    CHECK(KindOf("Gold (25) Added", words) == "added");
    CHECK(KindOf("Torch Removed", words) == "removed");
    CHECK(KindOf("Steel Arrow (24) Removed", words) == "removed");
}

TEST_CASE("any other line has no kind")
{
    const Words words{ "Added", "Removed" };
    CHECK(KindOf("Quicksaving...", words).empty());
    CHECK(KindOf("Bleak Falls Barrow added to your map.", words).empty());
    CHECK(KindOf("Added to your inventory: Iron Sword", words).empty());
    CHECK(KindOf("", words).empty());
    // The word alone names no item.
    CHECK(KindOf("Added", words).empty());
}

TEST_CASE("the words are the game's own, in whatever language it runs in")
{
    const Words words{ "hinzugef\xC3\xBCgt", "entfernt" };
    CHECK(KindOf("Eisenschwert hinzugef\xC3\xBCgt", words) == "added");
    CHECK(KindOf("Fackel entfernt", words) == "removed");
    CHECK(KindOf("Iron Sword Added", words).empty());
}

TEST_CASE("a word the game does not have tells nothing")
{
    CHECK(KindOf("Iron Sword Added", Words{}).empty());
    CHECK(KindOf("Iron Sword Added", Words{ "", "Removed" }).empty());
    CHECK(KindOf("Torch Removed", Words{ "", "Removed" }) == "removed");
}

TEST_CASE("notification translation keys resolve before display and classification")
{
    const auto lookup = [](std::string_view a_key) -> std::optional<std::string> {
        if (a_key == "$PHK_M_NOTPOSESELECTED") {
            return "Pose is not selected.";
        }
        if (a_key == "$PHK_M_FACECAPTURENPCEERROR") {
            return R"(Error:\nNPC is not selected.)";
        }
        if (a_key == "$MOD_ITEM_ADDED") {
            return "Steel Dagger Added";
        }
        return std::nullopt;
    };

    CHECK(TranslateText("$PHK_M_NOTPOSESELECTED", lookup) == "Pose is not selected.");
    CHECK(TranslateText("$PHK_M_FACECAPTURENPCEERROR", lookup) == "Error:\nNPC is not selected.");
    CHECK(TranslateText("<font color='#FF9900'>$PHK_M_NOTPOSESELECTED</font>", lookup) ==
          "<font color='#FF9900'>Pose is not selected.</font>");
    CHECK(TranslateText("Costs $50", lookup) == "Costs $50");

    const Words words{ "Added", "Removed" };
    CHECK(KindOf(TranslateText("$MOD_ITEM_ADDED", lookup), words) == "added");
}
