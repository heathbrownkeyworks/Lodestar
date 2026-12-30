#include "surfaces/saves/Listing.h"

#include "core/GfxJson.h"
#include "surfaces/saves/Saves.h"

namespace Lodestar::Saves
{
    namespace
    {
        // The text of the row the movie puts first in a list to save in.
        constexpr std::string_view kNewSave = "$[NEW SAVE]";

        // Set around Rows() during Listing::Delete so "idle": true lands in the exact same message as the
        // refreshed rows (never unlocking the UI before the updated indices arrive).
        thread_local bool g_attachIdleToRows = false;

        std::string Text(const Core::Json& a_json)
        {
            return a_json.dump(-1, ' ', false, Core::Json::error_handler_t::replace);
        }

        Core::Json Row(const RE::GFxValue& a_entry)
        {
            Core::Json row = Core::Plain(a_entry);
            if (const auto text = row.find("text"); text != row.end() && text->is_string() && text->get_ref<const std::string&>() == kNewSave) {
                row["isNew"] = true;
            }
            return row;
        }
    }

    // The movie's panel of saves: its list's entries, which the game fills, and how many the movie has the
    // game fill at a time.
    struct Listing::Panel
    {
        RE::GFxValue panel;
        RE::GFxValue entries;
        RE::GFxValue batch;

        [[nodiscard]] std::uint32_t Size() const { return entries.GetArraySize(); }

        [[nodiscard]] std::string Text(std::uint32_t a_row) const
        {
            RE::GFxValue entry;
            RE::GFxValue text;
            return a_row < Size() && entries.GetElement(a_row, &entry) && entry.IsObject() && entry.GetMember("text", &text) && text.IsString() ?
                       std::string{ text.GetString() } :
                       std::string{};
        }

        // Finds the movie's own "All Characters" ($ShowAllSave) row so PickAll forwards the engine's exact id/flags.
        [[nodiscard]] std::optional<std::uint32_t> FindShowAllRow() const
        {
            for (std::uint32_t row = 0; row < Size(); ++row) {
                RE::GFxValue entry;
                if (!entries.GetElement(row, &entry) || !entry.IsObject()) {
                    continue;
                }
                RE::GFxValue text;
                if (entry.GetMember("text", &text) && text.IsString() && std::string_view{ text.GetString() } == "$ShowAllSave") {
                    return row;
                }
                RE::GFxValue id;
                entry.GetMember("id", &id);
                if (id.IsUndefined() || (id.IsNumber() && id.GetNumber() == 4294967295.0)) {
                    return row;
                }
            }
            return std::nullopt;
        }
    };

    bool Listing::Find(Panel& a_panel)
    {
        RE::GFxValue list;
        return _menu.Panel(a_panel.panel) && a_panel.panel.IsObject() && a_panel.panel.GetMember("List_mc", &list) && list.IsObject() &&
               list.GetMember("entryList", &a_panel.entries) && a_panel.entries.IsArray() && a_panel.panel.GetMember("iBatchSize", &a_panel.batch) &&
               a_panel.batch.IsNumber() && a_panel.batch.GetNumber() > 0.0;
    }

    // To the page, once the game is done calling the movie.
    void Listing::Send(Core::Json a_message)
    {
        SKSE::GetTaskInterface()->AddTask([this, message = std::move(a_message)] { _menu.Say(message); });
    }

    // The page asked for what cannot be done: it stops waiting.
    void Listing::Refuse(std::string_view a_why)
    {
        SKSE::log::debug("{}: not done: {}", _tag, a_why);
        _menu.Say({ { "idle", true } });
    }

    void Listing::Sound(const char* a_sound)
    {
        const RE::GFxValue sound[]{ RE::GFxValue{ a_sound } };
        _menu.Shadow().Call("PlaySound", sound);
    }

