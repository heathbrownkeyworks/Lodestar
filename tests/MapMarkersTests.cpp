#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "surfaces/map/MarkerArt.h"
#include "surfaces/map/PaperRules.h"
#include "surfaces/map/SwfImports.h"

using Lodestar::Map::Blinks;
using Lodestar::Map::MarkerArt;
using Lodestar::Map::MarkerScale;

TEST_CASE("every marker type the map movie can make has an icon file, but the empty ones")
{
    const std::filesystem::path markers = std::filesystem::path{ LODESTAR_SOURCE_DIR } / "data" / "Interface" / "Lodestar" / "markers";
    for (int type = 0; type <= 70; ++type) {
        const auto art = MarkerArt(type);
        if (type == 0 || type == 60) {
            CHECK(art.empty());
            continue;
        }
        INFO("type " << type << ": " << art);
        REQUIRE_FALSE(art.empty());
        CHECK(std::filesystem::exists(markers / (std::string{ art } + ".dds")));
    }
}

TEST_CASE("a hold's castle is its jarl's palace and its capitol its city")
{
    CHECK(MarkerArt(35) == "map-palace-riften");
    CHECK(MarkerArt(39) == "map-palace-whiterun");
    CHECK(MarkerArt(40) == "map-city-whiterun");
    CHECK(MarkerArt(52) == "map-city-dawnstar");
}

TEST_CASE("past the places, the movie's own numbers")
{
    CHECK(MarkerArt(61) == "map-door");
    CHECK(MarkerArt(62) == "quest-marker");
    CHECK(MarkerArt(64) == "quest-marker");
    CHECK(MarkerArt(65) == "map-custom");
    CHECK(MarkerArt(66) == "map-player");
    CHECK(Blinks(62));
    CHECK(Blinks(66));
    CHECK_FALSE(Blinks(65));
    CHECK_FALSE(Blinks(1));
    CHECK(Lodestar::Map::SyncsMarkerRotation(66, true));
    CHECK_FALSE(Lodestar::Map::SyncsMarkerRotation(66, false));
    CHECK_FALSE(Lodestar::Map::SyncsMarkerRotation(40, true));
    CHECK_FALSE(Lodestar::Map::SyncsMarkerRotation(62, true));
}

TEST_CASE("temples use the temple portico while other shrines and holy sites keep the sanctuary arch")
{
    const std::filesystem::path markers = std::filesystem::path{ LODESTAR_SOURCE_DIR } / "data" / "Interface" / "Lodestar" / "markers";
    CHECK(std::filesystem::exists(markers / "map-temple.dds"));
    CHECK(MarkerArt(34, "Temple of Kynareth") == "map-temple");
    CHECK(MarkerArt(34, "Sky Haven Temple") == "map-temple");
    CHECK(MarkerArt(25, "Chantry of Auri-El") == "map-temple");
    CHECK(MarkerArt(34, "Shrine of Talos") == "map-daedric-shrine");
    CHECK(MarkerArt(34, "Emblem IV") == "map-daedric-shrine");
    CHECK(MarkerArt(53, "Temple of Miraak") == "map-miraak-temple");
}

