#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

#include "surfaces/message/SkyMessageRules.h"

using namespace Lodestar::Message::SkyMessageRules;

TEST_CASE("skymessage: FilterButtons removes empty strings and preserves order")
{
    const auto filtered = FilterButtons({ "", "Yes", "", "No", "Maybe", "" });
    REQUIRE(filtered.size() == 3);
    CHECK(filtered[0] == "Yes");
    CHECK(filtered[1] == "No");
    CHECK(filtered[2] == "Maybe");

    CHECK(FilterButtons({}).empty());
    CHECK(FilterButtons({ "", "" }).empty());
}

TEST_CASE("skymessage: Store allocates monotonic positive IDs and tracks availability")
{
    Store store;
    CHECK_FALSE(store.IsAvailable(0));
    CHECK_FALSE(store.IsAvailable(-1));
    CHECK_FALSE(store.IsAvailable(1));

    const auto id1 = store.Begin({ "Ok", "Cancel" });
    const auto id2 = store.Begin({ "A", "B", "C" });
    CHECK(id1 == 1);
    CHECK(id2 == 2);
    CHECK(store.PendingCount() == 2);
    CHECK_FALSE(store.IsAvailable(id1));
    CHECK(store.TakeResultText(id1).empty());
    CHECK(store.TakeResultIndex(id1) == -1);

    REQUIRE(store.Complete(id1, 1));
    CHECK(store.IsAvailable(id1));
    CHECK_FALSE(store.IsAvailable(id2));
}

TEST_CASE("skymessage: TakeResultText and TakeResultIndex respect deleteResultOnAccess")
{
    Store store;
    const auto id1 = store.Begin({ "First", "Second" });
    REQUIRE(store.Complete(id1, 1));

    // Read index without consuming so text can also be read.
    CHECK(store.TakeResultIndex(id1, false) == 1);
    CHECK(store.IsAvailable(id1));
    CHECK(store.TakeResultText(id1, true) == "Second");
    CHECK_FALSE(store.IsAvailable(id1));
    CHECK(store.PendingCount() == 0);

    // Default consumption via TakeResultIndex.
    const auto id2 = store.Begin({ "Only" });
    REQUIRE(store.Complete(id2, 0));
    CHECK(store.TakeResultIndex(id2) == 0);
    CHECK_FALSE(store.IsAvailable(id2));
    CHECK(store.TakeResultText(id2).empty());
}

TEST_CASE("skymessage: out-of-range button index yields empty text and still consumes")
{
    Store store;
    const auto id = store.Begin({ "Ok" });
    REQUIRE(store.Complete(id, 5));

    CHECK(store.TakeResultIndex(id, false) == 5);
    CHECK(store.TakeResultText(id, true).empty());
    CHECK_FALSE(store.IsAvailable(id));
    CHECK(store.PendingCount() == 0);
}

TEST_CASE("skymessage: Delete and Complete guard against stale or unknown IDs")
{
    Store store;
    const auto pendingId = store.Begin({ "Ok" });
    store.Delete(pendingId);
    CHECK(store.PendingCount() == 0);
    CHECK_FALSE(store.Complete(pendingId, 0));
    CHECK_FALSE(store.IsAvailable(pendingId));
    CHECK(store.PendingCount() == 0);

    const auto doneId = store.Begin({ "Yes", "No" });
    REQUIRE(store.Complete(doneId, 0));
    store.Delete(doneId);
    CHECK_FALSE(store.IsAvailable(doneId));
    CHECK(store.TakeResultText(doneId).empty());
    CHECK(store.TakeResultIndex(doneId) == -1);

    CHECK_FALSE(store.Complete(0, 0));
    CHECK_FALSE(store.Complete(-42, 0));
    CHECK_FALSE(store.Complete(999, 0));
}

TEST_CASE("skymessage: ClearSession drops pending entries without reusing IDs")
{
    Store store;
    const auto id1 = store.Begin({ "A" });
    const auto id2 = store.Begin({ "B" });
    REQUIRE(store.Complete(id2, 0));

    store.ClearSession();
    CHECK(store.PendingCount() == 0);
    CHECK_FALSE(store.IsAvailable(id2));
    CHECK_FALSE(store.Complete(id1, 0));

    const auto id3 = store.Begin({ "C" });
    CHECK(id3 > id2);
}

TEST_CASE("skymessage: concurrent message boxes resolve independently")
{
    Store store;
    const auto a = store.Begin({ "A0", "A1" });
    const auto b = store.Begin({ "B0", "B1" });
    const auto c = store.Begin({ "C0", "C1" });

    REQUIRE(store.Complete(b, 1));
    CHECK_FALSE(store.IsAvailable(a));
    CHECK(store.IsAvailable(b));
    CHECK_FALSE(store.IsAvailable(c));

    CHECK(store.TakeResultText(b) == "B1");
    REQUIRE(store.Complete(c, 0));
    REQUIRE(store.Complete(a, 1));
    CHECK(store.TakeResultText(a) == "A1");
    CHECK(store.TakeResultIndex(c) == 0);
    CHECK(store.PendingCount() == 0);
}