    // The page gets the rows of the movie's list it has not got yet: { "saves": { "saving", "characters",
    // "from", "rows", "processed", "total" } }, the rows from row "from" on. All of them when a_whole, or
    // when the list no longer starts with the rows the page has.
    void Listing::Rows(Holds a_holds, bool a_whole)
    {
        const bool             attachIdle = std::exchange(g_attachIdleToRows, false);
        const std::scoped_lock lock{ _listLock };
        Panel                  panel;
        if (!Find(panel)) {
            SKSE::log::warn("{}: the movie's list of saves is not where Lodestar looks", _tag);
            if (attachIdle) {
                Send({ { "idle", true } });
            }
            return;
        }
        auto&      listing = _list;
        const auto size = panel.Size();
        if (a_whole || listing.holds != a_holds || listing.sent == 0 || listing.sent > size || panel.Text(0) != listing.first ||
            panel.Text(listing.sent - 1) != listing.last) {
            listing.sent = 0;
        }
        const auto from = listing.sent;
        Core::Json rows = Core::Json::array();
        for (auto i = from; i < size; ++i) {
            RE::GFxValue entry;
            panel.entries.GetElement(i, &entry);
            rows.push_back(Row(entry));
        }
        if (a_holds == Holds::kSaves) {
            // What the names of the saves' files tell of the rows: the character and level of every one.
            Tell(rows, from, listing.saving, listing.total);
        }
        listing.holds = a_holds;
        listing.sent = size;
        listing.first = panel.Text(0);
        listing.last = size ? panel.Text(size - 1) : std::string{};
        SKSE::log::debug("{}: the movie's list has {} {} (the game has read {} of {}): rows {} on go to the page{}", _tag, size,
            a_holds == Holds::kCharacters ? "characters" : listing.saving ? "rows to save in" : "saves", listing.processed, listing.total, from,
            from == 0 && !rows.empty() ? "; the first is " + Text(rows.front()) + ", the last " + Text(rows.back()) : std::string{});
        Core::Json message{ { "saves",
            { { "saving", listing.saving },
                { "characters", a_holds == Holds::kCharacters },
                { "from", from },
                { "rows", std::move(rows) },
                { "processed", listing.processed },
                { "total", listing.total } } } };
        if (attachIdle) {
            message["idle"] = true;
        }
        Send(std::move(message));
    }

    // (is this the list's first batch, the saves read so far, the saves there are)
    void Listing::OnBatch(const RE::GFxFunctionHandler::Params& a_params)
    {
        const std::scoped_lock lock{ _listLock };
        auto&                  listing = _list;
        if (!listing.open) {
            return;
        }
        const bool first = a_params.argCount > 0 && a_params.args[0].IsBool() && a_params.args[0].GetBool();
        listing.processed = a_params.argCount > 1 && a_params.args[1].IsNumber() ? a_params.args[1].GetNumber() : 0.0;
        listing.total = a_params.argCount > 2 && a_params.args[2].IsNumber() ? a_params.args[2].GetNumber() : 0.0;
        Panel panel;
        if (first && Find(panel) && (panel.Text(0) == kNewSave) != listing.saving) {
            // The page's rows would not be the rows the game counts.
            SKSE::log::warn("{}: the movie's list {} with the row for a new save, and it was asked for to {}", _tag,
                listing.saving ? "does not start" : "starts", listing.saving ? "save in" : "load from");
            SKSE::GetTaskInterface()->AddTask([this] { _menu.HandBack("the list of saves is not as expected"); });
            return;
        }
        if (first && !listing.saving && listing.total == 0.0 && listing.retryAllWithMaxId) {
            listing.retryAllWithMaxId = false;
            if (Saves::CharacterStats().totalSaves > 0) {
                const RE::GFxValue which[]{ RE::GFxValue{ 4294967295.0 }, RE::GFxValue{ 4294967295.0 }, RE::GFxValue{ false }, panel.entries, panel.batch };
                SKSE::log::info("{}: CharacterSelected(undefined, 0xFFFFFFFF) returned 0 saves with saves on disk; retrying with id 0xFFFFFFFF (ISS-0097)", _tag);
                _menu.Shadow().Call("CharacterSelected", which);
                return;
            }
        }
        if (first && !listing.saving && listing.total == 0.0 && listing.holds == Holds::kCharacters) {
            return;  // no saves for this character: the movie asked for the characters, and they have come
        }
        Rows(Holds::kSaves, first);
    }

    void Listing::OnCharacters()
    {
        const std::scoped_lock lock{ _listLock };
        if (_list.open) {
            _list.processed = 0.0;
            _list.total = 0.0;
            Rows(Holds::kCharacters, true);
        }
    }

    void Listing::OnMayLoad()
    {
        const std::scoped_lock lock{ _listLock };
        if (_list.open && _list.asked >= 0) {
            _list.mayLoad = std::exchange(_list.asked, -1);
            Send({ { "mayLoad", _list.mayLoad } });
        }
    }

    void Listing::OnCancelled()
    {
        const std::scoped_lock lock{ _listLock };
        _list.asked = -1;
        _list.mayLoad = -1;
        Send({ { "idle", true } });
    }

