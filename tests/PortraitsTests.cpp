#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>

#include "surfaces/portraits/Crop.h"
#include "surfaces/portraits/CustomImport.h"
#include "surfaces/portraits/Files.h"
#include "surfaces/portraits/Fingerprint.h"
#include "surfaces/portraits/Party.h"
#include "surfaces/portraits/Pixels.h"
#include "surfaces/portraits/Settle.h"

using namespace Lodestar::Portraits;

TEST_CASE("fingerprint: the same look gives the same number, whatever the order of its parts", "[portraits]")
{
    LookParts a{ "Skyrim.esm|013746", 1, 50.0f, { "x|1|a.nif", "x|2|b.nif" }, { "h|1" }, { "Hair|hair.dds|0.5,0.2,0.1", "Head|head.dds|1,1,1" } };
    LookParts b = a;
    std::ranges::reverse(b.worn);
    std::ranges::reverse(b.shapes);
    CHECK(Fingerprint(a) == Fingerprint(b));
}

TEST_CASE("fingerprint: a hair colour or a weight changes it; noise in the weight does not", "[portraits]")
{
    LookParts a{ "r", 1, 50.0f, {}, {}, { "Hair|hair.dds|0.5,0.2,0.1" } };
    LookParts tint = a;
    tint.shapes[0] = "Hair|hair.dds|0.6,0.2,0.1";
    LookParts heavy = a;
    heavy.weight = 51.0f;
    LookParts noise = a;
    noise.weight = 50.004f;
    CHECK(Fingerprint(a) != Fingerprint(tint));
    CHECK(Fingerprint(a) != Fingerprint(heavy));
    CHECK(Fingerprint(a) == Fingerprint(noise));
}

TEST_CASE("fingerprint: parts are kept apart, so one part split in two is another look", "[portraits]")
{
    LookParts one{ "r", 0, 0.0f, { "ab" }, {}, {} };
    LookParts two{ "r", 0, 0.0f, { "a", "b" }, {}, {} };
    LookParts moved{ "r", 0, 0.0f, {}, { "ab" }, {} };
    CHECK(Fingerprint(one) != Fingerprint(two));
    CHECK(Fingerprint(one) != Fingerprint(moved));
}

TEST_CASE("fingerprint: hex is 16 lowercase digits", "[portraits]")
{
    CHECK(Hex(0xABCull) == "0000000000000abc");
}

TEST_CASE("files: keys differ by plugin and form, and are safe file names", "[portraits]")
{
    CHECK(FollowerKey("CS_KelsaIceheart.esp", 0x1018) == "cs_kelsaiceheart.esp-001018");
    CHECK(FollowerKey("My Mod.esp", 0x1018) == "my_mod.esp-001018");
    CHECK(FollowerKey("Other.esp", 0x1018) != FollowerKey("CS_KelsaIceheart.esp", 0x1018));
    CHECK(FollowerKey("CS_KelsaIceheart.esp", 0x1019) != FollowerKey("CS_KelsaIceheart.esp", 0x1018));
    CHECK(RuntimeKey(0xFF000ABC) == "runtime-ff000abc");
    CHECK(PlayerKey(0x1234) == "player-0000000000001234");
    CHECK(FileName("player-0000000000001234", 0xABC) == "player-0000000000001234-0000000000000abc.png");
}

TEST_CASE("files: Stale finds a key's other pictures and nothing else", "[portraits]")
{
    const auto dir = std::filesystem::temp_directory_path() / "lodestar-portraits-stale";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const std::string old = "a-00000000000000aa.png";
    const std::string keep = "a-00000000000000bb.png";
    for (const auto* name : { old.c_str(), keep.c_str(), "a-b-00000000000000cc.png", "a-00000000000000dd.png.tmp", "notes.txt" }) {
        std::ofstream(dir / name) << "x";
    }

    const auto stale = Stale(dir, "a", keep);

    REQUIRE(stale.size() == 1);
    CHECK(stale[0].filename() == old);
    std::filesystem::remove_all(dir);
}

