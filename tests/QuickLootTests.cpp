#include <catch2/catch_test_macros.hpp>

#include "surfaces/quickloot/Model.h"

using namespace Lodestar::QuickLoot;
using Lodestar::Core::Json;

namespace
{
    // The section as the store holds it: the defaults, the registry's switch, and a_changes laid over them.
    Json Settings(const Json& a_changes = Json::object())
    {
        Json settings = SettingDefaults();
        settings["enabled"] = true;
        settings.update(a_changes);
        return settings;
    }

    // A full chest in first person, out of combat, on foot.
    Facts Chest()
    {
        Facts facts;
        facts.container = true;
        return facts;
    }

    // A dead person.
    Facts Body()
    {
        Facts facts;
        facts.body = true;
        return facts;
    }
}

TEST_CASE("the defaults are the stand-in's", "[quickloot]")
{
    CHECK(SettingDefaults() == Json{ { "inCombat", true }, { "whenEmpty", false }, { "thirdPerson", true }, { "mounted", false },
                                   { "bodies", true }, { "animals", true }, { "dragons", true }, { "anchor", "center" },
                                   { "offsetX", 370 }, { "offsetY", -35 }, { "scale", 1 }, { "opacity", 100 },
                                   { "emptyOpacity", 30 }, { "minRows", 0 }, { "maxRows", 7 }, { "columns", "vwr" },
                                   { "sort", "default" }, { "keyTakeAll", "KeyR" }, { "keySearch", "KeyQ" } });
}

TEST_CASE("the fields match the journal's FastLoot group", "[quickloot]")
{
    const Json fields = SettingFields();
    REQUIRE(fields.size() == 19);
    const std::vector<std::string> keys{ "inCombat", "whenEmpty", "thirdPerson", "mounted", "bodies", "animals", "dragons",
        "anchor", "offsetX", "offsetY", "scale", "opacity", "emptyOpacity", "minRows", "maxRows", "columns", "sort",
        "keyTakeAll", "keySearch" };
    for (std::size_t n = 0; n < keys.size(); ++n) {
        CHECK(fields[n]["key"] == keys[n]);
        CHECK(fields[n]["label"].is_string());
    }
    CHECK(fields[0]["label"] == "Show in combat");
    CHECK(fields[7]["label"] == "Stands at");
    CHECK(fields[7]["choices"].size() == 9);
    CHECK(fields[7]["choices"][4] == Json{ { "value", "center" }, { "label", "Middle" } });
    CHECK(fields[8] == Json{ { "key", "offsetX" }, { "label", "Moved across" }, { "min", -960 }, { "max", 960 }, { "step", 10 }, { "unit", "px" } });
    CHECK(fields[10]["unit"] == "×");
    CHECK(fields[16]["choices"][2] == Json{ { "value", "ratio" }, { "label", "Most value per weight" } });
    CHECK(fields[17] == Json{ { "key", "keyTakeAll" }, { "label", "Take All key" }, { "kind", "key" } });
    CHECK(fields[18] == Json{ { "key", "keySearch" }, { "label", "Search key" }, { "kind", "key" } });

    // What the panel shows as the key's value comes from the defaults.
    Lodestar::Core::SettingsStore store;
    store.Declare("quickloot", SettingDefaults());
    store.Describe("quickloot", { { "title", "FastLoot" }, { "fields", fields } });
    const Json panel = store.Panel();
    CHECK(panel[0]["fields"][17]["kind"] == "key");
    CHECK(panel[0]["fields"][17]["value"] == "KeyR");
}

