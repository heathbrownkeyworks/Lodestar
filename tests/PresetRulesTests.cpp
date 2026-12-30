#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "surfaces/racemenu/PresetRules.h"

namespace PresetRules = Lodestar::RaceMenu::PresetRules;
using PresetRules::FaceHeadPartCandidate;

TEST_CASE("ExtractRaceIdentity parses playable and vampire race EditorIDs", "[racemenu][presets]")
{
    const auto breton = PresetRules::ExtractRaceIdentity("BretonRace");
    CHECK(breton.token == "breton");
    CHECK_FALSE(breton.vampire);

    const auto bretonVamp = PresetRules::ExtractRaceIdentity("BretonRaceVampire");
    CHECK(bretonVamp.token == "breton");
    CHECK(bretonVamp.vampire);

    const auto highElf = PresetRules::ExtractRaceIdentity("HighElfRace");
    CHECK(highElf.token == "highelf");
    CHECK_FALSE(highElf.vampire);

    const auto darkElfVamp = PresetRules::ExtractRaceIdentity("DarkElfRaceVampire");
    CHECK(darkElfVamp.token == "darkelf");
    CHECK(darkElfVamp.vampire);

    const auto nord = PresetRules::ExtractRaceIdentity("NordRace");
    CHECK(nord.token == "nord");
    CHECK_FALSE(nord.vampire);

    const auto orc = PresetRules::ExtractRaceIdentity("OrcRace");
    CHECK(orc.token == "orc");
    CHECK_FALSE(orc.vampire);
}

TEST_CASE("SelectMatchingFaceHeadPart keeps or maps High Poly Head to the player race", "[racemenu][presets]")
{
    const FaceHeadPartCandidate hphBreton{
        .formId = 0x02000A08,
        .editorId = "00KLH_FemaleHeadBreton",
        .fullName = "FemaleHeadBreton",
        .plugin = "High Poly Head.esm",
        .playable = true,
        .extraPart = false,
        .matchesSex = true,
        .validForRace = true,
    };
    const FaceHeadPartCandidate hphBretonAfflicted{
        .formId = 0x02000A0A,
        .editorId = "00KLH_FemaleHeadBretonAfflicted",
        .fullName = "FemaleHeadBretonAfflicted",
        .plugin = "High Poly Head.esm",
        .playable = true,
        .extraPart = false,
        .matchesSex = true,
        .validForRace = true,
    };
    const FaceHeadPartCandidate hphBretonVampire{
        .formId = 0x02000A0F,
        .editorId = "00KLH_FemaleHeadBretonVampire",
        .fullName = "FemaleHeadBretonVampire",
        .plugin = "High Poly Head.esm",
        .playable = true,
        .extraPart = false,
        .matchesSex = true,
        .validForRace = true,
    };
    const FaceHeadPartCandidate hphNord{
        .formId = 0x02000A06,
        .editorId = "00KLH_FemaleHeadNord",
        .fullName = "FemaleHeadNord",
        .plugin = "High Poly Head.esm",
        .playable = true,
        .extraPart = false,
        .matchesSex = true,
        .validForRace = true,
    };
    const FaceHeadPartCandidate vanillaBreton{
        .formId = 0x00051624,
        .editorId = "FemaleHeadBreton",
        .fullName = "FemaleHeadBreton",
        .plugin = "Skyrim.esm",
        .playable = true,
        .extraPart = false,
        .matchesSex = true,
        .validForRace = true,
    };
    const std::vector<FaceHeadPartCandidate> candidates{
        vanillaBreton, hphBretonAfflicted, hphBretonVampire, hphBreton, hphNord
    };

    SECTION("HPH Breton preset on Breton female keeps 00KLH_FemaleHeadBreton")
    {
        CHECK(PresetRules::SelectMatchingFaceHeadPart(hphBreton, "BretonRace", candidates) == 0x02000A08);
    }

    SECTION("HPH Nord preset loaded onto Breton female maps to 00KLH_FemaleHeadBreton")
    {
        CHECK(PresetRules::SelectMatchingFaceHeadPart(hphNord, "BretonRace", candidates) == 0x02000A08);
    }

    SECTION("HPH Nord preset loaded onto Breton Vampire female maps to 00KLH_FemaleHeadBretonVampire")
    {
        CHECK(PresetRules::SelectMatchingFaceHeadPart(hphNord, "BretonRaceVampire", candidates) == 0x02000A0F);
    }

    SECTION("Generic custom face headpart valid for player is preserved")
    {
        const FaceHeadPartCandidate genericHead{
            .formId = 0x05001234,
            .editorId = "Custom_FemaleHeadUniversal",
            .fullName = "Custom High Poly Head",
            .plugin = "CustomHead.esp",
            .playable = true,
            .extraPart = false,
            .matchesSex = true,
            .validForRace = true,
        };
        CHECK(PresetRules::SelectMatchingFaceHeadPart(genericHead, "BretonRace", { vanillaBreton, genericHead }) == 0x05001234);
    }
}

