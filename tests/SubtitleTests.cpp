#include <catch2/catch_test_macros.hpp>

#include <array>

#include "surfaces/subtitles/Gate.h"
#include "surfaces/subtitles/Watch.h"

namespace
{
    using namespace Lodestar::Subtitles::Watch;

    struct Run
    {
        StepResult last;
        int        kills = 0;
    };

    Run Advance(Tracker& a_tracker, std::span<const Sample> a_samples, double a_totalSec, double a_step = 0.1)
    {
        Run run;
        for (double elapsed = 0.0; elapsed < a_totalSec - 1e-9; elapsed += a_step) {
            const double dt = (std::min)(a_step, a_totalSec - elapsed);
            run.last = a_tracker.Step(a_samples, dt);
            if (run.last.killAll) {
                ++run.kills;
            }
        }
        return run;
    }

    Sample HaljaLine(bool a_playing)
    {
        return Sample{
            .speaker = 0x1001,
            .text = "Blood in my mouth. Finally, a fight worth waking up for.",
            .isActor = true,
            .inDialogue = false,
            .gone = false,
            .dead = false,
            .playing = a_playing,
        };
    }
}

TEST_CASE("SubtitleWatch keeps a voiced line active as long as audio plays, then clears lingering lines after grace")
{
    Tracker tracker;

    // A long 20-second voiced monologue never expires while its voice handle is playing.
    const std::array playing{ HaljaLine(true) };
    const auto       during = Advance(tracker, playing, 20.0);
    REQUIRE(during.last.hasActive);
    REQUIRE(during.kills == 0);
    REQUIRE(during.last.activeSpeakers == std::vector<std::uint32_t>{ 0x1001 });

    // Once audio stops, the line stays up through the grace window so normal HideSubtitle wins.
    const std::array silent{ HaljaLine(false) };
    const auto       grace = Advance(tracker, silent, 1.0);
    REQUIRE(grace.last.hasActive);
    REQUIRE(grace.kills == 0);
    REQUIRE(grace.last.activeSpeakers == std::vector<std::uint32_t>{ 0x1001 });

    // Past kPostAudioGrace (1.25 s) of silence, the stranded entry expires and requests KillSubtitles.
    const auto expired = Advance(tracker, silent, 0.3);
    REQUIRE_FALSE(expired.last.hasActive);
    REQUIRE(expired.kills == 1);
    REQUIRE(expired.last.activeSpeakers.empty());
}

TEST_CASE("SubtitleWatch clears a lingering speaker's glow without killing another active speaker")
{
    Tracker tracker;

    Sample halja = HaljaLine(true);
    Sample lydia{
        .speaker = 0x2002,
        .text = "I am sworn to carry your burdens.",
        .isActor = true,
        .playing = true,
    };

    const std::array bothPlaying{ halja, lydia };
    const auto       r1 = Advance(tracker, bothPlaying, 1.0);
    REQUIRE(r1.last.activeSpeakers.size() == 2);
    REQUIRE(r1.kills == 0);

    // Halja stops speaking while Lydia keeps talking.
    halja.playing = false;
    const std::array lydiaOnly{ halja, lydia };
    const auto       r2 = Advance(tracker, lydiaOnly, 1.5);
    REQUIRE(r2.last.hasActive);
    REQUIRE(r2.kills == 0);
    REQUIRE(r2.last.activeSpeakers == std::vector<std::uint32_t>{ 0x2002 });

    // Once Lydia also finishes and sits silent past grace, both are expired so KillSubtitles runs.
    lydia.playing = false;
    const std::array bothSilent{ halja, lydia };
    const auto       r3 = Advance(tracker, bothSilent, 1.3);
    REQUIRE_FALSE(r3.last.hasActive);
    REQUIRE(r3.kills == 1);
    REQUIRE(r3.last.activeSpeakers.empty());
}

TEST_CASE("SubtitleWatch never expires the active DialogueMenu conversation partner")
{
    Tracker tracker;

    Sample partner = HaljaLine(false);
    partner.inDialogue = true;
    const std::array samples{ partner };

    const auto res = Advance(tracker, samples, 30.0);
    REQUIRE(res.last.hasActive);
    REQUIRE(res.kills == 0);
    REQUIRE(res.last.activeSpeakers == std::vector<std::uint32_t>{ 0x1001 });
}

