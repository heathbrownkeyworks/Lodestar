#include <catch2/catch_test_macros.hpp>

#include "core/Actions.h"

using namespace Lodestar::Core;

TEST_CASE("an action runs its deed once and says it ran", "[actions]")
{
    int ran = 0;
    Actions::Add("actions-a", "retake", [&] { ++ran; });
    CHECK(Actions::Run("actions-a", "retake"));
    CHECK(ran == 1);
}

TEST_CASE("an unknown section or key runs nothing", "[actions]")
{
    int ran = 0;
    Actions::Add("actions-b", "retake", [&] { ++ran; });
    CHECK_FALSE(Actions::Run("actions-b", "other"));
    CHECK_FALSE(Actions::Run("actions-nothing", "retake"));
    CHECK_FALSE(Actions::Run("", ""));
    CHECK(ran == 0);
}

TEST_CASE("adding a pair again replaces its deed", "[actions]")
{
    int first = 0;
    int second = 0;
    Actions::Add("actions-c", "retake", [&] { ++first; });
    Actions::Add("actions-c", "retake", [&] { ++second; });
    CHECK(Actions::Run("actions-c", "retake"));
    CHECK(first == 0);
    CHECK(second == 1);
}
