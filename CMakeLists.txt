cmake_minimum_required(VERSION 3.21)

if(NOT DEFINED CMAKE_TOOLCHAIN_FILE AND DEFINED ENV{VCPKG_ROOT})
    set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE STRING "")
endif()
if(NOT DEFINED VCPKG_TARGET_TRIPLET)
    set(VCPKG_TARGET_TRIPLET "x64-windows-static" CACHE STRING "")
endif()

project(
    Lodestar
    VERSION 0.98.0
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# CommonLib from the pinned overlay port (ports/commonlibsse-ng, the same pin as
# Magelight UI). Its exported target re-exports these, so each must be findable.
find_package(directxtk CONFIG REQUIRED)
find_package(directxtex CONFIG REQUIRED)
find_package(directxmath CONFIG REQUIRED)
find_package(fmt CONFIG REQUIRED)
find_package(spdlog CONFIG REQUIRED)
find_package(CommonLibSSE CONFIG REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

set(PLUGIN_AUTHOR "ColdSun")
set(RC_DESCRIPTION "Lodestar SKSE Plugin")
configure_file(cmake/version.rc.in ${CMAKE_CURRENT_BINARY_DIR}/version.rc @ONLY)

# The parts with no game or host headers. The unit tests build these on their own.
set(LODESTAR_PURE_SOURCES
    src/core/Actions.cpp
    src/core/KeyNames.cpp
    src/core/Settings.cpp
    src/core/Surfaces.cpp
    src/core/Theme.cpp
    src/core/ThemeMessage.cpp
    src/surfaces/bestiary/Model.cpp
    src/surfaces/book/Model.cpp
    src/surfaces/cheats/Model.cpp
    src/surfaces/charactersheet/Model.cpp
    src/surfaces/console/Model.cpp
    src/surfaces/crafting/Categories.cpp
    src/surfaces/effects/SurvivalRules.cpp
    src/surfaces/favorites/Groups.cpp
    src/surfaces/hud/FollowerRules.cpp
    src/surfaces/hud/ShoutRules.cpp
    src/surfaces/hub/CharacterModel.cpp
    src/surfaces/lockpicking/Model.cpp
    src/surfaces/mcm/Helper.cpp
    src/surfaces/mcm/Memory.cpp
    src/surfaces/mcm/Page.cpp
    src/surfaces/mcm/Stars.cpp
    src/surfaces/notifications/History.cpp
    src/surfaces/notifications/NotificationSettings.cpp
    src/surfaces/portraits/Crop.cpp
    src/surfaces/portraits/CustomImport.cpp
    src/surfaces/portraits/Files.cpp
    src/surfaces/portraits/Fingerprint.cpp
    src/surfaces/portraits/Party.cpp
    src/surfaces/portraits/Pixels.cpp
    src/surfaces/portraits/Settle.cpp
    src/surfaces/quickloot/Model.cpp
    src/surfaces/tutorial/Model.cpp
    src/surfaces/uiext/Model.cpp
    src/surfaces/widgets/Ids.cpp
    src/surfaces/widgets/Places.cpp
    src/surfaces/widgets/Skins.cpp
)

add_library(${PROJECT_NAME} SHARED
    src/main.cpp
    src/core/Host.cpp
    src/core/Clipboard.cpp
    src/core/Compat.cpp
    src/core/ControlGroups.cpp
    src/core/Frame.cpp
    src/core/Hud.cpp
    src/core/HudMovie.cpp
    src/core/HudVeil.cpp
    src/core/HudView.cpp
    src/core/InputMap.cpp
    src/core/LoreBox.cpp
    src/core/MenuShell.cpp
    src/core/MovieCalls.cpp
    src/core/OStim.cpp
    src/core/Preview3D.cpp
    src/core/SceneDirector.cpp
    src/core/SettingsFile.cpp
    src/core/Stillness.cpp
    src/core/Takeover.cpp
    src/core/Tdm.cpp
    src/core/TrueHud.cpp
    src/surfaces/banners/Banners.cpp
    src/surfaces/barter/Barter.cpp
    src/surfaces/book/Book.cpp
    src/surfaces/charactersheet/CharacterSheet.cpp
    src/surfaces/cheats/Cheats.cpp
    src/surfaces/cheats/Index.cpp
    src/surfaces/cheats/Keys.cpp
    src/surfaces/compass/Compass.cpp
    src/surfaces/compass/FloatingMarkers.cpp
    src/surfaces/compass/Markers.cpp
    src/surfaces/console/Console.cpp
    src/surfaces/console/Inspect.cpp
    src/surfaces/console/Pick.cpp
    src/surfaces/container/Container.cpp
    src/surfaces/crafting/Crafting.cpp
    src/surfaces/dialogue/Dialogue.cpp
    src/surfaces/effects/Effects.cpp
    src/surfaces/effects/Survival.cpp
    src/surfaces/effects/SurvivalLevel.cpp
    src/surfaces/favorites/Favorites.cpp
    src/surfaces/favorites/GroupUse.cpp
    src/surfaces/hub/Character.cpp
    src/surfaces/hub/Hub.cpp
    src/surfaces/hud/Aim.cpp
    src/surfaces/hud/CarryWeight.cpp
    src/surfaces/hud/Casting.cpp
    src/surfaces/hud/Crosshair.cpp
    src/surfaces/hud/Followers.cpp
    src/surfaces/hud/Look.cpp
    src/surfaces/hud/Oxygen.cpp
    src/surfaces/hud/Prompt.cpp
    src/surfaces/hud/Shout.cpp
    src/surfaces/hud/Stage.cpp
    src/surfaces/hud/Target.cpp
    src/surfaces/hud/Vitals.cpp
    src/surfaces/gift/Gift.cpp
    src/surfaces/inventory/Inventory.cpp
    src/surfaces/items/ItemMenu.cpp
    src/surfaces/journal/Controls.cpp
    src/surfaces/journal/Help.cpp
    src/surfaces/journal/Journal.cpp
    src/surfaces/journal/LodestarSettings.cpp
    src/surfaces/journal/Quests.cpp
    src/surfaces/journal/Settings.cpp
    src/surfaces/journal/Stats.cpp
    src/surfaces/journal/System.cpp
    src/surfaces/levelup/LevelUp.cpp
    src/surfaces/loading/Loading.cpp
    src/surfaces/lockpicking/Lockpicking.cpp
    src/surfaces/magic/Magic.cpp
    src/surfaces/mainmenu/Atmosphere.cpp
    src/surfaces/mainmenu/MainMenu.cpp
    src/surfaces/map/CustomIcons.cpp
    src/surfaces/map/Finder.cpp
    src/surfaces/map/Glow.cpp
    src/surfaces/map/Map.cpp
    src/surfaces/map/Paper.cpp
    src/surfaces/mcm/HelperNatives.cpp
    src/surfaces/mcm/Logo.cpp
    src/surfaces/mcm/Mcm.cpp
    src/surfaces/mcm/Panel.cpp
    src/surfaces/mcm/Recall.cpp
    src/surfaces/mcm/Natives.cpp
    src/surfaces/message/Message.cpp
    src/surfaces/message/SkyMessage.cpp
    src/surfaces/nameplates/Nameplates.cpp
    src/surfaces/racemenu/Film.cpp
    src/surfaces/racemenu/Model.cpp
    src/surfaces/racemenu/RaceMenu.cpp
    src/surfaces/racemenu/Sculpt.cpp
    src/surfaces/racemenu/Presets.cpp
    src/surfaces/portraits/ImageImport.cpp
    src/surfaces/portraits/Look.cpp
    src/surfaces/portraits/Portraits.cpp
    src/surfaces/portraits/Render.cpp
    src/surfaces/notifications/Notifications.cpp
    src/surfaces/notifications/Page.cpp
    src/surfaces/notifications/Tap.cpp
    src/surfaces/quickloot/Input.cpp
    src/surfaces/quickloot/Inventory.cpp
    src/surfaces/quickloot/QuickLoot.cpp
    src/surfaces/saves/Listing.cpp
    src/surfaces/saves/Saves.cpp
    src/surfaces/skills/Skills.cpp
    src/surfaces/sleep/Sleep.cpp
    src/surfaces/subtitles/Subtitles.cpp
    src/surfaces/subtitles/Watch.cpp
    src/surfaces/tracker/Tracker.cpp
    src/surfaces/training/Training.cpp
    src/surfaces/tutorial/Tutorial.cpp
    src/surfaces/uiext/UiExt.cpp
    src/surfaces/bestiary/Bestiary.cpp
    src/surfaces/widgets/Arrange.cpp
    src/surfaces/widgets/Widgets.cpp
    ${LODESTAR_PURE_SOURCES}
    ${CMAKE_CURRENT_BINARY_DIR}/version.rc
)

# The portraits' shaders (src/surfaces/portraits/Portrait.hlsl), compiled here so a mistake in them fails the build
# instead of the game's first capture.
find_program(LODESTAR_FXC fxc HINTS "C:/Program Files (x86)/Windows Kits/10/bin/10.0.26100.0/x64" REQUIRED)
set(LODESTAR_SHADER_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(LODESTAR_PORTRAIT_HLSL ${CMAKE_CURRENT_SOURCE_DIR}/src/surfaces/portraits/Portrait.hlsl)
add_custom_command(
    OUTPUT ${LODESTAR_SHADER_DIR}/PortraitVS.h ${LODESTAR_SHADER_DIR}/PortraitPS.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${LODESTAR_SHADER_DIR}
    COMMAND ${LODESTAR_FXC} /nologo /T vs_5_0 /E VS /Vn kPortraitVS /Fh ${LODESTAR_SHADER_DIR}/PortraitVS.h ${LODESTAR_PORTRAIT_HLSL}
    COMMAND ${LODESTAR_FXC} /nologo /T ps_5_0 /E PS /Vn kPortraitPS /Fh ${LODESTAR_SHADER_DIR}/PortraitPS.h ${LODESTAR_PORTRAIT_HLSL}
    DEPENDS ${LODESTAR_PORTRAIT_HLSL}
    COMMENT "Compiling the portrait shaders"
    VERBATIM
)
target_sources(${PROJECT_NAME} PRIVATE ${LODESTAR_SHADER_DIR}/PortraitVS.h ${LODESTAR_SHADER_DIR}/PortraitPS.h)

# Boot and main-menu native D3D11 wallpaper, snow & atmosphere shaders (src/surfaces/mainmenu/Atmosphere.hlsl).
set(LODESTAR_ATMO_HLSL ${CMAKE_CURRENT_SOURCE_DIR}/src/surfaces/mainmenu/Atmosphere.hlsl)
add_custom_command(
    OUTPUT
        ${LODESTAR_SHADER_DIR}/AtmosphereBackdropVS.h
        ${LODESTAR_SHADER_DIR}/AtmosphereBackdropPS.h
        ${LODESTAR_SHADER_DIR}/AtmosphereWallpaperPS.h
        ${LODESTAR_SHADER_DIR}/AtmosphereFlakeVS.h
        ${LODESTAR_SHADER_DIR}/AtmosphereFlakePS.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${LODESTAR_SHADER_DIR}
    COMMAND ${LODESTAR_FXC} /nologo /T vs_5_0 /E VSBackdrop /Vn kAtmosphereBackdropVS /Fh ${LODESTAR_SHADER_DIR}/AtmosphereBackdropVS.h ${LODESTAR_ATMO_HLSL}
    COMMAND ${LODESTAR_FXC} /nologo /T ps_5_0 /E PSBackdrop /Vn kAtmosphereBackdropPS /Fh ${LODESTAR_SHADER_DIR}/AtmosphereBackdropPS.h ${LODESTAR_ATMO_HLSL}
    COMMAND ${LODESTAR_FXC} /nologo /T ps_5_0 /E PSWallpaper /Vn kAtmosphereWallpaperPS /Fh ${LODESTAR_SHADER_DIR}/AtmosphereWallpaperPS.h ${LODESTAR_ATMO_HLSL}
    COMMAND ${LODESTAR_FXC} /nologo /T vs_5_0 /E VSFlake /Vn kAtmosphereFlakeVS /Fh ${LODESTAR_SHADER_DIR}/AtmosphereFlakeVS.h ${LODESTAR_ATMO_HLSL}
    COMMAND ${LODESTAR_FXC} /nologo /T ps_5_0 /E PSFlake /Vn kAtmosphereFlakePS /Fh ${LODESTAR_SHADER_DIR}/AtmosphereFlakePS.h ${LODESTAR_ATMO_HLSL}
    DEPENDS ${LODESTAR_ATMO_HLSL}
    COMMENT "Compiling the boot/main-menu wallpaper and atmosphere shaders"
    VERBATIM
)
target_sources(${PROJECT_NAME} PRIVATE
    ${LODESTAR_SHADER_DIR}/AtmosphereBackdropVS.h
    ${LODESTAR_SHADER_DIR}/AtmosphereBackdropPS.h
    ${LODESTAR_SHADER_DIR}/AtmosphereWallpaperPS.h
    ${LODESTAR_SHADER_DIR}/AtmosphereFlakeVS.h
    ${LODESTAR_SHADER_DIR}/AtmosphereFlakePS.h
)

target_precompile_headers(${PROJECT_NAME} PRIVATE cmake/PCH.h)
target_include_directories(${PROJECT_NAME} PRIVATE src api ${LODESTAR_SHADER_DIR})
target_include_directories(${PROJECT_NAME} SYSTEM PRIVATE extern/magelight extern/tailor)

target_compile_definitions(${PROJECT_NAME} PRIVATE
    PLUGIN_VERSION="${PROJECT_VERSION}"
    PLUGIN_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
    PLUGIN_VERSION_MINOR=${PROJECT_VERSION_MINOR}
    PLUGIN_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)
# Full standalone PDBs stay enabled for the < 1.0.0 beta so Crash Logger SSE resolves exact file/line stack frames.
target_compile_options(${PROJECT_NAME} PRIVATE /W4 /permissive- /utf-8 /Zc:preprocessor $<$<CONFIG:Release>:/Zi>)
target_link_options(${PROJECT_NAME} PRIVATE $<$<CONFIG:Release>:/DEBUG:FULL /PDBALTPATH:%_PDB% /OPT:REF /OPT:ICF>)

# The x64-windows-static triplet builds its libraries against the static CRT.
set_target_properties(${PROJECT_NAME} PROPERTIES
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)

target_link_libraries(${PROJECT_NAME} PRIVATE CommonLibSSE::CommonLibSSE nlohmann_json::nlohmann_json Microsoft::DirectXTex d3d11)

# FlatMapMarkersSSE.dll by name only, so Community Shaders keeps its post-processing off Lodestar's paper map
# (src/standin/FlatMapMarkers.cpp). Shipped in SKSE\Plugins\Lodestar, where SKSE does not load it as a plugin.
add_library(FlatMapMarkersSSE SHARED src/standin/FlatMapMarkers.cpp)
set_target_properties(FlatMapMarkersSSE PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# TrueHUD.dll stand-in so mods using TRUEHUD_API::RequestPluginAPI() connect directly to Lodestar
# (src/standin/TrueHudStandIn.cpp). Shipped in SKSE\Plugins\Lodestar, where SKSE does not load it as a plugin.
add_library(TrueHUD SHARED src/standin/TrueHudStandIn.cpp)
set_target_properties(TrueHUD PROPERTIES MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# SkyrimScripting.MessageBox.dll stand-in so mods checking FileExists(), SKSE.GetPluginVersion(), or
# GetModuleHandle() detect Papyrus MessageBox support while Lodestar serves SkyMessage natives directly.
add_library(SkyMessageStandIn SHARED src/standin/SkyMessageStandIn.cpp)
target_compile_options(SkyMessageStandIn PRIVATE /W4 /permissive- /utf-8)
set_target_properties(SkyMessageStandIn PROPERTIES
    OUTPUT_NAME "SkyrimScripting.MessageBox"
    MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
)

option(LODESTAR_TESTS "Build the unit tests" ON)
if(LODESTAR_TESTS)
    find_package(Catch2 3 CONFIG REQUIRED)
    enable_testing()

    add_executable(LodestarTests
        tests/ActionsTests.cpp
        tests/BestiaryTests.cpp
        tests/BookTests.cpp
        tests/CarryWeightTests.cpp
        tests/CheatsTests.cpp
        tests/CharacterModelTests.cpp
        tests/CharacterSheetTests.cpp
        tests/CompatTests.cpp
        tests/CompassTests.cpp
        tests/ConsoleTests.cpp
        tests/ConsumableRulesTests.cpp
        tests/CraftingCategoriesTests.cpp
        tests/FavoritesCardTests.cpp
        tests/GroupsTests.cpp
        tests/HistoryTests.cpp
        tests/HudFactsTests.cpp
        tests/HudModesTests.cpp
        tests/FollowerRulesTests.cpp
        tests/ShoutRulesTests.cpp
        tests/OxygenTests.cpp
        tests/CastingTests.cpp
        tests/HudRulesTests.cpp
        tests/InventoryChargeTests.cpp
        tests/ItemTypeRulesTests.cpp
        tests/KeyNamesTests.cpp
        tests/LockpickingTests.cpp
        tests/LoreBoxTests.cpp
        tests/MagicTests.cpp
        tests/McmHelperTests.cpp
        tests/McmMemoryTests.cpp
        tests/McmPageTests.cpp
        tests/McmStarsTests.cpp
        tests/MainMenuTests.cpp
        tests/MenuShellTests.cpp
        tests/MyPreciousesTests.cpp
        tests/OStimTests.cpp
        tests/SceneDirectorTests.cpp
        tests/SettingsTests.cpp
        tests/SkillTreeTests.cpp
        tests/SkyMessageTests.cpp
        tests/StealGuardTests.cpp
        tests/StillnessTests.cpp
        tests/SubtitleTests.cpp
        tests/SurvivalTests.cpp
        tests/TdmRulesTests.cpp
        tests/TrackerTests.cpp
        tests/TrueHudTests.cpp
        tests/SurfacesTests.cpp
        tests/NameplatesTests.cpp
        tests/NotificationKindsTests.cpp
        tests/NotificationSettingsTests.cpp
        tests/PresetRulesTests.cpp
        tests/QuickLootTests.cpp
        tests/RaceMenuTests.cpp
        tests/SavesTests.cpp
        tests/SculptRulesTests.cpp
        tests/ThemeMessageTests.cpp
        tests/MapMarkersTests.cpp
        tests/MapPlacesTests.cpp
        tests/TutorialTests.cpp
        tests/UiExtTests.cpp
        tests/WidgetIdsTests.cpp
        tests/WidgetSkinsTests.cpp
        tests/PortraitsTests.cpp
        ${LODESTAR_PURE_SOURCES}
    )
    target_include_directories(LodestarTests PRIVATE src api)
    target_compile_definitions(LodestarTests PRIVATE LODESTAR_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    target_compile_options(LodestarTests PRIVATE /W4 /permissive- /utf-8)
    set_target_properties(LodestarTests PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>"
    )
    target_link_libraries(LodestarTests PRIVATE nlohmann_json::nlohmann_json Catch2::Catch2WithMain)
    add_test(NAME LodestarTests COMMAND LodestarTests)
endif()