TEST_CASE("SubtitleWatch expires dead or unloaded speakers after audio stops")
{
    Tracker tracker;

    // A death bark still playing stays visible until the sound finishes.
    Sample dying = HaljaLine(true);
    dying.dead = true;
    const std::array dyingPlaying{ dying };
    const auto       r1 = Advance(tracker, dyingPlaying, 3.0);
    REQUIRE(r1.last.hasActive);
    REQUIRE(r1.kills == 0);

    // Once silent, the dead speaker clears after kPostAudioGrace.
    dying.playing = false;
    const std::array dyingSilent{ dying };
    const auto       r2 = Advance(tracker, dyingSilent, 1.3);
    REQUIRE_FALSE(r2.last.hasActive);
    REQUIRE(r2.kills == 1);
}

TEST_CASE("SubtitleWatch uses reading-time fallback when audio is never observed playing")
{
    Tracker tracker;

    Sample unvoiced{
        .speaker = 0x3003,
        .text = "Hmm?",
        .isActor = true,
        .playing = false,
    };
    const std::array samples{ unvoiced };

    // Minimum actor fallback is 4.5 s.
    const auto early = Advance(tracker, samples, 4.0);
    REQUIRE(early.last.hasActive);
    REQUIRE(early.kills == 0);

    const auto done = Advance(tracker, samples, 0.6);
    REQUIRE_FALSE(done.last.hasActive);
    REQUIRE(done.kills == 1);
}

TEST_CASE("SubtitleWatch gives non-actor speakers a generous fallback and ignores HTML markup in length")
{
    REQUIRE(VisibleChars("<font color='#BDBDBD'>Halja</font>: Hello") == 12);
    REQUIRE(ReadingTime("<font color='#BDBDBD'>Halja</font>: Hi", true) == kActorMinFallback);

    Tracker tracker;
    Sample  shrine{
        .speaker = 0x4004,
        .text = "A new hand touches the beacon.",
        .isActor = false,
        .playing = false,
    };
    const std::array samples{ shrine };

    // Still active well past the actor fallback (e.g. 9 s).
    const auto mid = Advance(tracker, samples, 9.0);
    REQUIRE(mid.last.hasActive);
    REQUIRE(mid.kills == 0);

    // Eventually expires past the non-actor fallback (~11.6 s for 30 chars).
    const auto late = Advance(tracker, samples, 4.0);
    REQUIRE_FALSE(late.last.hasActive);
    REQUIRE(late.kills >= 1);
}

TEST_CASE("SubtitleWatch clamps huge frame spikes and resets when the exact same line is spoken again")
{
    Tracker tracker;

    const std::array playing{ HaljaLine(true) };
    (void)tracker.Step(playing, 0.1);

    // A single 60-second hitch/alt-tab is clamped to kLongestFrame (0.25 s) and cannot expire the line.
    const std::array silent{ HaljaLine(false) };
    const auto       hitch = tracker.Step(silent, 60.0);
    REQUIRE(hitch.hasActive);
    REQUIRE_FALSE(hitch.killAll);

    // Let it expire, then simulate ShowSubtitle firing again with the same text.
    const auto expired = Advance(tracker, silent, 1.3);
    REQUIRE(expired.kills >= 1);

    tracker.NoteShown("<font color='#BDBDBD'>Halja</font>: Blood in my mouth. Finally, a fight worth waking up for.");
    const auto fresh = tracker.Step(silent, 0.1);
    REQUIRE(fresh.hasActive);
    REQUIRE_FALSE(fresh.killAll);
    REQUIRE(fresh.activeSpeakers == std::vector<std::uint32_t>{ 0x1001 });
}

TEST_CASE("CardWatch fades orphaned subtitle cards after SubtitleManager empties or reading timeout")
{
    SECTION("Emptied after live subtitle")
    {
        CardWatch card;
        card.OnShown("<font color='#BDBDBD'>Halja</font>: Blood in my mouth.");
        REQUIRE_FALSE(card.Step(true, 0.1));
        REQUIRE_FALSE(card.Step(false, 0.25));
        REQUIRE_FALSE(card.Step(false, 0.25));
        REQUIRE(card.Step(false, 0.25));  // 0.75 s reached
        // Subsequent steps stay false once hidden.
        REQUIRE_FALSE(card.Step(false, 0.25));
    }

    SECTION("Standalone ShowSubtitle without SubtitleManager entry")
    {
        CardWatch card;
        card.OnShown("Short.");
        bool expired = false;
        for (int i = 0; i < 40; ++i) {
            expired = expired || card.Step(false, 0.1);
        }
        REQUIRE_FALSE(expired);  // 4.0 s < 4.5 s minimum
        for (int i = 0; i < 10; ++i) {
            expired = expired || card.Step(false, 0.1);
        }
        REQUIRE(expired);
    }
}

