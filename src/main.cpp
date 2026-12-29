#include "core/Compat.h"
#include "core/Frame.h"
#include "core/Host.h"
#include "core/Hud.h"
#include "core/LoreBox.h"
#include "core/OStim.h"
#include "core/SettingsFile.h"
#include "core/Surfaces.h"
#include "core/Theme.h"
#include "core/ThemeMessage.h"
#include "core/TrueHud.h"
#include "surfaces/banners/Banners.h"
#include "surfaces/barter/Barter.h"
#include "surfaces/bestiary/Bestiary.h"
#include "surfaces/charactersheet/CharacterSheet.h"
#include "surfaces/cheats/Cheats.h"
#include "surfaces/compass/Compass.h"
#include "surfaces/compass/Markers.h"
#include "surfaces/console/Console.h"
#include "surfaces/container/Container.h"
#include "surfaces/crafting/Crafting.h"
#include "surfaces/dialogue/Dialogue.h"
#include "surfaces/message/Message.h"
#include "surfaces/message/SkyMessage.h"
#include "surfaces/effects/Effects.h"
#include "surfaces/favorites/Favorites.h"
#include "surfaces/hub/Hub.h"
#include "surfaces/hud/Aim.h"
#include "surfaces/hud/CarryWeight.h"
#include "surfaces/hud/Casting.h"
#include "surfaces/hud/Crosshair.h"
#include "surfaces/hud/Followers.h"
#include "surfaces/hud/Oxygen.h"
#include "surfaces/hud/Prompt.h"
#include "surfaces/hud/Shout.h"
#include "surfaces/hud/Target.h"
#include "surfaces/hud/Vitals.h"
#include "surfaces/gift/Gift.h"
#include "surfaces/inventory/Inventory.h"
#include "surfaces/journal/Journal.h"
#include "surfaces/levelup/LevelUp.h"
#include "surfaces/loading/Loading.h"
#include "surfaces/book/Book.h"
#include "surfaces/lockpicking/Lockpicking.h"
#include "surfaces/magic/Magic.h"
#include "surfaces/mainmenu/MainMenu.h"
#include "surfaces/map/Map.h"
#include "surfaces/map/Paper.h"
#include "surfaces/widgets/Widgets.h"
#include "surfaces/mcm/Mcm.h"
#include "surfaces/nameplates/Nameplates.h"
#include "surfaces/racemenu/RaceMenu.h"
#include "surfaces/notifications/Notifications.h"
#include "surfaces/portraits/Portraits.h"
#include "surfaces/quickloot/QuickLoot.h"
#include "surfaces/saves/Saves.h"
#include "surfaces/skills/Skills.h"
#include "surfaces/sleep/Sleep.h"
#include "surfaces/subtitles/Subtitles.h"
#include "surfaces/tracker/Tracker.h"
#include "surfaces/training/Training.h"
#include "surfaces/tutorial/Tutorial.h"
#include "surfaces/uiext/UiExt.h"

SKSEPluginInfo(
    .Version = { PLUGIN_VERSION_MAJOR, PLUGIN_VERSION_MINOR, PLUGIN_VERSION_PATCH, 0 },
    .Name = "Lodestar",
    .Author = "ColdSun",
    .SupportEmail = "",
    .StructCompatibility = SKSE::StructCompatibility::Independent,
    .RuntimeCompatibility = SKSE::VersionIndependence::AddressLibrary,
    .MinimumSKSEVersion = { 2, 0, 0, 0 }
)

namespace
{
    using namespace Lodestar;

    Core::SettingsStore g_settings;
    Core::Registry      g_surfaces{ g_settings, [](std::string_view a_line) { SKSE::log::info("{}", a_line); } };

    // Other plugins hear the theme and the scale (api/LodestarAPI.h). The first message goes out at
    // kDataLoaded, when the plugins that listen have registered and the settings file has been read; after
    // that a message goes out only when the theme or the scale is not what was last sent.
    bool        g_themeReady = false;
    std::string g_sentTheme;
    double      g_sentScale = 0.0;
    bool        g_themeSent = false;

