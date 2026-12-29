#include <catch2/catch_test_macros.hpp>

#include "surfaces/hud/Rules.h"

using namespace Lodestar::HudRules;

// The modes of each clip are the ones the game's own HUD movie lists for it (HUDMenu.as, HudElements).
TEST_CASE("a piece shows in the HUD modes the game shows its own in")
{
    for (const Piece piece : { Piece::kHealth, Piece::kMagicka, Piece::kStamina, Piece::kLeftCharge, Piece::kRightCharge, Piece::kArrows,
             Piece::kCrosshair, Piece::kStealth, Piece::kRollover, Piece::kEnemy }) {
        CHECK(Shows(piece, "All"));
        CHECK(Shows(piece, ""));  // no mode known yet counts as "All"
        CHECK_FALSE(Shows(piece, "TweenMode"));
        CHECK_FALSE(Shows(piece, "DialogueMode"));
        CHECK_FALSE(Shows(piece, "BookMode"));
        CHECK_FALSE(Shows(piece, "all"));
    }

    // On a horse the game keeps health and magicka and puts stamina away.
    CHECK(Shows(Piece::kHealth, "HorseMode"));
    CHECK(Shows(Piece::kMagicka, "HorseMode"));
    CHECK_FALSE(Shows(Piece::kStamina, "HorseMode"));
    CHECK(Shows(Piece::kStamina, "WarHorseMode"));

    CHECK(Shows(Piece::kRightCharge, "WarHorseMode"));
    CHECK_FALSE(Shows(Piece::kLeftCharge, "WarHorseMode"));
    CHECK(Shows(Piece::kArrows, "Swimming"));
    CHECK_FALSE(Shows(Piece::kArrows, "Favor"));

    // Sneaking: the eye in place of the crosshair, and the rollover stays.
    CHECK_FALSE(Shows(Piece::kCrosshair, "StealthMode"));
    CHECK(Shows(Piece::kStealth, "StealthMode"));
    CHECK(Shows(Piece::kRollover, "StealthMode"));
    CHECK_FALSE(Shows(Piece::kStealth, "Swimming"));
    CHECK_FALSE(Shows(Piece::kRollover, "HorseMode"));

    CHECK(Shows(Piece::kEnemy, "HorseMode"));
    CHECK(Shows(Piece::kEnemy, "Favor"));
    CHECK_FALSE(Shows(Piece::kEnemy, "WorldMapMode"));
}

TEST_CASE("a bar is sent as whole numbers, the value within the maximum")
{
    CHECK(Rounded(148.2f, 260.0f) == Bar{ 149, 260 });
    CHECK(Rounded(260.0f, 260.0f) == Bar{ 260, 260 });
    CHECK(Rounded(300.0f, 260.4f) == Bar{ 260, 260 });
    CHECK(Rounded(-12.0f, 100.0f) == Bar{ 0, 100 });
    CHECK(Rounded(0.0f, 100.0f) == Bar{ 0, 100 });

    // A sliver left is not drawn as none.
    CHECK(Rounded(0.2f, 100.0f) == Bar{ 1, 100 });

    CHECK(Rounded(259.6f, 260.0f).Full());
    CHECK_FALSE(Rounded(258.9f, 260.0f).Full());
}

TEST_CASE("with nothing to measure there is no bar")
{
    CHECK(Rounded(50.0f, 0.0f) == Bar{});
    CHECK(Rounded(50.0f, -20.0f) == Bar{});
    CHECK(Rounded(0.1f, 0.3f) == Bar{});
    CHECK(Rounded(std::numeric_limits<float>::quiet_NaN(), 100.0f) == Bar{});
    CHECK(Rounded(50.0f, std::numeric_limits<float>::infinity()) == Bar{});
    CHECK(Rounded(5.0e12f, 4.0e12f).max == 1000000000);
}

