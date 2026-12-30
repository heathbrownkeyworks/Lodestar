#include "surfaces/loading/Loading.h"

#include "core/Frame.h"
#include "core/Host.h"
#include "core/HudView.h"
#include "core/QuestWords.h"
#include "surfaces/saves/Saves.h"

#include <condition_variable>
#include <thread>

// The loading screen's overlay (docs/contracts/loading.md).
//
// While a loading screen is up the game's main thread is busy loading: nothing may be read from the game, and
// on AE the loading menu's open and close can come on another thread. So the player is read on the game thread
// while the game runs, into a snapshot kept a second old at most, and the snapshot is what the page is sent
// when the loading screen opens. A save being loaded is another character, or the same one at another time: its
// header is read from its file as SKSE says which save it is (kPreLoadGame), and that is sent instead.
namespace Lodestar::Loading
{
    namespace
    {
        // Magelight draws a view on loading screens from this version on, where it says it can.
        constexpr std::uint32_t kFirstHost = 11000;  // 1.10.0
        constexpr auto          kSnapshotEvery = std::chrono::seconds(5);  // refresh travel snapshot every 5 s during play
        // How long the loading screen waits to hear a save named before it is taken for a load through a door:
        // a save's load and the loading menu's opening come in either order, close together.
        constexpr auto kSaveWait = std::chrono::milliseconds(250);

        // The whole screen; the page keeps to its edges. Shown only while a loading screen is up.
        Core::HudView g_view{ "loading", { .fullscreen = true, .clickThrough = true } };

        // The menu events can come on any thread, the snapshot is written on the game thread, and the wait for a
        // save's name runs on a thread of its own, so everything below is under the lock.
        std::mutex  g_lock;
        bool        g_on = false;
        Core::Json  g_snapshot;          // the player as the game had them a moment ago; null when there is no game
        Core::Json  g_save;              // the save that is loading, from its header; null when none is
        bool        g_open = false;      // the loading menu is open
        bool        g_shown = false;     // the page has something up
        bool        g_newGame = false;   // New Game was chosen at the main menu: the next loading screen is its
        std::uint64_t g_screen = 0;      // counts the loading screens, so a late wait knows it is stale
        bool        g_hideGameText = true;

        // The loading menu's own movie (its level meter and tip) is to be hidden. Read by the menu's AdvanceMovie,
        // on the thread that advances and draws that movie: nothing else touches the movie.
        std::atomic_bool g_hideMovie{ false };
        // While Lodestar's loading overlay is shown (which draws its own Celestial Astrolabe spinner on every
        // load screen), hide the game's LoadWaitSpinner movie so save loads never show two overlapping spinners.
        std::atomic_bool g_hideSpinner{ false };

        // The skills by actor value, in the game's order (6 One-Handed to 23 Enchanting), named by the actor
        // value as the Skills menu's page names them.
        constexpr std::pair<RE::ActorValue, const char*> kSkills[] = {
            { RE::ActorValue::kOneHanded, "OneHanded" },
            { RE::ActorValue::kTwoHanded, "TwoHanded" },
            { RE::ActorValue::kArchery, "Marksman" },
            { RE::ActorValue::kBlock, "Block" },
            { RE::ActorValue::kSmithing, "Smithing" },
            { RE::ActorValue::kHeavyArmor, "HeavyArmor" },
            { RE::ActorValue::kLightArmor, "LightArmor" },
            { RE::ActorValue::kPickpocket, "Pickpocket" },
            { RE::ActorValue::kLockpicking, "Lockpicking" },
            { RE::ActorValue::kSneak, "Sneak" },
            { RE::ActorValue::kAlchemy, "Alchemy" },
            { RE::ActorValue::kSpeech, "Speechcraft" },
            { RE::ActorValue::kAlteration, "Alteration" },
            { RE::ActorValue::kConjuration, "Conjuration" },
            { RE::ActorValue::kDestruction, "Destruction" },
            { RE::ActorValue::kIllusion, "Illusion" },
            { RE::ActorValue::kRestoration, "Restoration" },
            { RE::ActorValue::kEnchanting, "Enchanting" },
        };

