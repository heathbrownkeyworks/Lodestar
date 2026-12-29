#include "surfaces/portraits/Portraits.h"

#include <DirectXTex.h>
#include <TailorAPI.h>
#include <wincodec.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <random>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#include "core/Actions.h"
#include "core/Frame.h"
#include "surfaces/portraits/Files.h"
#include "surfaces/portraits/Fingerprint.h"
#include "surfaces/portraits/ImageImport.h"
#include "surfaces/portraits/Look.h"
#include "surfaces/portraits/Party.h"
#include "surfaces/portraits/Render.h"
#include "surfaces/portraits/Settle.h"

// Threads: the Frame tick and the event sinks run alongside the game's frame and only set flags and post SKSE tasks.
// Everything else (the party, the settles, the queue, the capture) is touched only in SKSE tasks, the cosave
// callbacks and the game-thread functions of Portraits.h. A capture made outside an SKSE task deadlocked the driver
// in the spike (spec, Phase 0 findings).
namespace Lodestar::Portraits
{
    namespace
    {
        constexpr std::uint32_t kRecord = 'PRTR';
        constexpr std::uint32_t kVersion = 4;
        constexpr RE::FormID    kPlayer = 0x14;

        constexpr std::int64_t kSweepMs = 3000;   // periodic sweep for appearance changes with no event
        constexpr std::int64_t kPokeGapMs = 250;  // a burst of events makes one sweep
        constexpr int          kFaceWaitFrames = 60;
        constexpr double       kSlowSweepMs = 1.0;

        const std::filesystem::path kFolder{ "Data/Magelight/Lodestar/portraits" };
        constexpr std::string_view  kPageFolder = "Lodestar/portraits/";

        std::int64_t Now()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        double MsSince(std::chrono::steady_clock::time_point a_from)
        {
            return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - a_from).count();
        }

        // Shared with the tick and the sinks.
        std::atomic<bool>          g_on = false;
        std::atomic<bool>          g_poke = false;
        std::atomic<bool>          g_work = false;  // a queue, a face wait or a picture under way
        std::atomic<bool>          g_sweepPosted = false;
        std::atomic<bool>          g_advancePosted = false;
        std::atomic<std::int64_t>  g_lastSweep = 0;
        std::atomic<std::int64_t>  g_readyAt = 0;  // a waiting look can be captured from then: sweep then
        std::atomic<std::uint32_t> g_generation = 0;  // a load makes every capture and write under way stale
        std::atomic<std::uint64_t> g_stateGeneration = 1;  // bumped whenever player/party portrait state changes
        std::atomic<bool>          g_followers = false;  // the follower frame is shown: followers' pictures are taken (FollowerPictures)

        void BumpStateGeneration()
        {
            g_stateGeneration.fetch_add(1, std::memory_order_release);
        }

        // Single managed worker thread for PNG encoding, stale file cleanup, index.json writes, and disk scans.
        // Calls CoInitializeEx once on startup and CoUninitialize only if CoInitializeEx succeeded.
        class DiskWorker
        {
        public:
            ~DiskWorker() { Stop(); }

            void Enqueue(std::function<void()> a_task)
            {
                std::scoped_lock lock{ _mutex };
                if (_stopping) {
                    return;
                }
                if (!_thread.joinable()) {
                    _thread = std::jthread([this](std::stop_token a_stop) { Run(std::move(a_stop)); });
                }
                _queue.push_back(std::move(a_task));
                _cv.notify_one();
            }

            void Stop()
            {
                {
                    std::scoped_lock lock{ _mutex };
                    if (_stopping) {
                        return;
                    }
                    _stopping = true;
                    _queue.clear();
                }
                if (_thread.joinable()) {
                    _thread.request_stop();
                    _cv.notify_all();
                    _thread.join();
                }
            }

        private:
            void Run(std::stop_token a_stop)
            {
                const HRESULT com = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
                for (;;) {
                    std::function<void()> task;
                    {
                        std::unique_lock lock{ _mutex };
                        _cv.wait(lock, a_stop, [this] { return _stopping || !_queue.empty(); });
                        if (_stopping || a_stop.stop_requested()) {
                            break;
                        }
                        if (_queue.empty()) {
                            continue;
                        }
                        task = std::move(_queue.front());
                        _queue.pop_front();
                    }
                    if (task) {
                        task();
                    }
                }
                if (SUCCEEDED(com)) {
                    CoUninitialize();
                }
            }

            std::mutex                        _mutex;
            std::condition_variable_any       _cv;
            std::deque<std::function<void()>> _queue;
            bool                              _stopping = false;
            std::jthread                      _thread;
        };
        DiskWorker g_diskWorker;

        struct CachedIdentity
        {
            std::string   key;
            std::uint64_t keyCharacterId = 0;  // player only: matches g_characterId
            std::uint64_t fingerprint = 0;
            std::string   file;                // "Lodestar/portraits/<key>-<fingerprint>.png"
            bool          keyResolved = false;
        };

        struct LocalIndexEdit
        {
            std::optional<std::uint64_t> fingerprint;
            bool                         locked = false;
            bool                         custom = false;
            std::uint64_t                look = 0;
        };

        // Guarded by g_stateLock: mutated by SKSE tasks (Sweep, Advance, Write/Scan completion), cosave, and Halt/Revert,
        // and read from the main thread by PartyPortraits / PlayerPortrait.
        std::recursive_mutex                             g_stateLock;
        Portraits::Party                                 g_party;
        std::uint64_t                                    g_playerHave = 0;
        std::uint64_t                                    g_characterId = 0;
        std::uint32_t                                    g_retakes = 0;        // legacy global RetakeAll counter (kept in cosave)
        std::uint32_t                                    g_playerRetakes = 0;  // Retake(kPlayer) / RetakeAll: only the player's picture is new
        bool                                             g_playerLocked = false;
        bool                                             g_playerCustom = false;
        std::uint32_t                                    g_raceMenuEdits = 0;  // RaceMenu closed: in the player's look (a sculpt shows nowhere else)
        CachedIdentity                                   g_playerCache;
        std::unordered_map<RE::FormID, CachedIdentity>   g_identityCache;
        struct Watch
        {
            PoseHold     hold;
            AdjustWindow adjust;
            int          faceWait = 0;
            std::int64_t lastWaitLogMs = 0;
            std::string  lastWaitReason;

            void Reset()
            {
                hold.Reset();
                adjust.Reset();
                faceWait = 0;
            }

            void ResetHold()
            {
                hold.Reset();
                faceWait = 0;
            }
        };

        std::unordered_map<RE::FormID, Settle>           g_settles;
        std::unordered_map<RE::FormID, std::uint64_t>    g_haveLook;  // appearance-only look hash of the saved portrait (*have)
        std::vector<RE::FormID>                          g_pending;  // settled looks waiting for a clean live-camera shot
        std::unordered_map<RE::FormID, Watch>            g_watches;
        std::unordered_set<RE::FormID>                   g_writing;
        std::unordered_set<RE::FormID>                   g_failed;        // a write failed: said once
        std::unordered_set<RE::FormID>                   g_retakeQueued;  // explicitly asked to retake; cleared once the new shot is saved
        bool                                             g_checkFiles = false;
        bool                                             g_diskHydrated = false;
        std::optional<std::uint32_t>                     g_diskScanGen;
        PortraitIndex                                    g_index;
        std::unordered_map<std::string, LocalIndexEdit>  g_indexLocalEdits;
        std::unordered_set<std::string>                  g_diskFiles;
        std::unordered_map<std::string, std::uint64_t>   g_diskLatest;

        std::uint64_t GenerateRandomCharacterId()
        {
            std::random_device rd;
            std::seed_seq      seq{ rd(), rd(), rd(), rd() };
            std::mt19937_64    rng{ seq };
            std::uint64_t      id = rng();
            while (id == 0) {
                id = rng();
            }
            return id;
        }

