#include <catch2/catch_test_macros.hpp>

#include "core/MenuShellRules.h"

using namespace Lodestar::Core::MenuShellRules;

namespace
{
    // RE::UserEvents::INPUT_CONTEXT_ID values (consistent on SE/AE/VR for 0..15; kNone is 17 on SE, 18 on AE).
    constexpr std::uint32_t kGameplay = 0;
    constexpr std::uint32_t kMenuMode = 1;
    constexpr std::uint32_t kConsole = 2;
    constexpr std::uint32_t kItemMenu = 3;
    constexpr std::uint32_t kFavorites = 6;
    constexpr std::uint32_t kMap = 7;
    constexpr std::uint32_t kStats = 8;
    constexpr std::uint32_t kBook = 10;
    constexpr std::uint32_t kJournal = 12;
    constexpr std::uint32_t kLockpicking = 15;
    constexpr std::uint32_t kNoneSE = 17;
    constexpr std::uint32_t kNoneAE = 18;
    constexpr std::uint32_t kNoneVR = 22;
}

TEST_CASE("menus unpaused by Skyrim Souls RE still register as taking input")
{
    // Exact flag words captured from Magelight.log under Skyrim Souls RE (ISS-0006), where kPausesGame (0x1)
    // is stripped from interactive menus.
    CHECK(TakesInput("TweenMenu", 0x3000CD44, kMenuMode));
    CHECK(TakesInput("InventoryMenu", 0x3000A5C4, kNoneAE));
    CHECK(TakesInput("MagicMenu", 0x3000A5CC, kItemMenu));
    CHECK(TakesInput("StatsMenu", 0x300081CC, kStats));
    CHECK(TakesInput("MapMenu", 0x30009140, kMap));
    CHECK(TakesInput("Journal Menu", 0x30000F4C, kJournal));
    CHECK(TakesInput("MessageBoxMenu", 0x30000554, kMenuMode));

    // Other interactive menus with kPausesGame stripped (or absent in vanilla).
    CHECK(TakesInput("Dialogue Menu", 0x4400, kMenuMode));       // kUpdateUsesCursor | kDontHideCursorWhenTopmost
    CHECK(TakesInput("Crafting Menu", 0x6488, kItemMenu));       // kUsesMenuContext | kDisablePauseMenu | kUpdateUsesCursor | kInventoryItemMenu | kDontHideCursorWhenTopmost
    CHECK(TakesInput("Book Menu", 0x0388, kBook));               // kUsesMenuContext | kDisablePauseMenu | kRequiresUpdate | kTopmostRenderedMenu
    CHECK(TakesInput("FavoritesMenu", 0xA400, kFavorites));      // kUpdateUsesCursor | kInventoryItemMenu | kCustomRendering
    CHECK(TakesInput("Sleep/Wait Menu", 0x20900, kMenuMode));    // kRequiresUpdate | kAllowSaving | kApplicationMenu
    CHECK(TakesInput("Lockpicking Menu", 0x0180, kLockpicking)); // kDisablePauseMenu | kRequiresUpdate, context kLockpicking
    CHECK(TakesInput("Console", 0x0946, kConsole));              // kAlwaysOpen | kUsesCursor
}

TEST_CASE("HUD, overlays, cursor, and Magelight menus do not register as taking input")
{
    // Exact flag words from Magelight.log for non-input menus.
    CHECK_FALSE(TakesInput("HUD Menu", 0x00018942, kNoneAE));
    CHECK_FALSE(TakesInput("Cursor Menu", 0x00008840, kNoneAE));
    CHECK_FALSE(TakesInput("Fader Menu", 0x00008842, kNoneAE));
    CHECK_FALSE(TakesInput("LoadWaitSpinner", 0x00000842, kNoneAE));
    CHECK_FALSE(TakesInput("Mist Menu", 0x000048C0, kNoneAE));
    CHECK_FALSE(TakesInput("CombatAlertOverlayMenu", 0x00000840, kNoneAE));
    CHECK_FALSE(TakesInput("SafeZoneMenu", 0x00000000, kNoneSE));
    CHECK_FALSE(TakesInput("TitleSequence Menu", 0x00000000, kNoneVR));
    CHECK_FALSE(TakesInput("GameplayOverlay", 0x00000842, kGameplay));

    // Magelight's own views/focus carrier never count as above a Lodestar page.
    CHECK_FALSE(TakesInput("MagelightFocus", 0x0000C84C, kMenuMode));
    CHECK_FALSE(TakesInput("MagelightOverlay", 0x02010840, kNoneAE));
}

