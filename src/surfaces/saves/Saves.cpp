#include "surfaces/saves/Saves.h"

#include <condition_variable>
#include <deque>
#include <list>
#include <thread>
#include <unordered_map>

// The game's side of Saves.h: which file is a row's, by the engine's own list of saves, and the reading of one
// file for its screenshot.
namespace Lodestar::Saves
{
    namespace
    {
        constexpr std::size_t   kNameRoom = 512;      // more than a file's name can be
        constexpr std::uint32_t kMostSaves = 100000;  // a list longer than this is taken for a misread

        // A row of the list has been found that is not the engine's save of that number, or the engine's list
        // could not be read: nothing more is told of this list. Guarded by g_orderLock across movie/game threads.
        std::mutex g_orderLock;
        bool       g_apart = false;

        // Which way the engine's list runs against the movie's, once a row has told (Tell). Kept as g_apart is.
        Order g_order = Order::kUnknown;

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        // The name of the file of the engine's save a_index (as the engine has it, which is without ".ess" as
        // far as is known), and in a_size how many saves the engine's list has. False when there is no such
        // save or the list cannot be read.
        // BGSSaveLoadManager's list and an entry's file name are at the same place in the CommonLibSSE-NG
        // headers for SE 1.5.97, AE and VR, but only AE 1.6.1170 has run this. A game that keeps them elsewhere
        // must cost the details and not the game: nothing is taken on trust (a fault while reading is caught),
        // and what is read is only believed once the row's own number agrees with it (Fits).
        bool EngineName(std::uint32_t a_index, std::uint32_t& a_size, char* a_name)
        {
            a_name[0] = '\0';
            __try {
                const auto* manager = RE::BGSSaveLoadManager::GetSingleton();
                if (!manager) {
                    return false;
                }
                const auto& list = manager->saveGameList;
                a_size = list.size();
                if (a_size > kMostSaves || a_index >= a_size) {
                    return false;
                }
                const auto* entry = list[a_index];
                const char* name = entry ? entry->fileName.c_str() : nullptr;
                if (!name) {
                    return false;
                }
                std::size_t size = 0;
                for (; size < kNameRoom - 1 && name[size]; ++size) {
                    a_name[size] = name[size];
                }
                a_name[size] = '\0';
                return size > 0;
            } __except (1) {
                a_name[0] = '\0';
                return false;
            }
        }

        // The first names of the engine's list, for the log when the list is not what the rows are.
        std::string Start()
        {
            std::string   start;
            std::uint32_t size = 0;
            char          file[kNameRoom];
            for (std::uint32_t i = 0; i < 3 && EngineName(i, size, file); ++i) {
                start += std::format("{}'{}'", i ? ", " : "", file);
            }
            return start.empty() ? std::string{ "nothing that can be read" } : start;
        }

        // When a save was made ("YYYYMMDDhhmmss", UTC) as "YYYY-MM-DD hh:mm" on this machine's clock, which
        // is the clock the game shows a save's date by.
        std::string Local(std::string_view a_made)
        {
            const auto part = [&](std::size_t a_from, std::size_t a_size) { return static_cast<int>(Number(a_made.substr(a_from, a_size)).value_or(0)); };
            std::tm    utc{};
            utc.tm_year = part(0, 4) - 1900;
            utc.tm_mon = part(4, 2) - 1;
            utc.tm_mday = part(6, 2);
            utc.tm_hour = part(8, 2);
            utc.tm_min = part(10, 2);
            utc.tm_sec = part(12, 2);
            const auto time = _mkgmtime(&utc);
            std::tm    local{};
            if (time == -1 || localtime_s(&local, &time) != 0) {
                return {};
            }
            return std::format("{:04}-{:02}-{:02} {:02}:{:02}", local.tm_year + 1900, local.tm_mon + 1, local.tm_mday, local.tm_hour, local.tm_min);
        }