TEST_CASE("High Hrothgar uses its own monastery-and-peak marker on any place type")
{
    const std::filesystem::path markers = std::filesystem::path{ LODESTAR_SOURCE_DIR } / "data" / "Interface" / "Lodestar" / "markers";
    CHECK(std::filesystem::exists(markers / "map-high-hrothgar.dds"));
    CHECK(MarkerArt(11, "High Hrothgar") == "map-high-hrothgar");
    CHECK(MarkerArt(34, "High Hrothgar") == "map-high-hrothgar");
    CHECK(MarkerArt(3, "High Hrothgar") == "map-high-hrothgar");
    CHECK(MarkerArt(88, "High Hrothgar") == "map-high-hrothgar");
    CHECK(MarkerArt(92, "Sky Haven Temple") == "map-temple");
    CHECK(MarkerArt(62, "High Hrothgar") == "quest-marker");
    CHECK(MarkerScale("map-high-hrothgar") == 1.0);
    CHECK(MarkerScale("map-temple") == 1.0);
    CHECK(MarkerScale("map-city-whiterun") == 1.0);
    CHECK(Lodestar::Map::MarkerBaseSize(4) < Lodestar::Map::MarkerBaseSize(6));   // Cave < Fort
    CHECK(Lodestar::Map::MarkerBaseSize(6) < Lodestar::Map::MarkerBaseSize(40));  // Fort < Whiterun Capitol
    CHECK(Lodestar::Map::MarkerBaseSize(40) < Lodestar::Map::MarkerBaseSize(62)); // Capitol < QuestTarget
    CHECK(Lodestar::Map::MarkerBaseSize(40) < Lodestar::Map::MarkerBaseSize(63)); // Capitol < QuestTargetDoor
    CHECK(Lodestar::Map::MarkerBaseSize(40) < Lodestar::Map::MarkerBaseSize(64)); // Capitol < MultipleQuestTarget
    CHECK(Lodestar::Map::MarkerBaseSize(66) == Lodestar::Map::MarkerBaseSize(40)); // PlayerMarker prominent as Capitol
    CHECK(Lodestar::Map::IsQuestTarget(62));
    CHECK(Lodestar::Map::IsQuestTarget(63));
    CHECK(Lodestar::Map::IsQuestTarget(64));
    CHECK_FALSE(Lodestar::Map::IsQuestTarget(61));
    CHECK_FALSE(Lodestar::Map::IsQuestTarget(65));
}

TEST_CASE("CoMAP custom icon names and place-name fallbacks resolve to painted Lodestar icons")
{
    const std::filesystem::path markers = std::filesystem::path{ LODESTAR_SOURCE_DIR } / "data" / "Interface" / "Lodestar" / "markers";
    for (const char* custom : { "GlacialCaveMarker", "MineshaftMarker", "FortDawnguardMarker", "CastleVolkiharMarker",
             "DeciduousClearingMarker", "DeciduousGroveMarker", "ElvenRuinsMarker", "DwemerLiftMarker", "OblivionGateMarker",
             "DarkBrotherhoodMarker", "TavernMarker", "COTNFalkreathCastleMarker", "LocalVanillaMarker15", "HighHrothgarMarker" }) {
        const auto art = Lodestar::Map::ResolvedMarkerArt(88, "Custom Place", custom);
        INFO("custom icon " << custom << " -> " << art);
        REQUIRE_FALSE(art.empty());
        CHECK(std::filesystem::exists(markers / (std::string{ art } + ".dds")));
    }
    CHECK(Lodestar::Map::ResolvedMarkerArt(88, "Bleakcoast Cave", "GlacialCaveMarker") == "map-cave");
    CHECK(Lodestar::Map::ResolvedMarkerArt(88, "Embershard Mine", "MineshaftMarker") == "map-mine");
    CHECK(Lodestar::Map::ResolvedMarkerArt(88, "Fort Dawnguard", "FortDawnguardMarker") == "map-fort");
    CHECK(Lodestar::Map::ResolvedMarkerArt(88, "Some Unknown Cave", "") == "map-cave");
    CHECK(Lodestar::Map::ResolvedMarkerArt(88, "Ancient Barrow", "") == "map-ruin");
    CHECK(Lodestar::Map::MarkerBaseSize(88, "GlacialCaveMarker") < Lodestar::Map::MarkerBaseSize(88, "FortDawnguardMarker"));
}