    // The game has read a save the page asked about and written what it found to its entry: the character, the
    // level, the time played, the date. The page gets the entry of the row it asked about last,
    // { "detail": { "row", ... } }, and tells whether it is the one the game has read by what is in it.
    void Listing::OnRead()
    {
        const std::scoped_lock lock{ _listLock };
        auto&                  listing = _list;
        Panel                  panel;
        RE::GFxValue           entry;
        const auto             row = listing.detail;
        if (listing.open && listing.holds == Holds::kSaves && row >= 0 && Find(panel) && static_cast<std::uint32_t>(row) < panel.Size() &&
            panel.entries.GetElement(static_cast<std::uint32_t>(row), &entry) && entry.IsObject()) {
            Core::Json detail = Row(entry);
            detail["row"] = row;
            SKSE::log::debug("{}: the game has read a save; row {} is now {}", _tag, row, Text(detail));
            // The same row by its save's file: whether the file's name told the page what the game has now
            // read ("fileless" when not), and the save's screenshot ("shot", or null) decoded asynchronously on
            // the background thumbnail worker so disk I/O and PNG encoding never stall the game thread.
            const auto at = static_cast<std::uint32_t>(row);
            const bool agrees = Agrees(at, listing.saving, detail);
            ShotAsync(this, at, detail, [this, detail, agrees](Core::Json a_shot) mutable {
                bool stillOpen = false;
                {
                    const std::scoped_lock guard{ _listLock };
                    stillOpen = _list.open && _list.holds == Holds::kSaves;
                }
                if (stillOpen) {
                    _menu.Say({ { "detail", std::move(detail) }, { "shot", std::move(a_shot) }, { "fileless", !agrees } });
                }
            });
        }
    }

    std::optional<std::array<RE::GFxValue, 2>> Listing::Open(bool a_saving)
    {
        const std::scoped_lock lock{ _listLock };
        Panel                  panel;
        RE::GFxValue           set;
        // The movie puts the row for a new save first when this says so, and takes it away when not.
        if (!Find(panel) || !panel.panel.SetMember("bSaving", RE::GFxValue{ a_saving }) || !panel.panel.GetMember("bSaving", &set) || !set.IsBool() ||
            set.GetBool() != a_saving) {
            SKSE::log::warn("{}: the movie's list of saves is not where Lodestar looks", _tag);
            return std::nullopt;
        }
        CancelShot(this);
        _list = {};
        _list.open = true;
        _list.saving = a_saving;
        return std::array{ panel.entries, panel.batch };
    }

    // As the movie asks for them from a list to load from.
    void Listing::Characters()
    {
        const std::scoped_lock lock{ _listLock };
        Panel                  panel;
        if (!_list.open || _list.saving || !Find(panel)) {
            Refuse("no list to load from is open");
            return;
        }
        CancelShot(this);
        if (_list.processed < _list.total) {
            SKSE::log::debug("{}: ForceStopSaveListLoading() before PopulateCharacterList at {} of {}", _tag, _list.processed, _list.total);
            _menu.Shadow().Call("ForceStopSaveListLoading");
        }
        _list.holds = Holds::kNothing;
        _list.asked = -1;
        _list.mayLoad = -1;
        _list.retryAllWithMaxId = false;
        const RE::GFxValue list[]{ panel.entries, panel.batch };
        SKSE::log::debug("{}: PopulateCharacterList(the movie's list, {})", _tag, panel.batch.GetNumber());
        _menu.Shadow().Call("PopulateCharacterList", list);
    }

    // As the movie asks for them: the character's id and flags as the game gave them, is the list to save in,
    // the list, the batch. Every character's saves are asked for as the movie does for an entry with no id: no
    // id, and every flag.
    void Listing::Character(std::optional<std::uint32_t> a_row)
    {
        const std::scoped_lock lock{ _listLock };
        Panel                  panel;
        RE::GFxValue           entry;
        if (!_list.open || _list.holds != Holds::kCharacters || !Find(panel) ||
            (a_row && (*a_row >= panel.Size() || !panel.entries.GetElement(*a_row, &entry) || !entry.IsObject()))) {
            Refuse("no such character in the list");
            return;
        }
        RE::GFxValue id;
        RE::GFxValue flags;
        if (a_row) {
            entry.GetMember("id", &id);
            entry.GetMember("flags", &flags);
        }
        if (id.IsUndefined()) {
            flags = 4294967295.0;
        } else if (flags.IsUndefined()) {
            flags = 0.0;
        }
        CancelShot(this);
        _list.holds = Holds::kNothing;
        if (a_row) {
            _list.retryAllWithMaxId = false;
        }
        const RE::GFxValue which[]{ id, flags, RE::GFxValue{ _list.saving }, panel.entries, panel.batch };
        SKSE::log::debug("{}: CharacterSelected({}, {}, {}, the movie's list, {}) for {}", _tag, id.IsNumber() ? id.GetNumber() : -1.0,
            flags.IsNumber() ? flags.GetNumber() : -1.0, _list.saving, panel.batch.GetNumber(),
            a_row ? std::format("row {} '{}'", *a_row, panel.Text(*a_row)) : std::string{ "every character" });
        _menu.Shadow().Call("CharacterSelected", which);
    }

