#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "core/SceneDirectorRules.h"

using namespace Lodestar::Core::SceneDirectorRules;

TEST_CASE("SceneDirector defaults match shipped SD.ini (12% letterbox)")
{
    const Config config{};
    CHECK(config.enabled);
    CHECK(config.letterbox);
    CHECK(config.heightThousandths == 120);
    CHECK(LetterboxFraction(config) == Catch::Approx(0.12));
}

TEST_CASE("SceneDirector INI parsing reads [Direction] keys and ignores other sections")
{
    Config config{};
    ApplyIni(config,
        "\xEF\xBB\xBF; Scene Director\r\n"
        "[Diagnostics]\r\n"
        "bEnabled = 0\r\n"
        "iLetterboxHeight = 999\r\n"
        "\r\n"
        "[Direction]\r\n"
        "bEnabled=1 ; active\r\n"
        "bLetterbox = true\r\n"
        "iLetterboxHeight = 150 # 15%\r\n"
        "[Lighting]\r\n"
        "bEnabled=0\r\n");

    CHECK(config.enabled);
    CHECK(config.letterbox);
    CHECK(config.heightThousandths == 150);
    CHECK(LetterboxFraction(config) == Catch::Approx(0.15));
}

TEST_CASE("SceneDirector INI files override key by key in precedence order")
{
    Config config{};
    ApplyIni(config,
        "[Direction]\n"
        "bEnabled=1\n"
        "bLetterbox=1\n"
        "iLetterboxHeight=120\n");
    CHECK(LetterboxFraction(config) == Catch::Approx(0.12));

    // SD_user.ini overrides only bar height
    ApplyIni(config,
        "[direction]\n"
        "iletterboxheight=180\n");
    CHECK(LetterboxFraction(config) == Catch::Approx(0.18));

    // MCM overrides bLetterbox=0
    ApplyIni(config,
        "[Direction]\n"
        "bLetterbox=0\n");
    CHECK(LetterboxFraction(config) == Catch::Approx(0.0));
}

TEST_CASE("SceneDirector letterbox returns 0 when disabled, off, or zero height, and clamps extreme values")
{
    {
        Config config{};
        ApplyIni(config, "[Direction]\nbEnabled=0\n");
        CHECK(LetterboxFraction(config) == Catch::Approx(0.0));
    }
    {
        Config config{};
        ApplyIni(config, "[Direction]\nbLetterbox=false\n");
        CHECK(LetterboxFraction(config) == Catch::Approx(0.0));
    }
    {
        Config config{};
        ApplyIni(config, "[Direction]\niLetterboxHeight=0\n");
        CHECK(LetterboxFraction(config) == Catch::Approx(0.0));
    }
    {
        Config config{};
        ApplyIni(config, "[Direction]\niLetterboxHeight=-40\n");
        CHECK(LetterboxFraction(config) == Catch::Approx(0.0));
    }
    {
        Config config{};
        ApplyIni(config, "[Direction]\niLetterboxHeight=450\n");
        CHECK(LetterboxFraction(config) == Catch::Approx(0.25));
    }
    {
        Config config{};
        ApplyIni(config, "[Direction]\niLetterboxHeight=notanumber\nbLetterbox=maybe\n");
        CHECK(LetterboxFraction(config) == Catch::Approx(0.12));
    }
}
