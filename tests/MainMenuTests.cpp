#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <set>
#include <string>
#include <vector>

#include "surfaces/mainmenu/Entries.h"
#include "surfaces/mainmenu/MistRules.h"
#include "surfaces/mainmenu/WallpaperRules.h"

using namespace Lodestar::MainMenu;

// The texts are those of the main menus installed with the game this was built for (AE 1.6.1170).
TEST_CASE("an entry of the game's movie has the id its text spells")
{
    CHECK(IdOf("$CONTINUE") == "continue");
    CHECK(IdOf("$NEW") == "new");
    CHECK(IdOf("$LOAD") == "load");
    CHECK(IdOf("$QUIT") == "quit");
    CHECK(IdOf("$CREDITS") == "credits");
    CHECK(IdOf("$HELP") == "help");
    CHECK(IdOf("$MOD MANAGER") == "mod-manager");
    CHECK(IdOf("$DOWNLOADABLE CONTENT") == "downloadable-content");
    CHECK(IdOf("Sky UI  5") == "sky-ui-5");
}

TEST_CASE("a text with no letter or digit has no id")
{
    CHECK(IdOf("").empty());
    CHECK(IdOf("$").empty());
    CHECK(IdOf(" - ").empty());
    CHECK(IdOf("\xC3\x86").empty());
}

TEST_CASE("the page does continue, new, load and quit itself, and nothing else")
{
    CHECK(Own("continue"));
    CHECK(Own("new"));
    CHECK(Own("load"));
    CHECK(Own("quit"));
    CHECK_FALSE(Own("credits"));
    CHECK_FALSE(Own("mod-manager"));
    CHECK_FALSE(Own(""));
}

TEST_CASE("the page steps aside for the game's menus that pause, and gives the menu to the game for the rest")
{
    CHECK(StepsAside("credits"));
    CHECK(StepsAside("help"));
    CHECK_FALSE(StepsAside("mod-manager"));
    CHECK_FALSE(StepsAside("downloadable-content"));
    CHECK_FALSE(StepsAside("load"));
}

TEST_CASE("the game's movie is at its entries in its main state, as they come in, and before it is set up")
{
    CHECK(AtEntries("Main"));
    CHECK(AtEntries("MainStartAnim"));
    CHECK(AtEntries(""));
    CHECK_FALSE(AtEntries("MainConfirm"));
    CHECK_FALSE(AtEntries("MainConfirmStartAnim"));
    CHECK_FALSE(AtEntries("CharacterSelection"));
    CHECK_FALSE(AtEntries("SaveLoad"));
    CHECK_FALSE(AtEntries("DLC"));
    CHECK_FALSE(AtEntries("MainEndAnim"));
}

TEST_CASE("boot-init Loading Menu does not disable mist replacement before Main Menu opens")
{
    MistState s;
    s.BeginBoot();
    CHECK(s.ShouldReplaceMist());

    // Skyrim opens Loading Menu ~28ms before Mist Menu and LoadWaitSpinner during startup.
    s.OnLoadingMenu(true);
    CHECK(s.ShouldReplaceMist());

    // kDataLoaded queries RE::UI::IsMenuOpen while Loading Menu is still open and Main Menu is not.
    s.SyncOpenMenus(false, true);
    CHECK(s.ShouldReplaceMist());

    // Main Menu finally opens: seamless transition out of bootPhase into mainMenuOpen.
    s.OnMainMenu(true);
    CHECK(s.ShouldReplaceMist());

    // Player starts loading a save: Main Menu closes, then Loading Menu opens -> vanilla mist restored.
    s.OnMainMenu(false);
    CHECK_FALSE(s.ShouldReplaceMist());
    s.OnLoadingMenu(true);
    CHECK_FALSE(s.ShouldReplaceMist());

    // Loading finishes, gameplay runs, then later the player returns to Main Menu.
    s.OnLoadingMenu(false);
    CHECK_FALSE(s.ShouldReplaceMist());
    s.OnMainMenu(true);
    CHECK(s.ShouldReplaceMist());
}