    bool Listing::Pick(std::uint32_t a_id)
    {
        const std::scoped_lock lock{ _listLock };
        Panel                  panel;
        if (!_list.open || !Find(panel)) {
            return false;
        }
        for (std::uint32_t row = 0; row < panel.Size(); ++row) {
            RE::GFxValue entry;
            RE::GFxValue id;
            if (panel.entries.GetElement(row, &entry) && entry.IsObject() && entry.GetMember("id", &id) && id.IsNumber() &&
                id.GetNumber() == static_cast<double>(a_id)) {
                _list.holds = Holds::kCharacters;
                Character(row);
                return true;
            }
        }
        return false;
    }

    bool Listing::PickAll()
    {
        const std::scoped_lock lock{ _listLock };
        Panel                  panel;
        if (!_list.open || !Find(panel)) {
            return false;
        }
        _list.holds = Holds::kCharacters;
        if (const auto showAllRow = panel.FindShowAllRow()) {
            _list.retryAllWithMaxId = false;
            SKSE::log::debug("{}: PickAll using movie's $ShowAllSave row {}", _tag, *showAllRow);
            Character(*showAllRow);
            return true;
        }
        _list.retryAllWithMaxId = true;
        Character(std::nullopt);
        return true;
    }

    Core::Json Listing::SnapshotRows()
    {
        const std::scoped_lock lock{ _listLock };
        Panel                  panel;
        Core::Json             rows = Core::Json::array();
        if (!Find(panel)) {
            return rows;
        }
        const auto size = panel.Size();
        for (std::uint32_t i = 0; i < size; ++i) {
            RE::GFxValue entry;
            if (panel.entries.GetElement(i, &entry)) {
                rows.push_back(Row(entry));
            }
        }
        return rows;
    }

    // The game reads the save when the movie asks for its screenshot (PrepSaveGameScreenshot: the save's
    // number among the saves, the entry to write to), as the movie does for the save the selection rests on,
    // and answers ScreenshotReady (OnRead).
    void Listing::Detail(std::uint32_t a_row)
    {
        const std::scoped_lock lock{ _listLock };
        Panel                  panel;
        RE::GFxValue           entry;
        const auto             first = _list.saving ? 1u : 0u;  // the row for a new save is not a save
        if (!_list.open || _list.holds != Holds::kSaves || !Find(panel) || a_row < first || a_row >= panel.Size() ||
            !panel.entries.GetElement(a_row, &entry) || !entry.IsObject()) {
            return;
        }
        _list.detail = static_cast<std::int32_t>(a_row);
        const RE::GFxValue which[]{ RE::GFxValue{ static_cast<double>(a_row - first) }, entry };
        SKSE::log::debug("{}: PrepSaveGameScreenshot({}, the entry) for row {} '{}'", _tag, a_row - first, a_row, panel.Text(a_row));
        _menu.Shadow().Call("PrepSaveGameScreenshot", which);
    }

    // The game stops reading saves if it still is, as the movie has it.
    void Listing::Stop()
    {
        const std::scoped_lock lock{ _listLock };
        CancelShot(this);
        if (_list.open && _list.processed < _list.total) {
            SKSE::log::debug("{}: ForceStopSaveListLoading() at {} of {}", _tag, _list.processed, _list.total);
            _menu.Shadow().Call("ForceStopSaveListLoading");
        }
        _list = {};
    }

    // The row of the list of saves the page names, when the list is one of saves to save in or to load from as
    // a_saving says and has such a row.
    bool Listing::Has(bool a_saving, std::uint32_t a_row, Panel& a_panel)
    {
        const std::scoped_lock lock{ _listLock };
        return _list.open && _list.saving == a_saving && _list.holds == Holds::kSaves && Find(a_panel) && a_row < a_panel.Size() &&
               (a_panel.Text(0) == kNewSave) == a_saving;
    }