        // Where the game keeps its saves: beside the folder SKSE logs to (My Games\<this game>), in the folder
        // the game's own setting names. Under a mod manager this is the folder the game sees, as it must be.
        std::filesystem::path Directory()
        {
            const auto  logs = SKSE::log::log_directory();
            auto*       collection = RE::INISettingCollection::GetSingleton();
            const auto* setting = collection ? collection->GetSetting("sLocalSavePath:General") : nullptr;
            const char* saves = setting && setting->GetType() == RE::Setting::Type::kString ? setting->GetString() : nullptr;
            return logs ? logs->parent_path() / (saves && *saves ? saves : "Saves") : std::filesystem::path{};
        }

        // The start of a save's file, which is more than a header is, and the header in it.
        std::optional<Header> Head(std::ifstream& a_stream, std::vector<std::uint8_t>& a_bytes)
        {
            a_bytes.resize(4096);
            a_stream.read(reinterpret_cast<char*>(a_bytes.data()), static_cast<std::streamsize>(a_bytes.size()));
            a_bytes.resize(static_cast<std::size_t>(a_stream.gcount()));
            return ReadHeader(a_bytes);
        }

        // Reads on to where the screenshot's pixels end. False when the file ends before they do.
        bool Pixels(std::ifstream& a_stream, const Header& a_header, std::vector<std::uint8_t>& a_bytes)
        {
            const auto had = a_bytes.size();
            const auto all = a_header.pixels + std::size_t{ a_header.width } * a_header.height * a_header.bytes;
            if (all > had) {
                a_bytes.resize(all);
                a_stream.clear();
                a_stream.seekg(static_cast<std::streamoff>(had));
                a_stream.read(reinterpret_cast<char*>(a_bytes.data()) + had, static_cast<std::streamsize>(all - had));
                return static_cast<std::size_t>(a_stream.gcount()) == all - had;
            }
            return true;
        }
        // Directory index cache for Shot() and Last() so highlighting rows does not re-enumerate the Saves folder
        // on every row change, and MainMenu's repeated Last() calls do not re-read/re-encode the newest save.
        struct CachedSaveFile
        {
            std::filesystem::path           path;
            std::filesystem::file_time_type written{};
            std::uintmax_t                  size = 0;
            std::optional<Named>            named;
            std::string                     localDay;
        };

        std::mutex                      g_cacheLock;
        std::filesystem::path           g_saveDir;
        std::filesystem::path           g_cachedDir;
        std::filesystem::file_time_type g_cachedDirTime{};
        bool                            g_dirCacheValid = false;
        std::vector<CachedSaveFile>     g_cachedFiles;

        struct ShotCacheKey
        {
            std::filesystem::path           path;
            std::filesystem::file_time_type written{};
            std::uintmax_t                  size = 0;
            std::uint32_t                   widest = 0;

            bool operator==(const ShotCacheKey&) const = default;
        };

        struct ShotCacheValue
        {
            std::string   location;
            std::string   src;
            std::uint32_t width = 0;
            std::uint32_t height = 0;
        };

        constexpr std::size_t                               kShotCacheMax = 32;
        std::list<std::pair<ShotCacheKey, ShotCacheValue>> g_shotLru;  // front = MRU, back = LRU; guarded by g_cacheLock

        struct LastSaveCache
        {
            std::filesystem::path           path;
            std::filesystem::file_time_type written{};
            std::uintmax_t                  size = 0;
            std::uint32_t                   widest = 0;
            std::uint32_t                   character = 0;
            bool                            hasCharacter = false;
            Core::Json                      row;
        };
        LastSaveCache g_lastCache;

        // Resolves and caches the Saves directory on the calling thread so the background thumbnail worker never
        // needs to touch RE::INISettingCollection.
        std::filesystem::path CachedDirectory()
        {
            {
                const std::scoped_lock lock{ g_cacheLock };
                if (!g_saveDir.empty()) {
                    return g_saveDir;
                }
            }
            auto dir = Directory();
            if (!dir.empty()) {
                const std::scoped_lock lock{ g_cacheLock };
                if (g_saveDir.empty()) {
                    g_saveDir = dir;
                }
                return g_saveDir;
            }
            return dir;
        }