TEST_CASE("files: Stale on a folder that does not exist is empty", "[portraits]")
{
    CHECK(Stale(std::filesystem::temp_directory_path() / "lodestar-no-such-folder", "a", "").empty());
}

namespace
{
    constexpr std::uint32_t A = 0x0A, B = 0x0B, C = 0x0C;

    std::vector<std::uint32_t> Forms(const Party& a_party)
    {
        std::vector<std::uint32_t> forms;
        for (const auto& member : a_party.Members()) {
            forms.push_back(member.form);
        }
        return forms;
    }

    std::vector<std::uint32_t> Joining(Party& a_party, std::initializer_list<std::uint32_t> a_now)
    {
        const std::vector<std::uint32_t> now(a_now);
        return a_party.Join(now);
    }

    const Standing kStaying{ true, true, false };
}

TEST_CASE("party: followers join in the order they are first seen, once", "[portraits]")
{
    Party party;
    Joining(party, { A, B });
    const auto joined = Joining(party, { B, A, C });
    CHECK(Forms(party) == std::vector<std::uint32_t>{ A, B, C });
    CHECK(joined == std::vector<std::uint32_t>{ C });
}

TEST_CASE("party: a follower who is away keeps their slot", "[portraits]")
{
    Party party;
    Joining(party, { A, B });
    Joining(party, { B });
    const auto left = party.Prune([](std::uint32_t) { return kStaying; });
    CHECK(left.empty());
    CHECK(Forms(party) == std::vector<std::uint32_t>{ A, B });
}

TEST_CASE("party: dismissed or dead leaves", "[portraits]")
{
    Party party;
    Joining(party, { A, B });
    const auto left = party.Prune([](std::uint32_t a_form) { return a_form == A ? Standing{ true, false, false } : Standing{ true, true, true }; });
    CHECK(left == std::vector<std::uint32_t>{ A, B });
    CHECK(party.Members().empty());
}

TEST_CASE("party: a follower whose reference is gone leaves", "[portraits]")
{
    Party party;
    Joining(party, { A, B });
    party.Prune([](std::uint32_t a_form) { return a_form == A ? Standing{ false, false, false } : kStaying; });
    CHECK(Forms(party) == std::vector<std::uint32_t>{ B });
}

TEST_CASE("party: one who left and comes back joins at the end", "[portraits]")
{
    Party party;
    Joining(party, { A, B });
    party.Prune([](std::uint32_t a_form) { return a_form == A ? Standing{ true, false, false } : kStaying; });
    Joining(party, { A });
    CHECK(Forms(party) == std::vector<std::uint32_t>{ B, A });
}

TEST_CASE("party: Restore keeps the saved order, retakes, lock state, and new joins go after it", "[portraits]")
{
    Party party;
    party.Restore({ { B, 1, 0, 3, true }, { A, 0, 0, 1, false } });
    CHECK(Forms(party) == std::vector<std::uint32_t>{ A, B });
    REQUIRE(party.Find(A));
    REQUIRE(party.Find(B));
    CHECK(party.Find(A)->retakes == 1);
    CHECK_FALSE(party.Find(A)->locked);
    CHECK(party.Find(B)->retakes == 3);
    CHECK(party.Find(B)->locked);
    Joining(party, { C });
    CHECK(Forms(party) == std::vector<std::uint32_t>{ A, B, C });
    REQUIRE(party.Find(C));
    CHECK(party.Find(C)->joined == 2);
    CHECK(party.Find(C)->retakes == 0);
    CHECK_FALSE(party.Find(C)->locked);
}

namespace
{
    constexpr std::uint64_t kA = 0xA, kB = 0xB, kC = 0xC;
}

TEST_CASE("settle: a look with an up-to-date picture needs nothing", "[portraits]")
{
    Settle settle;
    CHECK(settle.Check(0, kA, kA, true) == Step::kNothing);
}

