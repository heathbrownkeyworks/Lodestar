#include <catch2/catch_test_macros.hpp>

#include "surfaces/book/Model.h"

using namespace Lodestar::Book::Model;

TEST_CASE("Book Model normalizes reading preferences safely", "[book]")
{
    CHECK(NormalizeTextSize("sm") == "sm");
    CHECK(NormalizeTextSize("md") == "md");
    CHECK(NormalizeTextSize("lg") == "lg");
    CHECK(NormalizeTextSize("huge") == "md");
    CHECK(NormalizeTextSize("") == "md");

    CHECK(NormalizePaperTone("warm") == "warm");
    CHECK(NormalizePaperTone("night") == "night");
    CHECK(NormalizePaperTone("sepia") == "warm");
}

TEST_CASE("Book Model maps Skyrim ActorValue indices to readable skill names", "[book]")
{
    CHECK(SkillName(6) == "One-Handed");
    CHECK(SkillName(14) == "Lockpicking");
    CHECK(SkillName(20) == "Destruction");
    CHECK(SkillName(23) == "Enchanting");
    CHECK(SkillName(0).empty());
    CHECK(SkillName(99).empty());
}

TEST_CASE("Book Model sanitizes line endings and NULs while preserving markup", "[book]")
{
    const std::string raw = std::string("Line 1\r\n<i>Line 2</i>\r[pagebreak]\0End", 39);
    const auto        clean = SanitizeBookText(raw);
    CHECK(clean == "Line 1\n<i>Line 2</i>\n[pagebreak]End");
}

TEST_CASE("Book Model classifies letters, notes, journals, and books accurately", "[book]")
{
    // Real-world modded courier letter (CSV_Vayne.esp: A Sealed Letter) — Type=BookOrTome!
    {
        ClassifyInput in;
        in.title = "A Sealed Letter";
        in.worldModel = "Clutter\\Books\\Note03.nif";
        in.inventoryModel = "Clutter\\Books\\Note01\\Note01.nif";
        in.pickupSoundFormID = 0x000C7A54u;
        CHECK(ClassifyBook(in) == Kind::Note);
        CHECK(KindName(ClassifyBook(in)) == "note");
    }

    // Book Covers Skyrim courier letter
    {
        ClassifyInput in;
        in.title = "Letter from Courier";
        in.worldModel = "clutter\\books\\BCSSENote.nif";
        in.inventoryModel = "clutter\\books\\note01\\NoteBorder05CA.nif";
        in.pickupSoundFormID = 0x000C7A54u;
        CHECK(ClassifyBook(in) == Kind::Note);
    }

    // Torn journal fragment on a single note sheet stays a Note (Note priority > Journal)
    {
        ClassifyInput in;
        in.title = "Journal Fragment";
        in.worldModel = "clutter\\books\\BCSSENote.nif";
        in.pickupSoundFormID = 0x000C7A54u;
        CHECK(ClassifyBook(in) == Kind::Note);
    }

    // Dawnguard: Valerica's Journal (vanilla & Book Covers Skyrim)
    {
        ClassifyInput in;
        in.title = "Journal - Valerica's";
        in.worldModel = "clutter\\books\\BCSSEJournal.nif";
        in.inventoryModel = "clutter\\books\\book01\\character assets\\JournalValericaCA.nif";
        CHECK(ClassifyBook(in) == Kind::Journal);
        CHECK(KindName(ClassifyBook(in)) == "journal");
    }

    // Creation Club journal with JournalLowPoly model
    {
        ClassifyInput in;
        in.title = "Wild Horse Notes";
        in.worldModel = "Clutter\\Books\\JournalLowPoly01.nif";
        in.inventoryModel = "Clutter\\Books\\Book01\\Character Assets\\JournalBasic.nif";
        CHECK(ClassifyBook(in) == Kind::Journal);
    }

    // Diary / Journal with standard book mesh falls back by title
    {
        ClassifyInput in;
        in.title = "The Diary of Faire Agarwen";
        in.worldModel = "clutter\\books\\BCSSEBookStandard.nif";
        CHECK(ClassifyBook(in) == Kind::Journal);
    }

    // Modded courier letter that accidentally kept a generic book mesh falls back by title
    {
        ClassifyInput in;
        in.title = "A Sealed Letter";
        in.worldModel = "Clutter\\Books\\BasicBook01.nif";
        CHECK(ClassifyBook(in) == Kind::Note);
    }

    // Bound lore books with "Notes" (plural) or "Missive" or "Recipe" stay Books
    {
        ClassifyInput in;
        in.title = "Notes on Racial Phylogeny";
        in.worldModel = "clutter\\books\\BCSSEBookStandard.nif";
        CHECK(ClassifyBook(in) == Kind::Book);

        in.title = "The Nirnroot Missive";
        CHECK(ClassifyBook(in) == Kind::Book);

        in.title = "Chaurus Pie: A Recipe";
        CHECK(ClassifyBook(in) == Kind::Book);
    }

    // Spell tomes stay Books even if title has unusual words
    {
        ClassifyInput in;
        in.title = "Spell Tome: Valerica's Beacon";
        in.teachesSpell = true;
        in.worldModel = "Clutter\\Books\\SpellTomeConjurationLowPoly.nif";
        CHECK(ClassifyBook(in) == Kind::Book);
        CHECK(KindName(ClassifyBook(in)) == "book");
    }
}