        // Refreshes g_cachedFiles only when the Saves folder's modification time changes or Invalidate() ran. Lock held.
        const std::vector<CachedSaveFile>& IndexedSaves(const std::filesystem::path& a_directory)
        {
            std::error_code ec;
            const auto      dirTime = std::filesystem::last_write_time(a_directory, ec);
            if (!ec && g_dirCacheValid && a_directory == g_cachedDir && dirTime == g_cachedDirTime) {
                return g_cachedFiles;
            }
            g_cachedFiles.clear();
            std::error_code failed;
            for (std::filesystem::directory_iterator it{ a_directory, failed }, end; !failed && it != end; it.increment(failed)) {
                std::error_code unread;
                const auto&     path = it->path();
                if (path.extension() != ".ess" || !it->is_regular_file(unread) || unread) {
                    continue;
                }
                const auto written = it->last_write_time(unread);
                if (unread) {
                    continue;
                }
                const auto fileSize = it->file_size(unread);
                if (unread) {
                    continue;
                }
                CachedSaveFile entry;
                entry.path = path;
                entry.written = written;
                entry.size = fileSize;
                entry.named = FromName(reinterpret_cast<const char*>(path.filename().u8string().c_str()));
                if (entry.named) {
                    const auto local = Local(entry.named->made);
                    entry.localDay = local.size() >= 10 ? local.substr(0, 10) : local;
                }
                g_cachedFiles.push_back(std::move(entry));
            }
            g_cachedDir = a_directory;
            g_cachedDirTime = dirTime;
            g_dirCacheValid = !ec && !failed;
            return g_cachedFiles;
        }

        struct ShotRequest
        {
            const void*                     channel = nullptr;
            std::uint64_t                   gen = 0;
            std::uint32_t                   row = 0;
            Core::Json                      entry;
            std::uint32_t                   widest = 320;
            std::function<void(Core::Json)> onDone;
        };

        // Single managed worker for async save thumbnail reads/encoding; cancels superseded requests on rapid
        // scrolling and stops cleanly on DLL unload.
        class ShotWorker
        {
        public:
            ShotWorker() :
                _thread([this](std::stop_token a_stop) { Run(std::move(a_stop)); })
            {}

            ~ShotWorker()
            {
                _thread.request_stop();
                _cv.notify_all();
            }

            void Submit(const void* a_channel, std::uint32_t a_row, Core::Json a_entry, std::function<void(Core::Json)> a_onDone,
                std::uint32_t a_widest)
            {
                {
                    std::scoped_lock lock{ _mutex };
                    const auto       gen = ++_channelGen[a_channel];
                    bool             replaced = false;
                    for (auto& pending : _queue) {
                        if (pending.channel == a_channel) {
                            pending = ShotRequest{ a_channel, gen, a_row, std::move(a_entry), a_widest, std::move(a_onDone) };
                            replaced = true;
                            break;
                        }
                    }
                    if (!replaced) {
                        _queue.push_back(ShotRequest{ a_channel, gen, a_row, std::move(a_entry), a_widest, std::move(a_onDone) });
                    }
                }
                _cv.notify_one();
            }

            void Cancel(const void* a_channel)
            {
                std::scoped_lock lock{ _mutex };
                ++_channelGen[a_channel];
                std::erase_if(_queue, [a_channel](const ShotRequest& r) { return r.channel == a_channel; });
            }