TEST_CASE("a container with items shows; switched off, locked, blocked, living, summoned never", "[quickloot]")
{
    CHECK(Shows(Chest(), Settings()));
    CHECK(Shows(Body(), Settings()));
    CHECK_FALSE(Shows(Chest(), Settings({ { "enabled", false } })));

    Facts locked = Chest();
    locked.locked = true;
    CHECK_FALSE(Shows(locked, Settings()));

    Facts blocked = Chest();
    blocked.blocked = true;
    CHECK_FALSE(Shows(blocked, Settings()));

    Facts living;
    living.living = true;
    CHECK_FALSE(Shows(living, Settings()));

    Facts summoned = Body();
    summoned.summoned = true;
    CHECK_FALSE(Shows(summoned, Settings()));

    CHECK_FALSE(Shows(Facts{}, Settings()));  // neither a container nor a body: a door, a plant
}

TEST_CASE("combat, third person, mounted and empty follow their settings", "[quickloot]")
{
    Facts combat = Chest();
    combat.combat = true;
    CHECK(Shows(combat, Settings()));
    CHECK_FALSE(Shows(combat, Settings({ { "inCombat", false } })));

    Facts third = Chest();
    third.thirdPerson = true;
    CHECK(Shows(third, Settings()));
    CHECK_FALSE(Shows(third, Settings({ { "thirdPerson", false } })));

    Facts mounted = Chest();
    mounted.mounted = true;
    CHECK_FALSE(Shows(mounted, Settings()));
    CHECK(Shows(mounted, Settings({ { "mounted", true } })));

    Facts empty = Chest();
    empty.empty = true;
    CHECK_FALSE(Shows(empty, Settings()));
    CHECK(Shows(empty, Settings({ { "whenEmpty", true } })));
}

TEST_CASE("bodies, animals and dragons follow their switches", "[quickloot]")
{
    CHECK_FALSE(Shows(Body(), Settings({ { "bodies", false } })));

    Facts wolf = Body();
    wolf.animal = true;
    CHECK(Shows(wolf, Settings({ { "bodies", false } })));
    CHECK_FALSE(Shows(wolf, Settings({ { "animals", false } })));

    Facts dragon = Body();
    dragon.dragon = true;
    CHECK(Shows(dragon, Settings({ { "bodies", false }, { "animals", false } })));
    CHECK_FALSE(Shows(dragon, Settings({ { "dragons", false } })));

    // A container is no body: the three switches leave it alone.
    CHECK(Shows(Chest(), Settings({ { "bodies", false }, { "animals", false }, { "dragons", false } })));
}

TEST_CASE("an object keeps its index under one id; a new object gets the next; a new id forgets them", "[quickloot]")
{
    Indexes indexes;
    indexes.Begin(1);
    CHECK(indexes.Of(0x12) == 0);
    CHECK(indexes.Of(0x34) == 1);
    CHECK(indexes.Of(0x12) == 0);
    CHECK(indexes.Of(0x56) == 2);
    indexes.Begin(1);  // the same target read again
    CHECK(indexes.Of(0x34) == 1);
    indexes.Begin(2);
    // A new number: a select the page sent for the last target names nothing of this one.
    CHECK(indexes.Of(0x56) == 3);
    CHECK(indexes.Of(0x12) == 4);
}

TEST_CASE("a taken object's index is not given to the next new one", "[quickloot]")
{
    Indexes indexes;
    indexes.Begin(1);
    CHECK(indexes.Of(0xA) == 0);
    CHECK(indexes.Of(0xB) == 1);
    // 0xB is taken, so the next read holds only 0xA, and then 0xC is added.
    indexes.Begin(1);
    CHECK(indexes.Of(0xA) == 0);
    CHECK(indexes.Of(0xC) == 2);
}

TEST_CASE("Refused: Activate's key, the other key, Escape and nothing", "[quickloot]")
{
    const std::vector<std::string> activate{ "KeyE" };
    CHECK(Refused("KeyE", activate, "KeyQ"));
    CHECK(Refused("KeyQ", activate, "KeyQ"));
    CHECK(Refused("Escape", activate, "KeyQ"));
    CHECK(Refused("", activate, "KeyQ"));
    CHECK_FALSE(Refused("KeyT", activate, "KeyQ"));
}

