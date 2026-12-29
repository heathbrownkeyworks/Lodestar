#pragma once

#include <memory>
#include <string_view>

#include "core/Surfaces.h"

namespace Lodestar::MainMenu
{
    // The main menu (docs/contracts/mainmenu.md): Lodestar's page in front of the game's "Main Menu", which
    // stays open behind it, hidden, with the game's scene left as it is. Continue, a new game, loading (the
    // list of saves, as the Journal's) and quitting go through the callbacks the game's movie calls. The first
    // main menu is open before Lodestar starts, so its shell takes the open menu over (MenuShell::Adopt).
    // Settings section "mainmenu".
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface();

    // Installs the MistMenu::PostDisplay hook during SKSEPluginLoad (before the pre-main-menu boot screen
    // renders its very first frame) so vanilla mist is replaced by Lodestar's native snow atmosphere from frame 0.
    void InstallEarlyMistHook();

    // Updates the native boot/main-menu snow atmosphere palette when the user changes Lodestar's theme.
    void SetTheme(std::string_view a_theme);

    // Handles boot/load transitions so vanilla mist stays replaced through boot/Main Menu and restores on Loading Screens.
    void OnGameMessage(std::uint32_t a_type);

    // Releases early boot-phase mist suppression if Magelight UI could not be acquired at kDataLoaded.
    void OnHostFailed();
}