        private:
            void Run(std::stop_token a_stop)
            {
                while (true) {
                    ShotRequest req;
                    {
                        std::unique_lock lock{ _mutex };
                        _cv.wait(lock, a_stop, [this] { return !_queue.empty(); });
                        if (a_stop.stop_requested()) {
                            return;
                        }
                        req = std::move(_queue.front());
                        _queue.pop_front();
                        if (_channelGen[req.channel] != req.gen) {
                            continue;
                        }
                    }

                    Core::Json shot = Shot(req.row, req.entry, req.widest);

                    bool stillCurrent = false;
                    {
                        std::scoped_lock lock{ _mutex };
                        stillCurrent = !a_stop.stop_requested() && _channelGen[req.channel] == req.gen;
                    }
                    if (!stillCurrent || !req.onDone) {
                        continue;
                    }
                    if (auto* tasks = SKSE::GetTaskInterface()) {
                        tasks->AddTask([this, channel = req.channel, gen = req.gen, shot = std::move(shot), cb = std::move(req.onDone)]() mutable {
                            bool ok = false;
                            {
                                std::scoped_lock lock{ _mutex };
                                ok = _channelGen[channel] == gen;
                            }
                            if (ok) {
                                cb(std::move(shot));
                            }
                        });
                    }
                }
            }

            std::mutex                                     _mutex;
            std::condition_variable_any                    _cv;
            std::deque<ShotRequest>                        _queue;
            std::unordered_map<const void*, std::uint64_t> _channelGen;
            std::jthread                                   _thread;
        };

        ShotWorker& Worker()
        {
            static ShotWorker worker;
            return worker;
        }
    }

    namespace
    {
        // What one way of reading the engine's list tells of a batch of rows.
        struct Batch
        {
            Core::Json    rows;  // the batch with "file" added to the rows told
            std::uint32_t size = 0;
            std::uint32_t told = 0;
            std::uint32_t silent = 0;
            std::string   example;
            std::string   why;  // the row that is not its save, or why the engine's list cannot be had; empty when none
        };

        // The rows of a batch, from row a_from on, against the engine's list read as a_order runs.
        Batch TellAs(const Core::Json& a_rows, std::uint32_t a_from, bool a_saving, double a_total, Order a_order)
        {
            Batch               result{ a_rows };
            const std::uint32_t first = a_saving ? 1 : 0;  // the row for a new save is not a save
            for (std::size_t i = 0; i < result.rows.size(); ++i) {
                auto&      row = result.rows[i];
                const auto at = a_from + static_cast<std::uint32_t>(i);
                if (at < first) {
                    continue;
                }
                if (!row.is_object() || !row.contains("fileNum")) {
                    ++result.silent;  // nothing to know its save by
                    continue;
                }
                char file[kNameRoom];
                EngineName(0, result.size, file);  // the list's size
                const auto index = EngineIndex(at - first, result.size, a_order);
                if (!index || !EngineName(*index, result.size, file)) {
                    result.why = std::format("the engine's list of {} saves has none for row {} {}", result.size, at, Text(row));
                    break;
                }
                // Read the other way, the engine's list must hold the list's saves and no more.
                if (result.size > a_total || (a_order == Order::kReversed && result.size != a_total)) {
                    result.why = std::format("the engine's list has {} saves and the game counts {}", result.size, a_total);
                    break;
                }
                const auto named = FromName(file);
                if (!named) {
                    ++result.silent;
                    continue;
                }
                if (!Fits(*named, row)) {
                    result.why = std::format("row {} {} is not the engine's save {}, '{}'", at, Text(row), *index, file);
                    break;
                }
                row["file"] = { { "name", named->name }, { "level", named->level }, { "played", named->minutes }, { "saved", Local(named->made) } };
                if (result.told++ == 0) {
                    result.example = std::format("; row {} is '{}': {}", at, file, Text(row));
                }
            }
            return result;
        }
    }