TEST_CASE("auto-load skipping Main Menu clears boot phase so the save loading screen keeps vanilla mist")
{
    MistState s;
    s.BeginBoot();
    CHECK(s.ShouldReplaceMist());

    s.OnGameLoadOrNew();
    s.OnLoadingMenu(true);
    CHECK_FALSE(s.ShouldReplaceMist());
}

TEST_CASE("disabled surface, atmosphere off, or handed-back menu never suppresses vanilla mist")
{
    MistState s;
    s.BeginBoot();
    s.atmosphere = false;
    CHECK_FALSE(s.ShouldReplaceMist());

    s.atmosphere = true;
    s.given = true;
    CHECK_FALSE(s.ShouldReplaceMist());

    s.given = false;
    s.DisableSurface();
    CHECK_FALSE(s.ShouldReplaceMist());
}

TEST_CASE("atmosphere theme maps all five Lodestar themes and defaults unknown ids to skyrim")
{
    CHECK(AtmosphereThemeOf("skyrim") == AtmosphereTheme::kSkyrim);
    CHECK(AtmosphereThemeOf("regal") == AtmosphereTheme::kRegal);
    CHECK(AtmosphereThemeOf("obsidian") == AtmosphereTheme::kObsidian);
    CHECK(AtmosphereThemeOf("frost") == AtmosphereTheme::kFrost);
    CHECK(AtmosphereThemeOf("ostim") == AtmosphereTheme::kOStim);
    CHECK(AtmosphereThemeOf("") == AtmosphereTheme::kSkyrim);
    CHECK(AtmosphereThemeOf("unknown") == AtmosphereTheme::kSkyrim);
}

TEST_CASE("wallpaper picker never selects the same wallpaper twice in a row")
{
    const std::vector<std::string> empty{};
    CHECK_FALSE(PickNextWallpaperIndex(empty, "", 0).has_value());

    const std::vector<std::string> single{ "01-the-guiding-peak.jpg" };
    CHECK(PickNextWallpaperIndex(single, "01-the-guiding-peak.jpg", 42) == 0);

    const std::vector<std::string> pair{ "a.jpg", "b.jpg" };
    CHECK(PickNextWallpaperIndex(pair, "a.jpg", 0) == 1);
    CHECK(PickNextWallpaperIndex(pair, "A.JPG", 99) == 1);
    CHECK(PickNextWallpaperIndex(pair, "b.jpg", 7) == 0);

    const std::vector<std::string> ten{
        "01-the-guiding-peak.jpg",
        "02-the-dwemer-astrolabe.jpg",
        "03-the-skyforge-star.jpg",
        "04-sea-of-ghosts-beacon.jpg",
        "05-the-wayfinders-desk.jpg",
        "06-the-obsidian-standing-stone.jpg",
        "07-sanctuary-of-the-eldergleam-star.jpg",
        "08-the-star-forged-word-wall.jpg",
        "09-the-rifts-autumn-wayshrine.jpg",
        "10-the-astral-arcanaeum.jpg",
    };

    // Unknown or deleted previous name allows any entry.
    CHECK(PickNextWallpaperIndex(ten, "deleted.jpg", 0) == 0);
    CHECK(PickNextWallpaperIndex(ten, "deleted.jpg", 9) == 9);

    // 500 simulated launches: never repeats consecutively and visits every wallpaper.
    std::string          last;
    std::set<std::size_t> seen;
    std::uint64_t        state = 0x123456789ABCDEF0ull;
    for (int i = 0; i < 500; ++i) {
        state = state * 6364136223846793005ull + 1442695040888963407ull;
        const auto idx = PickNextWallpaperIndex(ten, last, state);
        REQUIRE(idx.has_value());
        CHECK(ten[*idx] != last);
        last = ten[*idx];
        seen.insert(*idx);
    }
    CHECK(seen.size() == ten.size());
}