TEST_CASE("SWF import preflight reads FWS and CWS ImportAssets/ImportAssets2 tags and flags missing SkyUI imports")
{
    const std::vector<std::uint8_t> kFws{
        0x46, 0x57, 0x53, 0x0F, 0x70, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1E, 0x01, 0x00, 0xD3, 0x11, 0x67,
        0x66, 0x78, 0x66, 0x6F, 0x6E, 0x74, 0x6C, 0x69, 0x62, 0x2E, 0x73, 0x77, 0x66, 0x00, 0x01, 0x00,
        0x00, 0x00, 0xD8, 0x11, 0x73, 0x6B, 0x79, 0x75, 0x69, 0x5C, 0x62, 0x75, 0x74, 0x74, 0x6F, 0x6E,
        0x61, 0x72, 0x74, 0x2E, 0x73, 0x77, 0x66, 0x00, 0x01, 0x00, 0x00, 0x00, 0x5B, 0x0E, 0x73, 0x6B,
        0x79, 0x75, 0x69, 0x2F, 0x6D, 0x61, 0x70, 0x6D, 0x61, 0x72, 0x6B, 0x65, 0x72, 0x61, 0x72, 0x74,
        0x2E, 0x73, 0x77, 0x66, 0x00, 0x01, 0x00, 0x00, 0x00, 0xD3, 0x11, 0x47, 0x46, 0x58, 0x46, 0x4F,
        0x4E, 0x54, 0x4C, 0x49, 0x42, 0x2E, 0x53, 0x57, 0x46, 0x00, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00
    };
    const std::vector<std::uint8_t> kCws{
        0x43, 0x57, 0x53, 0x0F, 0x70, 0x00, 0x00, 0x00, 0x78, 0x9C, 0x63, 0x60, 0x90, 0x63, 0x64, 0xB8,
        0x2C, 0x98, 0x9E, 0x56, 0x91, 0x96, 0x9F, 0x57, 0x92, 0x93, 0x99, 0xA4, 0x57, 0x5C, 0x9E, 0xC6,
        0xC0, 0xC8, 0xC0, 0xC0, 0x70, 0x43, 0xB0, 0x38, 0xBB, 0xB2, 0x34, 0x33, 0x26, 0xA9, 0xB4, 0xA4,
        0x24, 0x3F, 0x2F, 0xB1, 0xA8, 0x04, 0x2E, 0x13, 0xCD, 0x07, 0x96, 0xD1, 0xCF, 0x4D, 0x2C, 0xC8,
        0x4D, 0x2C, 0xCA, 0x4E, 0x2D, 0x42, 0x96, 0xBC, 0x2C, 0xE8, 0xEE, 0x16, 0xE1, 0xE6, 0xEF, 0x17,
        0xE2, 0xE3, 0xE9, 0xA4, 0x17, 0x1C, 0xEE, 0x06, 0x16, 0x64, 0x60, 0x00, 0x00, 0x8B, 0xE7, 0x1D,
        0xDB
    };

    const std::vector<std::string> expected{ "gfxfontlib.swf", "skyui/buttonart.swf", "skyui/mapmarkerart.swf" };
    CHECK(Lodestar::Map::SwfImports(kFws) == expected);
    CHECK(Lodestar::Map::SwfImports(kCws) == expected);

    // Only vanilla gfxfontlib exists (via Exported .gfx); both SkyUI imports are reported missing.
    const auto missing = Lodestar::Map::MissingSwfImports(kCws, [](const std::string& a_path) {
        return a_path == "Interface/Exported/gfxfontlib.gfx";
    });
    CHECK(missing == std::vector<std::string>{ "skyui/buttonart.swf", "skyui/mapmarkerart.swf" });

    // Malformed / truncated buffers fail safely without throwing or hanging.
    CHECK(Lodestar::Map::SwfImports({}).empty());
    const std::vector<std::uint8_t> kGarbage{ 'C', 'W', 'S', 0x0F, 0x20, 0x00, 0x00, 0x00, 0x78, 0x9C, 0xFF, 0xFF, 0xFF };
    CHECK(Lodestar::Map::SwfImports(kGarbage).empty());
}