TEST_CASE("SubtitleGate suppresses vanilla text and resumes unfinished dialogue lines on re-enable")
{
    using Lodestar::Subtitles::Gate;
    Gate gate;

    SECTION("Exiting DialogueMenu mid-sentence replays the held line in Lodestar instead of vanilla")
    {
        // DialogueMenu opens -> HUD subtitles disabled.
        const auto off = gate.OnSetEnabled(false, true, true);
        REQUIRE(off.action == Gate::Action::kHide);

        // NPC speaks while DialogueMenu is open (SubtitleText.enabled == false):
        // Lodestar must take the call (kSuppressOnly) so vanilla SubtitleText.htmlText stays empty.
        const auto held = gate.OnShow("<font color='#BDBDBD'>Lydia</font>: I am sworn to carry your burdens.", false, true, true);
        REQUIRE(held.action == Gate::Action::kSuppressOnly);
        REQUIRE_FALSE(gate.Shown());
        REQUIRE(gate.Pending() == "<font color='#BDBDBD'>Lydia</font>: I am sworn to carry your burdens.");

        // Player exits DialogueMenu before Lydia finishes speaking -> SetSubtitlesEnabled(true):
        // Lodestar suppresses vanilla's reveal and displays Lydia's remaining line on Lodestar's view.
        const auto resumed = gate.OnSetEnabled(true, true, true);
        REQUIRE(resumed.action == Gate::Action::kShow);
        REQUIRE(resumed.text == "<font color='#BDBDBD'>Lydia</font>: I am sworn to carry your burdens.");
        REQUIRE(gate.Shown());

        // Redundant SetSubtitlesEnabled(true) while already shown does not re-trigger the card.
        const auto redundant = gate.OnSetEnabled(true, true, true);
        REQUIRE(redundant.action == Gate::Action::kSuppressOnly);

        // Speaker finishes -> HideSubtitle clears pending state.
        gate.OnHide();
        REQUIRE_FALSE(gate.Shown());
        REQUIRE(gate.Pending().empty());
    }

    SECTION("Waiting until the speaker finishes before exiting dialogue shows nothing on re-enable")
    {
        (void)gate.OnSetEnabled(false, true, true);
        const auto held = gate.OnShow("<font color='#BDBDBD'>Hulda</font>: Take a seat.", false, true, true);
        REQUIRE(held.action == Gate::Action::kSuppressOnly);

        // Speaker finishes while still in dialogue.
        gate.OnHide();
        REQUIRE(gate.Pending().empty());

        // Exiting dialogue re-enables subtitles with nothing to replay, still suppressing vanilla.
        const auto after = gate.OnSetEnabled(true, true, true);
        REQUIRE(after.action == Gate::Action::kSuppressOnly);
        REQUIRE_FALSE(gate.Shown());
    }

    SECTION("Active world subtitle paused by SetSubtitlesEnabled(false) resumes if still speaking")
    {
        const auto live = gate.OnShow("<font color='#BDBDBD'>Lydia</font>: Look, a cave!", true, true, true);
        REQUIRE(live.action == Gate::Action::kShow);
        REQUIRE(live.text == "<font color='#BDBDBD'>Lydia</font>: Look, a cave!");

        // Entering dialogue hides the HUD card, then the page reports idle after fading.
        const auto off = gate.OnSetEnabled(false, true, true);
        REQUIRE(off.action == Gate::Action::kHide);
        gate.OnIdle();
        REQUIRE_FALSE(gate.Shown());
        REQUIRE(gate.Pending() == "<font color='#BDBDBD'>Lydia</font>: Look, a cave!");

        // Exiting dialogue before HideSubtitle resumes the still-active line.
        const auto back = gate.OnSetEnabled(true, true, true);
        REQUIRE(back.action == Gate::Action::kShow);
        REQUIRE(back.text == "<font color='#BDBDBD'>Lydia</font>: Look, a cave!");
    }

    SECTION("Unready view passes through to vanilla, and Reset / tm clears pending lines")
    {
        REQUIRE(gate.OnShow("Early line", false, false, true).action == Gate::Action::kPassToVanilla);
        REQUIRE(gate.OnSetEnabled(true, false, true).action == Gate::Action::kPassToVanilla);

        // Hold a line, then hide menus via `tm` (menusShowing == false): pending is dropped.
        REQUIRE(gate.OnShow("Held line", false, true, true).action == Gate::Action::kSuppressOnly);
        REQUIRE(gate.OnSetEnabled(true, true, false).action == Gate::Action::kHide);
        REQUIRE(gate.Pending().empty());

        // Orphan expiry / load Reset also clears pending.
        REQUIRE(gate.OnShow("Another line", false, true, true).action == Gate::Action::kSuppressOnly);
        gate.Reset();
        REQUIRE(gate.OnSetEnabled(true, true, true).action == Gate::Action::kSuppressOnly);
    }
}