        void PersistIndex()
        {
            if (!g_diskHydrated) {
                return;  // local edits are held in g_indexLocalEdits and persisted once the initial scan merges them
            }
            PortraitIndex snapshot = g_index;
            const auto    folder = kFolder;
            g_diskWorker.Enqueue([snapshot = std::move(snapshot), folder] {
                if (!snapshot.Save(folder)) {
                    SKSE::log::warn("[portraits] could not save portrait index to {}", (folder / "index.json").string());
                }
            });
        }

        void RecordIndexSet(const std::string& a_key, std::uint64_t a_fingerprint, bool a_locked, bool a_custom = false,
            std::uint64_t a_look = 0)
        {
            g_index.Set(a_key, a_fingerprint, a_locked, a_custom, a_look);
            if (!g_diskHydrated) {
                g_indexLocalEdits[a_key] = LocalIndexEdit{ a_fingerprint, a_locked, a_custom, a_look };
                return;
            }
            PersistIndex();
        }

        void RecordIndexLocked(const std::string& a_key, bool a_locked)
        {
            g_index.SetLocked(a_key, a_locked);
            if (!g_diskHydrated) {
                g_indexLocalEdits[a_key] = LocalIndexEdit{ std::nullopt, a_locked, false, 0 };
                return;
            }
            PersistIndex();
        }

