#include "core/SettingsFile.h"

#include <Windows.h>

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <filesystem>
#include <format>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

namespace Lodestar::Core::SettingsFile
{
    namespace
    {
        using namespace std::chrono_literals;

        // What a file looked like at the last look: missing, or its time and size.
        struct Stamp
        {
            bool                            exists = false;
            std::filesystem::file_time_type written{};
            std::uintmax_t                  size = 0;

            bool operator==(const Stamp&) const = default;
        };

        struct WriteTaskState
        {
            std::mutex              lock;
            std::condition_variable cv;
            bool                    done = false;
            bool                    canWrite = false;
            std::string             text;
        };

        struct ReloadTaskState
        {
            std::mutex              lock;
            std::condition_variable cv;
            bool                    done = false;
            bool                    baseOk = false;
            bool                    userOk = false;
        };

        // Header written by older versions of Lodestar when in-game changes overwrote Lodestar.json directly.
        // Used once on startup to migrate existing beta users' in-game settings into Lodestar.User.json.
        constexpr std::string_view kLegacyHeadingPrefix =
            "// Lodestar settings. Change them here, or in the game from the Tab menu's Settings.";

        constexpr std::string_view kUserHeading =
            "// Lodestar user settings. Changes made in the game are saved here and override Lodestar.json.\n"
            "// This file is not shipped with Lodestar releases, so your settings survive mod updates.\n"
            "// A change saved here takes effect in the running game within a second or two; delete a line to fall back to defaults.\n";

        SettingsStore*        g_store = nullptr;
        std::filesystem::path g_basePath;
        std::filesystem::path g_userPath;
        std::atomic_bool      g_unsaved{ false };
        std::atomic_bool      g_stopping{ false };
        bool                  g_loadedOnce = false;  // game thread only: true once the disk files were read

        // Lock ordering: g_writeLock -> g_stampLock (never inverted; never held across AddTask waits).
        std::mutex              g_writeLock;
        std::mutex              g_stampLock;
        Stamp                   g_baseSeen;
        Stamp                   g_userSeen;
        std::mutex              g_wakeLock;
        std::condition_variable g_wakeCv;

        void StopWorker();

        struct Worker
        {
            std::jthread thread;

            ~Worker() { StopWorker(); }
        };

        Worker g_worker;

        void StopWorker()
        {
            {
                const std::scoped_lock lock{ g_wakeLock };
                g_stopping.store(true, std::memory_order_release);
            }
            g_wakeCv.notify_all();
            if (g_worker.thread.joinable()) {
                g_worker.thread.request_stop();
                if (g_worker.thread.get_id() != std::this_thread::get_id()) {
                    g_worker.thread.join();
                }
            }
        }

        std::filesystem::path PluginsFolder()
        {
            wchar_t exe[1024]{};
            REX::W32::GetModuleFileNameW(nullptr, exe, static_cast<std::uint32_t>(std::size(exe)));
            return std::filesystem::path(exe).parent_path() / L"Data" / L"SKSE" / L"Plugins";
        }

        Stamp Look(const std::filesystem::path& a_path)
        {
            std::error_code ec;
            Stamp           stamp;
            stamp.written = std::filesystem::last_write_time(a_path, ec);
            if (ec) {
                return {};
            }
            stamp.size = std::filesystem::file_size(a_path, ec);
            if (ec) {
                return {};
            }
            stamp.exists = true;
            return stamp;
        }

