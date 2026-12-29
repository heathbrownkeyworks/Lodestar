#include <catch2/catch_test_macros.hpp>

#include "surfaces/racemenu/ImportRules.h"
#include "surfaces/racemenu/SculptRules.h"

namespace SculptRules = Lodestar::RaceMenu::SculptRules;

TEST_CASE("EndsWithNif matches case-insensitively and requires a stem", "[racemenu][sculpt]")
{
    CHECK(SculptRules::EndsWithNif("Serana.nif"));
    CHECK(SculptRules::EndsWithNif("Pookie2.NIF"));
    CHECK(SculptRules::EndsWithNif("a.NiF"));
    CHECK_FALSE(SculptRules::EndsWithNif(".nif"));
    CHECK_FALSE(SculptRules::EndsWithNif("nif"));
    CHECK_FALSE(SculptRules::EndsWithNif("Serana.dds"));
    CHECK_FALSE(SculptRules::EndsWithNif(""));
}

TEST_CASE("CleanSculptName trims whitespace and strips .nif/.dds extensions", "[racemenu][sculpt]")
{
    CHECK(SculptRules::CleanSculptName("Pookie2") == "Pookie2");
    CHECK(SculptRules::CleanSculptName("  My Follower  ") == "My Follower");
    CHECK(SculptRules::CleanSculptName("Serana.nif") == "Serana");
    CHECK(SculptRules::CleanSculptName("Serana.NIF") == "Serana");
    CHECK(SculptRules::CleanSculptName("Serana.dds") == "Serana");
    CHECK(SculptRules::CleanSculptName("  Serana  .nif ") == "Serana");
    CHECK(SculptRules::CleanSculptName("v1.2 Head") == "v1.2 Head");
}

TEST_CASE("CleanSculptName rejects invalid Windows filenames", "[racemenu][sculpt]")
{
    CHECK(SculptRules::CleanSculptName("").empty());
    CHECK(SculptRules::CleanSculptName("   ").empty());
    CHECK(SculptRules::CleanSculptName(".nif").empty());
    CHECK(SculptRules::CleanSculptName(".dds").empty());
    CHECK(SculptRules::CleanSculptName("bad.").empty());
    CHECK(SculptRules::CleanSculptName("a|b").empty());
    CHECK(SculptRules::CleanSculptName("a/b").empty());
    CHECK(SculptRules::CleanSculptName("a\\b").empty());
    CHECK(SculptRules::CleanSculptName("a:b").empty());
    CHECK(SculptRules::CleanSculptName("a*b").empty());
    CHECK(SculptRules::CleanSculptName("a?b").empty());
    CHECK(SculptRules::CleanSculptName("a\"b").empty());
    CHECK(SculptRules::CleanSculptName("a<b").empty());
    CHECK(SculptRules::CleanSculptName("a>b").empty());
    CHECK(SculptRules::CleanSculptName("bad\x01name").empty());
    CHECK(SculptRules::CleanSculptName("CON").empty());
    CHECK(SculptRules::CleanSculptName("nul").empty());
    CHECK(SculptRules::CleanSculptName("COM1.nif").empty());
    CHECK(SculptRules::CleanSculptName("lpt9.backup").empty());
}

TEST_CASE("DefaultSculptName matches VertexEditor unpadded format", "[racemenu][sculpt]")
{
    CHECK(SculptRules::DefaultSculptName(12, 19, 2026, 16, 40, 46) == "Head_12-19-2026_16-40-46");
    CHECK(SculptRules::DefaultSculptName(1, 5, 2027, 3, 7, 9) == "Head_1-5-2027_3-7-9");
}

TEST_CASE("ShouldDisplaySculptViewport requires both a view rect and visible state", "[racemenu][sculpt]")
{
    CHECK(SculptRules::ShouldDisplaySculptViewport(true, false));
    CHECK_FALSE(SculptRules::ShouldDisplaySculptViewport(true, true));
    CHECK_FALSE(SculptRules::ShouldDisplaySculptViewport(false, false));
    CHECK_FALSE(SculptRules::ShouldDisplaySculptViewport(false, true));
}

TEST_CASE("Import path helpers normalize, find parent, and convert Data-relative paths", "[racemenu][sculpt]")
{
    namespace Import = SculptRules::Import;
    CHECK(Import::NormalizeSeparators("D:/Games/Skyrim/Data/SKSE/Plugins/CharGen/") ==
          "D:\\Games\\Skyrim\\Data\\SKSE\\Plugins\\CharGen");
    CHECK(Import::NormalizeSeparators("C:/") == "C:\\");
    CHECK(Import::ParentFolder("D:\\Games\\Skyrim\\Data\\SKSE\\Plugins\\CharGen") ==
          "D:\\Games\\Skyrim\\Data\\SKSE\\Plugins");
    CHECK(Import::ParentFolder("C:\\Games") == "C:\\");
    CHECK(Import::ParentFolder("C:\\").empty());
    CHECK(Import::IsSameFolder("d:/games/Data", "D:\\Games\\data\\"));
    CHECK(Import::ToSkeePath("D:\\Games\\Skyrim\\Data\\SKSE\\Plugins\\CharGen\\Head.nif", "D:\\Games\\Skyrim") ==
          "Data\\SKSE\\Plugins\\CharGen\\Head.nif");
    CHECK(Import::ToSkeePath("E:\\Presets\\Head.nif", "D:\\Games\\Skyrim") == "E:\\Presets\\Head.nif");
    // Lexical normalization keeps MO2 virtual Data paths intact without resolving to Overwrite/mod folders.
    CHECK(Import::ToSkeePath("D:\\MO2\\Game Root\\Data\\SKSE\\Plugins\\CharGen\\Averie4_Test.nif", "D:\\MO2\\Game Root") ==
          "Data\\SKSE\\Plugins\\CharGen\\Averie4_Test.nif");
}