        std::uint64_t DeterministicPlayerId()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return 0;
            }
            const char*       name = player->GetDisplayFullName();
            const auto*       base = player->GetActorBase();
            const auto*       race = player->GetRace();
            const auto*       raceFile = race ? race->GetFile(0) : nullptr;
            const std::string raceText = race && raceFile
                                             ? std::format("{}|{:06x}", raceFile->GetFilename(), race->GetLocalFormID())
                                         : race ? std::format("runtime|{:08x}", race->GetFormID())
                                                : std::string{};
            const int         sex = base && base->GetSex() == RE::SEX::kFemale ? 1 : 0;
            return PlayerIdFrom(name ? name : "", raceText, sex);
        }

        struct Capture
        {
            RE::FormID    form = 0;
            bool          begun = false;
            std::uint64_t fingerprint = 0;
            std::uint64_t look = 0;
        };
        Capture g_capture;

        // The capture of a_form's look failed: the same look is tried again later (Settle::Failed), not every sweep.
        void Failed(RE::FormID a_form)
        {
            if (auto it = g_settles.find(a_form); it != g_settles.end()) {
                it->second.Failed(static_cast<std::uint64_t>(Now()));
            }
        }

        void UpdateWork()
        {
            g_work = !g_pending.empty() || g_capture.form != 0;
        }

        RE::Actor* ActorOf(RE::FormID a_form)
        {
            return a_form == kPlayer ? RE::PlayerCharacter::GetSingleton() : RE::TESForm::LookupByID<RE::Actor>(a_form);
        }

        std::string NameOf(RE::FormID a_form, RE::Actor* a_actor)
        {
            const char* name = a_actor ? a_actor->GetDisplayFullName() : nullptr;
            return name && *name ? std::string{ name } : std::format("{:08X}", a_form);
        }

        std::string NameOf(RE::FormID a_form)
        {
            return NameOf(a_form, ActorOf(a_form));
        }

        void InvalidateCachedPath(RE::FormID a_form)
        {
            if (a_form == kPlayer) {
                if (g_playerCache.keyCharacterId != g_characterId) {
                    g_playerCache = {};
                } else {
                    g_playerCache.fingerprint = 0;
                    g_playerCache.file.clear();
                }
                return;
            }
            if (auto it = g_identityCache.find(a_form); it != g_identityCache.end()) {
                it->second.fingerprint = 0;
                it->second.file.clear();
            }
        }

        std::string KeyOf(RE::FormID a_form, RE::Actor* a_actor = nullptr)
        {
            if (a_form == kPlayer) {
                if (g_characterId == 0) {
                    if (const auto det = DeterministicPlayerId(); det != 0) {
                        g_characterId = det;
                    } else {
                        g_characterId = GenerateRandomCharacterId();
                    }
                }
                if (g_playerCache.key.empty() || g_playerCache.keyCharacterId != g_characterId) {
                    g_playerCache.key = PlayerKey(g_characterId);
                    g_playerCache.keyCharacterId = g_characterId;
                    g_playerCache.fingerprint = 0;
                    g_playerCache.file.clear();
                    g_playerCache.keyResolved = true;
                }
                return g_playerCache.key;
            }
            auto& cache = g_identityCache[a_form];
            if (cache.keyResolved && !cache.key.empty()) {
                return cache.key;
            }
            const RE::TESForm* form = a_actor ? static_cast<const RE::TESForm*>(a_actor) : RE::TESForm::LookupByID(a_form);
            if (!form) {
                return RuntimeKey(a_form);
            }
            const auto* file = form->GetFile(0);
            cache.key = ((a_form >> 24) == 0xFF || !file) ? RuntimeKey(a_form) : FollowerKey(file->GetFilename(), form->GetLocalFormID());
            cache.keyResolved = true;
            cache.fingerprint = 0;
            cache.file.clear();
            return cache.key;
        }

        std::string CachedFileOf(RE::FormID a_form, RE::Actor* a_actor, std::uint64_t a_have)
        {
            if (a_have == 0) {
                return {};
            }
            if (a_form == kPlayer) {
                (void)KeyOf(kPlayer, a_actor);
                if (g_playerCache.fingerprint != a_have || g_playerCache.file.empty()) {
                    g_playerCache.fingerprint = a_have;
                    g_playerCache.file = std::string{ kPageFolder } + FileName(g_playerCache.key, a_have);
                }
                return g_playerCache.file;
            }
            const auto key = KeyOf(a_form, a_actor);
            if (auto it = g_identityCache.find(a_form); it != g_identityCache.end() && it->second.keyResolved) {
                auto& cache = it->second;
                if (cache.fingerprint != a_have || cache.file.empty()) {
                    cache.fingerprint = a_have;
                    cache.file = std::string{ kPageFolder } + FileName(cache.key, a_have);
                }
                return cache.file;
            }
            return std::string{ kPageFolder } + FileName(key, a_have);
        }

        // The saved picture's look; null for someone no longer in the party.
        std::uint64_t* HaveOf(RE::FormID a_form)
        {
            if (a_form == kPlayer) {
                return &g_playerHave;
            }
            auto* member = g_party.Find(a_form);
            return member ? &member->fingerprint : nullptr;
        }

        // Appearance-only hash (without retake counters) so loading a save never spuriously re-queues
        // a character whose saved portrait already matches how they look.
        std::uint64_t BaseLookOf(RE::Actor& a_actor)
        {
            auto look = Look::Read(a_actor);
            look.shapes.push_back("framing|2");  // bumped when crop framing changes
            if (a_actor.IsPlayerRef()) {
                look.shapes.push_back(std::format("racemenu|{}", g_raceMenuEdits));
            }
            const auto hash = Fingerprint(look);
            return hash ? hash : 1;
        }

        std::uint64_t LookOf(RE::Actor& a_actor)
        {
            auto look = Look::Read(a_actor);
            look.shapes.push_back("framing|2");  // bumped when crop framing changes so unlocked portraits recapture
            look.shapes.push_back(std::format("retake|{}", g_retakes));
            std::uint32_t ownRetakes = 0;
            if (a_actor.IsPlayerRef()) {
                ownRetakes = g_playerRetakes;
                look.shapes.push_back(std::format("racemenu|{}", g_raceMenuEdits));
            } else if (const auto* member = g_party.Find(a_actor.GetFormID())) {
                ownRetakes = member->retakes;
            }
            if (ownRetakes > 0) {
                look.shapes.push_back(std::format("retake-one|{}", ownRetakes));
            }
            const auto fingerprint = Fingerprint(look);
            return fingerprint ? fingerprint : 1;  // 0 means "no picture"
        }

        bool IsLocked(RE::FormID a_form)
        {
            if (a_form == kPlayer) {
                return g_playerLocked;
            }
            const auto* member = g_party.Find(a_form);
            return member && member->locked;
        }

        bool IsPendingUnlocked(RE::FormID a_form)
        {
            return g_retakeQueued.contains(a_form) || g_capture.form == a_form || g_writing.contains(a_form) ||
                   std::ranges::find(g_pending, a_form) != g_pending.end();
        }

        bool IsPending(RE::FormID a_form)
        {
            return !IsLocked(a_form) && IsPendingUnlocked(a_form);
        }

        void Forget(RE::FormID a_form)
        {
            g_settles.erase(a_form);
            std::erase(g_pending, a_form);
            g_watches.erase(a_form);
            g_retakeQueued.erase(a_form);
            if (g_capture.form == a_form && !g_capture.begun) {
                g_capture = {};
            }
            BumpStateGeneration();
        }

        bool IsCustom(RE::FormID a_form)
        {
            if (a_form == kPlayer) {
                return g_playerCustom;
            }
            const auto* member = g_party.Find(a_form);
            return member && member->custom;
        }

        void SetLockedState(RE::FormID a_form, bool a_locked)
        {
            if (a_form == kPlayer) {
                g_playerLocked = a_locked;
                if (!a_locked) {
                    g_playerCustom = false;
                }
            } else if (auto* member = g_party.Find(a_form)) {
                member->locked = a_locked;
                if (!a_locked) {
                    member->custom = false;
                }
            }
        }

        void SetCustomState(RE::FormID a_form, bool a_custom)
        {
            if (a_form == kPlayer) {
                g_playerCustom = a_custom;
            } else if (auto* member = g_party.Find(a_form)) {
                member->custom = a_custom;
            }
        }

        // Restores a character's locked or saved portrait from the in-memory disk cache (populated on g_diskWorker)
        // so portraits and locks survive restarting or reloading without blocking the game thread on USVFS I/O.
        void HydrateFromCache(RE::FormID a_form)
        {
            if (!g_diskHydrated) {
                return;
            }
            auto* have = HaveOf(a_form);
            if (!have) {
                return;
            }
            const auto key = KeyOf(a_form);
            const auto fileExists = [&](std::uint64_t a_fp) {
                return a_fp != 0 && g_diskFiles.contains(FileName(key, a_fp));
            };
            const auto latestOnDisk = [&]() -> std::optional<std::uint64_t> {
                const auto it = g_diskLatest.find(key);
                return it != g_diskLatest.end() ? std::optional<std::uint64_t>{ it->second } : std::nullopt;
            };

            if (const auto saved = g_index.Find(key)) {
                if (saved->locked && fileExists(saved->fingerprint)) {
                    const bool changed = *have != saved->fingerprint || !IsLocked(a_form) || IsCustom(a_form) != saved->custom;
                    *have = saved->fingerprint;
                    g_haveLook[a_form] = saved->look;
                    SetLockedState(a_form, true);
                    SetCustomState(a_form, saved->custom);
                    Forget(a_form);
                    if (changed) {
                        InvalidateCachedPath(a_form);
                        BumpStateGeneration();
                    }
                    return;
                }
                if (!saved->locked && fileExists(saved->fingerprint)) {
                    const bool changed = *have != saved->fingerprint;
                    if (*have == 0 || !fileExists(*have)) {
                        *have = saved->fingerprint;
                    }
                    g_haveLook[a_form] = saved->look;
                    SetCustomState(a_form, false);
                    if (changed) {
                        InvalidateCachedPath(a_form);
                        BumpStateGeneration();
                    }
                    return;
                }
            }

            if (*have != 0 && !fileExists(*have)) {
                if (const auto latest = latestOnDisk()) {
                    *have = *latest;
                    g_haveLook[a_form] = 0;
                } else {
                    *have = 0;
                    g_haveLook.erase(a_form);
                    if (IsLocked(a_form)) {
                        SetLockedState(a_form, false);
                    }
                }
                InvalidateCachedPath(a_form);
                BumpStateGeneration();
            } else if (*have == 0) {
                if (const auto latest = latestOnDisk()) {
                    *have = *latest;
                    g_haveLook[a_form] = 0;
                    InvalidateCachedPath(a_form);
                    BumpStateGeneration();
                }
            }
        }

        void HydrateAllFromCache()
        {
            HydrateFromCache(kPlayer);
            for (const auto& member : g_party.Members()) {
                HydrateFromCache(member.form);
            }
        }

        // Enqueues a single off-thread scan of kFolder + index.json for the current save generation.
        void RequestDiskScan()
        {
            const std::uint32_t generation = g_generation.load(std::memory_order_acquire);
            if (g_diskScanGen && *g_diskScanGen == generation) {
                return;
            }
            g_diskScanGen = generation;
            const auto folder = kFolder;
            g_diskWorker.Enqueue([folder, generation] {
                auto snapshot = std::make_shared<DiskScan>(ScanDisk(folder));
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([snapshot = std::move(snapshot), generation] {
                        const std::scoped_lock lock{ g_stateLock };
                        if (generation != g_generation.load(std::memory_order_acquire)) {
                            return;
                        }
                        g_index = std::move(snapshot->index);
                        g_diskFiles = std::move(snapshot->files);
                        g_diskLatest = std::move(snapshot->latest);
                        const bool hadLocalEdits = !g_indexLocalEdits.empty();
                        for (const auto& [key, edit] : g_indexLocalEdits) {
                            if (edit.fingerprint) {
                                g_index.Set(key, *edit.fingerprint, edit.locked, edit.custom, edit.look);
                            } else {
                                g_index.SetLocked(key, edit.locked);
                            }
                        }
                        g_indexLocalEdits.clear();
                        g_diskHydrated = true;
                        g_checkFiles = false;
                        HydrateAllFromCache();
                        if (hadLocalEdits) {
                            PersistIndex();
                        }
                        BumpStateGeneration();
                        g_poke = true;
                    });
                }
            });
        }

        // Written on the managed disk worker: <file>.tmp, then renamed. Stale PNG deletion is deferred until
        // the game-thread completion callback confirms the character is still unlocked and commits *have.
        void Write(RE::FormID a_form, Render::Image a_image, std::uint64_t a_fingerprint, std::uint64_t a_look)
        {
            const auto key = KeyOf(a_form);
            const auto file = FileName(key, a_fingerprint);
            const auto generation = g_generation.load(std::memory_order_acquire);
            const auto folder = kFolder;
            g_writing.insert(a_form);
            BumpStateGeneration();
            auto imagePtr = std::make_shared<Render::Image>(std::move(a_image));
            g_diskWorker.Enqueue([a_form, image = std::move(imagePtr), folder, key, file, a_fingerprint, a_look, generation] {
                const auto      start = std::chrono::steady_clock::now();
                std::error_code error;
                std::filesystem::create_directories(folder, error);
                const auto temporary = folder / (file + ".tmp");
                const auto target = folder / file;
                // Backbuffer pixels are already sRGB-encoded: tag the PNG as sRGB so WebKit/Ultralight does not
                // read DirectXTex's default linear gAMA=1.0 chunk and double-gamma-encode (wash out) the portrait.
                const DirectX::Image raw{ image->width, image->height, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, std::size_t{ image->width } * 4,
                    image->rgba.size(), image->rgba.data() };
                bool written = SUCCEEDED(DirectX::SaveToWICFile(raw, DirectX::WIC_FLAGS_FORCE_SRGB,
                    DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG), temporary.c_str()));
                if (written && g_generation.load(std::memory_order_acquire) != generation) {
                    // Save changed while encoding: discard temp file without touching the new save's portraits.
                    std::filesystem::remove(temporary, error);
                    written = false;
                } else if (written) {
                    std::filesystem::rename(temporary, target, error);
                    if (error) {
                        std::error_code rmErr;
                        std::filesystem::remove(target, rmErr);
                        error.clear();
                        std::filesystem::rename(temporary, target, error);
                    }
                    written = !error;
                }
                if (!written) {
                    std::filesystem::remove(temporary, error);
                }
                const double ms = MsSince(start);
                if (auto* tasks = SKSE::GetTaskInterface()) {
                    tasks->AddTask([a_form, folder, key, file, a_fingerprint, a_look, generation, written, ms] {
                        const std::scoped_lock lock{ g_stateLock };
                        g_writing.erase(a_form);
                        if (generation != g_generation.load(std::memory_order_acquire)) {
                            BumpStateGeneration();
                            return;
                        }
                        auto* have = HaveOf(a_form);
                        if (!written) {
                            Failed(a_form);
                            if (g_failed.insert(a_form).second) {
                                SKSE::log::warn("[portraits] {}'s picture could not be written to {}: the old one stays", NameOf(a_form),
                                    (folder / file).string());
                            }
                            BumpStateGeneration();
                            return;
                        }
                        g_failed.erase(a_form);
                        g_retakeQueued.erase(a_form);
                        if (have && (!IsLocked(a_form) || *have == 0)) {
                            *have = a_fingerprint;
                            g_haveLook[a_form] = a_look;
                            InvalidateCachedPath(a_form);
                            g_diskFiles.insert(file);
                            g_diskLatest[key] = a_fingerprint;
                            const std::string prefix = key + "-";
                            std::erase_if(g_diskFiles, [&](const std::string& a_name) {
                                return a_name != file && a_name.size() == prefix.size() + 16 + 4 && a_name.starts_with(prefix) &&
                                       a_name.ends_with(".png");
                            });
                            RecordIndexSet(key, *have, IsLocked(a_form), false, a_look);
                            BumpStateGeneration();
                            // Lock state confirmed and *have committed: safe to remove older PNGs on the worker thread.
                            g_diskWorker.Enqueue([folder, key, keep = file, generation] {
                                if (g_generation.load(std::memory_order_acquire) != generation) {
                                    return;
                                }
                                std::error_code removing;
                                for (const auto& stale : Stale(folder, key, keep)) {
                                    if (g_generation.load(std::memory_order_acquire) != generation) {
                                        break;
                                    }
                                    std::filesystem::remove(stale, removing);
                                }
                            });
                            SKSE::log::info("[portraits] {}: saved {} ({:.1f} ms on a worker thread)", NameOf(a_form), file, ms);
                        } else {
                            // Character was locked (or left the party) while the PNG was encoding: preserve the locked
                            // portrait and delete the newly written unused PNG off the game thread.
                            if (!have || *have != a_fingerprint) {
                                g_diskFiles.erase(file);
                                g_diskWorker.Enqueue([unused = folder / file] {
                                    std::error_code removing;
                                    std::filesystem::remove(unused, removing);
                                });
                            }
                            BumpStateGeneration();
                            SKSE::log::info("[portraits] {}: discarded {} (locked or left party during save)", NameOf(a_form), file);
                        }
                    });
                }
            });
        }

        // One step of live camera capture, once a frame while any character waits for a shot or a crop is in flight.
        void Advance()
        {
            g_advancePosted = false;
            const std::scoped_lock lock{ g_stateLock };
            if (g_capture.begun) {
                Render::Image image;
                switch (Render::Finish(image)) {
                case Render::Ready::kNotYet:
                    return;
                case Render::Ready::kDone:
                    Write(g_capture.form, std::move(image), g_capture.fingerprint, g_capture.look);
                    break;
                case Render::Ready::kNo:
                    Failed(g_capture.form);
                    break;
                }
                g_capture = {};
                UpdateWork();
                BumpStateGeneration();
                return;
            }
            if (g_pending.empty()) {
                UpdateWork();
                return;
            }
            if (!Render::ScreenReady()) {
                for (auto& [form, watch] : g_watches) {
                    watch.Reset();
                }
                return;
            }

            // Pick the best currently visible, facing, steady pending character so one off-screen follower (or a
            // first-person player) never blocks another follower standing right in front of the camera.
            const std::int64_t nowMs = Now();
            RE::FormID         bestForm = 0;
            RE::Actor*         bestActor = nullptr;
            Render::Candidate  bestCand{};
            int                bestFaceWait = 0;
            Look::Face         bestFace{};

            for (const RE::FormID form : g_pending) {
                auto* actor = ActorOf(form);
                auto* have = HaveOf(form);
                if (!actor || !have || IsLocked(form) || !Look::Calm(*actor)) {
                    g_watches[form].Reset();
                    continue;
                }
                auto&             watch = g_watches[form];
                const bool        isPlayer = form == kPlayer;
                const bool        logWait = g_retakeQueued.contains(form) && (watch.lastWaitLogMs == 0 || nowMs - watch.lastWaitLogMs >= 3000);
                Render::Candidate cand{};
                std::string       why;
                const bool        ok = Render::Evaluate(*actor, cand, logWait ? &why : nullptr);
                if (isPlayer) {
                    if (cand.inFrontArc) {
                        watch.adjust.NoteFrontArc(nowMs);
                    } else {
                        watch.adjust.NoteAway(nowMs);
                    }
                }
                if (!ok) {
                    watch.ResetHold();
                    if (logWait && !why.empty() && (why != watch.lastWaitReason || nowMs - watch.lastWaitLogMs >= 6000)) {
                        watch.lastWaitLogMs = nowMs;
                        watch.lastWaitReason = why;
                        SKSE::log::info("[portraits] waiting for {}: {}", NameOf(form, actor), why);
                    }
                    continue;
                }
                const SteadyPose   pose{ cand.rect.centerX, cand.rect.centerY, cand.toCam, cand.faceForward };
                const std::int64_t holdMs = isPlayer ? kPlayerSteadyHoldMs : kSteadyHoldMs;
                const bool         steady = watch.hold.Update(nowMs, pose, holdMs);
                if (isPlayer && !watch.adjust.Ready(nowMs)) {
                    watch.faceWait = 0;
                    if (logWait) {
                        watch.lastWaitLogMs = nowMs;
                        watch.lastWaitReason = "adjusting";
                        SKSE::log::info("[portraits] waiting for {}: adjusting camera ({:.1f} s left)", NameOf(form, actor),
                            static_cast<double>(watch.adjust.RemainingMs(nowMs)) / 1000.0);
                    }
                    continue;
                }
                if (!steady) {
                    watch.faceWait = 0;
                    continue;
                }
                const auto face = Look::ReadFace(*actor);
                if (!face.calm && watch.faceWait < kFaceWaitFrames) {
                    ++watch.faceWait;
                    continue;
                }
                const bool better = bestForm == 0 || cand.rect.side > bestCand.rect.side ||
                                    (cand.rect.side == bestCand.rect.side && cand.facingDot > bestCand.facingDot);
                if (better) {
                    bestForm = form;
                    bestActor = actor;
                    bestCand = cand;
                    bestFaceWait = watch.faceWait;
                    bestFace = face;
                }
            }

            if (bestForm == 0 || !bestActor) {
                return;
            }

            const auto fp = LookOf(*bestActor);
            const auto lookHash = BaseLookOf(*bestActor);
            const auto began = Render::Begin(bestCand);
            if (began == Render::Began::kBroken) {
                g_pending.clear();
                g_watches.clear();
                g_capture = {};
                UpdateWork();
                BumpStateGeneration();
                return;
            }
            std::erase(g_pending, bestForm);
            g_watches.erase(bestForm);
            g_capture = Capture{ bestForm, true, fp, lookHash };
            UpdateWork();
            BumpStateGeneration();
            SKSE::log::info("[portraits] {}: camera crop {}x{} at ({}, {}), dist {:.0f}, facing {:.2f}, pitch {:.2f}{}", NameOf(bestForm), bestCand.rect.side,
                bestCand.rect.side, bestCand.rect.left, bestCand.rect.top, bestCand.distance, bestCand.facingDot, bestCand.pitchSin,
                bestFace.calm ? "" : std::format(" (face not calm after {} frames: blink {:.2f}, speech {:.2f})", bestFaceWait, bestFace.blink, bestFace.speech));
        }

        // Who is in the party, and whose look changed.
        void Sweep()
        {
            g_sweepPosted = false;
            const std::scoped_lock lock{ g_stateLock };
            g_lastSweep = Now();
            const auto start = std::chrono::steady_clock::now();
            if (g_checkFiles) {
                RequestDiskScan();
            }

            std::vector<std::uint32_t> now;
            if (auto* lists = RE::ProcessLists::GetSingleton()) {
                for (const auto& handle : lists->highActorHandles) {
                    const auto actor = handle.get();
                    if (actor && Look::JoinsParty(*actor)) {
                        now.push_back(actor->GetFormID());
                    }
                }
            }
            const auto joined = g_party.Join(now);
            for (const auto form : joined) {
                HydrateFromCache(form);
                SKSE::log::info("[portraits] {} joined the party ({} in it)", NameOf(form), g_party.Members().size());
            }
            if (!joined.empty()) {
                BumpStateGeneration();
            }
            const auto left = g_party.Prune([](std::uint32_t a_form) {
                auto* actor = RE::TESForm::LookupByID<RE::Actor>(a_form);
                return Standing{ actor != nullptr, actor && actor->IsPlayerTeammate(), actor && actor->IsDead() };
            });
            for (const auto form : left) {
                SKSE::log::info("[portraits] {} left the party", NameOf(form));
                g_identityCache.erase(form);
                g_haveLook.erase(form);
                Forget(form);
            }
            if (!g_diskHydrated) {
                UpdateWork();
                return;
            }
            // The followers' looks only while their frame is shown: hidden, the player's picture alone is kept up
            // Hiding the follower frame disables follower captures to save GPU work.
            std::vector<RE::FormID> characters{ kPlayer };
            if (g_followers) {
                for (const auto& member : g_party.Members()) {
                    characters.push_back(member.form);
                }
            }
            std::size_t looked = 0;
            bool        pendingChanged = false;
            for (const auto form : characters) {
                if (IsLocked(form)) {
                    if (std::erase(g_pending, form) > 0) {
                        pendingChanged = true;
                    }
                    g_watches.erase(form);
                    g_settles.erase(form);
                    if (g_retakeQueued.erase(form) > 0) {
                        pendingChanged = true;
                    }
                    continue;
                }
                auto* actor = ActorOf(form);
                auto* have = HaveOf(form);
                if (!actor || !have || !actor->Get3D(false)) {
                    continue;  // away: their picture stays as it was
                }
                ++looked;
                const auto currentLook = BaseLookOf(*actor);
                const auto currentFp = LookOf(*actor);
                const bool explicitRetake = g_retakeQueued.contains(form);

                // When an existing saved portrait was hydrated from disk (e.g. after loading a save) without a
                // stored appearance hash yet, adopt the actor's current appearance as its baseline instead of
                // spuriously queuing a recapture on load.
                if (*have != 0 && !explicitRetake) {
                    auto& savedLook = g_haveLook[form];
                    if (savedLook == 0) {
                        savedLook = currentLook;
                        RecordIndexSet(KeyOf(form, actor), *have, false, false, currentLook);
                    }
                } else if (*have == 0 && !explicitRetake) {
                    const auto key = KeyOf(form, actor);
                    const auto fileName = FileName(key, currentFp);
                    if (g_diskFiles.contains(fileName)) {
                        *have = currentFp;
                        g_haveLook[form] = currentLook;
                        InvalidateCachedPath(form);
                        RecordIndexSet(key, currentFp, false, false, currentLook);
                        BumpStateGeneration();
                        SKSE::log::info("[portraits] {}: reused saved {}", NameOf(form, actor), fileName);
                    }
                }

                const std::uint64_t wantKey = explicitRetake ? currentFp : currentLook;
                const std::uint64_t haveKey = explicitRetake ? *have : (*have != 0 ? g_haveLook[form] : 0);
                const auto          step = g_settles[form].Check(static_cast<std::uint64_t>(Now()), wantKey, haveKey, Look::Calm(*actor));
                if (step == Step::kNothing) {
                    if (std::erase(g_pending, form) > 0) {
                        pendingChanged = true;
                    }
                    g_watches.erase(form);
                    if (g_retakeQueued.erase(form) > 0) {
                        pendingChanged = true;
                    }
                    continue;
                }
                const bool busy = g_capture.form == form || g_writing.contains(form) || std::ranges::find(g_pending, form) != g_pending.end();
                if (step == Step::kCapture && !busy) {
                    g_pending.push_back(form);
                    pendingChanged = true;
                }
            }
            if (pendingChanged) {
                BumpStateGeneration();
            }
            std::uint64_t readyAt = 0;
            for (const auto& [form, settle] : g_settles) {
                if (const auto at = settle.ReadyAt(); at && (!readyAt || at < readyAt)) {
                    readyAt = at;
                }
            }
            g_readyAt = static_cast<std::int64_t>(readyAt);
            UpdateWork();

            const double ms = MsSince(start);
            if (ms > kSlowSweepMs) {
                SKSE::log::info("[portraits] sweep: {} characters, {:.2f} ms", looked, ms);
            } else {
                SKSE::log::debug("[portraits] sweep: {} characters, {:.2f} ms", looked, ms);
            }
        }

        class Clock final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                if (!g_on) {
                    return;
                }
                const auto now = Now();
                if (g_work && !g_advancePosted.exchange(true)) {
                    SKSE::GetTaskInterface()->AddTask(Advance);
                }
                const auto since = now - g_lastSweep.load();
                const auto readyAt = g_readyAt.load();
                // Only a look that becomes ready after the last sweep brings the next one forward: one that waits
                // for a calm moment is checked by the 3 s sweep, not every 250 ms through a long fight.
                const bool ready = readyAt && readyAt > g_lastSweep.load() && now >= readyAt;
                if (!g_sweepPosted && (since >= kSweepMs || ready || (g_poke && since >= kPokeGapMs))) {
                    g_poke = false;
                    g_sweepPosted = true;
                    SKSE::GetTaskInterface()->AddTask(Sweep);
                }
            }
        };
        Clock g_clock;

        bool Watched(RE::TESObjectREFR* a_ref)
        {
            auto* actor = a_ref ? a_ref->As<RE::Actor>() : nullptr;
            return actor && (actor->IsPlayerRef() || (g_followers && actor->IsPlayerTeammate()));
        }

        class Ears final :
            public RE::BSTEventSink<RE::TESEquipEvent>,
            public RE::BSTEventSink<RE::TESObjectLoadedEvent>,
            public RE::BSTEventSink<RE::MenuOpenCloseEvent>,
            public TailorAPI::ITailorListener1
        {
        public:
            RE::BSEventNotifyControl ProcessEvent(const RE::TESEquipEvent* a_event, RE::BSTEventSource<RE::TESEquipEvent>*) override
            {
                if (a_event && Watched(a_event->actor.get())) {
                    g_poke = true;
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::TESObjectLoadedEvent* a_event, RE::BSTEventSource<RE::TESObjectLoadedEvent>*) override
            {
                if (a_event && a_event->loaded && Watched(RE::TESForm::LookupByID<RE::TESObjectREFR>(a_event->formID))) {
                    g_poke = true;
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override
            {
                if (!a_event) {
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (a_event->opening && a_event->menuName == RE::LoadingMenu::MENU_NAME) {
                    Render::Drop();
                    return RE::BSEventNotifyControl::kContinue;
                }
                if (!a_event->opening && a_event->menuName == RE::RaceSexMenu::MENU_NAME) {
                    // A sculpt shows in no texture or form: the closed menu itself makes the player's look new.
                    SKSE::GetTaskInterface()->AddTask([] {
                        const std::scoped_lock lock{ g_stateLock };
                        ++g_raceMenuEdits;
                    });
                    g_poke = true;
                }
                return RE::BSEventNotifyControl::kContinue;
            }

            void OnOutfitChanged(RE::Actor*, const char*) override { g_poke = true; }
            void OnSituationChanged(RE::Actor*, const char*) override {}
        };
        Ears g_ears;

        TailorAPI::ITailorInterface1* g_tailor = nullptr;

        // Forgets every capture and write under way.
        void Halt()
        {
            const std::scoped_lock lock{ g_stateLock };
            g_generation.fetch_add(1, std::memory_order_acq_rel);
            Render::Drop();
            g_pending.clear();
            g_watches.clear();
            g_retakeQueued.clear();
            g_capture = {};
            g_settles.clear();
            g_readyAt = 0;
            UpdateWork();
            BumpStateGeneration();
        }

        // The listeners that tell the sweep a look may have changed, each on or off: all of them while the
        // surface is on. Game thread.
        struct Listeners
        {
            bool equip = false;     // TESEquipEvent
            bool loaded = false;    // TESObjectLoadedEvent
            bool tailor = false;    // Tailor's outfit changes
            bool raceMenu = false;  // MenuOpenCloseEvent: RaceMenu closing (a sculpt shows in no texture or form)
        };
        Listeners g_listening;

        void Listen(const Listeners& a_want)
        {
            auto* events = RE::ScriptEventSourceHolder::GetSingleton();
            auto* ui = RE::UI::GetSingleton();
            if (a_want.equip != g_listening.equip && events) {
                if (a_want.equip) {
                    events->AddEventSink<RE::TESEquipEvent>(&g_ears);
                } else {
                    events->RemoveEventSink<RE::TESEquipEvent>(&g_ears);
                }
            }
            if (a_want.loaded != g_listening.loaded && events) {
                if (a_want.loaded) {
                    events->AddEventSink<RE::TESObjectLoadedEvent>(&g_ears);
                } else {
                    events->RemoveEventSink<RE::TESObjectLoadedEvent>(&g_ears);
                }
            }
            if (a_want.raceMenu != g_listening.raceMenu && ui) {
                if (a_want.raceMenu) {
                    ui->AddEventSink<RE::MenuOpenCloseEvent>(&g_ears);
                } else {
                    ui->RemoveEventSink<RE::MenuOpenCloseEvent>(&g_ears);
                }
            }
            if (a_want.tailor != g_listening.tailor && g_tailor) {
                if (a_want.tailor) {
                    SKSE::GetTaskInterface()->AddTask([] { g_tailor->AddListener(&g_ears); });
                } else {
                    SKSE::GetTaskInterface()->AddTask([] { g_tailor->RemoveListener(&g_ears); });
                }
            }
            g_listening = a_want;
        }

        // Always on: the player's frame needs the player's picture, and the follower frame the party list. The
        // settings screen offers Retake portraits under HUD, as Portraits.
        class PortraitsSurface final : public Core::Surface
        {
        public:
            PortraitsSurface()
            {
                // Added here, not in Enable, so the button works from the first page.
                Core::Actions::Add("portraits", "retake", [] { RetakeAll(); });
            }

            std::string_view Id() const override { return "portraits"; }
            bool             Switchable() const override { return false; }
            Core::Json       Defaults() const override { return Core::Json::object(); }

            Core::Json Panel() const override
            {
                using Core::Json;
                const Json retake{ { "key", "retake" }, { "label", "Retake portraits" }, { "kind", "action" }, { "act", "Retake" } };
                return { { "title", "Portraits" }, { "fields", Json::array({ retake }) } };
            }

            bool Enable(const Core::Json&) override
            {
                if (!RE::ScriptEventSourceHolder::GetSingleton() || !RE::UI::GetSingleton()) {
                    return false;
                }
                Core::Frame::Use(g_clock);
                g_on.store(true, std::memory_order_release);
                g_poke = true;
                {
                    const std::scoped_lock lock{ g_stateLock };
                    g_checkFiles = true;
                    g_diskHydrated = false;
                    g_diskScanGen.reset();
                    RequestDiskScan();
                    BumpStateGeneration();
                }
                Listen({ true, true, true, true });
                SKSE::log::info("[portraits] on{}", g_tailor ? "; Tailor's outfit changes are heard" : "");
                return true;
            }

            void Disable() override
            {
                g_on.store(false, std::memory_order_release);
                BumpStateGeneration();
                Core::Frame::Unuse(g_clock);
                Listen({});
            }

            void Configure(const Core::Json&) override {}
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<PortraitsSurface>();
    }

    void Save(SKSE::SerializationInterface* a_save)
    {
        const std::scoped_lock lock{ g_stateLock };
        if (!a_save->OpenRecord(kRecord, kVersion)) {
            SKSE::log::warn("[portraits] the co-save would not take the party list: this save is without it");
            return;
        }
        KeyOf(kPlayer);  // draws the character's id if they have none yet
        const auto&        members = g_party.Members();
        const std::uint8_t playerLocked = g_playerLocked ? 1 : 0;
        const std::uint8_t playerCustom = g_playerCustom ? 1 : 0;
        bool               written = a_save->WriteRecordData(g_characterId) && a_save->WriteRecordData(g_retakes) &&
                       a_save->WriteRecordData(g_raceMenuEdits) && a_save->WriteRecordData(g_playerHave) &&
                       a_save->WriteRecordData(g_playerRetakes) && a_save->WriteRecordData(playerLocked) &&
                       a_save->WriteRecordData(playerCustom) &&
                       a_save->WriteRecordData(static_cast<std::uint32_t>(members.size()));
        for (const auto& member : members) {
            const std::uint8_t memberLocked = member.locked ? 1 : 0;
            const std::uint8_t memberCustom = member.custom ? 1 : 0;
            written = a_save->WriteRecordData(member.form) && a_save->WriteRecordData(member.joined) &&
                      a_save->WriteRecordData(member.fingerprint) && a_save->WriteRecordData(member.retakes) &&
                      a_save->WriteRecordData(memberLocked) && a_save->WriteRecordData(memberCustom) && written;
        }
        if (!written) {
            SKSE::log::warn("[portraits] the party list was not written whole to the co-save");
        }
    }

    bool Load(SKSE::SerializationInterface* a_save, std::uint32_t a_type, std::uint32_t a_version)
    {
        if (a_type != kRecord) {
            return false;
        }
        const std::scoped_lock lock{ g_stateLock };
        if (a_version < 1 || a_version > kVersion) {
            SKSE::log::warn("[portraits] this save's party list is of version {}, which this Lodestar cannot read: it starts empty", a_version);
            return true;
        }
        std::uint32_t count = 0;
        g_playerRetakes = 0;
        g_playerLocked = false;
        g_playerCustom = false;
        bool ok = a_save->ReadRecordData(g_characterId) == sizeof(g_characterId) &&
                  a_save->ReadRecordData(g_retakes) == sizeof(g_retakes) &&
                  a_save->ReadRecordData(g_raceMenuEdits) == sizeof(g_raceMenuEdits) &&
                  a_save->ReadRecordData(g_playerHave) == sizeof(g_playerHave);
        if (ok && a_version >= 2) {
            ok = a_save->ReadRecordData(g_playerRetakes) == sizeof(g_playerRetakes);
        }
        if (ok && a_version >= 3) {
            std::uint8_t lockedByte = 0;
            ok = a_save->ReadRecordData(lockedByte) == sizeof(lockedByte);
            g_playerLocked = lockedByte != 0;
        }
        if (ok && a_version >= 4) {
            std::uint8_t customByte = 0;
            ok = a_save->ReadRecordData(customByte) == sizeof(customByte);
            g_playerCustom = customByte != 0;
        }
        if (!ok || a_save->ReadRecordData(count) != sizeof(count)) {
            SKSE::log::warn("[portraits] this save's party list ends early: it starts empty");
            Revert();
            return true;
        }
        std::vector<Member> members;
        std::size_t         gone = 0;
        for (std::uint32_t i = 0; i < count; ++i) {
            Member saved;
            bool   memberOk = a_save->ReadRecordData(saved.form) == sizeof(saved.form) &&
                            a_save->ReadRecordData(saved.joined) == sizeof(saved.joined) &&
                            a_save->ReadRecordData(saved.fingerprint) == sizeof(saved.fingerprint);
            if (memberOk && a_version >= 2) {
                memberOk = a_save->ReadRecordData(saved.retakes) == sizeof(saved.retakes);
            }
            if (memberOk && a_version >= 3) {
                std::uint8_t lockedByte = 0;
                memberOk = a_save->ReadRecordData(lockedByte) == sizeof(lockedByte);
                saved.locked = lockedByte != 0;
            }
            if (memberOk && a_version >= 4) {
                std::uint8_t customByte = 0;
                memberOk = a_save->ReadRecordData(customByte) == sizeof(customByte);
                saved.custom = customByte != 0;
            }
            if (!memberOk) {
                SKSE::log::warn("[portraits] this save's party list ends early: {} of {} members read", members.size(), count);
                break;
            }
            RE::FormID form = 0;
            if (a_save->ResolveFormID(saved.form, form)) {
                saved.form = form;
                members.push_back(saved);
            } else {
                ++gone;
            }
        }
        g_party.Restore(std::move(members));
        g_playerCache = {};
        g_identityCache.clear();
        g_haveLook.clear();
        g_indexLocalEdits.clear();
        g_diskHydrated = false;
        g_diskScanGen.reset();
        g_checkFiles = true;
        BumpStateGeneration();
        SKSE::log::info("[portraits] party list loaded: {} members{}", g_party.Members().size(),
            gone ? std::format(", {} left out (their mod is gone)", gone) : "");
        return true;
    }

    void Revert()
    {
        const std::scoped_lock lock{ g_stateLock };
        Halt();
        g_party.Clear();
        g_playerHave = 0;
        g_characterId = 0;
        g_retakes = 0;
        g_playerRetakes = 0;
        g_playerLocked = false;
        g_playerCustom = false;
        g_raceMenuEdits = 0;
        g_failed.clear();
        g_playerCache = {};
        g_identityCache.clear();
        g_haveLook.clear();
        g_indexLocalEdits.clear();
        g_diskFiles.clear();
        g_diskLatest.clear();
        g_diskHydrated = false;
        g_diskScanGen.reset();
        g_checkFiles = true;
        BumpStateGeneration();
        Render::ForgetShapes();
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        using Message = SKSE::MessagingInterface;
        if (a_type == Message::kPostLoad) {
            g_tailor = TailorAPI::RequestInterface1();
        } else if (a_type == Message::kPreLoadGame) {
            Halt();  // the game thread, before the load: a write finishing after it is ignored
        } else if (a_type == Message::kPostLoadGame || a_type == Message::kNewGame) {
            {
                const std::scoped_lock lock{ g_stateLock };
                if (a_type == Message::kNewGame) {
                    // Fresh non-zero random character ID so new games never collide on pre-chargen "Prisoner".
                    g_characterId = GenerateRandomCharacterId();
                    g_playerHave = 0;
                    g_playerLocked = false;
                    g_playerCustom = false;
                    g_playerRetakes = 0;
                    g_raceMenuEdits = 0;
                    g_playerCache = {};
                    g_haveLook.erase(kPlayer);
                }
                g_indexLocalEdits.clear();
                g_diskHydrated = false;
                g_diskScanGen.reset();
                g_checkFiles = true;
                RequestDiskScan();
                BumpStateGeneration();
            }
            g_poke = true;
        }
    }

    std::vector<Portrait> PartyPortraits()
    {
        const std::scoped_lock lock{ g_stateLock };
        auto*                  player = RE::PlayerCharacter::GetSingleton();
        if (g_checkFiles && player) {
            RequestDiskScan();
        }
        const auto&           members = g_party.Members();
        std::vector<Portrait> told;
        told.reserve(1 + members.size());
        const bool on = g_on.load(std::memory_order_acquire);

        told.push_back({
            kPlayer,
            NameOf(kPlayer, player),
            on && g_playerHave ? CachedFileOf(kPlayer, player, g_playerHave) : std::string{},
            player && player->Get3D(false) != nullptr,
            on && !g_playerLocked && IsPendingUnlocked(kPlayer),
            g_playerLocked,
            g_playerCustom,
        });

        for (const auto& member : members) {
            auto* actor = RE::TESForm::LookupByID<RE::Actor>(member.form);
            told.push_back({
                member.form,
                NameOf(member.form, actor),
                on && member.fingerprint ? CachedFileOf(member.form, actor, member.fingerprint) : std::string{},
                actor && actor->Get3D(false) != nullptr,
                on && !member.locked && IsPendingUnlocked(member.form),
                member.locked,
                member.custom,
            });
        }
        return told;
    }

    Portrait PlayerPortrait()
    {
        const std::scoped_lock lock{ g_stateLock };
        auto*                  player = RE::PlayerCharacter::GetSingleton();
        if (g_checkFiles && player) {
            RequestDiskScan();
        }
        const bool on = g_on.load(std::memory_order_acquire);
        return {
            kPlayer,
            NameOf(kPlayer, player),
            on && g_playerHave ? CachedFileOf(kPlayer, player, g_playerHave) : std::string{},
            player && player->Get3D(false) != nullptr,
            on && !g_playerLocked && IsPendingUnlocked(kPlayer),
            g_playerLocked,
            g_playerCustom,
        };
    }

    bool On()
    {
        return g_on.load(std::memory_order_acquire);
    }

    std::uint64_t Generation()
    {
        return g_stateGeneration.load(std::memory_order_acquire);
    }

    void FollowerPictures(bool a_on)
    {
        if (g_followers.exchange(a_on) == a_on) {
            return;
        }
        if (a_on) {
            g_poke = true;  // the next sweep reads their looks: a picture whose look changed meanwhile is taken
            SKSE::log::info("[portraits] the follower frame is shown: the followers' pictures are kept up");
            return;
        }
        // Their captures and waits dropped, on the game thread; the player's are kept. A write already under way
        // finishes: it only saves a picture.
        SKSE::GetTaskInterface()->AddTask([] {
            const std::scoped_lock lock{ g_stateLock };
            if (g_followers) {
                return;  // shown again before this ran
            }
            std::erase_if(g_pending, [](RE::FormID a_form) { return a_form != kPlayer; });
            std::erase_if(g_watches, [](const auto& a_watch) { return a_watch.first != kPlayer; });
            std::erase_if(g_retakeQueued, [](RE::FormID a_form) { return a_form != kPlayer; });
            if (g_capture.form != 0 && g_capture.form != kPlayer) {
                if (g_capture.begun) {
                    Render::Drop();
                }
                g_capture = {};
            }
            std::erase_if(g_settles, [](const auto& a_settle) { return a_settle.first != kPlayer; });
            UpdateWork();
            BumpStateGeneration();
        });
        SKSE::log::info("[portraits] the follower frame is hidden: only the player's picture is kept up");
    }

    bool Retake(std::uint32_t a_form)
    {
        if (a_form != kPlayer && !g_followers.load(std::memory_order_acquire)) {
            return false;
        }
        const std::scoped_lock lock{ g_stateLock };
        if (a_form != kPlayer && !g_followers.load(std::memory_order_acquire)) {
            return false;
        }
        if (IsLocked(a_form)) {
            return false;
        }
        if (a_form == kPlayer) {
            ++g_playerRetakes;
        } else if (auto* member = g_party.Find(a_form)) {
            ++member->retakes;
        } else {
            return false;
        }
        g_watches.erase(a_form);
        g_settles.erase(a_form);
        g_retakeQueued.insert(a_form);
        if (g_capture.form != a_form && !g_writing.contains(a_form) &&
            std::ranges::find(g_pending, a_form) == g_pending.end()) {
            g_pending.push_back(a_form);
        }
        UpdateWork();
        BumpStateGeneration();
        g_poke = true;
        SKSE::log::info("[portraits] {}'s picture will be taken again", NameOf(a_form));
        return true;
    }

    bool RetakePlayer()
    {
        return Retake(kPlayer);
    }

    bool SetLocked(std::uint32_t a_form, bool a_locked)
    {
        const std::scoped_lock lock{ g_stateLock };
        if (a_form == kPlayer) {
            g_playerLocked = a_locked;
            if (!a_locked) {
                g_playerCustom = false;
            }
        } else if (auto* member = g_party.Find(a_form)) {
            member->locked = a_locked;
            if (!a_locked) {
                member->custom = false;
            }
        } else {
            return false;
        }
        if (a_locked) {
            Forget(a_form);
            if (g_capture.form == a_form && g_capture.begun) {
                Render::Drop();
                g_capture = {};
            }
            UpdateWork();
        } else {
            g_poke = true;
        }
        const auto key = KeyOf(a_form);
        if (const auto* have = HaveOf(a_form); have && *have != 0) {
            const auto lookIt = g_haveLook.find(a_form);
            const auto savedLook = lookIt != g_haveLook.end() ? lookIt->second : 0;
            RecordIndexSet(key, *have, a_locked, a_locked && IsCustom(a_form), savedLook);
        } else {
            RecordIndexLocked(key, a_locked);
        }
        BumpStateGeneration();
        SKSE::log::info("[portraits] {}'s portrait is {}", NameOf(a_form), a_locked ? "locked" : "unlocked");
        return true;
    }

    void RetakeAll()
    {
        const std::scoped_lock lock{ g_stateLock };
        auto queueNow = [](RE::FormID a_form) {
            if (g_capture.form != a_form && !g_writing.contains(a_form) &&
                std::ranges::find(g_pending, a_form) == g_pending.end()) {
                g_pending.push_back(a_form);
            }
        };
        if (!g_playerLocked) {
            ++g_playerRetakes;
            g_watches.erase(kPlayer);
            g_settles.erase(kPlayer);
            g_retakeQueued.insert(kPlayer);
            queueNow(kPlayer);
        }
        if (g_followers) {
            for (const auto& m : g_party.Members()) {
                if (auto* member = g_party.Find(m.form); member && !member->locked) {
                    ++member->retakes;
                    g_watches.erase(member->form);
                    g_settles.erase(member->form);
                    g_retakeQueued.insert(member->form);
                    queueNow(member->form);
                }
            }
        }
        UpdateWork();
        BumpStateGeneration();
        g_poke = true;
        SKSE::log::info("[portraits] every unlocked picture will be taken again");
    }

    bool UnlockAndRetake(std::uint32_t a_form)
    {
        const std::scoped_lock lock{ g_stateLock };
        if (a_form != kPlayer && !g_party.Find(a_form)) {
            return false;
        }
        if (IsLocked(a_form) || IsCustom(a_form)) {
            SetLocked(a_form, false);
        }
        if (a_form == kPlayer || g_followers.load(std::memory_order_acquire)) {
            (void)Retake(a_form);
        }
        return true;
    }

    void ImportCustom(std::uint32_t a_form, std::filesystem::path a_sourcePath, ImportCrop a_crop,
        std::function<void(ImportResult)> a_onDone)
    {
        auto finishNow = [&](ImportResult a_result) {
            if (a_onDone) {
                a_onDone(std::move(a_result));
            }
        };

        std::string   key;
        std::uint32_t generation = 0;
        {
            const std::scoped_lock lock{ g_stateLock };
            if (a_form != kPlayer && !g_party.Find(a_form)) {
                finishNow({ false, a_form, "", "Character is no longer in the party." });
                return;
            }
            key = KeyOf(a_form);
            generation = g_generation.load(std::memory_order_acquire);
        }

        const auto folder = kFolder;
        g_diskWorker.Enqueue([a_form, sourcePath = std::move(a_sourcePath), a_crop, folder, key = std::move(key), generation,
                                 onDone = std::move(a_onDone)]() mutable {
            const auto start = std::chrono::steady_clock::now();
            auto       baked = ImageImport::BakePortrait(sourcePath, a_crop);
            ImportResult result{ false, a_form, "", baked.error };

            std::string file;
            if (baked.ok) {
                file = FileName(key, baked.fingerprint);
                std::error_code error;
                std::filesystem::create_directories(folder, error);
                const auto temporary = folder / (file + ".tmp");
                const auto target = folder / file;
                const DirectX::Image raw{ baked.width, baked.height, DXGI_FORMAT_R8G8B8A8_UNORM_SRGB, std::size_t{ baked.width } * 4,
                    baked.rgba.size(), baked.rgba.data() };
                bool written = SUCCEEDED(DirectX::SaveToWICFile(raw, DirectX::WIC_FLAGS_FORCE_SRGB,
                    DirectX::GetWICCodec(DirectX::WIC_CODEC_PNG), temporary.c_str()));
                if (written && g_generation.load(std::memory_order_acquire) != generation) {
                    std::filesystem::remove(temporary, error);
                    written = false;
                    result.error = "Game state changed while importing.";
                } else if (written) {
                    std::filesystem::rename(temporary, target, error);
                    if (error) {
                        std::error_code rmErr;
                        std::filesystem::remove(target, rmErr);
                        error.clear();
                        std::filesystem::rename(temporary, target, error);
                    }
                    written = !error;
                    if (!written) {
                        result.error = "Could not save portrait file to Data/Magelight/Lodestar/portraits.";
                    }
                } else {
                    result.error = "Could not encode portrait PNG.";
                }
                if (!written) {
                    std::filesystem::remove(temporary, error);
                } else {
                    result.ok = true;
                    result.file = std::string{ kPageFolder } + file;
                    result.error.clear();
                }
            }

            const double ms = MsSince(start);
            if (auto* tasks = SKSE::GetTaskInterface()) {
                auto sharedResult = std::make_shared<ImportResult>(std::move(result));
                tasks->AddTask([a_form, folder, key, file, fp = baked.fingerprint, generation, ms, sharedResult = std::move(sharedResult),
                                   onDone = std::move(onDone)]() mutable {
                    {
                        const std::scoped_lock lock{ g_stateLock };
                        if (sharedResult->ok && generation == g_generation.load(std::memory_order_acquire)) {
                            if (auto* have = HaveOf(a_form)) {
                                *have = fp;
                                SetLockedState(a_form, true);
                                SetCustomState(a_form, true);
                                Forget(a_form);
                                if (g_capture.form == a_form && g_capture.begun) {
                                    Render::Drop();
                                    g_capture = {};
                                }
                                UpdateWork();
                                InvalidateCachedPath(a_form);
                                g_diskFiles.insert(file);
                                g_diskLatest[key] = fp;
                                const std::string prefix = key + "-";
                                std::erase_if(g_diskFiles, [&](const std::string& a_name) {
                                    return a_name != file && a_name.size() == prefix.size() + 16 + 4 && a_name.starts_with(prefix) &&
                                           a_name.ends_with(".png");
                                });
                                RecordIndexSet(key, fp, true, true);
                                BumpStateGeneration();
                                g_diskWorker.Enqueue([folder, key, keep = file, generation] {
                                    if (g_generation.load(std::memory_order_acquire) != generation) {
                                        return;
                                    }
                                    std::error_code removing;
                                    for (const auto& stale : Stale(folder, key, keep)) {
                                        if (g_generation.load(std::memory_order_acquire) != generation) {
                                            break;
                                        }
                                        std::filesystem::remove(stale, removing);
                                    }
                                });
                                SKSE::log::info("[portraits] {}: imported custom portrait {} ({:.1f} ms)", NameOf(a_form), file, ms);
                            } else {
                                sharedResult->ok = false;
                                sharedResult->file.clear();
                                sharedResult->error = "Character left the party while importing.";
                                g_diskWorker.Enqueue([unused = folder / file] {
                                    std::error_code removing;
                                    std::filesystem::remove(unused, removing);
                                });
                            }
                        } else if (sharedResult->ok) {
                            sharedResult->ok = false;
                            sharedResult->file.clear();
                            sharedResult->error = "Game state changed while importing.";
                            g_diskWorker.Enqueue([unused = folder / file] {
                                std::error_code removing;
                                std::filesystem::remove(unused, removing);
                            });
                        }
                    }
                    if (onDone) {
                        onDone(std::move(*sharedResult));
                    }
                });
            }
        });
    }

    std::filesystem::path PortraitsFolder()
    {
        return kFolder;
    }
}