TEST_CASE("settle: a new look waits a second unchanged, then captures", "[portraits]")
{
    Settle settle;
    CHECK(settle.Check(0, kA, kB, true) == Step::kWait);
    CHECK(settle.Check(999, kA, kB, true) == Step::kWait);
    CHECK(settle.Check(1000, kA, kB, true) == Step::kCapture);
}

TEST_CASE("settle: a look still changing restarts the second", "[portraits]")
{
    Settle settle;
    CHECK(settle.Check(0, kA, kB, true) == Step::kWait);
    CHECK(settle.Check(500, kC, kB, true) == Step::kWait);
    CHECK(settle.Check(1000, kC, kB, true) == Step::kWait);
    CHECK(settle.Check(1500, kC, kB, true) == Step::kCapture);
}

TEST_CASE("settle: not calm holds the capture", "[portraits]")
{
    Settle settle;
    CHECK(settle.Check(0, kA, kB, true) == Step::kWait);
    CHECK(settle.Check(5000, kA, kB, false) == Step::kWait);
    CHECK(settle.Check(5001, kA, kB, true) == Step::kCapture);
}

TEST_CASE("settle: no picture yet is a change", "[portraits]")
{
    Settle settle;
    CHECK(settle.Check(0, kA, 0, true) == Step::kWait);
    CHECK(settle.Check(1000, kA, 0, true) == Step::kCapture);
}

TEST_CASE("settle: a failed capture waits 30 seconds before trying the same look again", "[portraits]")
{
    Settle settle;
    CHECK(settle.Check(0, kA, kB, true) == Step::kWait);
    CHECK(settle.Check(1000, kA, kB, true) == Step::kCapture);
    settle.Failed(1000);
    CHECK(settle.Check(4000, kA, kB, true) == Step::kWait);
    CHECK(settle.Check(30999, kA, kB, true) == Step::kWait);
    CHECK(settle.Check(31000, kA, kB, true) == Step::kCapture);
}

TEST_CASE("settle: each failure doubles the wait", "[portraits]")
{
    Settle settle;
    settle.Check(0, kA, kB, true);
    settle.Check(1000, kA, kB, true);
    settle.Failed(1000);
    settle.Check(31000, kA, kB, true);
    settle.Failed(31000);
    CHECK(settle.Check(90999, kA, kB, true) == Step::kWait);
    CHECK(settle.Check(91000, kA, kB, true) == Step::kCapture);
}

TEST_CASE("settle: a new look after a failure is tried after its own second", "[portraits]")
{
    Settle settle;
    settle.Check(0, kA, kB, true);
    settle.Check(1000, kA, kB, true);
    settle.Failed(1000);
    CHECK(settle.Check(2000, kC, kB, true) == Step::kWait);
    CHECK(settle.Check(3000, kC, kB, true) == Step::kCapture);
}

TEST_CASE("settle: ReadyAt says when a waiting look can next be captured", "[portraits]")
{
    Settle settle;
    CHECK(settle.ReadyAt() == 0);
    settle.Check(500, kA, kB, true);
    CHECK(settle.ReadyAt() == 500 + kSettleMs);
    settle.Check(1500, kA, kB, true);
    settle.Failed(1500);
    CHECK(settle.ReadyAt() == 1500 + 30000);
    settle.Check(2000, kA, kA, true);
    CHECK(settle.ReadyAt() == 0);
}

TEST_CASE("worn weapons: the nodes the game hangs weapons, quivers and shields on", "[portraits]")
{
    CHECK(WornWeaponNode("WeaponBack"));
    CHECK(WornWeaponNode("WeaponSword"));
    CHECK(WornWeaponNode("QUIVER"));
    CHECK(WornWeaponNode("SHIELD"));
    CHECK(WornWeaponNode("ShieldBack"));
    CHECK_FALSE(WornWeaponNode("NPC Head [Head]"));
    CHECK_FALSE(WornWeaponNode("NPC R Hand [RHnd]"));
    CHECK_FALSE(WornWeaponNode(""));
}