TEST_CASE("a number is printed with no zeros trailing")
{
    CHECK(Figure(9.0, 1) == "9");
    CHECK(Figure(0.5, 1) == "0.5");
    CHECK(Figure(12.34, 1) == "12.3");
    CHECK(Figure(69.6, 0) == "70");
    CHECK(Figure(100.0, 0) == "100");
    CHECK(Figure(1000.0, 1) == "1000");
    CHECK(Figure(-0.01, 1) == "0");
    CHECK(Figure(0.0, 2) == "0");
    CHECK(Figure(std::numeric_limits<double>::quiet_NaN(), 1).empty());
    CHECK(Figure(std::numeric_limits<double>::infinity(), 1).empty());
}

TEST_CASE("the eye opens from the first frame of the game's own to the last")
{
    CHECK(Seen(1.0, 100.0) == 0.0);
    CHECK(Seen(100.0, 100.0) == 1.0);
    CHECK(Seen(50.5, 100.0) == 0.5);
    CHECK(Seen(0.0, 100.0) == 0.0);
    CHECK(Seen(140.0, 100.0) == 1.0);

    // A clip of one frame, or none read, says nothing.
    CHECK(Seen(1.0, 1.0) == 0.0);
    CHECK(Seen(0.0, 0.0) == 0.0);
    CHECK(Seen(std::numeric_limits<double>::quiet_NaN(), 100.0) == 0.0);
}

TEST_CASE("the game's text is the deed on one line and the name on the next")
{
    CHECK(SplitPrompt("Take\nSkyforge Steel Sword", false) == PromptText{ "Take", "Skyforge Steel Sword", "", false });
    CHECK(SplitPrompt("Talk\r\nLydia", false) == PromptText{ "Talk", "Lydia", "", false });
    CHECK(SplitPrompt("Open<br>The Bannered Mare", false) == PromptText{ "Open", "The Bannered Mare", "", false });
    CHECK(SplitPrompt("  Search \n  Bandit Marauder  \n", false) == PromptText{ "Search", "Bandit Marauder", "", false });
}

TEST_CASE("a coloured deed is read, and its colour remembered")
{
    CHECK(SplitPrompt("<font color='#FF0000'>Steal</font>\nSilver Ingot", false) == PromptText{ "Steal", "Silver Ingot", "", true });
    CHECK(SplitPrompt("<FONT COLOR=\"#ff0000\">Pickpocket</FONT><BR/>Nazeem", false) == PromptText{ "Pickpocket", "Nazeem", "", true });
    // Mods colour every deed: only red is a crime.
    CHECK(SplitPrompt("<font color=\"#63ff64\">Talk</font>\nKelsa Iceheart", false) == PromptText{ "Talk", "Kelsa Iceheart", "", false });
    CHECK(SplitPrompt("<font color=\"#235cff\">Open</font>\nWhiterun", false) == PromptText{ "Open", "Whiterun", "", false });
    CHECK(SplitPrompt("<font color='#CC3333'>Steal</font>\nSweetroll", false).tinted);
    CHECK_FALSE(SplitPrompt("<font color='#FFFF00'>Take</font>\nGold", false).tinted);
    CHECK_FALSE(SplitPrompt("<font color='red'>Take</font>\nGold", false).tinted);

    // A font tag with no colour is only a font.
    CHECK(SplitPrompt("<font face='$EverywhereBoldFont'>Take</font>\nGold", false) == PromptText{ "Take", "Gold", "", false });
}

TEST_CASE("what the game puts in brackets after the name is the note")
{
    CHECK(SplitPrompt("Search\nBarrel (Empty)", false) == PromptText{ "Search", "Barrel", "Empty", false });
    CHECK(SplitPrompt("Take\nIron Arrow (12)", false) == PromptText{ "Take", "Iron Arrow", "12", false });

    // Brackets that are not at the end, or are all there is, stay in the name.
    CHECK(SplitPrompt("Read\nLetter (sealed) from Jarl", false).name == "Letter (sealed) from Jarl");
    CHECK(SplitPrompt("Take\n(Unnamed)", false) == PromptText{ "Take", "(Unnamed)", "", false });
    CHECK(SplitPrompt("Take\nSword ()", false).name == "Sword ()");
}

