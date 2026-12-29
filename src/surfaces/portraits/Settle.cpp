#include "surfaces/portraits/Settle.h"

#include <algorithm>

namespace Lodestar::Portraits
{
    namespace
    {
        constexpr std::uint64_t kFirstRetryMs = 30000;
        constexpr std::uint64_t kLongestRetryMs = 480000;
    }

    Step Settle::Check(std::uint64_t a_now, std::uint64_t a_seen, std::uint64_t a_have, bool a_calm)
    {
        if (a_seen == a_have) {
            _waiting = false;
            _failures = 0;
            return Step::kNothing;
        }
        if (!_waiting || a_seen != _seen) {
            _waiting = true;
            _seen = a_seen;
            _since = a_now;
            _failures = 0;
            return Step::kWait;
        }
        const bool ready = _failures > 0 ? a_now >= _retryAt : a_now - _since >= kSettleMs;
        return ready && a_calm ? Step::kCapture : Step::kWait;
    }

    void Settle::Failed(std::uint64_t a_now)
    {
        ++_failures;
        const int doublings = (std::min)(_failures - 1, 4);
        _retryAt = a_now + (std::min)(kFirstRetryMs << doublings, kLongestRetryMs);
    }

    std::uint64_t Settle::ReadyAt() const
    {
        if (!_waiting) {
            return 0;
        }
        return _failures > 0 ? _retryAt : _since + kSettleMs;
    }
}
