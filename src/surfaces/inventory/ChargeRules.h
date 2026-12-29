#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

namespace Lodestar::Inventory::ChargeRules
{
    // InventoryDefines.ICT_LIST: the card type UpdateItemCardInfo sends for ShowSoulGemList.
    inline constexpr int kItemCardListType = 14;

    struct SoulGemOption
    {
        int         index = 0;
        std::string text;
        double      chargeAdded = 0.0;
    };

    [[nodiscard]] inline double ClampPercent(double a_value)
    {
        if (!std::isfinite(a_value) || a_value <= 0.0) {
            return 0.0;
        }
        return (std::min)(a_value, 100.0);
    }

    [[nodiscard]] inline bool IsChargeablePercent(double a_charge)
    {
        return std::isfinite(a_charge) && a_charge >= 0.0 && a_charge < 100.0;
    }

    [[nodiscard]] inline double ProjectedCharge(double a_current, double a_added)
    {
        const double added = std::isfinite(a_added) && a_added > 0.0 ? a_added : 0.0;
        return ClampPercent(ClampPercent(a_current) + added);
    }

    [[nodiscard]] inline bool IsValidSoulGemChoice(int a_weaponIndex, int a_chargingWeapon, int a_gemIndex,
        std::size_t a_gemCount)
    {
        return a_weaponIndex >= 0 && a_chargingWeapon >= 0 && a_weaponIndex == a_chargingWeapon && a_gemIndex >= 0 &&
               static_cast<std::size_t>(a_gemIndex) < a_gemCount;
    }
}