    void Tell(Core::Json& a_rows, std::uint32_t a_from, bool a_saving, double a_total)
    {
        const std::scoped_lock lock{ g_orderLock };
        if (a_from == 0) {
            g_apart = false;  // the list anew
            g_order = Order::kUnknown;
        }
        if (g_apart || !a_rows.is_array() || a_rows.empty()) {
            return;
        }
        // Until a row has told which way the engine's list runs, the batch is read both ways: the same way as the
        // list first, then the other. The first way that every row with a file of the game's naming fits is
        // the list's from then on.
        auto result = TellAs(a_rows, a_from, a_saving, a_total, g_order == Order::kUnknown ? Order::kSame : g_order);
        if (g_order == Order::kUnknown) {
            if (result.why.empty() && result.told > 0) {
                g_order = Order::kSame;
            } else if (!result.why.empty()) {
                auto other = TellAs(a_rows, a_from, a_saving, a_total, Order::kReversed);
                if (other.why.empty()) {
                    SKSE::log::debug("[saves] the engine's list runs the other way from the movie's ({})", result.why);
                    result = std::move(other);
                    if (result.told > 0) {
                        g_order = Order::kReversed;
                    }
                }
            }
        }
        if (!result.why.empty()) {
            // Rows told before the one that is wrong are no surer than it: nothing of this batch is told.
            g_apart = true;
            SKSE::log::warn("[saves] {}: nothing is told of the rows from {} on (the engine's list starts with {})", result.why, a_from, Start());
            return;
        }
        a_rows = std::move(result.rows);
        SKSE::log::debug("[saves] rows {} to {}: {} told by the names of their files, {} not (the engine's list has {} saves {}, the game counts {}){}",
            a_from, a_from + a_rows.size() - 1, result.told, result.silent, result.size,
            g_order == Order::kReversed ? "oldest first" : g_order == Order::kSame ? "as the list" : "in an order not yet known", a_total, result.example);
    }

    bool Agrees(std::uint32_t a_row, bool a_saving, const Core::Json& a_detail)
    {
        const std::scoped_lock lock{ g_orderLock };
        const std::uint32_t first = a_saving ? 1 : 0;
        std::uint32_t       size = 0;
        char                file[kNameRoom];
        const auto          name = a_detail.find("name");
        const auto          level = a_detail.find("level");
        const auto          played = a_detail.find("playTime");
        EngineName(0, size, file);  // the list's size
        const auto index = !g_apart && g_order != Order::kUnknown && a_row >= first ? EngineIndex(a_row - first, size, g_order) : std::nullopt;
        const auto named = index && EngineName(*index, size, file) ? FromName(file) : std::nullopt;
        if (!named || name == a_detail.end() || !name->is_string()) {
            SKSE::log::debug("[saves] row {}: nothing to hold against what the game read", a_row);
            return true;
        }
        if (Fits(*named, a_detail) && name->get_ref<const std::string&>() == named->name && level != a_detail.end() && level->is_number() &&
            level->get<double>() == named->level && played != a_detail.end() && played->is_string() &&
            Minutes(played->get_ref<const std::string&>()) == named->minutes) {
            SKSE::log::debug("[saves] row {} agrees: the game read what the name of '{}' says ({}, level {}, {} minutes played)", a_row, file,
                named->name, named->level, named->minutes);
            return true;
        }
        g_apart = true;
        SKSE::log::warn("[saves] row {} DISAGREES: the game read {}, and the name of '{}' says {}, level {}, {} minutes played: nothing more is told of this list",
            a_row, Text(a_detail), file, named->name, named->level, named->minutes);
        return false;
    }