    void SendTheme(const std::string& a_theme, double a_scale)
    {
        if (g_themeSent && a_theme == g_sentTheme && a_scale == g_sentScale) {
            return;
        }
        g_themeSent = true;
        g_sentTheme = a_theme;
        g_sentScale = a_scale;
        auto message = Core::MakeThemeMessage(a_theme, a_scale);
        if (const auto* messaging = SKSE::GetMessagingInterface()) {
            messaging->Dispatch(LodestarAPI::kThemeMessage, &message, sizeof message, nullptr);
        }
        SKSE::log::info("[theme] sent \"{}\" at {}", a_theme, a_scale);
    }

    void ApplyCoreSettings(const Core::Json& a_core)
    {
        bool        known = true;
        std::string theme = Core::ThemeOf(a_core, known);
        if (!known) {
            SKSE::log::warn("[settings] Lodestar has no theme {}: \"{}\" is used", a_core["theme"].dump(), theme);
        }
        const double scale = Core::ScaleOf(a_core.value("scale", Core::Json{}));
        Core::Host::SetTheme(theme);
        Core::Host::SetScale(scale);
        MainMenu::SetTheme(theme);
        if (g_themeReady) {
            SendTheme(theme, scale);
        }
    }

    // What Lodestar keeps in the save game goes through here: each record is the surface's that owns it.
    constexpr std::uint32_t kSaveId = 'LDST';

    void OnSave(SKSE::SerializationInterface* a_save)
    {
        Favorites::Save(a_save);
        Portraits::Save(a_save);
    }

    void OnLoad(SKSE::SerializationInterface* a_save)
    {
        std::uint32_t type = 0;
        std::uint32_t version = 0;
        std::uint32_t length = 0;
        while (a_save->GetNextRecordInfo(type, version, length)) {
            if (!Favorites::Load(a_save, type, version) && !Portraits::Load(a_save, type, version)) {
                SKSE::log::warn("[save] a record this Lodestar does not know was left unread ({:08X})", type);
            }
        }
    }

    void OnRevert(SKSE::SerializationInterface*)
    {
        Favorites::Revert();
        Portraits::Revert();
    }

    // The controls Magelight switches off while a page holds the keyboard: movement, looking, activate, the
    // menus, the view switch and the zoom. Fighting and sneaking it leaves on.
    constexpr std::uint32_t kMagelightHeld = 0x22F;
    constexpr std::uint32_t kMagelightLeft = 0xC0;

