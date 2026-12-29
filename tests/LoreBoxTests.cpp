#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/LoreBoxRules.h"

using namespace Lodestar::LoreBoxRules;

TEST_CASE("LoreBox translation decoder handles UTF-16 LE BOM, UTF-8 BOM, and plain UTF-8")
{
    // UTF-16 LE with BOM: "$LoreBox_Test\tHello"
    const std::string          ascii = "$LoreBox_Test\tHello";
    std::vector<std::uint8_t> utf16le{ 0xFF, 0xFE };
    for (const char ch : ascii) {
        utf16le.push_back(static_cast<std::uint8_t>(ch));
        utf16le.push_back(0x00);
    }
    CHECK(DecodeTranslationFile(utf16le) == ascii);

    // UTF-8 with BOM
    const std::vector<std::uint8_t> utf8bom{ 0xEF, 0xBB, 0xBF, '$', 'L', 'o', 'r', 'e', 'B', 'o', 'x', '_', 'A', '\t', 'O', 'K' };
    CHECK(DecodeTranslationFile(utf8bom) == "$LoreBox_A\tOK");
}

TEST_CASE("LoreBox HTML cleaner strips Scaleform tags, decodes entities, and preserves paragraphs")
{
    CHECK(CleanLoreHtml("<p align=\"justify\">A sleek, shimmering fish found in Skyrim&apos;s waters.</p>") ==
          "A sleek, shimmering fish found in Skyrim's waters.");

    CHECK(CleanLoreHtml("<p>First line.</p><p>Second &amp; <i>italic</i> line<br/>Third line.</p>") ==
          "First line.\nSecond & italic line\nThird line.");

    CHECK(CleanLoreHtml("<img src='img://test.dds'/>  Forged   at   night.  ") == "Forged at night.");
}

TEST_CASE("LoreBox translation parser extracts only $LoreBox_* entries and keeps first definition")
{
    const std::string sample =
        "$LOREBOX_NAME\tLoreBox\r\n"
        "$LoreBox_DaedricArmor\tMyths claim Daedric should always be worked on at night.\r\n"
        "$LoreBox_DaedricArmor\tthis is a test\r\n"
        "$LoreBox_BriarHeart\t<p align=\"justify\">Harvested from Forsworn Briarhearts.</p>\r\n"
        "$OtherKey\tIgnored\r\n";

    std::unordered_map<std::string, std::string> map;
    const auto                                   added = ParseTranslations(sample, map);
    CHECK(added == 2);
    REQUIRE(map.contains("lorebox_daedricarmor"));
    CHECK(map["lorebox_daedricarmor"] == "Myths claim Daedric should always be worked on at night.");
    REQUIRE(map.contains("lorebox_briarheart"));
    CHECK(map["lorebox_briarheart"] == "Harvested from Forsworn Briarhearts.");
    CHECK_FALSE(map.contains("lorebox_name"));
    CHECK_FALSE(map.contains("otherkey"));
}

TEST_CASE("LoreBox JoinLore deduplicates and joins multiple lore blocks cleanly")
{
    CHECK(JoinLore({ "Alpha.", "Alpha.", "Beta." }) == "Alpha.\nBeta.");
    CHECK(JoinLore({ "", "Only." }) == "Only.");
    CHECK(JoinLore({}).empty());
}