TEST_CASE("pixels: a blended picture's colour is divided back out of its alpha", "[portraits]")
{
    std::vector<std::uint8_t> rgba{ 64, 32, 16, 128, 10, 20, 30, 0, 200, 100, 50, 255 };
    Unpremultiply(rgba);
    CHECK(rgba == std::vector<std::uint8_t>{ 128, 64, 32, 128, 10, 20, 30, 0, 200, 100, 50, 255 });
}

TEST_CASE("crop: FrameHead centers on NPCEyeBone with scaled vertical drop and falls back cleanly", "[portraits]")
{
    // Standard XPMSSE head -> eye offset (~8.1 forward, ~3.7 up) turned ~20 deg right:
    // FrameHead anchors horizontally on the eye bone so the face stays centered, and drops kEyeDrop below eye Z.
    const auto framed = FrameHead({ 0.0f, 0.0f, 100.0f }, Vec3{ 2.8f, 7.6f, 103.7f }, 1.0f);
    CHECK(framed.center.x == 2.8f);
    CHECK(framed.center.y == 7.6f);
    CHECK(framed.center.z == 103.7f - kEyeDrop);
    CHECK(framed.halfHeight == kHalfHeight);

    // Tall race scale scales both the vertical drop and crop half-height proportionally.
    const auto tall = FrameHead({ 0.0f, 0.0f, 100.0f }, Vec3{ 0.0f, 8.5f, 104.0f }, 1.1f);
    CHECK(tall.center.z == 104.0f - kEyeDrop * 1.1f);
    CHECK(tall.halfHeight == kHalfHeight * 1.1f);

    // Missing or bogus (too far / at origin) eye bone falls back to NPC Head [Head] + kFaceLift.
    const auto noEye = FrameHead({ 10.0f, 20.0f, 100.0f }, std::nullopt, 1.0f);
    CHECK(noEye.center.x == 10.0f);
    CHECK(noEye.center.y == 20.0f);
    CHECK(noEye.center.z == 100.0f + kFaceLift);

    const auto badEye = FrameHead({ 10.0f, 20.0f, 100.0f }, Vec3{ 0.0f, 0.0f, 0.0f }, 1.0f);
    CHECK(badEye.center.x == 10.0f);
    CHECK(badEye.center.z == 100.0f + kFaceLift);
}