    // The game keeps its control switches in the save. A save written while a Lodestar page held the keyboard
    // (the Journal's Save, before it gave the keyboard back first) brings the game up with no activate, no
    // menus and no Escape. Such a save is known by Magelight's own set being off with fighting and sneaking
    // on, which no DisablePlayerControls leaves; those controls are switched back on. The log has the switches
    // either way.
    void RepairControls(const char* a_when)
    {
        auto* controls = RE::ControlMap::GetSingleton();
        if (!controls) {
            return;
        }
        // Never restore gameplay controls while Magelight UI mode or a pausing/modal menu legitimately holds them.
        if (const auto* api = Core::Host::Api(); api && api->GetUIModeOwner() != 0) {
            return;
        }
        if (auto* ui = RE::UI::GetSingleton(); ui && (ui->GameIsPaused() || ui->IsMenuOpen(RE::MainMenu::MENU_NAME) ||
                                                         ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME))) {
            return;
        }
        std::uint32_t enabled = 0;
        std::uint32_t stored = 0;
        controls->GetControlsState(enabled, stored);
        const bool held = (enabled & (kMagelightHeld & ~0x3u)) == 0 && (enabled & kMagelightLeft) == kMagelightLeft;
        SKSE::log::info("[controls] {}: the game's controls are {:08X} (stored {:08X}){}", a_when, enabled, stored,
            held ? ": Magelight's set is off, as a save written while a page held the keyboard has it: switched back on" : "");
        if (held) {
            controls->ToggleControls(static_cast<RE::ControlMap::UEFlag>(kMagelightHeld), true, false);
        }
    }

    void OnMessage(SKSE::MessagingInterface::Message* a_message)
    {
        if (!a_message) {
            return;
        }
        if (a_message->type == SKSE::MessagingInterface::kPostLoadGame || a_message->type == SKSE::MessagingInterface::kNewGame) {
            RepairControls("a game has loaded");
            Core::Frame::After(std::chrono::seconds(5), [] { RepairControls("five seconds after the load"); });
        }
        if (a_message->type != SKSE::MessagingInterface::kDataLoaded) {
            if (a_message->type == SKSE::MessagingInterface::kPreLoadGame || a_message->type == SKSE::MessagingInterface::kNewGame) {
                Core::Hud::ResetModes();
                HudAim::Reset();
                Oxygen::Reset();
                CarryWeight::Reset();
                Casting::Reset();
                Shout::Reset();
                Target::Reset();
            }
            if (a_message->type == SKSE::MessagingInterface::kSaveGame || a_message->type == SKSE::MessagingInterface::kDeleteGame) {
                Saves::Invalidate();
            }
            Subtitles::OnGameMessage(a_message->type);
            Tracker::OnGameMessage(a_message->type);
            Effects::OnGameMessage(a_message->type);
            Compass::OnGameMessage(a_message->type);
            Nameplates::OnGameMessage(a_message->type);
            Followers::OnGameMessage(a_message->type);
            Banners::OnGameMessage(a_message->type);
            Mcm::OnGameMessage(a_message->type);
            Widgets::OnGameMessage(a_message->type);
            Core::OStim::OnGameMessage(a_message->type);
            Core::TrueHud::OnGameMessage(a_message->type);
            Notifications::OnGameMessage(a_message->type);
            Message::SkyMessage::OnGameMessage(a_message->type);
            Loading::OnGameMessage(a_message->type, a_message->data);
            MainMenu::OnGameMessage(a_message->type);
            Portraits::OnGameMessage(a_message->type);
            return;
        }

        // Refresh game thread ID for TrueHUD API consumers.
        Core::TrueHud::OnGameMessage(a_message->type);

        // Check for conflicting/replaced mods (real SkyUI, MCM Helper DLL, MCM Recorder, missing stand-in)
        // so any issues are logged immediately and shown on the Main Menu.
        Core::Compat::Check();

        // The paper map is the game's world map with other numbers: it needs no page and no host.
        Map::Paper::Start();
        // SkyUI's HUD widgets, for Lodestar's SKI_WidgetBase: no page either, the game's HUD movie.
        Widgets::Start();
        // OStim Standalone compatibility: detects active player scenes so Lodestar windows (except Console)
        // and HUD overlays stay out of the way.
        Core::OStim::Start();
        // BestiaryMenu host wrapper: takes over with a synthetic carrier when SkyUI is absent, and prevents
        // DragonbornsBestiary.dll's null-uiMovie CTD even if Lodestar's Bestiary surface is disabled.
        Bestiary::Start();

        // Every section is declared before the file is read, so the file's mistakes are reported in full.
        g_settings.Declare("core", Core::CoreDefaults());
        g_settings.Describe("core", Core::CorePanel());
        g_settings.Subscribe("core", ApplyCoreSettings);
        g_surfaces.Add(Notifications::MakeSurface());
        g_surfaces.Add(Subtitles::MakeSurface());
        g_surfaces.Add(Banners::MakeSurface());
        g_surfaces.Add(Effects::MakeSurface());
        g_surfaces.Add(Widgets::MakeSurface(g_settings));
        g_surfaces.Add(Widgets::MakeArrangeSurface(g_settings));
        g_surfaces.Add(Vitals::MakeSurface());
        g_surfaces.Add(Followers::MakeSurface());
        g_surfaces.Add(Shout::MakeSurface());
        g_surfaces.Add(Oxygen::MakeSurface());
        g_surfaces.Add(CarryWeight::MakeSurface());
        g_surfaces.Add(Casting::MakeSurface());
        g_surfaces.Add(Compass::MakeSurface());
        g_surfaces.Add(Tracker::MakeSurface());
        g_surfaces.Add(Crosshair::MakeSurface());
        g_surfaces.Add(Prompt::MakeSurface());
        g_surfaces.Add(QuickLoot::MakeSurface());
        g_surfaces.Add(Target::MakeSurface());
        g_surfaces.Add(Nameplates::MakeSurface());
        g_surfaces.Add(Hub::MakeSurface());
        g_surfaces.Add(Cheats::MakeSurface(g_settings));
        g_surfaces.Add(Console::MakeSurface());
        g_surfaces.Add(Favorites::MakeSurface());
        g_surfaces.Add(LoreBox::MakeSurface());
        g_surfaces.Add(Inventory::MakeSurface());
        g_surfaces.Add(Magic::MakeSurface());
        g_surfaces.Add(Container::MakeSurface());
        g_surfaces.Add(Barter::MakeSurface());
        g_surfaces.Add(Gift::MakeSurface());
        g_surfaces.Add(Crafting::MakeSurface());
        g_surfaces.Add(Message::MakeSurface());
        g_surfaces.Add(Tutorial::MakeSurface());
        g_surfaces.Add(UiExt::MakeSurface());
        g_surfaces.Add(Bestiary::MakeSurface());
        g_surfaces.Add(CharacterSheet::MakeSurface());
        g_surfaces.Add(Sleep::MakeSurface());
        g_surfaces.Add(Training::MakeSurface());
        g_surfaces.Add(LevelUp::MakeSurface());
        g_surfaces.Add(RaceMenu::MakeSurface());
        g_surfaces.Add(Skills::MakeSurface());
        g_surfaces.Add(Dialogue::MakeSurface());
        g_surfaces.Add(Journal::MakeSurface(g_settings));
        g_surfaces.Add(Mcm::MakeSurface());
        g_surfaces.Add(Map::MakeSurface());
        g_surfaces.Add(MainMenu::MakeSurface());
        g_surfaces.Add(Loading::MakeSurface());
        g_surfaces.Add(Book::MakeSurface(g_settings));
        g_surfaces.Add(Lockpicking::MakeSurface());
        g_surfaces.Add(Portraits::MakeSurface());
        Core::SettingsFile::Start(g_settings);

        // The file is read by now: its theme and scale are the ones to tell the other plugins.
        {
            const Core::Json core = g_settings.Get("core");
            bool             known = true;
            SendTheme(Core::ThemeOf(core, known), Core::ScaleOf(core.value("scale", Core::Json{})));
            g_themeReady = true;
        }

        // Without the host no surface is started, and the game draws everything itself.
        if (Core::Host::Acquire()) {
            g_surfaces.Start();
        } else {
            MainMenu::OnHostFailed();
        }
    }
}