        // The painted icon of a quest by the game's number for its kind, as the Journal's page has them.
        constexpr const char* kQuestArts[] = { "quest-side", "quest-main", "quest-college", "quest-thieves", "quest-brotherhood",
            "quest-companions", "quest-misc", "quest-daedric", "quest-side", "quest-civil-war", "quest-dawnguard", "quest-dragonborn" };

        std::string Text(const char* a_text)
        {
            return a_text ? a_text : "";
        }

        int Whole(float a_value)
        {
            return static_cast<int>(std::floor(a_value + 0.0001f));
        }

        // The five highest skills by their base level, highest first, the game's order at the same level.
        Core::Json Skills(RE::PlayerCharacter& a_player)
        {
            const auto* values = a_player.AsActorValueOwner();
            auto*       infos = RE::ActorValueList::GetSingleton();
            if (!values || !infos) {
                return nullptr;
            }
            struct Skill
            {
                const char* id;
                std::string name;
                int         level;
            };
            std::vector<Skill> skills;
            for (const auto& [value, id] : kSkills) {
                const auto* info = infos->GetActorValueInfo(value);
                skills.push_back({ id, info ? Text(info->GetFullName()) : std::string{}, Whole(values->GetBaseActorValue(value)) });
            }
            std::ranges::stable_sort(skills, std::greater{}, &Skill::level);
            Core::Json told = Core::Json::array();
            for (std::size_t i = 0; i < 5 && i < skills.size(); ++i) {
                told.push_back({ { "id", skills[i].id }, { "name", skills[i].name }, { "level", skills[i].level } });
            }
            return told;
        }

        // Those following the player: the player's teammates among the actors the game runs in full, but for
        // horses and what the player has summoned or raised.
        Core::Json Followers()
        {
            Core::Json told = Core::Json::array();
            auto*      lists = RE::ProcessLists::GetSingleton();
            if (!lists) {
                return told;
            }
            for (const auto& handle : lists->highActorHandles) {
                const auto actor = handle.get();
                if (!actor || actor->IsPlayerRef() || !actor->IsPlayerTeammate() || actor->IsCommandedActor() || actor->IsHorse() ||
                    actor->IsDead()) {
                    continue;
                }
                told.push_back({ { "name", Text(actor->GetDisplayFullName()) }, { "level", actor->GetLevel() } });
            }
            std::sort(told.begin(), told.end(),
                [](const Core::Json& a, const Core::Json& b) { return a["name"].get_ref<const std::string&>() < b["name"].get_ref<const std::string&>(); });
            return told;
        }

        // The tracked quest, by the objective the game showed last of a quest the player tracks.
        Core::Json Quest(RE::PlayerCharacter& a_player)
        {
            const auto& objectives = a_player.GetObjectives();
            for (auto at = objectives.size(); at-- > 0;) {
                const auto& shown = objectives[at];
                const auto* objective = shown.Objective;
                auto*       quest = objective ? objective->ownerQuest : nullptr;
                if (!quest || shown.InstanceState != RE::QUEST_OBJECTIVE_STATE::kDisplayed || !quest->IsActive()) {
                    continue;
                }
                const auto  type = static_cast<std::size_t>(quest->GetType());
                Core::Json  told{ { "name", Text(quest->GetName()) },
                     { "art", type < std::size(kQuestArts) ? kQuestArts[type] : "quest-side" } };
                if (const auto words = Core::FilledObjective(*quest, objective->displayText.c_str()); words && !words->empty()) {
                    told["objective"] = *words;
                }
                return told["name"].get_ref<const std::string&>().empty() ? nullptr : told;
            }
            return nullptr;
        }

        // The largest bounty on the player, and the hold it is in, by the crime faction's name.
        Core::Json Bounty(RE::PlayerCharacter& a_player)
        {
            const RE::TESFaction* most = nullptr;
            float                 gold = 0.0f;
            for (const auto& [faction, crime] : a_player.GetCrimeValue().crimeGoldMap) {
                const float owed = crime.violentCur + crime.nonViolentCur;
                if (faction && owed > gold) {
                    most = faction;
                    gold = owed;
                }
            }
            if (!most || gold < 1.0f) {
                return nullptr;
            }
            Core::Json told{ { "gold", Whole(gold) } };
            if (const char* hold = most->GetName(); hold && *hold) {
                told["hold"] = hold;
            }
            return told;
        }