    // The player chose the new save's row, or said yes to saving over another. Keeps _list intact until the
    // caller completes and closes the menu (so OnSaveDataEventSaveCANCEL returns to a working save list).
    bool Listing::Save(std::uint32_t a_row)
    {
        const std::scoped_lock lock{ _listLock };
        Panel                  panel;
        if (!Has(true, a_row, panel)) {
            Refuse("no such row to save in");
            return false;
        }
        SKSE::log::debug("{}: SaveGame({}) for row '{}'", _tag, a_row, panel.Text(a_row));
        Saves::Invalidate();
        Sound("UIMenuOK");
        const RE::GFxValue which[]{ RE::GFxValue{ static_cast<double>(a_row) } };
        if (!_menu.Shadow().Call("SaveGame", which)) {
            Refuse("the menu had closed");
            return false;
        }
        return true;
    }

    // The player chose a save to load. The game is asked whether it may (IsOKtoLoad) and answers
    // ConfirmOKToLoad, at once or after a message of its own; only then does the page ask the player.
    void Listing::AskLoad(std::uint32_t a_row)
    {
        const std::scoped_lock lock{ _listLock };
        Panel                  panel;
        if (!Has(false, a_row, panel)) {
            Refuse("no such save to load");
            return;
        }
        _list.asked = static_cast<std::int32_t>(a_row);
        _list.mayLoad = -1;
        SKSE::log::debug("{}: IsOKtoLoad({}) for row '{}'", _tag, a_row, panel.Text(a_row));
        const RE::GFxValue which[]{ RE::GFxValue{ static_cast<double>(a_row) } };
        _menu.Shadow().Call("IsOKtoLoad", which);
    }

    // The player said yes to loading the save the game said may be loaded.
    bool Listing::Load(std::uint32_t a_row)
    {
        const std::scoped_lock lock{ _listLock };
        Panel                  panel;
        if (!Has(false, a_row, panel) || _list.mayLoad != static_cast<std::int32_t>(a_row)) {
            Refuse("the game has not said this save may be loaded");
            return false;
        }
        SKSE::log::debug("{}: LoadGame({}) for row '{}'", _tag, a_row, panel.Text(a_row));
        _list.mayLoad = -1;
        Sound("UIMenuOK");
        return true;
    }

    void Listing::Forget()
    {
        const std::scoped_lock lock{ _listLock };
        _list.asked = -1;
        _list.mayLoad = -1;
    }

    // The player said yes to deleting that save. DeleteSave with the save's number among the saves, as the
    // movie calls it. The game says nothing back: the movie takes the row out of its list itself, and here the
    // list does, so that the rows stay the rows the game counts.
    std::optional<std::uint32_t> Listing::Delete(std::uint32_t a_row)
    {
        const std::scoped_lock lock{ _listLock };
        if (_list.open && _list.processed < _list.total) {
            Refuse("the list of saves is still loading");
            return std::nullopt;
        }
        Panel                  panel;
        const auto             first = _list.saving ? 1u : 0u;  // the row for a new save is not a save
        if (!Has(_list.saving, a_row, panel) || a_row < first) {
            Refuse("no such save to delete");
            return std::nullopt;
        }
        CancelShot(this);
        SKSE::log::debug("{}: DeleteSave({}) for row {} '{}'", _tag, a_row - first, a_row, panel.Text(a_row));
        const RE::GFxValue which[]{ RE::GFxValue{ static_cast<double>(a_row - first) } };
        _menu.Shadow().Call("DeleteSave", which);
        Saves::Invalidate();
        if (!panel.entries.RemoveElement(a_row)) {
            SKSE::log::warn("{}: the deleted save's row could not be taken out of the movie's list", _tag);
            _menu.HandBack("the list of saves is no longer the game's");
            return std::nullopt;
        }
        _list.asked = -1;
        _list.mayLoad = -1;
        _list.detail = -1;
        if (_list.total > 0.0) {
            _list.total -= 1.0;
        }
        if (_list.processed > _list.total) {
            _list.processed = _list.total;
        }
        g_attachIdleToRows = true;
        Rows(Holds::kSaves, true);
        return panel.Size() - first;
    }

    void Listing::Again()
    {
        const std::scoped_lock lock{ _listLock };
        if (_list.open && _list.holds != Holds::kNothing) {
            Rows(_list.holds, true);
        }
    }
}
