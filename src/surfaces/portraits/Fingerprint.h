#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// What a character looks like, as a short number: the same look always gives the same number, and a change that
// shows in their portrait gives another.
//
// No game headers, so it is unit tested (tests/PortraitsTests.cpp).
namespace Lodestar::Portraits
{
    // Everything that changes a portrait, as text. The order of a list's items does not matter.
    struct LookParts
    {
        std::string              race;        // "<plugin>|<local id hex>"
        int                      sex = 0;
        float                    weight = 0;  // 0..100
        std::vector<std::string> worn;        // one per worn armour addon: "<plugin>|<local id>|<model path>"
        std::vector<std::string> headParts;   // "<plugin>|<local id>"
        std::vector<std::string> shapes;      // one per visible shape: "<name>|<texture paths, ';'-joined>|<tint r,g,b>"
    };

    // FNV-1a, 64 bits. The weight counts to the hundredth.
    [[nodiscard]] std::uint64_t Fingerprint(const LookParts& a_look);

    // 16 lowercase hex digits.
    [[nodiscard]] std::string Hex(std::uint64_t a_value);

    // A node the game hangs a worn weapon, quiver or shield on (WeaponBack, WeaponSword, QUIVER, SHIELD, ShieldBack
    // ...). Portraits leave what is under them out, so they don't count in the look either.
    [[nodiscard]] bool WornWeaponNode(std::string_view a_name);

    // Worn weapons, quivers and shields stay out of the picture: a greatsword on
    // the back crossed the spike's portraits. The renderer and the look both follow it.
    inline constexpr bool kHideWornWeapons = true;
}
