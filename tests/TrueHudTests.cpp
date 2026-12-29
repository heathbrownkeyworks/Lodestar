#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>

#include "core/TrueHudRules.h"

using namespace Lodestar::Core::TrueHudRules;

TEST_CASE("truehud: HexColor masks upper byte and zero-pads")
{
    CHECK(HexColor(0x000000u) == "#000000");
    CHECK(HexColor(0x00FF0Au) == "#00ff0a");
    CHECK(HexColor(0xFFA600u) == "#ffa600");
    CHECK(HexColor(0x803366FFu) == "#3366ff");
}

TEST_CASE("truehud: EvaluateSpecial handles specialMode=false (0->max, Valhalla Stun)")
{
    // At rest (0) out of combat -> hidden.
    const auto rest = EvaluateSpecial(0.0f, 100.0f, false, false);
    CHECK(rest.value == 0);
    CHECK(rest.max == 100);
    CHECK(rest.share == 0.0f);
    CHECK_FALSE(rest.visible);

    // At rest (0) in combat -> visible.
    const auto combatRest = EvaluateSpecial(0.0f, 100.0f, false, true);
    CHECK(combatRest.visible);

    // At rest (0) with alwaysShow -> visible.
    CHECK(EvaluateSpecial(0.0f, 100.0f, false, false, true).visible);

    // Partially filled out of combat -> visible, rounded up so sliver never shows as 0.
    const auto sliver = EvaluateSpecial(0.25f, 100.0f, false, false);
    CHECK(sliver.value == 1);
    CHECK(sliver.max == 100);
    CHECK(sliver.visible);

    // Clamped above max.
    const auto over = EvaluateSpecial(150.0f, 100.0f, false, false);
    CHECK(over.value == 100);
    CHECK(over.max == 100);
    CHECK(over.share == 1.0f);
    CHECK(over.visible);
}

TEST_CASE("truehud: EvaluateSpecial handles specialMode=true (max->0, Poise)")
{
    // At rest (full) out of combat -> hidden.
    const auto full = EvaluateSpecial(80.0f, 80.0f, true, false);
    CHECK(full.value == 80);
    CHECK(full.max == 80);
    CHECK(full.share == 1.0f);
    CHECK_FALSE(full.visible);

    // At rest (full) in combat -> visible.
    CHECK(EvaluateSpecial(80.0f, 80.0f, true, true).visible);

    // Damaged out of combat -> visible.
    const auto damaged = EvaluateSpecial(45.5f, 80.0f, true, false);
    CHECK(damaged.value == 46);
    CHECK(damaged.max == 80);
    CHECK(damaged.visible);
}

TEST_CASE("truehud: EvaluateSpecial rejects invalid or zero max values")
{
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float inf = std::numeric_limits<float>::infinity();
    CHECK_FALSE(EvaluateSpecial(10.0f, 0.0f, false, true).visible);
    CHECK_FALSE(EvaluateSpecial(10.0f, 0.4f, false, true).visible);
    CHECK_FALSE(EvaluateSpecial(nan, 100.0f, false, true).visible);
    CHECK_FALSE(EvaluateSpecial(10.0f, inf, false, true).visible);
    CHECK(EvaluateSpecial(nan, 100.0f, false, true).max == 0);
}

TEST_CASE("truehud: RegistryState ownership, targets, pinned bars, bosses, visuals, and ClearSession")
{
    RegistryState state;
    constexpr std::uint32_t kModA = 10;
    constexpr std::uint32_t kModB = 20;

    // Target control lifecycle.
    CHECK(state.TargetOwner() == kNoOwner);
    CHECK(state.SetTarget(kModA, 1001) == ControlResult::kNotOwner);
    CHECK(state.RequestTargetControl(kModA) == ControlResult::kOk);
    CHECK(state.TargetOwner() == kModA);
    CHECK(state.RequestTargetControl(kModA) == ControlResult::kAlreadyGiven);
    CHECK(state.RequestTargetControl(kModB) == ControlResult::kAlreadyTaken);
    CHECK(state.SetTarget(kModB, 1002) == ControlResult::kNotOwner);
    CHECK(state.SetTarget(kModA, 1001) == ControlResult::kOk);
    CHECK(state.SetSoftTarget(kModA, 1002) == ControlResult::kOk);
    CHECK(state.Target() == 1001);
    CHECK(state.SoftTarget() == 1002);
    CHECK(state.ReleaseTargetControl(kModB) == ControlResult::kNotOwner);
    CHECK(state.ReleaseTargetControl(kModA) == ControlResult::kOk);
    CHECK(state.Target() == 0);
    CHECK(state.SoftTarget() == 0);
    CHECK(state.RequestTargetControl(kModB) == ControlResult::kOk);

    // Special control lifecycle.
    CHECK(state.RequestSpecialControl(kModA) == ControlResult::kOk);
    CHECK(state.RequestSpecialControl(kModB) == ControlResult::kAlreadyTaken);
    CHECK(state.RequestSpecialControl(kModA) == ControlResult::kAlreadyGiven);
    CHECK(state.ReleaseSpecialControl(kModB) == ControlResult::kNotOwner);

    // Pinned info bars dedupe and preserve order.
    state.AddInfoBar(0);
    state.AddInfoBar(501);
    state.AddInfoBar(502);
    state.AddInfoBar(501);
    CHECK(state.PinnedInfoBars().size() == 2);
    CHECK(state.HasPinnedInfoBar(501));
    state.RemoveInfoBar(501);
    CHECK_FALSE(state.HasPinnedInfoBar(501));
    CHECK(state.HasPinnedInfoBar(502));

    // Boss queue (Option A).
    state.AddBoss(701);
    state.AddBoss(702);
    state.AddBoss(701);
    CHECK(state.PrimaryBoss() == 701);
    CHECK(state.HasBoss(702));
    state.RemoveBoss(701);
    CHECK(state.PrimaryBoss() == 702);

    // Color overrides and monotonic flash sequences.
    state.OverrideColor(801, BarSlot::kSpecial, ColorKind::kBar, 0xFF3300u);
    state.OverrideColor(801, BarSlot::kSpecial, ColorKind::kFlash, 0xFFFFFFu);
    state.RecordFlash(801, BarSlot::kSpecial, false);
    const auto vis1 = state.VisualOf(801, BarSlot::kSpecial);
    CHECK(vis1.bar == 0xFF3300u);
    CHECK(vis1.flash == 0xFFFFFFu);
    CHECK(vis1.flashSeq == 1);
    CHECK_FALSE(vis1.flashLong);

    state.RecordFlash(801, BarSlot::kSpecial, true);
    const auto vis2 = state.VisualOf(801, BarSlot::kSpecial);
    CHECK(vis2.flashSeq == 2);
    CHECK(vis2.flashLong);

    state.RevertColor(801, BarSlot::kSpecial, ColorKind::kBar);
    CHECK_FALSE(state.VisualOf(801, BarSlot::kSpecial).bar.has_value());
    CHECK(state.VisualOf(801, BarSlot::kSpecial).flash == 0xFFFFFFu);

    // ClearSession wipes per-actor state while preserving plugin control owners.
    CHECK(state.SetTarget(kModB, 999) == ControlResult::kOk);
    state.ClearSession();
    CHECK(state.TargetOwner() == kModB);
    CHECK(state.SpecialOwner() == kModA);
    CHECK(state.Target() == 0);
    CHECK(state.PinnedInfoBars().empty());
    CHECK(state.PrimaryBoss() == 0);
    CHECK_FALSE(state.VisualOf(801, BarSlot::kSpecial).Any());
}