TEST_CASE("menu stacking: normal menus yield to newly opened menus, while Console and modal dialogs stay on top")
{
    // TweenMenu (depth 0) -> InventoryMenu (depth 0) / MagicMenu (depth 0) / StatsMenu (depth 3) / MapMenu (depth 3):
    // TweenMenu must NEVER block them from opening, and TweenMenu yields to them.
    CHECK_FALSE(BlocksOpening(0, false, 0, false));
    CHECK_FALSE(BlocksOpening(0, false, 3, false));

    // DialogueMenu (depth 3) -> BarterMenu (depth 0) / ContainerMenu (depth 0):
    // DialogueMenu must NEVER block Barter/Container even though its depthPriority is higher.
    CHECK_FALSE(BlocksOpening(3, false, 0, false));
    CHECK_FALSE(BlocksOpening(0, false, 3, false));

    // JournalMenu (depth 5) -> MCM (depth 3) and InventoryMenu (depth 0) -> BookMenu (depth 1):
    CHECK_FALSE(BlocksOpening(5, false, 3, false));
    CHECK_FALSE(BlocksOpening(0, false, 1, false));

    // Modal dialogs (MessageBoxMenu depth 10 modal, LevelUpMenu depth 3 modal) block non-modal menus opening underneath,
    // while non-modal menus never block modal dialogs (strictly antisymmetric: no deadlock).
    CHECK(BlocksOpening(10, true, 0, false));
    CHECK(BlocksOpening(10, true, 5, false));
    CHECK(BlocksOpening(3, true, 3, false));
    CHECK_FALSE(BlocksOpening(0, false, 10, true));
    CHECK_FALSE(BlocksOpening(5, false, 10, true));
    CHECK_FALSE(BlocksOpening(3, false, 3, true));

    // A second modal dialog takes focus over an existing modal dialog.
    CHECK_FALSE(BlocksOpening(10, true, 10, true));

    // Console (depth 12) blocks every other menu (including modal dialogs), and nothing blocks Console.
    CHECK(BlocksOpening(12, false, 10, true));
    CHECK(BlocksOpening(12, false, 3, false));
    CHECK(BlocksOpening(12, false, 0, false));
    CHECK_FALSE(BlocksOpening(10, true, 12, false));
    CHECK_FALSE(BlocksOpening(3, false, 12, false));
    CHECK_FALSE(BlocksOpening(12, false, 12, false));

    // IsStrictlyAbove (used for Adopt() and Lockpicking): strictly antisymmetric; equal-depth non-modal menus
    // never mutually treat each other as above.
    CHECK_FALSE(IsStrictlyAbove(0, false, 0, false));  // TweenMenu vs InventoryMenu/MagicMenu
    CHECK(IsStrictlyAbove(3, false, 5, false));        // JournalMenu over LockpickingMenu
    CHECK_FALSE(IsStrictlyAbove(5, false, 3, false));
    CHECK(IsStrictlyAbove(0, false, 10, true));        // MessageBoxMenu over MainMenu
    CHECK_FALSE(IsStrictlyAbove(10, true, 0, false));
    CHECK(IsStrictlyAbove(10, true, 12, false));       // Console over MessageBoxMenu
    CHECK_FALSE(IsStrictlyAbove(12, false, 10, true));
}

TEST_CASE("yieldable shells request NoTextEntry and PassPolledKeys when supported; normal shells only request Reclaim")
{
    CHECK(UIModeFlags(false, true) == kFlagReclaim);
    CHECK(UIModeFlags(false, false) == kFlagReclaim);
    CHECK(UIModeFlags(true, false) == (kFlagReclaim | kFlagNoTextEntry));
    CHECK(UIModeFlags(true, true) == (kFlagReclaim | kFlagNoTextEntry | kFlagPassPolledKeys));
}

TEST_CASE("yield resume button accepts Keyboard Escape and Gamepad B only")
{
    CHECK(IsYieldResumeButton(false, 0x01u));      // DIK_ESCAPE
    CHECK_FALSE(IsYieldResumeButton(false, 0x1Cu)); // DIK_RETURN
    CHECK_FALSE(IsYieldResumeButton(false, 0xCFu)); // DIK_END
    CHECK(IsYieldResumeButton(true, 0x2000u));     // XINPUT_GAMEPAD_B
    CHECK_FALSE(IsYieldResumeButton(true, 0x1000u)); // XINPUT_GAMEPAD_A
}

TEST_CASE("kAlwaysOpen menus can rehide on reopen while normal menus respect Build()")
{
    // Console (kAlwaysOpen = 0x2) is created once and reused across open/close cycles.
    CHECK(CanRehideOnReopen(0x0847u));
    CHECK(CanRehideOnReopen(0x0946u));

    // Normal menus are rebuilt on every open and must preserve Build()'s Wants() decision.
    CHECK_FALSE(CanRehideOnReopen(0x074Du));  // RaceSex Menu
    CHECK_FALSE(CanRehideOnReopen(0xA4C5u));  // InventoryMenu
    CHECK_FALSE(CanRehideOnReopen(0x0F6Du));  // Journal Menu
    CHECK_FALSE(CanRehideOnReopen(0x4444u));  // Dialogue Menu
    CHECK_FALSE(CanRehideOnReopen(0x6488u));  // Crafting Menu
}

TEST_CASE("ToggleMenus (tm) does not reveal a closed kAlwaysOpen shadow")
{
    // Closed Console after a screenshot mod toggles tm: shell is closed, menu is not open, shadow is still hidden.
    CHECK_FALSE(ShouldRevealOnMenusHidden(false, false, true));
    CHECK_FALSE(ShouldRevealOnMenusHidden(false, false, false));

    // Open Console (hidden, even if page is not currently active) or any active page MUST reveal for blind tm typing.
    CHECK(ShouldRevealOnMenusHidden(true, true, true));
    CHECK(ShouldRevealOnMenusHidden(true, false, false));
    CHECK(ShouldRevealOnMenusHidden(false, true, true));
    CHECK_FALSE(ShouldRevealOnMenusHidden(false, true, false));
}

TEST_CASE("StayUnder keeps page drawn only when matching overlay is actively shadowed")
{
    CHECK(ShouldStayUnder("LevelUp Menu", "LevelUp Menu", true));
    CHECK_FALSE(ShouldStayUnder("LevelUp Menu", "LevelUp Menu", false));
    CHECK_FALSE(ShouldStayUnder("LevelUp Menu", "MessageBoxMenu", true));
    CHECK_FALSE(ShouldStayUnder("", "LevelUp Menu", true));
}