    Core::Json Shot(std::uint32_t a_row, const Core::Json& a_entry, std::uint32_t a_widest)
    {
        const auto place = a_entry.find("text");
        if (place == a_entry.end() || !place->is_string()) {
            SKSE::log::debug("[saves] no screenshot for row {}: it names no place", a_row);
            return nullptr;
        }

        // The day the game shows for the row ("dateString", "MM/DD/YY" on this machine's clock) as Local writes
        // it, to tell apart saves of two characters of one name that are otherwise alike.
        std::string day;
        if (const auto date = a_entry.find("dateString"); date != a_entry.end() && date->is_string()) {
            const std::string_view text = date->get_ref<const std::string&>();
            const auto             first = text.find('/');
            const auto             second = text.find('/', first == std::string_view::npos ? first : first + 1);
            if (second != std::string_view::npos) {
                const auto month = Number(text.substr(0, first));
                const auto dayOf = Number(text.substr(first + 1, second - first - 1));
                const auto year = Number(text.substr(second + 1));
                if (month && dayOf && year) {
                    day = std::format("{:04}-{:02}-{:02}", *year < 100 ? 2000 + *year : *year, *month, *dayOf);
                }
            }
        }

        // The file of the row's save, by what its name tells: one made on the row's day before any other, and
        // the newest among those. Uses the directory mtime-cached index instead of enumerating disk on every row.
        const auto                      directory = CachedDirectory();
        std::filesystem::path           path;
        std::filesystem::file_time_type written{};
        std::uintmax_t                  fileSize = 0;
        std::optional<Named>            found;
        bool                            foundOnDay = false;
        std::uint32_t                   matches = 0;
        {
            const std::scoped_lock lock{ g_cacheLock };
            for (const auto& entry : IndexedSaves(directory)) {
                if (!entry.named || !IsRead(*entry.named, a_entry)) {
                    continue;
                }
                ++matches;
                const bool onDay = !day.empty() && entry.localDay == day;
                if (!found || (onDay && !foundOnDay) || (onDay == foundOnDay && entry.named->made > found->made)) {
                    found = entry.named;
                    foundOnDay = onDay;
                    path = entry.path;
                    written = entry.written;
                    fileSize = entry.size;
                }
            }
        }
        if (!found) {
            SKSE::log::debug("[saves] no screenshot for row {}: no file in '{}' is named for {}", a_row,
                reinterpret_cast<const char*>(directory.u8string().c_str()), Text(a_entry));
            return nullptr;
        }
        const auto  filename = std::string{ reinterpret_cast<const char*>(path.filename().u8string().c_str()) };
        const char* file = filename.c_str();
        if (matches > 1) {
            SKSE::log::debug("[saves] row {}: {} files are named for it; '{}' is taken{}", a_row, matches, file,
                foundOnDay ? ", made on the row's day" : ", the newest");
        }

        const ShotCacheKey cacheKey{ path, written, fileSize, a_widest };
        {
            const std::scoped_lock lock{ g_cacheLock };
            for (auto it = g_shotLru.begin(); it != g_shotLru.end(); ++it) {
                if (it->first == cacheKey) {
                    g_shotLru.splice(g_shotLru.begin(), g_shotLru, it);
                    if (it->second.location != place->get_ref<const std::string&>()) {
                        SKSE::log::warn("[saves] no screenshot for row {}: the row shows {} and the header of '{}' says '{}'", a_row, Text(*place), file,
                            it->second.location);
                        return nullptr;
                    }
                    return { { "row", a_row }, { "src", it->second.src }, { "width", it->second.width }, { "height", it->second.height } };
                }
            }
        }

        // Cache miss: read the save's header and thumbnail pixels, shrink, encode PNG/Base64, and cache in LRU.
        std::ifstream             stream(path, std::ios::binary);
        std::vector<std::uint8_t> bytes;
        const auto                header = Head(stream, bytes);
        if (!header) {
            SKSE::log::warn("[saves] no screenshot for row {}: '{}' in '{}' {}", a_row, file,
                reinterpret_cast<const char*>(directory.u8string().c_str()), bytes.empty() ? "cannot be read" : "does not start as a save does");
            return nullptr;
        }
        if (header->location != place->get_ref<const std::string&>()) {
            SKSE::log::warn("[saves] no screenshot for row {}: the row shows {} and the header of '{}' says '{}'", a_row, Text(*place), file,
                header->location);
            return nullptr;
        }
        if (!Pixels(stream, *header, bytes)) {
            SKSE::log::warn("[saves] no screenshot for row {}: '{}' ends before its {} by {} pixels do", a_row, file, header->width, header->height);
            return nullptr;
        }
        const auto picture = Shrunk(std::span{ bytes }.subspan(header->pixels), header->width, header->height, header->bytes, a_widest);
        const auto png = Png(picture);
        if (png.empty()) {
            SKSE::log::warn("[saves] no screenshot for row {}: {} by {} makes no picture {} wide", a_row, header->width, header->height, a_widest);
            return nullptr;
        }
        auto source = "data:image/png;base64," + Base64(png);
        SKSE::log::debug("[saves] row {} is '{}': its screenshot is {} by {}, sent {} by {} in {} characters (its header: {}, level {}, {}, {} played)",
            a_row, file, header->width, header->height, picture.width, picture.height, source.size(), header->name, header->level, header->race, header->played);
        {
            const std::scoped_lock lock{ g_cacheLock };
            for (auto it = g_shotLru.begin(); it != g_shotLru.end(); ++it) {
                if (it->first == cacheKey) {
                    g_shotLru.erase(it);
                    break;
                }
            }
            if (g_shotLru.size() >= kShotCacheMax) {
                g_shotLru.pop_back();
            }
            g_shotLru.emplace_front(cacheKey, ShotCacheValue{ header->location, source, picture.width, picture.height });
        }
        return { { "row", a_row }, { "src", std::move(source) }, { "width", picture.width }, { "height", picture.height } };
    }