TEST_CASE("the message is the contract's", "[quickloot]")
{
    State state;
    state.id = 1;
    state.title = "Thief Cache";
    Item arrow;
    arrow.index = 0;
    arrow.text = "Iron Arrow";
    arrow.count = 10;
    arrow.type = 42;
    arrow.value = 1;
    arrow.weight = 0.0;
    arrow.art = "arrow";
    state.items.push_back(arrow);
    state.carryNow = 132;
    state.carryMost = 1387;
    state.take = { "KeyE" };
    state.takeAll = { "KeyR" };
    state.search = { "KeyQ" };
    state.settings = Settings();

    const std::string text = Message(state);
    // The contract's example, word for word apart from how a number is written.
    const Json example = Json::parse(R"({"id":1,"title":"Thief Cache","steal":false,"empty":false,"items":[{"index":0,"text":"Iron Arrow","count":10,"type":42,"value":1,"weight":0,"art":"arrow","stolen":false,"enchanted":0,"book":"","quest":false,"gold":false}],"carry":{"now":132,"most":1387},"device":"keys","keys":{"take":["KeyE"],"takeAll":["KeyR"],"search":["KeyQ"]},"pad":{"take":"A","takeAll":"X","search":"Back"},"settings":{"anchor":"center","offsetX":370,"offsetY":-35,"scale":1,"opacity":100,"emptyOpacity":30,"minRows":0,"maxRows":7,"columns":"vwr","sort":"default"}})");
    CHECK(Json::parse(text) == example);
    // In the contract's order.
    CHECK(text.starts_with(R"({"id":1,"title":"Thief Cache","steal":false,"empty":false,"items":[{"index":0,"text":"Iron Arrow")"));
    CHECK(text.find(R"("pad":{"take":"A","takeAll":"X","search":"Back"},"settings":{"anchor":"center")") != std::string::npos);

    // No weight and no art: both are left out.
    state.items[0].weight.reset();
    state.items[0].art.clear();
    state.pad = true;
    const Json other = Json::parse(Message(state));
    CHECK_FALSE(other["items"][0].contains("weight"));
    CHECK_FALSE(other["items"][0].contains("art"));
    CHECK(other["device"] == "pad");
}

TEST_CASE("an empty state says empty and sends no items", "[quickloot]")
{
    State state;
    state.id = 3;
    state.title = "Barrel";
    state.settings = Settings();
    const Json message = Json::parse(Message(state));
    CHECK(message["empty"] == true);
    CHECK(message["items"] == Json::array());
}

TEST_CASE("the key plan takes the three keys, the arrows, the wheel and the pad's five", "[quickloot]")
{
    const KeyPlan plan = Plan(18, 19, 16);  // E, R, Q
    CHECK(plan.keyboard == std::vector<std::uint32_t>{ 18, 19, 16, 200, 208 });
    CHECK(plan.mouse == std::vector<std::uint32_t>{ 8, 9 });
    CHECK(plan.pad == std::vector<std::uint32_t>{ 0x1000, 0x4000, 0x0020, 0x0001, 0x0002 });

    // A key the game has not mapped is not taken.
    CHECK(Plan(0xFF, 19, 0).keyboard == std::vector<std::uint32_t>{ 19, 200, 208 });
}

TEST_CASE("two reads of the same target give each object the same index", "[quickloot]")
{
    // As Read numbers a target's objects: once for each read, under the target's id.
    const auto read = [](Indexes& a_indexes, std::uint64_t a_id, const std::vector<std::uint32_t>& a_forms) {
        a_indexes.Begin(a_id);
        std::vector<std::uint32_t> numbers;
        for (const auto form : a_forms) {
            numbers.push_back(a_indexes.Of(form));
        }
        return numbers;
    };
    Indexes indexes;
    const auto first = read(indexes, 7, { 0x100, 0x200, 0x300 });
    CHECK(read(indexes, 7, { 0x100, 0x200, 0x300 }) == first);
    // 0x200 was taken: the others keep theirs, in whatever order the game lists them.
    CHECK(read(indexes, 7, { 0x300, 0x100 }) == std::vector<std::uint32_t>{ first[2], first[0] });
}