TEST_CASE("wallpaper extension filter accepts jpg, jpeg, png, and dds case-insensitively")
{
    CHECK(IsSupportedWallpaperExtension(".jpg"));
    CHECK(IsSupportedWallpaperExtension(".JPG"));
    CHECK(IsSupportedWallpaperExtension(".jpeg"));
    CHECK(IsSupportedWallpaperExtension(".png"));
    CHECK(IsSupportedWallpaperExtension(".DDS"));
    CHECK_FALSE(IsSupportedWallpaperExtension(".webp"));
    CHECK_FALSE(IsSupportedWallpaperExtension(".txt"));
    CHECK_FALSE(IsSupportedWallpaperExtension(""));
}

TEST_CASE("cover UV math preserves aspect ratio across 16:9, ultrawide, and 4:3 viewports")
{
    const auto exact = ComputeCoverUv(1920.0f, 1080.0f, 1344.0f, 756.0f);
    CHECK(exact.scaleX == Catch::Approx(1.0f));
    CHECK(exact.scaleY == Catch::Approx(1.0f));
    CHECK(exact.offsetX == Catch::Approx(0.0f));
    CHECK(exact.offsetY == Catch::Approx(0.0f));

    // 21:9 ultrawide (3440x1440) displaying a 16:9 image crops vertically around the center.
    const auto wide = ComputeCoverUv(3440.0f, 1440.0f, 1344.0f, 756.0f);
    CHECK(wide.scaleX == Catch::Approx(1.0f));
    CHECK(wide.offsetX == Catch::Approx(0.0f));
    CHECK(wide.scaleY < 1.0f);
    CHECK(wide.offsetY == Catch::Approx((1.0f - wide.scaleY) * 0.5f));

    // 4:3 viewport displaying a 16:9 image crops horizontally around the center.
    const auto narrow = ComputeCoverUv(1600.0f, 1200.0f, 1344.0f, 756.0f);
    CHECK(narrow.scaleY == Catch::Approx(1.0f));
    CHECK(narrow.offsetY == Catch::Approx(0.0f));
    CHECK(narrow.scaleX == Catch::Approx(0.75f));
    CHECK(narrow.offsetX == Catch::Approx(0.125f));

    // Degenerate dimensions fall back safely to full UV.
    const auto bad = ComputeCoverUv(0.0f, 1080.0f, 1344.0f, 756.0f);
    CHECK(bad.scaleX == Catch::Approx(1.0f));
    CHECK(bad.scaleY == Catch::Approx(1.0f));
}

TEST_CASE("boot and main-menu wallpaper follows the same boot-through-main-menu lifecycle as mist replacement")
{
    MistState s;
    s.BeginBoot();
    CHECK(s.ShouldDrawWallpaper());
    CHECK(s.ShouldReplaceMist());
    CHECK(s.WantsMistHook());

    // Boot-init Loading Menu keeps the same wallpaper from boot frame 0 until Main Menu opens.
    s.OnLoadingMenu(true);
    CHECK(s.ShouldDrawWallpaper());

    // Seamless transition into Main Menu.
    s.OnMainMenu(true);
    CHECK(s.ShouldDrawWallpaper());

    // Loading a save stops wallpaper during gameplay loading screens.
    s.OnMainMenu(false);
    s.OnLoadingMenu(true);
    CHECK_FALSE(s.ShouldDrawWallpaper());

    // Returning to Main Menu shows wallpaper again.
    s.OnLoadingMenu(false);
    s.OnMainMenu(true);
    CHECK(s.ShouldDrawWallpaper());

    // Disabling atmosphere still allows rotating wallpapers to draw.
    s.atmosphere = false;
    CHECK_FALSE(s.ShouldReplaceMist());
    CHECK(s.ShouldDrawWallpaper());
    CHECK(s.WantsMistHook());

    // Disabling wallpapers too stops both.
    s.wallpapers = false;
    CHECK_FALSE(s.ShouldDrawWallpaper());
    CHECK_FALSE(s.WantsMistHook());
}