    void ShotAsync(const void* a_channel, std::uint32_t a_row, Core::Json a_entry, std::function<void(Core::Json)> a_onDone, std::uint32_t a_widest)
    {
        (void)CachedDirectory();  // resolve INI path on calling thread before worker runs
        Worker().Submit(a_channel, a_row, std::move(a_entry), std::move(a_onDone), a_widest);
    }

    void CancelShot(const void* a_channel)
    {
        Worker().Cancel(a_channel);
    }

    Core::Json Last(std::uint32_t& a_character, std::uint32_t a_widest, bool* a_hasCharacter)
    {
        a_character = 0;
        if (a_hasCharacter) {
            *a_hasCharacter = false;
        }
        // The newest of the saves' files by when it was written. That this is the save the game's Continue
        // loads is taken from what the game shows there and not from its code: the name of the first save of
        // the engine's own list is logged beside it, for when that list has been filled.
        const auto                      directory = CachedDirectory();
        std::filesystem::path           newest;
        std::filesystem::file_time_type when{};
        std::uintmax_t                  newestSize = 0;
        std::uint32_t                   files = 0;
        {
            const std::scoped_lock lock{ g_cacheLock };
            const auto&            entries = IndexedSaves(directory);
            files = static_cast<std::uint32_t>(entries.size());
            for (const auto& entry : entries) {
                if (newest.empty() || entry.written > when) {
                    newest = entry.path;
                    when = entry.written;
                    newestSize = entry.size;
                }
            }
            if (!newest.empty() && newest == g_lastCache.path && when == g_lastCache.written && newestSize == g_lastCache.size &&
                a_widest == g_lastCache.widest && !g_lastCache.row.is_null()) {
                a_character = g_lastCache.character;
                if (a_hasCharacter) {
                    *a_hasCharacter = g_lastCache.hasCharacter;
                }
                return g_lastCache.row;
            }
        }
        const auto folder = std::string{ reinterpret_cast<const char*>(directory.u8string().c_str()) };
        if (newest.empty()) {
            SKSE::log::debug("[saves] the last save: '{}' has no save", folder);
            return nullptr;
        }
        const auto                file = std::string{ reinterpret_cast<const char*>(newest.filename().u8string().c_str()) };
        std::ifstream             stream(newest, std::ios::binary);
        std::vector<std::uint8_t> bytes;
        const auto                header = Head(stream, bytes);
        if (!header) {
            SKSE::log::warn("[saves] the last save: '{}', the newest of {} in '{}', {}", file, files, folder,
                bytes.empty() ? "cannot be read" : "does not start as a save does");
            return nullptr;
        }
        const auto named = FromName(file);
        Core::Json row = RowOf(*header, named, named ? Local(named->made) : std::string{});
        const bool hasCharacter = named && named->hasCharacter;
        a_character = hasCharacter ? named->character : 0;
        if (a_hasCharacter) {
            *a_hasCharacter = hasCharacter;
        }

        // The race as the game names it. A save's header has the race's editor id.
        if (const auto* race = RE::TESForm::LookupByEditorID<RE::TESRace>(header->race); race && race->GetName() && *race->GetName()) {
            row["raceName"] = race->GetName();
        }

        row["shot"] = nullptr;
        if (Pixels(stream, *header, bytes)) {
            const auto picture = Shrunk(std::span{ bytes }.subspan(header->pixels), header->width, header->height, header->bytes, a_widest);
            if (const auto png = Png(picture); !png.empty()) {
                row["shot"] = { { "src", "data:image/png;base64," + Base64(png) }, { "width", picture.width }, { "height", picture.height } };
            }
        }

        std::uint32_t size = 0;
        char          first[kNameRoom];
        const bool    listed = EngineName(0, size, first);
        SKSE::log::debug("[saves] the last save: '{}', the newest of {} in '{}': {}, level {}, {}, {} played, at '{}', {} (the engine's list has {} saves{})", file,
            files, folder, header->name, header->level, header->race, header->played, header->location,
            row["shot"].is_null() ? "no picture" : "with its picture", size, listed ? std::format(", the first '{}'", first) : std::string{});
        {
            const std::scoped_lock lock{ g_cacheLock };
            g_lastCache = { newest, when, newestSize, a_widest, a_character, hasCharacter, row };
        }
        return row;
    }