TEST_CASE("a stale selection finds no object", "[quickloot]")
{
    const std::vector<std::pair<std::uint32_t, std::uint32_t>> listed{ { 0, 0x100 }, { 2, 0x300 } };
    CHECK(FormAt(listed, 2) == std::optional<std::uint32_t>{ 0x300 });
    CHECK(FormAt(listed, 0) == std::optional<std::uint32_t>{ 0x100 });
    CHECK_FALSE(FormAt(listed, 1).has_value());  // taken, or taken by someone else
    CHECK_FALSE(FormAt({}, 0).has_value());
}

TEST_CASE("dropped references get distinct stable indexes from inventory stacks of the same form", "[quickloot]")
{
    Indexes indexes;
    indexes.Begin(1);
    const auto inBag = indexes.Of(0x12EB7);
    const auto dropA = indexes.Of(0x12EB7, 0x100001);
    const auto dropB = indexes.Of(0x12EB7, 0x100002);
    CHECK(inBag != dropA);
    CHECK(dropA != dropB);
    CHECK(inBag != dropB);

    // Same target reread: every handle keeps its own index.
    indexes.Begin(1);
    CHECK(indexes.Of(0x12EB7, 0x100002) == dropB);
    CHECK(indexes.Of(0x12EB7) == inBag);
    CHECK(indexes.Of(0x12EB7, 0x100001) == dropA);

    // New target forgets them and continues numbering.
    indexes.Begin(2);
    CHECK(indexes.Of(0x12EB7, 0x100001) > dropB);
}

TEST_CASE("ItemAt resolves dropped and container items and returns null for stale selections", "[quickloot]")
{
    Item bag;
    bag.index = 0;
    bag.form = 0x100;

    Item dropped;
    dropped.index = 3;
    dropped.form = 0x100;
    dropped.drop = 0x200005;

    const std::vector<Item> items{ bag, dropped };
    const Item*             foundBag = ItemAt(items, 0);
    REQUIRE(foundBag != nullptr);
    CHECK(foundBag->form == 0x100);
    CHECK(foundBag->drop == 0);

    const Item* foundDrop = ItemAt(items, 3);
    REQUIRE(foundDrop != nullptr);
    CHECK(foundDrop->form == 0x100);
    CHECK(foundDrop->drop == 0x200005);

    CHECK(ItemAt(items, 1) == nullptr);
    CHECK(ItemAt({}, 0) == nullptr);

    // The message contract never sends the internal drop handle.
    State state;
    state.id = 4;
    state.title = "Skeleton";
    dropped.text = "Ancient Nord Sword";
    dropped.count = 1;
    state.items.push_back(dropped);
    state.settings = Settings();
    const Json sent = Json::parse(Message(state));
    CHECK_FALSE(sent["items"][0].contains("drop"));
}

TEST_CASE("the key plan follows a rebound key", "[quickloot]")
{
    const KeyPlan plan = Plan(18, 20, 16);  // E, T, Q
    CHECK(std::ranges::find(plan.keyboard, 20u) != plan.keyboard.end());
    CHECK(std::ranges::find(plan.keyboard, 19u) == plan.keyboard.end());
}

TEST_CASE("the control group bit is the lowest one above the game's that no mapping carries", "[quickloot]")
{
    // The game's own groups (bits 0 to 11) and mappings with no group (the top bit alone) leave bit 12 free.
    CHECK(FreeGroupBit({ 0x1, 0x4, 0x800, 0x80000000 }) == std::optional<std::uint32_t>{ 1u << 12 });
    // Another mod's group on bit 12: the next one.
    CHECK(FreeGroupBit({ 0x4 | (1u << 12) }) == std::optional<std::uint32_t>{ 1u << 13 });
    // Nothing free from 12 to 30.
    CHECK_FALSE(FreeGroupBit({ 0x7FFFF000 }).has_value());
}