TEST_CASE("Lodestar ships a self-contained cursormenu.swf with no external SWF imports")
{
    const std::filesystem::path swfPath = std::filesystem::path{ LODESTAR_SOURCE_DIR } / "data" / "Interface" / "cursormenu.swf";
    REQUIRE(std::filesystem::exists(swfPath));
    std::ifstream in{ swfPath, std::ios::binary };
    REQUIRE(in.good());
    const std::vector<std::uint8_t> bytes{ std::istreambuf_iterator<char>{ in }, {} };
    REQUIRE(bytes.size() > 64);
    CHECK(bytes[0] == 'C');
    CHECK(bytes[1] == 'W');
    CHECK(bytes[2] == 'S');
    CHECK(Lodestar::Map::SwfImports(bytes).empty());
}

TEST_CASE("Lodestar ships a self-contained skyui/buttonart.swf exporting ButtonArt with no external imports")
{
    const std::filesystem::path swfPath =
        std::filesystem::path{ LODESTAR_SOURCE_DIR } / "data" / "Interface" / "skyui" / "buttonart.swf";
    REQUIRE(std::filesystem::exists(swfPath));
    std::ifstream in{ swfPath, std::ios::binary };
    REQUIRE(in.good());
    const std::vector<std::uint8_t> bytes{ std::istreambuf_iterator<char>{ in }, {} };
    REQUIRE(bytes.size() > 1024);
    CHECK(bytes[0] == 'C');
    CHECK(bytes[1] == 'W');
    CHECK(bytes[2] == 'S');
    CHECK(Lodestar::Map::SwfImports(bytes).empty());

    // Verify ScreenArcherMenu's ImportAssets2 contract (gfxfontlib.swf + skyui/buttonart.swf) resolves cleanly.
    const std::vector<std::uint8_t> samLikeImports{
        'F', 'W', 'S', 0x0F, 0x3D, 0x00, 0x00, 0x00,
        0x00, 0x00, 0x18, 0x01, 0x00,
        0xD8, 0x11, 's', 'k', 'y', 'u', 'i', '/', 'b', 'u', 't', 't', 'o', 'n', 'a', 'r', 't', '.', 's', 'w', 'f', 0x00,
        0x01, 0x00, 0x00, 0x00,
        0x00, 0x00
    };
    CHECK(Lodestar::Map::SwfImports(samLikeImports) == std::vector<std::string>{ "skyui/buttonart.swf" });
    const auto missing = Lodestar::Map::MissingSwfImports(samLikeImports, [&](const std::string& a_path) {
        return a_path == "Interface/skyui/buttonart.swf" && std::filesystem::exists(swfPath);
    });
    CHECK(missing.empty());
}

namespace
{
    const Lodestar::Map::PaperTable::Row* FindPaperRow(std::string_view a_world)
    {
        for (const auto& row : Lodestar::Map::PaperTable::kRows) {
            if (std::string_view{ row.world } == a_world) {
                return &row;
            }
        }
        return nullptr;
    }
}