TEST_CASE("crop: CheckPose requires front-facing eye-level poses and rejects profiles, bowed heads, and out-of-range", "[portraits]")
{
    // Head at origin facing +Y, camera straight in front at Y = 100.
    const auto front = CheckPose({ 0.0f, 100.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f });
    CHECK(front.ok);
    CHECK(front.facingDot > 0.99f);
    CHECK(front.cameraUp.z > 0.99f);
    CHECK(front.toCam.y > 0.99f);
    CHECK(front.faceForward.y > 0.99f);

    // Slight ~15-degree turn: accepted for both followers and the player.
    CHECK(CheckPose({ 26.0f, 97.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, kMinFacingDot).ok);
    CHECK(CheckPose({ 26.0f, 97.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, kPlayerMinFacingDot).ok);

    // ~20-degree turn: acceptable for a follower, rejected by the stricter player front-facing threshold (~16 deg).
    CHECK(CheckPose({ 34.0f, 94.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, kMinFacingDot).ok);
    CHECK_FALSE(CheckPose({ 34.0f, 94.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, kPlayerMinFacingDot).ok);

    // 45-degree, 60-degree, pure side profile, and back of head: all rejected.
    CHECK_FALSE(CheckPose({ 70.0f, 70.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }).ok);
    CHECK_FALSE(CheckPose({ 87.0f, 50.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }).ok);
    CHECK_FALSE(CheckPose({ 100.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }).ok);
    CHECK_FALSE(CheckPose({ 0.0f, -100.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }).ok);

    // Steep top-down angle (> ~20 degrees): rejected.
    CHECK_FALSE(CheckPose({ 0.0f, 80.0f, 80.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }).ok);
    CHECK_FALSE(CheckPose({ 0.0f, 90.0f, 45.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }).ok);

    // Camera slightly above eye level (+15 deg) with a level head passes, but a head bowed down (-20 deg) fails.
    CHECK(CheckPose({ 0.0f, 97.0f, 26.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, kPlayerMinFacingDot).ok);
    CHECK_FALSE(CheckPose({ 0.0f, 97.0f, 26.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 0.94f, -0.34f }, kPlayerMinFacingDot).ok);

    // Too close or too far: rejected.
    CHECK_FALSE(CheckPose({ 0.0f, 10.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }).ok);
    CHECK_FALSE(CheckPose({ 0.0f, 500.0f, 0.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }).ok);
}

TEST_CASE("crop: ComputeCrop turns bottom-up screen coords into a centered top-down pixel square", "[portraits]")
{
    // 1920x1080 screen; head centered at x=0.5, bottom-up y=0.6 (top-down y=0.4 -> 432 px);
    // top/bottom +/- 0.15 in y -> 0.30 * 1080 = 324 px square.
    const auto rect = ComputeCrop({ true, 0.5f, 0.6f, 0.5f }, { true, 0.5f, 0.75f, 0.5f }, { true, 0.5f, 0.45f, 0.5f }, 1920, 1080);
    REQUIRE(rect.has_value());
    CHECK(rect->side == 324);
    CHECK(rect->left == 960 - 162);
    CHECK(rect->top == 432 - 162);

    // Too small (< kMinCropPx): rejected.
    CHECK_FALSE(ComputeCrop({ true, 0.5f, 0.5f, 0.5f }, { true, 0.5f, 0.53f, 0.5f }, { true, 0.5f, 0.47f, 0.5f }, 1920, 1080).has_value());

    // Clipped by top edge: rejected.
    CHECK_FALSE(ComputeCrop({ true, 0.5f, 0.95f, 0.5f }, { true, 0.5f, 1.05f, 0.5f }, { true, 0.5f, 0.85f, 0.5f }, 1920, 1080).has_value());

    // Behind camera: rejected.
    CHECK_FALSE(ComputeCrop({ false, 0.5f, 0.5f, 0.5f }, { true, 0.5f, 0.65f, 0.5f }, { true, 0.5f, 0.35f, 0.5f }, 1920, 1080).has_value());
}

TEST_CASE("crop: IsPoseSteady accepts small breathing sway and rejects camera orbit and head turns", "[portraits]")
{
    const SteadyPose base{ 0.50f, 0.50f, { 0.0f, 1.0f, 0.0f }, { 0.0f, 1.0f, 0.0f } };

    // Small sway (~1 deg): steady.
    const SteadyPose slight{ 0.505f, 0.498f, { 0.017f, 0.99985f, 0.0f }, { -0.017f, 0.99985f, 0.0f } };
    CHECK(IsPoseSteady(base, slight));

    // Screen center jumped: not steady.
    CHECK_FALSE(IsPoseSteady(base, { 0.55f, 0.50f, base.toCam, base.faceForward }));

    // Camera orbited 6 degrees around the head (even though screen center did not move): not steady.
    CHECK_FALSE(IsPoseSteady(base, { 0.50f, 0.50f, { 0.1045f, 0.9945f, 0.0f }, base.faceForward }));

    // Head turned 6 degrees (even though screen center and camera did not move): not steady.
    CHECK_FALSE(IsPoseSteady(base, { 0.50f, 0.50f, base.toCam, { 0.1045f, 0.9945f, 0.0f } }));
}

TEST_CASE("crop: PoseHold waits for an orbit to stop before firing and requires consecutive steady frames", "[portraits]")
{
    PoseHold hold;
    const SteadyPose deg18{ 0.50f, 0.50f, { 0.309f, 0.951f, 0.0f }, { 0.0f, 1.0f, 0.0f } };
    const SteadyPose deg12{ 0.50f, 0.50f, { 0.208f, 0.978f, 0.0f }, { 0.0f, 1.0f, 0.0f } };
    const SteadyPose deg06{ 0.50f, 0.50f, { 0.105f, 0.995f, 0.0f }, { 0.0f, 1.0f, 0.0f } };
    const SteadyPose front{ 0.50f, 0.50f, { 0.000f, 1.000f, 0.0f }, { 0.0f, 1.0f, 0.0f } };

    // Orbiting from 18 deg to 0 deg keeps resetting the anchor even past kSteadyHoldMs.
    CHECK_FALSE(hold.Update(0, deg18));
    CHECK_FALSE(hold.Update(100, deg12));
    CHECK_FALSE(hold.Update(200, deg06));
    CHECK_FALSE(hold.Update(300, front));

    // Once stopped at front, it still waits the full hold duration and minimum frames.
    CHECK_FALSE(hold.Update(450, front));
    CHECK_FALSE(hold.Update(549, front));
    CHECK(hold.Update(550, front));

    // A single lag spike (> kSteadyHoldMs in 2 frames) still waits for kMinSteadyFrames.
    hold.Reset();
    CHECK_FALSE(hold.Update(1000, front));
    CHECK_FALSE(hold.Update(1500, front));
    CHECK(hold.Update(1516, front));
}

TEST_CASE("crop: AdjustWindow gives the player 4 seconds to adjust in the front arc and resets when leaving", "[portraits]")
{
    AdjustWindow adjust;
    CHECK_FALSE(adjust.Ready(0));

    // Camera swings into the front arc at t = 1000: not ready during the 4-second adjustment window.
    adjust.NoteFrontArc(1000);
    CHECK_FALSE(adjust.Ready(1000));
    CHECK_FALSE(adjust.Ready(4999));
    CHECK(adjust.RemainingMs(2500) == 2500);

    // Brief wobble away (< kPlayerAdjustResetMs) does not wipe out adjustment progress.
    adjust.NoteAway(2000);
    adjust.NoteFrontArc(2400);
    CHECK(adjust.Ready(5000));
    CHECK(adjust.RemainingMs(5000) == 0);

    // Leaving the front arc for >= kPlayerAdjustResetMs resets the window for next time.
    adjust.NoteAway(5000 + kPlayerAdjustResetMs);
    CHECK_FALSE(adjust.Ready(5000 + kPlayerAdjustResetMs));
    adjust.NoteFrontArc(10000);
    CHECK_FALSE(adjust.Ready(12000));
    CHECK(adjust.Ready(14000));
}

TEST_CASE("files: PlayerIdFrom is deterministic across reloads and differs across characters", "[portraits]")
{
    const auto a = PlayerIdFrom("Freya", "Skyrim.esm|013746", 1);
    const auto b = PlayerIdFrom("freya", "skyrim.esm|013746", 1);
    const auto otherName = PlayerIdFrom("Vulkus", "Skyrim.esm|013746", 1);
    const auto otherSex = PlayerIdFrom("Freya", "Skyrim.esm|013746", 0);
    const auto otherRace = PlayerIdFrom("Freya", "Skyrim.esm|013742", 1);
    CHECK(a != 0);
    CHECK(a == b);
    CHECK(a != otherName);
    CHECK(a != otherSex);
    CHECK(a != otherRace);
}

TEST_CASE("files: PortraitIndex roundtrips saved fingerprints and lock state and LatestOnDisk finds existing PNGs", "[portraits]")
{
    const auto dir = std::filesystem::temp_directory_path() / "lodestar-portraits-index-test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    PortraitIndex writer;
    writer.Set("player-0000000000001234", 0x4e4a402a8ead5c94ull, true);
    writer.Set("cs_kelsaiceheart.esp-001018", 0x434af047f8805afbull, false);
    writer.SetLocked("cs_kelsaiceheart.esp-001018", true);
    REQUIRE(writer.Save(dir));

    PortraitIndex reader;
    reader.Load(dir);
    REQUIRE(reader.Size() == 2);
    const auto p = reader.Find("player-0000000000001234");
    REQUIRE(p.has_value());
    CHECK(p->fingerprint == 0x4e4a402a8ead5c94ull);
    CHECK(p->locked);

    const auto f = reader.Find("cs_kelsaiceheart.esp-001018");
    REQUIRE(f.has_value());
    CHECK(f->fingerprint == 0x434af047f8805afbull);
    CHECK(f->locked);

    // LatestOnDisk recovers the fingerprint of an existing PNG for a character key.
    std::ofstream(dir / FileName("cs_kelsaiceheart.esp-001018", 0x434af047f8805afbull)) << "png";
    const auto latest = LatestOnDisk(dir, "cs_kelsaiceheart.esp-001018");
    REQUIRE(latest.has_value());
    CHECK(*latest == 0x434af047f8805afbull);
    CHECK_FALSE(LatestOnDisk(dir, "missing-key").has_value());

    std::filesystem::remove_all(dir);
}

TEST_CASE("files: PortraitIndex persists custom flag and clears it when unlocked", "[portraits]")
{
    const auto dir = std::filesystem::temp_directory_path() / "lodestar-portraits-custom-index-test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);

    PortraitIndex writer;
    writer.Set("player-0000000000001234", 0x1122334455667788ull, true, true, 0xaabbccddeeff0011ull);
    writer.Set("skyrim.esm-000a2c94", 0x9988776655443322ull, true, false, 0x1234567890abcdefull);
    REQUIRE(writer.Save(dir));

    PortraitIndex reader;
    reader.Load(dir);
    const auto customEntry = reader.Find("player-0000000000001234");
    REQUIRE(customEntry.has_value());
    CHECK(customEntry->locked);
    CHECK(customEntry->custom);
    CHECK(customEntry->look == 0xaabbccddeeff0011ull);

    const auto autoLocked = reader.Find("skyrim.esm-000a2c94");
    REQUIRE(autoLocked.has_value());
    CHECK(autoLocked->locked);
    CHECK_FALSE(autoLocked->custom);
    CHECK(autoLocked->look == 0x1234567890abcdefull);

    // Unlocking clears custom status as well.
    reader.SetLocked("player-0000000000001234", false);
    const auto unlocked = reader.Find("player-0000000000001234");
    REQUIRE(unlocked.has_value());
    CHECK_FALSE(unlocked->locked);
    CHECK_FALSE(unlocked->custom);

    std::filesystem::remove_all(dir);
}

TEST_CASE("custom import: ComputeCustomCrop centers, pans, zooms, and clamps invalid inputs", "[portraits]")
{
    CHECK(ComputeCustomCrop(0, 500, {}) == PixelSquare{ 0, 0, 0 });
    CHECK(ComputeCustomCrop(500, 0, {}) == PixelSquare{ 0, 0, 0 });

    // Landscape 1920x1080 at default 1x zoom -> centered 1080x1080 square.
    CHECK(ComputeCustomCrop(1920, 1080, { 1.0f, 0.0f, 0.0f }) == PixelSquare{ 420, 0, 1080 });
    // Pan left/right extremes.
    CHECK(ComputeCustomCrop(1920, 1080, { 1.0f, -1.0f, 0.0f }) == PixelSquare{ 0, 0, 1080 });
    CHECK(ComputeCustomCrop(1920, 1080, { 1.0f, 1.0f, 0.0f }) == PixelSquare{ 840, 0, 1080 });

    // Portrait 800x1200 at default 1x zoom -> centered 800x800, or top-aligned when offsetY = -1.
    CHECK(ComputeCustomCrop(800, 1200, { 1.0f, 0.0f, 0.0f }) == PixelSquare{ 0, 200, 800 });
    CHECK(ComputeCustomCrop(800, 1200, { 1.0f, 0.0f, -1.0f }) == PixelSquare{ 0, 0, 800 });
    CHECK(ComputeCustomCrop(800, 1200, { 1.0f, 0.0f, 1.0f }) == PixelSquare{ 0, 400, 800 });

    // Square 1000x1000 at 2x zoom -> 500x500 centered at (250, 250).
    CHECK(ComputeCustomCrop(1000, 1000, { 2.0f, 0.0f, 0.0f }) == PixelSquare{ 250, 250, 500 });
    // Out-of-bounds zoom and NaN offsets sanitize cleanly.
    const auto sane = SanitizeCrop({ 99.0f, std::numeric_limits<float>::quiet_NaN(), -5.0f });
    CHECK(sane.zoom == kCustomZoomMax);
    CHECK(sane.offsetX == 0.0f);
    CHECK(sane.offsetY == -1.0f);
}

TEST_CASE("custom import: extension filtering and fingerprinting", "[portraits]")
{
    CHECK(IsSupportedImageExtension(".png"));
    CHECK(IsSupportedImageExtension("JPG"));
    CHECK(IsSupportedImageExtension(".jpeg"));
    CHECK(IsSupportedImageExtension(".dds"));
    CHECK(IsSupportedImageExtension(".tga"));
    CHECK(IsSupportedImageExtension(".bmp"));
    CHECK_FALSE(IsSupportedImageExtension(".txt"));
    CHECK_FALSE(IsSupportedImageExtension(".esp"));
    CHECK_FALSE(IsSupportedImageExtension(""));

    const std::uint8_t a[4] = { 10, 20, 30, 255 };
    const std::uint8_t b[4] = { 10, 20, 31, 255 };
    const auto         fa = CustomImageFingerprint(a, sizeof(a));
    const auto         fb = CustomImageFingerprint(b, sizeof(b));
    CHECK(fa != 0);
    CHECK(fa == CustomImageFingerprint(a, sizeof(a)));
    CHECK(fa != fb);
}

TEST_CASE("custom import: ListDirectory filters images, sorts folders first, and builds breadcrumbs", "[portraits]")
{
    const auto dir = std::filesystem::temp_directory_path() / "lodestar-custom-browse-test";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / "SubB");
    std::filesystem::create_directories(dir / "SubA");
    std::filesystem::create_directories(dir / ".hidden");
    std::ofstream(dir / "beta.jpg") << "jpg";
    std::ofstream(dir / "Alpha.png") << "png";
    std::ofstream(dir / "readme.txt") << "txt";

    const auto listing = ListDirectory(reinterpret_cast<const char*>(dir.u8string().c_str()), BrowseSort::kName);
    CHECK(listing.error.empty());
    CHECK_FALSE(listing.isDrives);
    CHECK_FALSE(listing.crumbs.empty());
    CHECK_FALSE(listing.parent.empty());
    REQUIRE(listing.entries.size() == 4);
    CHECK(listing.entries[0].kind == "dir");
    CHECK(listing.entries[0].name == "SubA");
    CHECK(listing.entries[1].kind == "dir");
    CHECK(listing.entries[1].name == "SubB");
    CHECK(listing.entries[2].kind == "image");
    CHECK(listing.entries[2].name == "Alpha.png");
    CHECK(listing.entries[2].ext == "PNG");
    CHECK(listing.entries[3].kind == "image");
    CHECK(listing.entries[3].name == "beta.jpg");
    CHECK(listing.entries[3].ext == "JPG");

    const auto missing = ListDirectory(reinterpret_cast<const char*>((dir / "does-not-exist").u8string().c_str()));
    CHECK_FALSE(missing.error.empty());

    std::filesystem::remove_all(dir);
}
