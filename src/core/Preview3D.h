#pragma once

#include <cstdint>

// Drives Skyrim's Inventory3DManager for menus that show a 3D item preview (Inventory, Container, Barter,
// Gift, Crafting): mouse drag rotation, gamepad right-stick rotation, and item zoom in/out while Magelight
// UI holds focus. All functions must be called on the game thread.
namespace Lodestar::Core::Preview3D
{
    [[nodiscard]] bool HasModel();
    [[nodiscard]] bool IsZoomed();

    // Applies a mouse drag delta (in pixels) to the active 3D preview model.
    bool RotateMouse(std::int32_t a_dx, std::int32_t a_dy);

    // Applies a right-thumbstick vector ([-1, 1]) to the active 3D preview model.
    bool RotateThumbstick(float a_x, float a_y);

    // Toggles or explicitly sets 3D item zoom; returns the resulting zoomed state.
    bool ToggleZoom();
    bool SetZoom(bool a_zoomed);

    // Ensures zoom is turned off (e.g. when switching items or closing a menu).
    void ResetZoom();

    // Ref-counted right-stick polling while a 3D-preview menu is open.
    void AcquirePad();
    void ReleasePad();
}