TEST_CASE("standalone paper-map worldspaces detach from parent map and preserve FWMF offsets when kept attached")
{
    using namespace Lodestar::Map::PaperRules;

    // DLC1HunterHQWorld (Dayspring Canyon / Fort Dawnguard):
    // Without a Dayspring Canyon Tamriel marker, stays attached to Tamriel at its southeast FWMF offset
    // instead of zeroing XY and dumping Fort Dawnguard west of Whiterun.
    const auto* dayspring = FindPaperRow("DLC1HunterHQWorld");
    REQUIRE(dayspring != nullptr);
    REQUIRE(dayspring->detachMap);
    REQUIRE(dayspring->parentOffset.has_value());
    CHECK(dayspring->parentOffset->x == 212992.0f);
    CHECK(dayspring->parentOffset->y == -110592.0f);

    const auto keptAttached = PlanWorld(*dayspring, { .ownPaper = true, .parentPaper = true, .packLoaded = false, .allowDetach = false });
    CHECK_FALSE(keptAttached.detachMap);
    CHECK_FALSE(keptAttached.camera.has_value());
    REQUIRE(keptAttached.offset.has_value());
    CHECK(keptAttached.offset->x == 212992.0f);
    CHECK(keptAttached.offset->y == -110592.0f);
    CHECK(std::string_view{ keptAttached.source } == kFwmfPlugin);

    // With a Dayspring Tamriel marker (e.g. Atlas Map Markers) + Dayspring paper map, detaches cleanly.
    const auto detachedDayspring = PlanWorld(*dayspring, { .ownPaper = true, .parentPaper = true, .packLoaded = false, .allowDetach = true });
    CHECK(detachedDayspring.detachMap);
    CHECK(detachedDayspring.camera.has_value());
    REQUIRE(detachedDayspring.offset.has_value());
    CHECK(detachedDayspring.offset->x == 0.0f);
    CHECK(detachedDayspring.offset->y == 0.0f);

    // With Atlas Map Markers but NO Dayspring paper map, still keeps FWMF's southeast offset.
    const auto noOwnPaperDayspring = PlanWorld(*dayspring, { .ownPaper = false, .parentPaper = true, .packLoaded = false, .allowDetach = true });
    CHECK_FALSE(noOwnPaperDayspring.detachMap);
    CHECK_FALSE(noOwnPaperDayspring.camera.has_value());
    REQUIRE(noOwnPaperDayspring.offset.has_value());
    CHECK(noOwnPaperDayspring.offset->x == 212992.0f);
    CHECK(noOwnPaperDayspring.offset->y == -110592.0f);

    // Soul Cairn, Forgotten Vale, Blackreach, Sovngarde, Skuldafn, Deepwood Vale, Apocrypha:
    // detach when their own paper map is installed so their markers never spill onto Tamriel/Solstheim.
    for (const char* world : { "Blackreach", "DLC01SoulCairn", "DLC01FalmerValley", "Sovngarde", "SkuldafnWorld",
             "DeepwoodRedoubtWorld", "DLC2ApocryphaWorld" }) {
        const auto* row = FindPaperRow(world);
        INFO("world " << world);
        REQUIRE(row != nullptr);
        CHECK(row->detachMap);
        const auto plan = PlanWorld(*row, { .ownPaper = true, .parentPaper = true, .packLoaded = false, .allowDetach = true });
        CHECK(plan.detachMap);
        CHECK(plan.camera.has_value());
        CHECK(plan.offset.has_value());
    }

    // Without Soul Cairn / Forgotten Vale paper maps, preserve FWMF's parent-attached XY offsets.
    const auto* soulCairn = FindPaperRow("DLC01SoulCairn");
    REQUIRE(soulCairn != nullptr);
    const auto soulFallback = PlanWorld(*soulCairn, { .ownPaper = false, .parentPaper = true, .packLoaded = false, .allowDetach = true });
    CHECK_FALSE(soulFallback.detachMap);
    CHECK_FALSE(soulFallback.camera.has_value());
    REQUIRE(soulFallback.offset.has_value());
    CHECK(soulFallback.offset->x == -143360.0f);
    CHECK(soulFallback.offset->y == 139264.0f);

    const auto* vale = FindPaperRow("DLC01FalmerValley");
    REQUIRE(vale != nullptr);
    const auto valeFallback = PlanWorld(*vale, { .ownPaper = false, .parentPaper = true, .packLoaded = false, .allowDetach = true });
    CHECK_FALSE(valeFallback.detachMap);
    CHECK_FALSE(valeFallback.camera.has_value());
    REQUIRE(valeFallback.offset.has_value());
    CHECK(valeFallback.offset->x == -204800.0f);
    CHECK(valeFallback.offset->y == 69632.0f);

    // City child worldspaces (e.g. WhiterunWorld) stay attached and apply FWMF offset when Tamriel is paper.
    const auto* whiterun = FindPaperRow("WhiterunWorld");
    REQUIRE(whiterun != nullptr);
    CHECK_FALSE(whiterun->detachMap);
    const auto whiterunPlan = PlanWorld(*whiterun, { .ownPaper = false, .parentPaper = true, .packLoaded = false, .allowDetach = true });
    CHECK_FALSE(whiterunPlan.detachMap);
    CHECK_FALSE(whiterunPlan.camera.has_value());
    CHECK(whiterunPlan.offset.has_value());
}