        // Where the player is: the location's name, else the cell's, else the worldspace's.
        std::string Place(RE::PlayerCharacter& a_player)
        {
            if (const auto* location = a_player.GetCurrentLocation(); location && location->GetName() && *location->GetName()) {
                return location->GetName();
            }
            if (const auto* cell = a_player.GetParentCell(); cell && cell->GetName() && *cell->GetName()) {
                return cell->GetName();
            }
            const auto* world = a_player.GetWorldspace();
            return world ? Text(world->GetName()) : std::string{};
        }

        // The game writes the day, the time and the date as one line: "Loredas, 9:14 PM, 23rd of Sun's Dusk, 4E
        // 201". The page has the weekday and time on one line and the date under it.
        void Dated(Core::Json& a_told)
        {
            auto* calendar = RE::Calendar::GetSingleton();
            if (!calendar) {
                return;
            }
            char line[160]{};
            calendar->GetTimeDateString(line, static_cast<std::uint32_t>(std::size(line)), true);
            const std::string_view whole = line;
            const auto             first = whole.find(", ");
            const auto             second = first == std::string_view::npos ? first : whole.find(", ", first + 2);
            if (second == std::string_view::npos) {
                a_told["day"] = std::string{ whole };
            } else {
                a_told["day"] = std::string{ whole.substr(0, second) };
                a_told["date"] = std::string{ whole.substr(second + 2) };
            }
            const float hour = calendar->GetHour();
            a_told["night"] = hour < 6.0f || hour >= 20.0f;
        }

        // Safe gold sum without calling RE::Actor::GetGoldAmount(), which can null-deref during early
        // new-game / post-load initialization (ISS-0084).
        int SafeGoldAmount(RE::PlayerCharacter& a_player)
        {
            std::int64_t total = 0;
            if (const auto* base = a_player.GetBaseObject()) {
                if (const auto* cont = base->As<RE::TESContainer>(); cont && cont->containerObjects) {
                    for (std::uint32_t i = 0; i < cont->numContainerObjects; ++i) {
                        const auto* obj = cont->containerObjects[i];
                        if (obj && obj->obj && obj->obj->IsGold()) {
                            total += obj->count;
                        }
                    }
                }
            }
            if (const auto* changes = a_player.GetInventoryChanges(true); changes && changes->entryList) {
                for (const auto* entry : *changes->entryList) {
                    if (entry && entry->object && entry->object->IsGold()) {
                        total += entry->countDelta;
                    }
                }
            }
            return static_cast<int>((std::max)(std::int64_t{ 0 }, total));
        }

