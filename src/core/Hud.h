#pragma once

namespace Lodestar::Core::Hud
{
    // A surface's ear on the HUD. Make it a static: Core keeps a pointer to it while it is in use.
    class Tap
    {
    public:
        // Called for every message the game hands HUDMenu, on whichever thread delivers it, before the menu
        // sees it. True takes the message: the menu and the taps after this one never get it.
        virtual bool OnHudMessage(RE::HUDMenu& a_menu, RE::UIMessage& a_message) = 0;

    protected:
        ~Tap() = default;
    };

    // Core owns the one hook on HUDMenu::ProcessMessage, so surfaces never patch that vtable themselves.
    // Use installs the hook when it is the first tap and routes messages through a_tap as well; Unuse takes
    // a_tap out, and the hook with the last one. False when there is no hook to give (VR lays HUDMenu out
    // differently and is not covered yet) or no room for one more tap. Game thread.
    bool Use(Tap& a_tap);
    void Unuse(Tap& a_tap);

    // The message's HUD payload, or null when it carries something else.
    [[nodiscard]] const RE::HUDData* AsHudData(const RE::UIMessage& a_message);

    // Whether the game is drawing its HUD at all: the HUD menu is open, menus are not hidden (the "tm" console
    // command), and no menu above it is flagged topmost-rendered (a mod's own full-screen menu). Game thread.
    [[nodiscard]] bool Visible();

    // The HUD mode in force ("All", "DialogueMode", "TweenMode", ...; see HudModes), known only while the
    // hook is in. Empty until the first mode message.
    [[nodiscard]] std::string Mode();

    // Clears the tracked HUD mode stack on save load / new game so a stale mode never hides HUD parts.
    void ResetModes();

    // Scopes a per-frame cache for Visible() across all HUD ticks fired in Core::Frame. Game thread.
    void BeginFrame();
    void EndFrame();
}