TEST_CASE("borrowed hold-castle marker types do not show as Jarl's Palace")
{
    using Lodestar::Map::BorrowedCastleKind;
    using Lodestar::Map::IsBorrowedCastleMarker;
    using Lodestar::Map::ResolvedMarkerArt;

    // Vanilla and expansion hold palaces keep their palace crests.
    CHECK_FALSE(IsBorrowedCastleMarker(39, "Dragonsreach", true));
    CHECK(ResolvedMarkerArt(39, "Dragonsreach", "", true) == "map-palace-whiterun");
    CHECK_FALSE(IsBorrowedCastleMarker(41, "Blue Palace", true));
    CHECK(ResolvedMarkerArt(41, "Blue Palace", "", true) == "map-palace-solitude");
    CHECK_FALSE(IsBorrowedCastleMarker(37, "Palace of the Kings", true));
    CHECK(ResolvedMarkerArt(37, "Palace of the Kings", "", true) == "map-palace-windhelm");
    CHECK_FALSE(IsBorrowedCastleMarker(51, "White Hall", false));
    CHECK(ResolvedMarkerArt(51, "White Hall", "", false) == "map-palace-dawnstar");
    CHECK_FALSE(IsBorrowedCastleMarker(49, "Jarl's Longhouse", false));
    CHECK(ResolvedMarkerArt(49, "Jarl's Longhouse", "", false) == "map-palace-falkreath");

    // Hendraheim (CC cceejsse004-hall.esl, TNAM=51) and player-home mods (e.g. Skystone Palace/Castle).
    CHECK(IsBorrowedCastleMarker(51, "Hendraheim", false));
    CHECK(ResolvedMarkerArt(51, "Hendraheim", "", false) == "map-home");
    CHECK(BorrowedCastleKind("Hendraheim") == "Home");
    CHECK(IsBorrowedCastleMarker(51, "Hendraheim", true));  // minor-hold slot fallback even without plugin origin
    CHECK(ResolvedMarkerArt(51, "Hendraheim", "", true) == "map-home");

    CHECK(IsBorrowedCastleMarker(39, "Skystone Palace", false));
    CHECK(ResolvedMarkerArt(39, "Skystone Palace", "", false) == "map-home");
    CHECK(IsBorrowedCastleMarker(39, "Skystone Castle", false));
    CHECK(ResolvedMarkerArt(39, "Skystone Castle", "", false) == "map-fort");
    CHECK(BorrowedCastleKind("Skystone Castle") == "Castle");

    CHECK(IsBorrowedCastleMarker(47, "Mystery Manor", false));
    CHECK(ResolvedMarkerArt(47, "Mystery Manor", "", false) == "map-home");
    CHECK(IsBorrowedCastleMarker(45, "Some Longhouse", false));
    CHECK(ResolvedMarkerArt(45, "Some Longhouse", "", false) == "map-nordic-dwelling");
    CHECK(BorrowedCastleKind("Some Longhouse") == "Nordic dwelling");

    // CoMAP custom icon names: specific hold palaces stay palaces; generic "palace" maps to home.
    CHECK(ResolvedMarkerArt(88, "COTN Falkreath Castle", "COTNFalkreathCastleMarker") == "map-palace-falkreath");
    CHECK(ResolvedMarkerArt(88, "Custom Palace", "CustomPalaceMarker") == "map-home");
    CHECK(ResolvedMarkerArt(88, "Blue Palace", "BluePalaceMarker") == "map-palace-solitude");
    CHECK(ResolvedMarkerArt(88, "Palace of the Kings", "PalaceOfTheKingsMarker") == "map-palace-windhelm");
}