        // The player as the overlay shows them, read now. Null when there is no player in the world. Game thread.
        Core::Json Read()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !player->GetParentCell() || !player->Is3DLoaded() || !player->GetActorRuntimeData().currentProcess) {
                return nullptr;
            }
            Core::Json told{ { "kind", "travel" }, { "name", Text(player->GetName()) }, { "level", player->GetLevel() } };
            if (const auto* race = player->GetRace()) {
                told["race"] = Text(race->GetName());
                told["raceId"] = Text(race->GetFormEditorID());
            }
            if (const auto* base = player->GetActorBase()) {
                told["sex"] = base->GetSex() == RE::SEX::kFemale ? 1 : 0;
            }
            if (const auto* skills = player->GetInfoRuntimeData().skills; skills && skills->data && skills->data->levelThreshold > 0.0f) {
                told["progress"] = std::clamp(skills->data->xp / skills->data->levelThreshold, 0.0f, 1.0f);
            }
            if (auto skills = Skills(*player); !skills.is_null()) {
                told["skills"] = std::move(skills);
            }
            told["gold"] = SafeGoldAmount(*player);
            told["followers"] = Followers();
            Dated(told);
            if (auto place = Place(*player); !place.empty()) {
                told["location"] = std::move(place);
            }
            if (auto quest = Quest(*player); !quest.is_null()) {
                told["quest"] = std::move(quest);
            }
            if (const int perks = player->GetGameStatsData().perkCount; perks > 0) {
                told["perks"] = perks;
            }
            if (const auto* values = player->AsActorValueOwner()) {
                if (const int souls = Whole(values->GetActorValue(RE::ActorValue::kDragonSouls)); souls > 0) {
                    told["souls"] = souls;
                }
            }
            if (auto bounty = Bounty(*player); !bounty.is_null()) {
                told["bounty"] = std::move(bounty);
            }
            return told;
        }

        // The save that is loading, from its file's header: who, where and how long played. Its race's name is
        // the game's when the game knows the race by the header's editor id.
        Core::Json SaveOf(std::string_view a_file)
        {
            const auto header = Saves::HeaderOf(a_file);
            if (!header) {
                SKSE::log::debug("[loading] '{}' has no header that can be read: the game's own overlay is shown", a_file);
                return nullptr;
            }
            Core::Json told{ { "kind", "save" }, { "name", header->name }, { "level", header->level }, { "raceId", header->race },
                { "sex", header->sex == 1 ? 1 : 0 }, { "location", header->location }, { "played", header->played } };
            if (const auto* race = RE::TESForm::LookupByEditorID<RE::TESRace>(header->race); race && race->GetName() && *race->GetName()) {
                told["race"] = race->GetName();
            }
            return told;
        }

        // The loading menu's AdvanceMovie: the movie runs its frame, then is shown or hidden as the page wants.
        // On the thread that draws the movie, so the movie is never touched while it draws. Its 3D model is not
        // the movie's and stays.
        constexpr std::size_t kAdvanceMovie = 0x5;  // IMenu vtable slot
        void AdvanceThunk(RE::LoadingMenu* a_this, float a_interval, std::uint32_t a_currentTime);
        void SpinnerAdvanceThunk(RE::LoadWaitSpinner* a_this, float a_interval, std::uint32_t a_currentTime);
        REL::Relocation<decltype(&AdvanceThunk)>        g_advance;
        REL::Relocation<decltype(&SpinnerAdvanceThunk)> g_spinnerAdvance;
        bool                                            g_hooked = false;

        void AdvanceThunk(RE::LoadingMenu* a_this, float a_interval, std::uint32_t a_currentTime)
        {
            g_advance(a_this, a_interval, a_currentTime);
            if (a_this && a_this->uiMovie) {
                const bool visible = !g_hideMovie.load();
                if (a_this->uiMovie->GetVisible() != visible) {
                    a_this->uiMovie->SetVisible(visible);
                }
            }
        }

        void SpinnerAdvanceThunk(RE::LoadWaitSpinner* a_this, float a_interval, std::uint32_t a_currentTime)
        {
            g_spinnerAdvance(a_this, a_interval, a_currentTime);
            if (a_this && a_this->uiMovie) {
                const bool visible = !g_hideSpinner.load();
                if (a_this->uiMovie->GetVisible() != visible) {
                    a_this->uiMovie->SetVisible(visible);
                }
            }
        }

        // Once, at the first Enable; it passes everything through while the page is not up. VR is not covered.
        void Hook()
        {
            if (g_hooked || REL::Module::IsVR()) {
                return;
            }
            REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_LoadingMenu[0] };
            g_advance = vtable.write_vfunc(kAdvanceMovie, AdvanceThunk);
            REL::Relocation<std::uintptr_t> spinnerVtable{ RE::VTABLE_LoadWaitSpinner[0] };
            g_spinnerAdvance = spinnerVtable.write_vfunc(kAdvanceMovie, SpinnerAdvanceThunk);
            g_hooked = true;
            SKSE::log::info("[loading] AdvanceMovie hooks installed (LoadingMenu, LoadWaitSpinner)");
        }

        // Puts up what there is to show for this loading screen. Under the lock.
        void ShowLocked(const Core::Json& a_told)
        {
            if (!g_open || a_told.is_null()) {
                return;
            }
            if (!g_view.Show("loading", a_told.dump(-1, ' ', false, Core::Json::error_handler_t::replace))) {
                SKSE::log::debug("[loading] the page is not ready: the game's own overlay is shown");
                return;
            }
            g_shown = true;
            g_hideMovie = g_hideGameText && g_hooked;
            g_hideSpinner = g_hooked;
            SKSE::log::debug("[loading] shown: {}", a_told.value("kind", ""));
        }

        void HideLocked()
        {
            g_hideMovie = false;
            g_hideSpinner = false;
            if (g_shown) {
                g_view.Hide();
                g_shown = false;
            }
        }

        // Single managed timer worker for the brief wait after LoadingMenu opens (for kPreLoadGame to name a
        // save before showing the travel snapshot). Replaces per-transition detached threads and stops cleanly
        // on DLL unload.
        class SaveWaitWorker
        {
        public:
            SaveWaitWorker() :
                _thread([this](std::stop_token a_stop) { Run(std::move(a_stop)); })
            {}

            ~SaveWaitWorker()
            {
                _thread.request_stop();
                _cv.notify_all();
            }

            void Arm(std::uint64_t a_screen, std::chrono::steady_clock::time_point a_deadline)
            {
                {
                    std::scoped_lock lock{ _mutex };
                    _pending = true;
                    _screen = a_screen;
                    _deadline = a_deadline;
                }
                _cv.notify_one();
            }

            void Cancel()
            {
                {
                    std::scoped_lock lock{ _mutex };
                    _pending = false;
                }
                _cv.notify_one();
            }

        private:
            void Run(std::stop_token a_stop)
            {
                while (true) {
                    std::uint64_t screen = 0;
                    bool          fire = false;
                    {
                        std::unique_lock lock{ _mutex };
                        _cv.wait(lock, a_stop, [this] { return _pending; });
                        if (a_stop.stop_requested()) {
                            return;
                        }
                        while (_pending) {
                            const auto deadline = _deadline;
                            const auto armedScreen = _screen;
                            const bool wokenEarly = _cv.wait_until(lock, a_stop, deadline, [this, armedScreen, deadline] {
                                return !_pending || _screen != armedScreen || _deadline != deadline;
                            });
                            if (a_stop.stop_requested()) {
                                return;
                            }
                            if (!wokenEarly) {
                                screen = _screen;
                                _pending = false;
                                fire = true;
                                break;
                            }
                        }
                    }
                    if (!fire) {
                        continue;
                    }
                    std::scoped_lock lock{ g_lock };
                    if (g_on && screen == g_screen && !g_shown) {
                        ShowLocked(g_save.is_null() ? g_snapshot : g_save);
                    }
                }
            }

            std::mutex                            _mutex;
            std::condition_variable_any           _cv;
            bool                                  _pending = false;
            std::uint64_t                         _screen = 0;
            std::chrono::steady_clock::time_point _deadline{};
            std::jthread                          _thread;
        };

        SaveWaitWorker& WaitWorker()
        {
            static SaveWaitWorker worker;
            return worker;
        }

        void Opened()
        {
            std::uint64_t screen = 0;
            {
                std::scoped_lock lock(g_lock);
                g_open = true;
                screen = ++g_screen;
                if (!g_save.is_null()) {
                    ShowLocked(g_save);
                    return;
                }
                if (g_newGame) {
                    ShowLocked(Core::Json{ { "kind", "new" } });
                    return;
                }
            }
            // Wait a moment for a save to be named before showing the player as they were.
            WaitWorker().Arm(screen, std::chrono::steady_clock::now() + kSaveWait);
        }

        void Closed()
        {
            WaitWorker().Cancel();
            std::scoped_lock lock(g_lock);
            g_open = false;
            ++g_screen;
            g_save = nullptr;
            g_newGame = false;
            HideLocked();
        }

        class Ear final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->menuName == RE::LoadingMenu::MENU_NAME) {
                    a_event->opening ? Opened() : Closed();
                } else if (a_event->menuName == RE::MainMenu::MENU_NAME && a_event->opening) {
                    // Back at the main menu there is no game: the next load is a save's, or a new game's once
                    // the main menu says so.
                    std::scoped_lock lock(g_lock);
                    g_snapshot = nullptr;
                    g_newGame = false;
                }
                return RE::BSEventNotifyControl::kContinue;
            }
        };

        // Reads the player periodically while unpaused in the world (never during pause, main menu, or loading screens).
        class EachFrame final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                const auto now = std::chrono::steady_clock::now();
                if (_read && now - _last < kSnapshotEvery) {
                    return;
                }
                auto* ui = RE::UI::GetSingleton();
                if (!ui || ui->GameIsPaused() || ui->IsMenuOpen(RE::LoadingMenu::MENU_NAME)) {
                    return;
                }
                _last = now;
                _read = true;
                auto             told = ui->IsMenuOpen(RE::MainMenu::MENU_NAME) ? Core::Json{} : Read();
                std::scoped_lock lock(g_lock);
                g_snapshot = std::move(told);
            }

        private:
            std::chrono::steady_clock::time_point _last{};
            bool                                  _read = false;
        };

        Ear       g_ear;
        EachFrame g_eachFrame;

        class LoadingSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "loading"; }
            Core::Json       Defaults() const override { return { { "hideGameText", true } }; }

            Core::Json Panel() const override
            {
                return { { "title", "Loading screens" },
                    { "fields", Core::Json::array({ { { "key", "hideGameText" }, { "label", "Hide the game's level meter and tip" } } }) } };
            }

            bool Enable(const Core::Json& a_settings) override
            {
                const auto* api = Core::Host::Api();
                if (!api || api->hostVersionNumber < kFirstHost || api->QueryCapability("loadingScreen") != 1) {
                    SKSE::log::info("[loading] Magelight {} draws no page on loading screens (1.10.0 with its page thread is needed): the game's own overlay is shown",
                        api ? api->hostVersion : "(none)");
                    return false;
                }
                if (!g_view.Create()) {
                    return false;
                }
                if (api->SetViewLoadingScreen(g_view.Id(), true) != MAGELIGHT_API::Result::Ok) {
                    SKSE::log::warn("[loading] Magelight would not mark the view for loading screens: {}", api->GetLastErrorMessage(Core::Host::Id()));
                    return false;
                }
                Configure(a_settings);
                Hook();
                RE::UI::GetSingleton()->AddEventSink<RE::MenuOpenCloseEvent>(&g_ear);
                Core::Frame::Use(g_eachFrame);
                {
                    std::scoped_lock lock(g_lock);
                    g_on = true;
                }
                return true;
            }

            void Disable() override
            {
                Core::Frame::Unuse(g_eachFrame);
                RE::UI::GetSingleton()->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_ear);
                if (const auto* api = Core::Host::Api(); api && g_view.Id()) {
                    api->SetViewLoadingScreen(g_view.Id(), false);
                }
                WaitWorker().Cancel();
                std::scoped_lock lock(g_lock);
                g_on = false;
                g_open = false;
                ++g_screen;
                g_save = nullptr;
                HideLocked();
            }

            void Configure(const Core::Json& a_settings) override
            {
                std::scoped_lock lock(g_lock);
                g_hideGameText = a_settings.value("hideGameText", true);
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<LoadingSurface>();
    }

    void OnGameMessage(std::uint32_t a_type, const void* a_data)
    {
        using Message = SKSE::MessagingInterface;
        {
            std::scoped_lock lock(g_lock);
            if (!g_on) {
                return;
            }
            // A brand-new game has no travel snapshot yet; EachFrame captures it once unpaused in the world.
            if (a_type == Message::kNewGame) {
                g_snapshot = nullptr;
                return;
            }
            // The player as the loaded game has them, at once: a door taken in the first second must not show
            // the game before. Game thread.
            if (a_type == Message::kPostLoadGame) {
                g_snapshot = Read();
                return;
            }
            if (a_type != Message::kPreLoadGame) {
                return;
            }
            // A save is loading: whatever the player was is not what is coming, header or none.
            g_snapshot = nullptr;
            g_newGame = false;
        }
        // The header is read outside the lock: a file read is slow beside the rest.
        const std::string file = a_data ? static_cast<const char*>(a_data) : "";
        auto              told = SaveOf(file);
        std::scoped_lock  lock(g_lock);
        g_save = std::move(told);
        SKSE::log::debug("[loading] the save '{}' is loading", file);
        if (!g_open) {
            return;
        }
        // A loading screen already up with the player as they were shows the save instead, or nothing when its
        // header cannot be read.
        if (!g_save.is_null()) {
            ShowLocked(g_save);
        } else {
            HideLocked();
        }
    }

    void NewGame()
    {
        std::scoped_lock lock(g_lock);
        g_newGame = true;
        SKSE::log::debug("[loading] New Game was chosen: its loading screen is shown as a new game's");
    }
}
