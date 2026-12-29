#include <catch2/catch_test_macros.hpp>

#include "surfaces/mcm/Stars.h"

using namespace Lodestar::Mcm::Stars;

TEST_CASE("mcm stars: tier conversion parses names and numbers safely", "[mcm][stars]")
{
    CHECK(TierFromInt(0) == Tier::kNone);
    CHECK(TierFromInt(1) == Tier::kBronze);
    CHECK(TierFromInt(2) == Tier::kSilver);
    CHECK(TierFromInt(3) == Tier::kGold);
    CHECK(TierFromInt(-1) == Tier::kNone);
    CHECK(TierFromInt(99) == Tier::kNone);

    CHECK(TierName(Tier::kNone) == "none");
    CHECK(TierName(Tier::kBronze) == "bronze");
    CHECK(TierName(Tier::kSilver) == "silver");
    CHECK(TierName(Tier::kGold) == "gold");

    CHECK(TierFromName("gold") == Tier::kGold);
    CHECK(TierFromName("  GOLD ") == Tier::kGold);
    CHECK(TierFromName("Silver") == Tier::kSilver);
    CHECK(TierFromName("bronze") == Tier::kBronze);
    CHECK(TierFromName("3") == Tier::kGold);
    CHECK(TierFromName("2") == Tier::kSilver);
    CHECK(TierFromName("1") == Tier::kBronze);
    CHECK(TierFromName("0") == Tier::kNone);
    CHECK(TierFromName("bogus") == Tier::kNone);
}

TEST_CASE("mcm stars: store tracks tiers case-insensitively, updates, clears, and roundtrips JSON", "[mcm][stars]")
{
    Store store;
    CHECK(store.Count() == 0);
    CHECK(store.Of("Skyrim Unbound", "Skyrim Unbound.esp") == Tier::kNone);

    CHECK(store.Set("Skyrim Unbound", "Skyrim Unbound.esp", Tier::kGold));
    CHECK_FALSE(store.Set("Skyrim Unbound", "Skyrim Unbound.esp", Tier::kGold));  // unchanged
    CHECK(store.Set("Nether's Follower Framework", "nwsFollowerFramework.esp", Tier::kSilver));
    CHECK(store.Set("Precision", "Precision.esp", Tier::kBronze));
    CHECK(store.Count() == 3);

    CHECK(store.Of("skyrim unbound", "SKYRIM UNBOUND.ESP") == Tier::kGold);
    CHECK(store.Of("Nether's Follower Framework", "nwsFollowerFramework.esp") == Tier::kSilver);
    CHECK(store.Of("Precision", "Precision.esp") == Tier::kBronze);

    // Updating tier in place
    CHECK(store.Set("Precision", "Precision.esp", Tier::kGold));
    CHECK(store.Of("Precision", "Precision.esp") == Tier::kGold);
    CHECK(store.Count() == 3);

    // Clearing removes the entry
    CHECK(store.Set("Precision", "Precision.esp", Tier::kNone));
    CHECK(store.Of("Precision", "Precision.esp") == Tier::kNone);
    CHECK_FALSE(store.Set("Precision", "Precision.esp", Tier::kNone));
    CHECK(store.Count() == 2);

    // JSON roundtrip
    const auto json = store.ToJson();
    REQUIRE(json["version"] == 1);
    REQUIRE(json["mods"].size() == 2);

    const auto restored = Store::FromJson(json);
    CHECK(restored.Count() == 2);
    CHECK(restored.Of("Skyrim Unbound", "Skyrim Unbound.esp") == Tier::kGold);
    CHECK(restored.Of("Nether's Follower Framework", "nwsFollowerFramework.esp") == Tier::kSilver);
}

TEST_CASE("mcm stars: exact plugin match takes precedence over file-less entry and numeric JSON tiers parse", "[mcm][stars]")
{
    const auto raw = Lodestar::Core::Json{
        { "version", 1 },
        { "mods", Lodestar::Core::Json::array({
            { { "name", "TrueHUD" }, { "file", "" }, { "tier", "bronze" } },
            { { "name", "TrueHUD" }, { "file", "TrueHUD.esl" }, { "tier", 3 } },
            { { "name", "Ignored" }, { "file", "Ignored.esp" }, { "tier", "none" } },
            "not-an-object",
        }) },
    };

    const auto store = Store::FromJson(raw);
    CHECK(store.Count() == 2);
    CHECK(store.Of("TrueHUD", "TrueHUD.esl") == Tier::kGold);
    CHECK(store.Of("TrueHUD", "OtherPlugin.esp") == Tier::kBronze);
    CHECK(store.Of("Ignored", "Ignored.esp") == Tier::kNone);
}
