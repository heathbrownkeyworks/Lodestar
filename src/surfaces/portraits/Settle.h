#pragma once

#include <cstdint>

// When a character's changed look is ready to be photographed (settling): the look has held for a second
// (Tailor swaps several pieces in a row) and the character is calm. One Settle a character.
//
// No game headers, so it is unit tested (tests/PortraitsTests.cpp).
namespace Lodestar::Portraits
{
    inline constexpr std::uint64_t kSettleMs = 1000;

    enum class Step
    {
        kNothing,  // the saved picture shows this look
        kWait,
        kCapture
    };

    class Settle
    {
    public:
        // a_now in milliseconds; a_seen: the look's fingerprint now; a_have: the saved picture's (0 = none yet);
        // a_calm: the character is calm (Look::Calm).
        Step Check(std::uint64_t a_now, std::uint64_t a_seen, std::uint64_t a_have, bool a_calm);

        // The capture Check asked for failed (nothing to draw, the file would not write): the same look is tried
        // again after 30 seconds, then 60, 120 ... up to 8 minutes. A new look starts over.
        void Failed(std::uint64_t a_now);

        // When a waiting look can next be captured; 0 when nothing is waiting.
        [[nodiscard]] std::uint64_t ReadyAt() const;

    private:
        std::uint64_t _seen = 0;   // the look last seen that the picture doesn't show
        std::uint64_t _since = 0;  // when it was first seen
        bool          _waiting = false;
        int           _failures = 0;   // failed captures of _seen
        std::uint64_t _retryAt = 0;    // after a failure: when _seen is tried again
    };
}