TEST_CASE("Weight helpers round float drift without losing integer weight", "[racemenu][presets]")
{
    CHECK(PresetRules::NormalizeWeight(0.0) == 0.0);
    CHECK(PresetRules::NormalizeWeight(29.0) == 29.0);
    CHECK(PresetRules::NormalizeWeight(57.0) == 57.0);
    CHECK(PresetRules::NormalizeWeight(58.0) == 58.0);
    CHECK(PresetRules::NormalizeWeight(59.999996) == 60.0);
    CHECK(PresetRules::NormalizeWeight(60.0) == 60.0);
    CHECK(PresetRules::NormalizeWeight(60.000004) == 60.0);
    CHECK(PresetRules::NormalizeWeight(100.0) == 100.0);
    CHECK(PresetRules::NormalizeWeight(-5.0) == 0.0);
    CHECK(PresetRules::NormalizeWeight(120.0) == 100.0);

    // 0..1 normalized slider
    CHECK_THAT(PresetRules::WeightSliderPosition(60.0, 0.0, 1.0), Catch::Matchers::WithinAbs(0.60, 1e-6));
    CHECK_THAT(PresetRules::WeightSliderPosition(59.999996, 0.0, 1.0), Catch::Matchers::WithinAbs(0.60, 1e-6));
    CHECK(PresetRules::WeightFromSlider(0.59999996, 1.0) == 60.0);
    CHECK(PresetRules::WeightFromSlider(0.29, 1.0) == 29.0);
    CHECK(PresetRules::WeightFromSlider(0.57, 1.0) == 57.0);
    CHECK(PresetRules::WeightFromSlider(0.58, 1.0) == 58.0);

    // 0..100 raw slider
    CHECK(PresetRules::WeightSliderPosition(60.0, 0.0, 100.0) == 60.0);
    CHECK(PresetRules::WeightSliderPosition(59.999996, 0.0, 100.0) == 60.0);
    CHECK(PresetRules::WeightFromSlider(59.999996, 100.0) == 60.0);
    CHECK(PresetRules::WeightFromSlider(60.000004, 100.0) == 60.0);
    CHECK(PresetRules::WeightFromSlider(100.0, 100.0) == 100.0);
}

TEST_CASE("Preset relative path helpers support subfolders and reject traversal", "[racemenu][presets]")
{
    CHECK(PresetRules::IsJslotName("Hero.jslot"));
    CHECK(PresetRules::IsJslotName("Hero.JSLOT"));
    CHECK_FALSE(PresetRules::IsJslotName(".jslot"));
    CHECK_FALSE(PresetRules::IsJslotName("Hero.slot"));

    const auto root = PresetRules::NormalizePresetRelativePath("Hero.jslot");
    REQUIRE(root.has_value());
    CHECK(*root == "Hero.jslot");
    CHECK(PresetRules::PresetFolderOf(*root).empty());
    CHECK(PresetRules::PresetLeafOf(*root) == "Hero.jslot");

    const auto sub = PresetRules::NormalizePresetRelativePath("Miggyluv's Male Presets\\Sub\\Nord.jslot");
    REQUIRE(sub.has_value());
    CHECK(*sub == "Miggyluv's Male Presets/Sub/Nord.jslot");
    CHECK(PresetRules::PresetFolderOf(*sub) == "Miggyluv's Male Presets/Sub");
    CHECK(PresetRules::PresetLeafOf(*sub) == "Nord.jslot");
    CHECK(PresetRules::ToWindowsRelativePath(*sub) == "Miggyluv's Male Presets\\Sub\\Nord.jslot");

    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("/Hero.jslot").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("Folder/").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("../Hero.jslot").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("Folder/../Hero.jslot").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("./Hero.jslot").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("Folder//Hero.jslot").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("C:/Presets/Hero.jslot").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("Folder/Hero.slot").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("Folder/Hero.nif").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("Folder/Hero.dds").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("Folder/Bad*Name.jslot").has_value());
    CHECK_FALSE(PresetRules::NormalizePresetRelativePath("..\\..\\outside.jslot").has_value());
}

TEST_CASE("RaceHintFromEditorId extracts playable race hints from headpart EditorIDs", "[racemenu][presets]")
{
    CHECK(PresetRules::RaceHintFromEditorId("00KLH_FemaleHeadDarkElf") == "DarkElfRace");
    CHECK(PresetRules::RaceHintFromEditorId("FemaleHeadDunmer") == "DarkElfRace");
    CHECK(PresetRules::RaceHintFromEditorId("FemaleHeadHighElf") == "HighElfRace");
    CHECK(PresetRules::RaceHintFromEditorId("MaleHeadAltmer") == "HighElfRace");
    CHECK(PresetRules::RaceHintFromEditorId("FemaleHeadWoodElf") == "WoodElfRace");
    CHECK(PresetRules::RaceHintFromEditorId("FemaleHeadNord") == "NordRace");
    CHECK(PresetRules::RaceHintFromEditorId("FemaleHeadImperial") == "ImperialRace");
    CHECK(PresetRules::RaceHintFromEditorId("FemaleHeadBreton") == "BretonRace");
    CHECK(PresetRules::RaceHintFromEditorId("FemaleHeadRedguard") == "RedguardRace");
    CHECK(PresetRules::RaceHintFromEditorId("FemaleHeadOrc") == "OrcRace");
    CHECK(PresetRules::RaceHintFromEditorId("FemaleHeadKhajiit") == "KhajiitRace");
    CHECK(PresetRules::RaceHintFromEditorId("FemaleHeadArgonian") == "ArgonianRace");
    CHECK(PresetRules::RaceHintFromEditorId("FemaleHead").empty());
    CHECK(PresetRules::RaceHintFromEditorId("").empty());
}
