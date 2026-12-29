#pragma once

#include <optional>
#include <string>
#include <string_view>

// What the shout's cooldown gauge decides with no game in hand: when a wait begins and how long it was, when
// the voice is back, and the one message that tells the page what to draw. No game or host headers here, so
// the unit tests build it on their own.
namespace Lodestar::ShoutRules
{
    constexpr double kReadyFor = 2.0;  // seconds the page is told the voice is back, for its flare and fade
    constexpr double kGap = 1.0;       // seconds without a frame (a load screen) after which the watch starts over

    // What the gauge keeps from frame to frame.
    struct Watch
    {
        bool   active = false;   // the player waits for their voice
        double total = 0.0;      // the seconds the wait began with
        double last = 0.0;       // the seconds left at the last frame
        double backAt = -1e9;    // when the voice came back
        double at = -1e9;        // when the last frame was
        int    flash = 0;        // times the player called on the shout during this wait
    };

    struct Output
    {
        double left = 0.0;
        double total = 0.0;
        int    flash = 0;

        bool operator==(const Output&) const = default;
    };

    // Quantized evaluation without JSON formatting so callers can skip serialization on steady frames.
    [[nodiscard]] std::optional<Output> Evaluate(Watch& a_watch, double a_left, double a_now, bool a_pressed);

    [[nodiscard]] std::string Format(const Output& a_out);

    // One frame. a_left is the player's voice recovery time now, in seconds; a_now any clock in seconds;
    // a_pressed, that the player pressed Shout since the last frame. Returns the message for the page: while the
    // wait runs { left, total, flash }, left to a tenth and never 0; for kReadyFor seconds after it ends the
    // same with left 0; then "". A wait that grows (another shout, a shorter one ended early by a power) begins
    // anew, its total the new length and its flash 0. A press counts only while the wait runs: the game shouts
    // otherwise.
    std::string Step(Watch& a_watch, double a_left, double a_now, bool a_pressed);

    // Whether the gauge shows in a HUD mode: where the game shows its own shout meter (the compass's modes but
    // DialogueMode). Unknown (before the first mode message) counts as one of them.
    bool Shown(std::string_view a_mode);
}