    CharacterListSummary CharacterStats()
    {
        CharacterListSummary summary;
        const auto           directory = CachedDirectory();
        std::unordered_map<std::uint32_t, std::size_t> byId;
        const std::scoped_lock lock{ g_cacheLock };
        for (const auto& entry : IndexedSaves(directory)) {
            ++summary.totalSaves;
            if (!entry.named || !entry.named->hasCharacter) {
                continue;
            }
            const auto tick = static_cast<std::int64_t>(entry.written.time_since_epoch().count());
            auto [it, inserted] = byId.emplace(entry.named->character, summary.stats.size());
            if (inserted) {
                summary.stats.push_back(CharacterStat{ entry.named->character, 1, tick, entry.named->made });
            } else {
                auto& stat = summary.stats[it->second];
                ++stat.count;
                if (tick > stat.newestTick || (tick == stat.newestTick && entry.named->made > stat.newestMade)) {
                    stat.newestTick = tick;
                    stat.newestMade = entry.named->made;
                }
            }
        }
        return summary;
    }

    void Invalidate()
    {
        const std::scoped_lock lock{ g_cacheLock };
        g_dirCacheValid = false;
        g_lastCache = {};
        g_shotLru.clear();
    }

    std::optional<Header> HeaderOf(std::string_view a_file)
    {
        if (a_file.empty() || a_file.find_first_of("/\\:") != std::string_view::npos) {
            return std::nullopt;
        }
        std::string name{ a_file };
        if (!name.ends_with(".ess")) {
            name += ".ess";
        }
        // The game's name for its file is in the system's code page, not UTF-8, as a narrow path is read.
        try {
            const auto                path = Directory() / std::filesystem::path{ name };
            std::ifstream             stream(path, std::ios::binary);
            std::vector<std::uint8_t> bytes;
            return stream ? Head(stream, bytes) : std::nullopt;
        } catch (...) {
            return std::nullopt;
        }
    }
}