TEST_CASE("a text with no deed is all name")
{
    CHECK(SplitPrompt("Whiterun", false) == PromptText{ "", "Whiterun", "", false });

    // A door's destination comes with no deed, whatever its lines.
    CHECK(SplitPrompt("Dragonsreach\nGreat Hall", true) == PromptText{ "", "Dragonsreach Great Hall", "", false });
}

TEST_CASE("a text that is not understood is shown whole")
{
    // More lines than a deed and a name: the rest is kept, in order.
    CHECK(SplitPrompt("Unlock\nStrongbox\nAdept", false) == PromptText{ "Unlock", "Strongbox Adept", "", false });

    // What is not markup stays as written.
    CHECK(SplitPrompt("Take\nSword <of> Kings & Queens", false).name == "Sword  Kings & Queens");
    CHECK(SplitPrompt("Take\n3 < 5 pieces", false).name == "3 < 5 pieces");
    CHECK(SplitPrompt("Take\nA &amp; B &lt;C&gt; &unknown; D&nbsp;E", false).name == "A & B <C> &unknown; D E");
    CHECK(SplitPrompt("Take\nBroken <font color='#FF", false).name == "Broken <font color='#FF");

    // Text in another alphabet passes through byte for byte.
    CHECK(SplitPrompt("\xD0\x92\xD0\xB7\xD1\x8F\xD1\x82\xD1\x8C\n\xD0\x9C\xD0\xB5\xD1\x87", false) ==
          PromptText{ "\xD0\x92\xD0\xB7\xD1\x8F\xD1\x82\xD1\x8C", "\xD0\x9C\xD0\xB5\xD1\x87", "", false });
}

TEST_CASE("an empty text gives nothing to show")
{
    CHECK(SplitPrompt("", false) == PromptText{});
    CHECK(SplitPrompt(" \n \r\n<br>", false) == PromptText{});
    CHECK(SplitPrompt("<font color='#FF0000'></font>", false).name.empty());
}

TEST_CASE("a foe under the crosshair comes first, then the foe struck last, then anyone else aimed at")
{
    CHECK(Choose(true, true, false, true) == Who::kAimed);
    CHECK(Choose(true, true, true, false) == Who::kAimed);  // a foe is drawn even when the prompt names them
    CHECK(Choose(true, false, false, true) == Who::kFought);
    CHECK(Choose(false, false, false, true) == Who::kFought);
    CHECK(Choose(true, false, false, false) == Who::kAimed);

    // The prompt already names whoever the crosshair would activate.
    CHECK(Choose(true, false, true, false) == Who::kNobody);
    CHECK(Choose(false, false, false, false) == Who::kNobody);
}

TEST_CASE("xp progress is a whole percent from 0 to 100, hitting 100 only at the level threshold")
{
    CHECK(XpPercent(0.0f, 1000.0f) == 0);
    CHECK(XpPercent(-10.0f, 1000.0f) == 0);
    CHECK(XpPercent(640.0f, 1000.0f) == 64);
    CHECK(XpPercent(999.0f, 1000.0f) == 99);
    CHECK(XpPercent(1000.0f, 1000.0f) == 100);
    CHECK(XpPercent(1450.0f, 1000.0f) == 100);
    CHECK(XpPercent(50.0f, 0.0f) == 0);
    CHECK(XpPercent(50.0f, -10.0f) == 0);
    CHECK(XpPercent(std::numeric_limits<float>::quiet_NaN(), 100.0f) == 0);
    CHECK(XpPercent(50.0f, std::numeric_limits<float>::infinity()) == 0);
}

TEST_CASE("player frame style defaults to frost and accepts chalkline")
{
    CHECK(PlayerStyle("frost") == "frost");
    CHECK(PlayerStyle("chalkline") == "chalkline");
    CHECK(PlayerStyle("") == "frost");
    CHECK(PlayerStyle("unknown") == "frost");
}
