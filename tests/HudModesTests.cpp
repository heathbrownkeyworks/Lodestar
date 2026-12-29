#include <catch2/catch_test_macros.hpp>

#include "core/HudModes.h"

using Lodestar::Core::HudModes;

// The message order below is the one Lodestar.log recorded on 2026-11-19 (AE 1.6.1170).
TEST_CASE("the mode entered last is the one in force until it is left")
{
    HudModes modes;
    CHECK(modes.Current().empty());

    modes.Note("All", true);
    modes.Note("MovementDisabled", false);
    modes.Note("Favor", false);
    CHECK(modes.Current() == "All");

    modes.Note("DialogueMode", true);
    CHECK(modes.Current() == "DialogueMode");
    modes.Note("DialogueMode", false);
    modes.Note("MovementDisabled", false);
    CHECK(modes.Current() == "All");

    modes.Note("TweenMode", true);
    modes.Note("MovementDisabled", false);
    modes.Note("JournalMode", true);
    CHECK(modes.Current() == "JournalMode");
    modes.Note("JournalMode", false);
    CHECK(modes.Current() == "TweenMode");
}

TEST_CASE("a mode entered twice is held once")
{
    HudModes modes;
    modes.Note("All", true);
    modes.Note("TweenMode", true);
    modes.Note("All", true);
    CHECK(modes.Current() == "All");

    modes.Note("All", false);
    CHECK(modes.Current() == "TweenMode");
    modes.Note("TweenMode", false);
    CHECK(modes.Current().empty());
}
