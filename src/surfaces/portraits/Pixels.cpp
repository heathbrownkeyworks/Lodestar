#include "surfaces/portraits/Pixels.h"

#include <algorithm>
#include <cmath>

namespace Lodestar::Portraits
{
    void Unpremultiply(std::vector<std::uint8_t>& a_rgba)
    {
        for (std::size_t at = 0; at + 3 < a_rgba.size(); at += 4) {
            const int alpha = a_rgba[at + 3];
            if (alpha == 0 || alpha == 255) {
                continue;
            }
            for (std::size_t c = 0; c < 3; ++c) {
                const long straight = std::lround(a_rgba[at + c] * 255.0 / alpha);
                a_rgba[at + c] = static_cast<std::uint8_t>((std::min)(straight, 255L));
            }
        }
    }
}