TEST_CASE("Book Model normalizes image paths safely and skips drop-caps", "[book]")
{
    CHECK(NormalizeBookImagePath("img://Textures/Interface/Books/DBHand.png") ==
          "textures\\interface\\books\\dbhand.png");
    CHECK(NormalizeBookImagePath("  img://Textures/Interface/Books/Constellation/The Warrior.png  ") ==
          "textures\\interface\\books\\constellation\\the warrior.png");
    CHECK(NormalizeBookImagePath("/Textures/Interface/Books/Alchemy Ingredients/BleedingCrown.png") ==
          "textures\\interface\\books\\alchemy ingredients\\bleedingcrown.png");
    CHECK(NormalizeBookImagePath("Textures/Mod/Art.dds") ==
          "textures\\mod\\art.dds");

    // Illuminated drop-caps and legacy fancy_font drop-caps are skipped.
    CHECK(NormalizeBookImagePath("img://Textures/Interface/Books/Illuminated_Letters/T_letter.png").empty());
    CHECK(NormalizeBookImagePath("Book/fancy_font/d_80x61.dds").empty());

    // Traversal and drive paths are rejected.
    CHECK(NormalizeBookImagePath("img://Textures/../../secret.png").empty());
    CHECK(NormalizeBookImagePath("C:\\Windows\\win.ini").empty());
    CHECK(NormalizeBookImagePath("").empty());
}

TEST_CASE("Book Model extracts unique non-dropcap image tags including mismatched quotes", "[book]")
{
    const std::string raw =
        "<img src='img://Textures/Interface/Books/Illuminated_Letters/T_letter.png'>"
        "<IMG src=\"Book/fancy_font/d_80x61.dds\" width=80 height=61>"
        "<p align='center'><img src='img://Textures/Interface/Books/DBHand.png' width='230' height='230'></p>"
        "[pagebreak]"
        "<img src='img://Textures/Interface/Books/NDPainting.png\">"
        "[pagebreak]"
        "<img src=\"img://Textures/Interface/Books/Constellation/The Warrior.png\" height='400' width='260'>"
        "[pagebreak]"
        "<img src=img://Textures/Mod/Sketch.dds width=256 height=256>"
        "<img src='img://Textures/Interface/Books/DBHand.png' width='300' height='300'>"
        "<img src='img://../bad.png'>";

    const auto imgs = ExtractBookImages(raw);
    REQUIRE(imgs.size() == 4);
    CHECK(imgs[0] == "textures\\interface\\books\\dbhand.png");
    CHECK(imgs[1] == "textures\\interface\\books\\ndpainting.png");
    CHECK(imgs[2] == "textures\\interface\\books\\constellation\\the warrior.png");
    CHECK(imgs[3] == "textures\\mod\\sketch.dds");
}
