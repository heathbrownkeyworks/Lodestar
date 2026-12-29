#pragma once

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace Lodestar::MainMenu
{
    // Normalized UV scale + offset implementing CSS `object-fit: cover` for any screen/texture aspect ratio.
    struct CoverUv
    {
        float scaleX = 1.0f;
        float scaleY = 1.0f;
        float offsetX = 0.0f;
        float offsetY = 0.0f;
    };

    [[nodiscard]] constexpr CoverUv ComputeCoverUv(float a_screenW, float a_screenH, float a_texW, float a_texH) noexcept
    {
        if (a_screenW <= 0.0f || a_screenH <= 0.0f || a_texW <= 0.0f || a_texH <= 0.0f) {
            return {};
        }
        const float screenAspect = a_screenW / a_screenH;
        const float texAspect = a_texW / a_texH;
        if (screenAspect > texAspect) {
            const float sy = texAspect / screenAspect;
            return { 1.0f, sy, 0.0f, (1.0f - sy) * 0.5f };
        }
        if (screenAspect < texAspect) {
            const float sx = screenAspect / texAspect;
            return { sx, 1.0f, (1.0f - sx) * 0.5f, 0.0f };
        }
        return {};
    }

    [[nodiscard]] inline bool EqualIgnoreAsciiCase(std::string_view a_a, std::string_view a_b) noexcept
    {
        if (a_a.size() != a_b.size()) {
            return false;
        }
        for (std::size_t i = 0; i < a_a.size(); ++i) {
            const auto ca = static_cast<unsigned char>(a_a[i]);
            const auto cb = static_cast<unsigned char>(a_b[i]);
            if (std::tolower(ca) != std::tolower(cb)) {
                return false;
            }
        }
        return true;
    }

    [[nodiscard]] inline bool IsSupportedWallpaperExtension(std::string_view a_ext) noexcept
    {
        return EqualIgnoreAsciiCase(a_ext, ".jpg") || EqualIgnoreAsciiCase(a_ext, ".jpeg") ||
               EqualIgnoreAsciiCase(a_ext, ".png") || EqualIgnoreAsciiCase(a_ext, ".dds");
    }

    // Selects the next wallpaper index uniformly from all entries that do not match a_last (ASCII case-insensitive).
    // Guarantees the same wallpaper is never chosen twice in a row whenever 2 or more wallpapers are available.
    [[nodiscard]] inline std::optional<std::size_t> PickNextWallpaperIndex(
        std::span<const std::string> a_names,
        std::string_view             a_last,
        std::uint64_t                a_randomValue)
    {
        if (a_names.empty()) {
            return std::nullopt;
        }
        if (a_names.size() == 1) {
            return std::size_t{ 0 };
        }

        std::vector<std::size_t> eligible;
        eligible.reserve(a_names.size());
        for (std::size_t i = 0; i < a_names.size(); ++i) {
            if (a_last.empty() || !EqualIgnoreAsciiCase(a_names[i], a_last)) {
                eligible.push_back(i);
            }
        }
        if (eligible.empty()) {
            return static_cast<std::size_t>(a_randomValue % a_names.size());
        }
        return eligible[static_cast<std::size_t>(a_randomValue % eligible.size())];
    }
}
