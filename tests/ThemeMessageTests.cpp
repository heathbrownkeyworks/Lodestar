#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cstring>
#include <string>

#include "core/ThemeMessage.h"

using Lodestar::Core::MakeThemeMessage;

TEST_CASE("the theme message carries the id and the scale", "[theme-message]")
{
    const auto message = MakeThemeMessage("skyrim", 0.8);
    CHECK(message.version == 1);
    CHECK(std::string(message.theme) == "skyrim");
    CHECK(message.scale == Catch::Approx(0.8f));
}

TEST_CASE("an id too long for the message is cut to 31 characters", "[theme-message]")
{
    const std::string id(40, 'a');
    const auto        message = MakeThemeMessage(id, 1.0);
    CHECK(std::strlen(message.theme) == 31);
    CHECK(message.theme[31] == '\0');
    CHECK(std::string(message.theme) == id.substr(0, 31));
}

TEST_CASE("an empty id gives an empty theme", "[theme-message]")
{
    CHECK(MakeThemeMessage("", 1.0).theme[0] == '\0');
}

TEST_CASE("the message is 40 bytes, as other plugins read it", "[theme-message]")
{
    CHECK(sizeof(LodestarAPI::ThemeMessage) == 40);
}

TEST_CASE("the message type is 'LTHM' as one number", "[theme-message]")
{
    CHECK(LodestarAPI::kThemeMessage == 0x4C54484Du);
}