        bool WriteUserText(const std::filesystem::path& a_path, const std::string& a_text)
        {
            std::error_code ec;
            std::filesystem::create_directories(a_path.parent_path(), ec);
            // Atomic write via sibling .tmp + MoveFileExW (with rename fallback) so process termination
            // mid-write can never leave Lodestar.User.json truncated or corrupted.
            auto tmpPath = a_path;
            tmpPath += L".tmp";
            {
                std::ofstream file(tmpPath, std::ios::binary | std::ios::trunc);
                file << kUserHeading << a_text << '\n';
                file.flush();
                if (!file) {
                    file.close();
                    std::error_code rmEc;
                    std::filesystem::remove(tmpPath, rmEc);
                    SKSE::log::warn("[settings] {} could not be written: the change lasts until the game closes", a_path.filename().string());
                    return false;
                }
            }

            if (::MoveFileExW(tmpPath.c_str(), a_path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
                SKSE::log::info("[settings] {} written", a_path.filename().string());
                return true;
            }

            std::filesystem::rename(tmpPath, a_path, ec);
            if (!ec) {
                SKSE::log::info("[settings] {} written", a_path.filename().string());
                return true;
            }

            std::error_code rmEc;
            std::filesystem::remove(tmpPath, rmEc);
            SKSE::log::warn("[settings] {} could not be written: the change lasts until the game closes", a_path.filename().string());
            return false;
        }

        // Game thread. Reads Lodestar.json as the base layer; optionally returns its raw text if it carries the
        // legacy in-game writer header (for one-time migration into Lodestar.User.json).
        bool LoadBase(std::optional<std::string>* a_legacyOut = nullptr)
        {
            std::error_code ec;
            if (!std::filesystem::exists(g_basePath, ec)) {
                g_store->LoadBase("{}");
                SKSE::log::info("[settings] no {}: built-in defaults are used as base", g_basePath.filename().string());
                return true;
            }

            std::ifstream file(g_basePath, std::ios::binary);
            if (!file) {
                return false;
            }
            const std::string text{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
            const auto        problems = g_store->LoadBase(text);
            for (const std::string& problem : problems) {
                SKSE::log::warn("[settings] {}: {}", g_basePath.filename().string(), problem);
            }
            SKSE::log::info("[settings] {} read{}", g_basePath.filename().string(),
                problems.empty() ? "" : std::format(", {} problem(s)", problems.size()));
            if (a_legacyOut && text.starts_with(kLegacyHeadingPrefix)) {
                *a_legacyOut = text;
            }
            return true;
        }

        // Game thread. False when the file is there but could not be opened (an editor in the middle of
        // saving it): the watcher then tries again at its next look.
        bool LoadUser(bool a_startup, const std::optional<std::string>& a_legacyBase = std::nullopt)
        {
            std::error_code ec;
            if (!std::filesystem::exists(g_userPath, ec)) {
                if (a_startup && a_legacyBase) {
                    (void)g_store->Load(*a_legacyBase);
                    if (g_store->FileValid()) {
                        (void)g_store->RepairUser();
                        g_loadedOnce = true;
                        if (g_store->HasUserOverrides()) {
                            if (WriteUserText(g_userPath, g_store->Text())) {
                                SKSE::log::info("[settings] migrated previous in-game settings from {} to {}", g_basePath.filename().string(),
                                    g_userPath.filename().string());
                            }
                        }
                        return true;
                    }
                }
                g_store->Load("{}");
                g_loadedOnce = true;
                SKSE::log::info("[settings] no {}: base/default settings are used until changed in game", g_userPath.filename().string());
                return true;
            }

            std::ifstream file(g_userPath, std::ios::binary);
            if (!file) {
                return false;
            }
            const std::string text{ std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>() };
            file.close();
            const auto problems = g_store->Load(text);
            g_loadedOnce = true;
            for (const std::string& problem : problems) {
                SKSE::log::warn("[settings] {}: {}", g_userPath.filename().string(), problem);
            }
            if (!g_store->FileValid()) {
                SKSE::log::warn("[settings] {} will not be overwritten until its JSON error is fixed", g_userPath.filename().string());
                return true;
            }
            SKSE::log::info("[settings] {} read{}", g_userPath.filename().string(),
                problems.empty() ? "" : std::format(", {} problem(s)", problems.size()));

            if (a_startup) {
                const auto repaired = g_store->RepairUser();
                if (repaired.Changed()) {
                    const auto backupPath = std::filesystem::path{ g_userPath }.concat(L".bak");
                    std::error_code copyEc;
                    std::filesystem::copy_file(g_userPath, backupPath, std::filesystem::copy_options::overwrite_existing, copyEc);
                    if (copyEc) {
                        SKSE::log::warn("[settings] could not write backup {} ({}): leaving {} untouched", backupPath.filename().string(),
                            copyEc.message(), g_userPath.filename().string());
                    } else if (WriteUserText(g_userPath, g_store->Text())) {
                        SKSE::log::info("[settings] {} repaired ({} removed section(s), {} removed setting(s), {} repaired value(s)); previous file backed up to {}",
                            g_userPath.filename().string(), repaired.removedSections, repaired.removedKeys, repaired.repairedValues,
                            backupPath.filename().string());
                    }
                }
            }
            return true;
        }

        // Watcher thread. The text is the store's, so it is fetched on the game thread; the disk is touched
        // here. Returns true only when the file was written and flushed cleanly.
        bool Write(const std::filesystem::path& a_path, const std::stop_token& a_stop)
        {
            if (g_stopping.load(std::memory_order_acquire) || a_stop.stop_requested()) {
                return false;
            }
            auto* tasks = SKSE::GetTaskInterface();
            if (!tasks) {
                return false;
            }
            auto state = std::make_shared<WriteTaskState>();
            tasks->AddTask([state] {
                bool        canWrite = false;
                std::string text;
                if (!g_stopping.load(std::memory_order_acquire) && g_store) {
                    canWrite = g_loadedOnce && g_store->FileValid();
                    if (canWrite) {
                        text = g_store->Text();
                    }
                }
                {
                    const std::scoped_lock lk{ state->lock };
                    state->canWrite = canWrite;
                    state->text = std::move(text);
                    state->done = true;
                }
                state->cv.notify_one();
            });
            {
                std::unique_lock lk{ state->lock };
                while (!state->done && !g_stopping.load(std::memory_order_acquire) && !a_stop.stop_requested()) {
                    state->cv.wait_for(lk, 100ms);
                }
                if (!state->done) {
                    return false;
                }
            }

            if (!state->canWrite) {
                SKSE::log::warn("[settings] {} was not written because the file on disk has not loaded cleanly: the change lasts until the game closes",
                    a_path.filename().string());
                return false;
            }

            const std::scoped_lock writeLock{ g_writeLock };
            if (!WriteUserText(a_path, state->text)) {
                return false;
            }
            {
                const std::scoped_lock stampLock{ g_stampLock };
                g_userSeen = Look(a_path);
            }
            return true;
        }

        // A change notification on the folder would be cheaper still, but Mod Organizer's virtual file
        // system does not pass them on reliably. Checking two files each second costs nothing that shows.
        void Watch(std::stop_token a_stop)
        {
            while (!g_stopping.load(std::memory_order_acquire) && !a_stop.stop_requested()) {
                {
                    std::unique_lock lk{ g_wakeLock };
                    g_wakeCv.wait_for(lk, 1s, [&] {
                        return g_stopping.load(std::memory_order_acquire) || a_stop.stop_requested() ||
                               g_unsaved.load(std::memory_order_acquire);
                    });
                }
                if (g_stopping.load(std::memory_order_acquire) || a_stop.stop_requested()) {
                    break;
                }
                if (g_unsaved.exchange(false, std::memory_order_acq_rel)) {
                    // What was just written is what the store holds: not a change to read back.
                    // If Write skipped or failed, keep the old g_userSeen so an external fix still hot-reloads.
                    (void)Write(g_userPath, a_stop);
                    continue;
                }

                Stamp baseSeen;
                Stamp userSeen;
                {
                    const std::scoped_lock stampLock{ g_stampLock };
                    baseSeen = g_baseSeen;
                    userSeen = g_userSeen;
                }

                const Stamp baseNow = Look(g_basePath);
                const Stamp userNow = Look(g_userPath);
                const bool  baseChanged = baseNow != baseSeen;
                const bool  userChanged = userNow != userSeen && !g_unsaved.load(std::memory_order_acquire);
                if (!baseChanged && !userChanged) {
                    continue;
                }
                if (g_stopping.load(std::memory_order_acquire) || a_stop.stop_requested()) {
                    break;
                }
                auto* tasks = SKSE::GetTaskInterface();
                if (!tasks) {
                    return;
                }
                auto state = std::make_shared<ReloadTaskState>();
                tasks->AddTask([state, baseChanged, userChanged] {
                    bool baseOk = !baseChanged;
                    bool userOk = !userChanged;
                    if (!g_stopping.load(std::memory_order_acquire) && g_store) {
                        if (baseChanged) {
                            baseOk = LoadBase();
                        }
                        // Pending in-game edits always win over stale disk reload ticks.
                        if (userChanged && !g_unsaved.load(std::memory_order_acquire)) {
                            userOk = LoadUser(false);
                        }
                    }
                    {
                        const std::scoped_lock lk{ state->lock };
                        state->baseOk = baseOk;
                        state->userOk = userOk;
                        state->done = true;
                    }
                    state->cv.notify_one();
                });
                {
                    std::unique_lock lk{ state->lock };
                    while (!state->done && !g_stopping.load(std::memory_order_acquire) && !a_stop.stop_requested()) {
                        state->cv.wait_for(lk, 100ms);
                    }
                    if (!state->done) {
                        break;
                    }
                }
                {
                    const std::scoped_lock stampLock{ g_stampLock };
                    if (baseChanged && state->baseOk) {
                        g_baseSeen = baseNow;
                    }
                    if (userChanged && state->userOk) {
                        g_userSeen = userNow;
                    }
                }
            }
        }
    }

    void Start(SettingsStore& a_store)
    {
        StopWorker();
        g_store = &a_store;
        const auto folder = PluginsFolder();
        g_basePath = folder / L"Lodestar.json";
        g_userPath = folder / L"Lodestar.User.json";

        std::optional<std::string> legacyBase;
        const Stamp                baseSeen = Look(g_basePath);
        const bool                 baseOk = LoadBase(&legacyBase);
        const bool                 userOk = LoadUser(true, legacyBase);
        // Take the user stamp after LoadUser so any startup migration or repair write isn't reloaded back immediately.
        const Stamp                userSeen = Look(g_userPath);
        {
            const std::scoped_lock stampLock{ g_stampLock };
            g_baseSeen = baseOk ? baseSeen : Stamp{};
            g_userSeen = userOk ? userSeen : Stamp{};
        }
        g_stopping.store(false, std::memory_order_release);
        static const int atexitRegistered = std::atexit(StopWorker);
        (void)atexitRegistered;
        g_worker.thread = std::jthread(Watch);
    }

    void Save()
    {
        {
            const std::scoped_lock lock{ g_wakeLock };
            g_unsaved.store(true, std::memory_order_release);
        }
        g_wakeCv.notify_one();
    }

    void Flush()
    {
        if (!g_store) {
            return;
        }
        const std::scoped_lock writeLock{ g_writeLock };
        if (!g_unsaved.exchange(false, std::memory_order_acq_rel)) {
            return;
        }
        if (!g_loadedOnce || !g_store->FileValid()) {
            SKSE::log::warn("[settings] {} was not written because the file on disk has not loaded cleanly: the change lasts until the game closes",
                g_userPath.filename().string());
            return;
        }
        const std::string text = g_store->Text();
        if (WriteUserText(g_userPath, text)) {
            const std::scoped_lock stampLock{ g_stampLock };
            g_userSeen = Look(g_userPath);
        }
    }
}
