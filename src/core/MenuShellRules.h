#pragma once

#include <cstdint>
#include <string_view>

// Pure menu-stack classification rules for MenuShell (src/core/MenuShell.cpp), kept free of game and host
// headers so the unit tests build and verify them directly.
namespace Lodestar::Core::MenuShellRules
{
    // RE::UI_MENU_FLAGS bits that identify an interactive menu expecting keyboard, mouse, or gamepad input,
    // even when a mod such as Skyrim Souls RE strips kPausesGame (bit 0) so the world keeps running behind it.
    //
    //   bit 0  (0x00001) kPausesGame
    //   bit 2  (0x00004) kUsesCursor
    //   bit 3  (0x00008) kUsesMenuContext
    //   bit 4  (0x00010) kModal
    //   bit 10 (0x00400) kUpdateUsesCursor
    //   bit 13 (0x02000) kInventoryItemMenu
    //   bit 17 (0x20000) kApplicationMenu
    inline constexpr std::uint32_t kInputFlagMask =
        (1u << 0) | (1u << 2) | (1u << 3) | (1u << 4) | (1u << 10) | (1u << 13) | (1u << 17);

    // Non-gameplay menu input contexts in RE::UserEvents::INPUT_CONTEXT_ID: kMenuMode (1) through
    // kLockpicking (15). This range is identical across SE, AE, and VR (kGameplay is 0; kNone is 17 on SE,
    // 18 on AE, and 22 on VR). Menus like MapMenu (under Skyrim Souls RE) or LockpickingMenu carry none of
    // kInputFlagMask once kPausesGame is removed, yet still push a real menu input context.
    inline constexpr std::uint32_t kFirstMenuContext = 1;  // kMenuMode
    inline constexpr std::uint32_t kLastMenuContext = 15;  // kLockpicking

    // Whether an open menu expects player input and therefore requires a lower Lodestar page to step aside.
    // Magelight's own carrier/focus menus are how Lodestar pages receive input and never count as above them.
    [[nodiscard]] constexpr bool TakesInput(std::string_view a_name, std::uint32_t a_menuFlags, std::uint32_t a_inputContext)
    {
        if (a_name.starts_with("Magelight")) {
            return false;
        }
        if ((a_menuFlags & kInputFlagMask) != 0) {
            return true;
        }
        return a_inputContext >= kFirstMenuContext && a_inputContext <= kLastMenuContext;
    }

    // Console (depth 12) stands above every other menu, including modal dialogs.
    inline constexpr std::int8_t kConsoleDepth = 12;

    // Whether an already-open menu at (a_openDepth, a_openModal) stays on top of a newly opening menu at
    // (a_newDepth, a_newModal). Only Console (>= 12) and modal dialogs (over non-modal, non-Console menus)
    // override open-order focus. Normal menus always yield to a newly opened menu regardless of depthPriority
    // (e.g. TweenMenu depth 0 -> InventoryMenu/MagicMenu depth 0; DialogueMenu depth 3 -> BarterMenu/ContainerMenu
    // depth 0; JournalMenu depth 5 -> MCM).
    [[nodiscard]] constexpr bool BlocksOpening(std::int8_t a_openDepth, bool a_openModal, std::int8_t a_newDepth, bool a_newModal)
    {
        if (a_openDepth >= kConsoleDepth) {
            return a_newDepth < kConsoleDepth;
        }
        if (a_openModal && !a_newModal) {
            return a_newDepth < kConsoleDepth;
        }
        return false;
    }

    // Whether an already-open input-taking menu at (a_otherDepth, a_otherModal) stands strictly above a_own
    // (used for Adopt() and Lockpicking overlay checks). Strictly antisymmetric so equal-depth menus such as
    // TweenMenu (0) and InventoryMenu (0) never mutually treat each other as above.
    [[nodiscard]] constexpr bool IsStrictlyAbove(std::int8_t a_ownDepth, bool a_ownModal, std::int8_t a_otherDepth, bool a_otherModal)
    {
        if (BlocksOpening(a_otherDepth, a_otherModal, a_ownDepth, a_ownModal)) {
            return true;
        }
        if (BlocksOpening(a_ownDepth, a_ownModal, a_otherDepth, a_otherModal)) {
            return false;
        }
        return a_otherDepth > a_ownDepth;
    }

    // Magelight UI mode flags (matching MAGELIGHT_API::kUIModeFlag* bit values) so MenuShellTests can verify
    // yieldable main-menu flag selection without including Magelight host headers.
    inline constexpr std::uint32_t kFlagNoTextEntry = 4u;
    inline constexpr std::uint32_t kFlagReclaim = 8u;
    inline constexpr std::uint32_t kFlagPassPolledKeys = 16u;

    // UI mode flags requested by a shell. Yieldable shells (MainMenu) skip ControlMap::AllowTextInput and allow
    // polled-key reads through so external overlays and other mods can observe their hotkeys at the main menu.
    [[nodiscard]] constexpr std::uint32_t UIModeFlags(bool a_yieldable, bool a_canPassPolledKeys)
    {
        std::uint32_t flags = kFlagReclaim;
        if (a_yieldable) {
            flags |= kFlagNoTextEntry;
            if (a_canPassPolledKeys) {
                flags |= kFlagPassPolledKeys;
            }
        }
        return flags;
    }

    // DirectInput / XInput button codes that return a yielded main menu to Lodestar UI mode once the player
    // has closed an external overlay (Keyboard Escape = 0x01, Gamepad B = 0x2000).
    [[nodiscard]] constexpr bool IsYieldResumeButton(bool a_gamepad, std::uint32_t a_idCode)
    {
        return a_gamepad ? (a_idCode == 0x2000u) : (a_idCode == 0x01u);
    }

    // RE::UI_MENU_FLAGS::kAlwaysOpen (bit 1, 0x0002): menus like Console that RE::UI creates once and reuses
    // across open/close cycles without invoking entry->create (Shadow::Build) on subsequent opens.
    inline constexpr std::uint32_t kAlwaysOpenFlag = 1u << 1;

    // Whether an un-hidden menu opening via MenuOpenCloseEvent may be re-evaluated and hidden on reopen.
    // Only kAlwaysOpen menus reuse their IMenu instance without calling Shadow::Build; normal menus just ran
    // Shadow::Build for this open and must keep whatever Wants() decided.
    [[nodiscard]] constexpr bool CanRehideOnReopen(std::uint32_t a_menuFlags)
    {
        return (a_menuFlags & kAlwaysOpenFlag) != 0;
    }

    // Whether MenuShell::OnMenusHidden(true) (`tm`) must release the page and reveal the shadowed movie.
    // A closed kAlwaysOpen menu (e.g. Console while TMScreenshot toggles `tm`) still has _shadow.Hidden() == true
    // from its previous open; revealing it while closed would leave it stuck un-hidden on later opens.
    [[nodiscard]] constexpr bool ShouldRevealOnMenusHidden(bool a_shellActive, bool a_menuOpen, bool a_shadowHidden)
    {
        return a_shellActive || (a_menuOpen && a_shadowHidden);
    }

    // Whether a shell configured with a_stayUnder should keep its page drawn (State::kUnder) when a_openingMenu
    // opens above it. Only stay drawn when the overlay menu itself is actually shadowed by Lodestar; otherwise
    // step aside so a vanilla menu is never hidden behind an opaque page.
    [[nodiscard]] constexpr bool ShouldStayUnder(std::string_view a_stayUnder, std::string_view a_openingMenu, bool a_overlayShadowing)
    {
        return !a_stayUnder.empty() && a_openingMenu == a_stayUnder && a_overlayShadowing;
    }
}
