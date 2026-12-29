#include <catch2/catch_test_macros.hpp>

#include "surfaces/widgets/Ids.h"

#include <string>

using Lodestar::Widgets::Ids;

TEST_CASE("a widget keeps the ID it had in its save when that one is free")
{
    Ids ids;
    CHECK(ids.Take("[FertilityWidget <Quest (05001234)>]", 7) == 7);
    CHECK(ids.Holder(7) == "[FertilityWidget <Quest (05001234)>]");
}

TEST_CASE("a widget whose saved ID is taken, or that has none, gets the first free one")
{
    Ids ids;
    CHECK(ids.Take("a", 0) == 0);
    CHECK(ids.Take("b", 0) == 1);   // its saved ID is a's
    CHECK(ids.Take("c", -1) == 2);  // a new widget
    CHECK(ids.Take("d", 500) == 3); // an ID out of range is not kept
}

TEST_CASE("the same widget asking again gets the same ID")
{
    Ids ids;
    CHECK(ids.Take("a", 5) == 5);
    CHECK(ids.Take("a", 9) == 5);
    CHECK(ids.Holder(9).empty());
}

TEST_CASE("the 129th widget gets no ID, as with SkyUI")
{
    Ids ids;
    for (int i = 0; i < Ids::kCount; ++i) {
        REQUIRE(ids.Take("w" + std::to_string(i), -1) == i);
    }
    CHECK(ids.Take("one too many", -1) == -1);
    CHECK(ids.Take("w3", -1) == 3);  // one that has an ID still gets it
}

TEST_CASE("before a load every ID is free again, and a widget gets its saved one back")
{
    Ids ids;
    CHECK(ids.Take("a", 4) == 4);
    CHECK(ids.Take("b", -1) == 0);
    ids.Clear();
    CHECK(ids.Holder(4).empty());
    CHECK(ids.Take("b", 4) == 4);  // b loads first this time and was saved with 4
    CHECK(ids.Take("a", 4) == 0);
}

TEST_CASE("a widget with no name gets no ID")
{
    Ids ids;
    CHECK(ids.Take("", 2) == -1);
    CHECK(ids.Holder(2).empty());
}

TEST_CASE("multi-instance widgets (such as OStim's three OSexBar quests) get distinct load-order-independent keys")
{
    using Lodestar::Widgets::QuestTagOf;
    using Lodestar::Widgets::WidgetKeyOf;

    CHECK(QuestTagOf("[Osexbar <OSexIntegrationFirstBarQuest (05000E3F)>]") == "OSexIntegrationFirstBarQuest");
    CHECK(QuestTagOf("[Osexbar <OSexIntegrationSecondBarQuest (FE012804)>]") == "OSexIntegrationSecondBarQuest");
    CHECK(QuestTagOf("[Osexbar <OSexIntegrationThirdBarQuest (05000802)>]") == "OSexIntegrationThirdBarQuest");
    CHECK(QuestTagOf("plain_without_brackets").empty());

    // Single-instance widget keeps its legacy "<script>|<source>" key.
    CHECK(WidgetKeyOf("_JSW_SUB_WidgetCycle", "Fertility Mode/BeeingFemaleWid1.swf",
              "[_JSW_SUB_WidgetCycle <_JSW_SUB_WidgetQuest (0D0012C4)>]", false) ==
          "_JSW_SUB_WidgetCycle|Fertility Mode/BeeingFemaleWid1.swf");

    // Duplicate script+source widgets disambiguate cleanly by quest EditorID.
    const auto k1 = WidgetKeyOf("Osexbar", "skyui/meter.swf", "[Osexbar <OSexIntegrationFirstBarQuest (05000E3F)>]", true);
    const auto k2 = WidgetKeyOf("Osexbar", "skyui/meter.swf", "[Osexbar <OSexIntegrationSecondBarQuest (05000804)>]", true);
    const auto k3 = WidgetKeyOf("Osexbar", "skyui/meter.swf", "[Osexbar <OSexIntegrationThirdBarQuest (05000802)>]", true);
    CHECK(k1 == "Osexbar|skyui/meter.swf|OSexIntegrationFirstBarQuest");
    CHECK(k2 == "Osexbar|skyui/meter.swf|OSexIntegrationSecondBarQuest");
    CHECK(k3 == "Osexbar|skyui/meter.swf|OSexIntegrationThirdBarQuest");
    CHECK(k1 != k2);
    CHECK(k2 != k3);
}
