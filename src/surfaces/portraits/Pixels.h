#pragma once

#include <cstdint>
#include <vector>

// The portrait's pixels on their way to the PNG.
//
// No game headers, so it is unit tested (tests/PortraitsTests.cpp).
namespace Lodestar::Portraits
{
    // The pass blends over a transparent clear, which leaves the colour multiplied by the alpha; a PNG holds straight
    // alpha, so the colour is divided back out (hair edges would otherwise darken on a light page). RGBA, 8 bits.
    void Unpremultiply(std::vector<std::uint8_t>& a_rgba);
}
