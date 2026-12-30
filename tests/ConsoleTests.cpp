#include <catch2/catch_test_macros.hpp>

#include "surfaces/console/Model.h"

using namespace Lodestar::Console::Model;

TEST_CASE("Console Model formats and parses FormIDs", "[console]")
{
    CHECK(FormatFormId(0x14) == "00000014");
    CHECK(FormatFormId(0xFE012ABC) == "FE012ABC");

    CHECK(ParseFormId("14") == 0x14u);
    CHECK(ParseFormId("00013bbf") == 0x00013BBFu);
    CHECK(ParseFormId("0xFE001234") == 0xFE001234u);
    CHECK(ParseFormId("  0X0F  ") == 0x0Fu);
    CHECK_FALSE(ParseFormId("").has_value());
    CHECK_FALSE(ParseFormId("123456789").has_value());
    CHECK_FALSE(ParseFormId("00013BBG").has_value());
}

TEST_CASE("Console Model splits multi-command input safely", "[console]")
{
    const auto cmds = SplitCommands("tgm; help \"iron; sword\" 4;\n  tcl  \r\n# a comment\nplayer.additem f 500");
    REQUIRE(cmds.size() == 4);
    CHECK(cmds[0] == "tgm");
    CHECK(cmds[1] == "help \"iron; sword\" 4");
    CHECK(cmds[2] == "tcl");
    CHECK(cmds[3] == "player.additem f 500");
}

TEST_CASE("Console Model history deduplicates, caps, searches, and roundtrips JSON", "[console]")
{
    History h;
    h.Push("tgm");
    h.Push("  tcl  ");
    h.Push("player.additem f 100");
    h.Push("tgm");
    h.Push("   ");

    REQUIRE(h.Entries().size() == 3);
    CHECK(h.Entries()[0] == "tcl");
    CHECK(h.Entries()[1] == "player.additem f 100");
    CHECK(h.Entries()[2] == "tgm");

    const auto found = h.Search("ADDITEM");
    REQUIRE(found.size() == 1);
    CHECK(found[0] == "player.additem f 100");

    const auto json = h.ToJson();
    History    restored;
    restored.FromJson(json);
    CHECK(restored.Entries() == h.Entries());

    for (int i = 0; i < 250; ++i) {
        h.Push("cmd_" + std::to_string(i));
    }
    CHECK(h.Entries().size() == kMaxHistory);
    CHECK(h.Entries().back() == "cmd_249");
}

TEST_CASE("Console Model parses output lines and extracts clickable FormIDs", "[console]")
{
    const auto lines = ParseOutputLines(
        "----WEAPONS----\r\n"
        "WEAP: (000139B9) 'Daedric Sword'\n"
        "Script command \"bogus\" not found.\n"
        "Warning: item 0x0000000f low count\n"
        "Ref set to 0x00013BBF\n");

    REQUIRE(lines.size() == 5);
    CHECK(lines[0].kind == "header");
    CHECK(lines[0].formId.empty());

    CHECK(lines[1].kind == "out");
    CHECK(lines[1].formId == "000139B9");

    CHECK(lines[2].kind == "error");
    CHECK(lines[2].formId.empty());

    CHECK(lines[3].kind == "warn");
    CHECK(lines[3].formId == "0000000F");

    CHECK(lines[4].kind == "out");
    CHECK(lines[4].formId == "00013BBF");
}