SKSEPluginLoad(const SKSE::LoadInterface* a_skse)
{
    SKSE::Init(a_skse);
    // Info level with flush on warnings/errors avoids per-line disk flushes during gameplay.
    spdlog::set_level(spdlog::level::info);
    spdlog::flush_on(spdlog::level::warn);
    SKSE::log::info("Lodestar v{} loaded on runtime {}", PLUGIN_VERSION, REL::Module::get().version().string());

    // Calls written into the game: the paper map's marker lift (surfaces/map/Paper.cpp), the compass's
    // marker details (surfaces/compass/Markers.cpp), and the COCKS LoadMovie guard (surfaces/crafting/Crafting.cpp).
    SKSE::AllocTrampoline(14 + Lodestar::Compass::Markers::Room() + Lodestar::Crafting::Room());

    // Before Community Shaders looks for FlatMapMarkersSSE.dll at PostPostLoad (surfaces/map/Paper.cpp).
    Lodestar::Map::Paper::Announce();

    // Before third-party combat mods call TRUEHUD_API::RequestPluginAPI() at kPostLoad (core/TrueHud.cpp).
    Lodestar::Core::TrueHud::Announce();

    // Before Skyrim opens Mist Menu for the pre-main-menu boot screen (surfaces/mainmenu/MainMenu.cpp).
    Lodestar::MainMenu::InstallEarlyMistHook();

    const auto* messaging = SKSE::GetMessagingInterface();
    if (!messaging || !messaging->RegisterListener(OnMessage)) {
        SKSE::log::error("could not register the SKSE message listener");
        return false;
    }

    // SKI_ConfigBase's native functions: Lodestar's own version of SkyUI's script (data/Source/Scripts).
    const auto* papyrus = SKSE::GetPapyrusInterface();
    if (!papyrus || !papyrus->Register(Mcm::RegisterNatives)) {
        SKSE::log::error("could not register the mod configuration menu's Papyrus functions");
    }
    if (!papyrus || !papyrus->Register(Widgets::RegisterNatives)) {
        SKSE::log::error("could not register the HUD widgets' Papyrus functions");
    }
    if (!papyrus || !papyrus->Register(Message::SkyMessage::RegisterNatives)) {
        SKSE::log::error("could not register SkyMessage Papyrus functions");
    }

    const auto* save = SKSE::GetSerializationInterface();
    save->SetUniqueID(kSaveId);
    save->SetSaveCallback(OnSave);
    save->SetLoadCallback(OnLoad);
    save->SetRevertCallback(OnRevert);
    return true;
}