TEST_CASE("Console Model handles LF, CRLF, and Flash CR line breaks in output and tail slicing", "[console]")
{
    const auto crLines = ParseOutputLines("All map markers shown\rAll map markers hidden.\r\nGod mode enabled");
    REQUIRE(crLines.size() == 3);
    CHECK(crLines[0].text == "All map markers shown");
    CHECK(crLines[0].kind == "out");
    CHECK(crLines[1].text == "All map markers hidden.");
    CHECK(crLines[1].kind == "out");
    CHECK(crLines[2].text == "God mode enabled");
    CHECK(crLines[2].kind == "out");

    const auto [tail, omitted] = TailOutputSlice("line1\rline2\r\nline3\n\nline4\r", 2);
    CHECK(omitted == 2);
    const auto tailLines = ParseOutputLines(tail);
    REQUIRE(tailLines.size() == 2);
    CHECK(tailLines[0].text == "line3");
    CHECK(tailLines[1].text == "line4");

    std::vector<OutputLine> dst;
    AppendOutputBlock(dst, "a\rb\rc\rd\re\r", 2);
    REQUIRE(dst.size() == 3);
    CHECK(dst[0].kind == "warn");
    CHECK(dst[0].text == "... (3 earlier lines omitted)");
    CHECK(dst[1].text == "d");
    CHECK(dst[2].text == "e");

    TrimLog(dst, 2);
    REQUIRE(dst.size() == 2);
    CHECK(dst[0].text == "d");
    CHECK(dst[1].text == "e");
}

TEST_CASE("Console Model recognizes clear commands case-insensitively", "[console]")
{
    CHECK(IsClearCommand("clear"));
    CHECK(IsClearCommand("  CLEAR  "));
    CHECK(IsClearCommand("cls"));
    CHECK(IsClearCommand("CLS"));
    CHECK_FALSE(IsClearCommand("clearweather"));
    CHECK_FALSE(IsClearCommand("tmm 1"));
}

TEST_CASE("Console Model recognizes reference selection commands", "[console]")
{
    CHECK(IsSelectionCommand("prid 14"));
    CHECK(IsSelectionCommand("  PRID 00013BBF"));
    CHECK(IsSelectionCommand("pickrefbyid\t00014"));
    CHECK(IsSelectionCommand("prid"));
    CHECK(IsSelectionCommand("bat myscript"));
    CHECK_FALSE(IsSelectionCommand("disable"));
    CHECK_FALSE(IsSelectionCommand("prid2 14"));
    CHECK_FALSE(IsSelectionCommand("player.additem f 1"));
}

TEST_CASE("Console Model autocompletes plain and target-prefixed commands", "[console]")
{
    const std::vector<CommandEntry> table{
        { "ToggleGodMode", "tgm", "Toggle God mode", "", false },
        { "ToggleCollision", "tcl", "Toggle collision", "", false },
        { "AddItem", "", "Add item to container", "ObjectID Count [Flag]", true },
        { "AddSpell", "", "Add spell to actor", "SpellID", true },
        { "GetActorValue", "GetAV", "Get actor value", "ActorValue", true },
    };

    const auto god = CompleteCommand("tg", table);
    REQUIRE(god.size() == 1);
    CHECK(god[0].name == "ToggleGodMode");
    CHECK(god[0].replaceStart == 0);
    CHECK(god[0].replaceEnd == 2);

    // Prefix with target: only ref commands match, and replaceStart preserves "player."
    const auto refMatches = CompleteCommand("player.add", table);
    REQUIRE(refMatches.size() == 2);
    CHECK(refMatches[0].name == "AddItem");
    CHECK(refMatches[1].name == "AddSpell");
    CHECK(refMatches[0].replaceStart == 7);
    CHECK(refMatches[0].replaceEnd == 10);

    // Once user types a space (arguments), command completion stops.
    CHECK(CompleteCommand("player.additem f", table).empty());
}

TEST_CASE("Console Model quick commands catalog is populated", "[console]")
{
    const auto q = QuickCommandsJson();
    REQUIRE(q.is_array());
    CHECK(q.size() >= 25);
    CHECK(q[0].contains("category"));
    CHECK(q[0].contains("command"));
}

TEST_CASE("Console Model parses explicit FormIDs from selection commands", "[console]")
{
    CHECK(ParseSelectCommandFormId("prid 13488") == 0x13488u);
    CHECK(ParseSelectCommandFormId("  PRID   0x00013488  ") == 0x13488u);
    CHECK(ParseSelectCommandFormId("pickrefbyid 3D004E89") == 0x3D004E89u);
    CHECK_FALSE(ParseSelectCommandFormId("prid").has_value());
    CHECK_FALSE(ParseSelectCommandFormId("prid player").has_value());
    CHECK_FALSE(ParseSelectCommandFormId("disable 13488").has_value());
}
