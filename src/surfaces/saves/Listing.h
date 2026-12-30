#pragma once

#include "core/Settings.h"
#include "core/Takeover.h"

// The list of saves of a menu of the game's that Lodestar shadows: the Journal's system tab and the main menu
// have the same panel of saves in their movies (SaveLoadPanel), filled by the same code of the game's and
// asked for by the same callbacks.
//
// The game fills a list of the movie's own, a batch at a time, and tells the movie after each batch
// (onSaveLoadBatchComplete). The numbers the game takes for a save are rows of that list as the movie leaves
// it, so the game is had to fill the movie's list and the page is sent that list row for row: a row of the
// page is the row of the movie's list, and its number is what the movie would send.
namespace Lodestar::Saves
{
    // What a list needs of the menu it is in. Game thread.
    class Menu
    {
    public:
        // The menu, for the game's callbacks (PlaySound and the list's own).
        [[nodiscard]] virtual Core::Shadow& Shadow() = 0;

        // The movie's panel of saves. False when it is not where the menu looks.
        [[nodiscard]] virtual bool Panel(RE::GFxValue& a_panel) = 0;

        // To the page, now.
        virtual void Say(Core::Json a_message) = 0;

        // The list is no longer what the game counts by: the game's own menu takes it from here.
        virtual void HandBack(std::string_view a_why) = 0;

    protected:
        ~Menu() = default;
    };

    // One menu's list as its page has it. Make it a static of the menu's surface. Everything on the game
    // thread, but for what the game tells the movie (the On... functions), which come on the thread the game
    // calls the movie on.
    //
    // The page is sent (through Menu::Say):
    //   { "saves": { "saving", "characters", "from", "rows", "processed", "total" } }  the rows from "from" on
    //   { "detail": { "row", ... }, "shot", "fileless" }   what the game read of a save, and its picture
    //   { "mayLoad": <row> }   the game says the save may be loaded
    //   { "idle": true }       what the page waits for will not come
    class Listing
    {
    public:
        // a_tag starts the list's lines in the log: "[journal] system".
        Listing(Menu& a_menu, std::string_view a_tag) :
            _menu(a_menu), _tag(a_tag)
        {}

        // What the game tells the movie, after the movie's own function has run or in its place.
        void OnBatch(const RE::GFxFunctionHandler::Params& a_params);  // onSaveLoadBatchComplete
        void OnCharacters();                                           // onFillCharacterListComplete
        void OnMayLoad();                                              // ConfirmOKToLoad
        void OnCancelled();                                            // the game backed out of a load or a save
        void OnRead();                                                 // ScreenshotReady

        // The page is about to have the game fill the movie's list, to save in or to load from: the movie is
        // told which, and the list starts anew. What comes back is what the game's callbacks that fill the list
        // take last: the movie's list and the size of a batch. Nothing, with the reason logged, when the
        // movie's list is not where the menu looks.
        [[nodiscard]] std::optional<std::array<RE::GFxValue, 2>> Open(bool a_saving);

        // "characters": the characters there are saves of, in place of the saves.
        void Characters();

        // "character|<row>": that character's saves; with no row, every character's.
        void Character(std::optional<std::uint32_t> a_row);

        // The characters have come, and the page is to get one character's saves in place of them: those of
        // the character with this id are asked for. False when the list has no such character.
        bool Pick(std::uint32_t a_id);

        // The characters have come, and the page is to get every character's saves in place of them.
        bool PickAll();

        // Returns a plain JSON snapshot of the movie's current entryList rows without mutating listing state.
        [[nodiscard]] Core::Json SnapshotRows();

        // "detail|<row>": what the game knows of that save beyond its name.
        void Detail(std::uint32_t a_row);

        // "stop": the page left the list.
        void Stop();

        // "save|<row>": SaveGame. False when there is no such row to save in, and the page has been told.
        bool Save(std::uint32_t a_row);

        // "ask|<row>": may that save be loaded.
        void AskLoad(std::uint32_t a_row);

        // "load|<row>": true when the game has said that save may be loaded: the menu is to call LoadGame with
        // the row, as its movie does. When not, the page has been told.
        bool Load(std::uint32_t a_row);

        // "noload": the save that was asked about is forgotten.
        void Forget();

        // "delete|<row>": DeleteSave, and the page gets the whole list again. How many rows the list has left,
        // or nothing when no save was deleted.
        std::optional<std::uint32_t> Delete(std::uint32_t a_row);

        // "list": the whole list again, for a page that was away.
        void Again();

        // The list is closed and all of it forgotten.
        void Reset()
        {
            const std::scoped_lock lock{ _listLock };
            _list = {};
        }

        // The row the game is being asked about, and the one it said may be loaded, or -1.
        [[nodiscard]] std::int32_t Asked() const
        {
            const std::scoped_lock lock{ _listLock };
            return _list.asked;
        }
        [[nodiscard]] std::int32_t MayLoad() const
        {
            const std::scoped_lock lock{ _listLock };
            return _list.mayLoad;
        }

    private:
        enum class Holds
        {
            kNothing,  // the game has yet to answer
            kSaves,
            kCharacters,
        };

        struct List
        {
            bool          open = false;    // the page is in the list
            bool          saving = false;  // it was asked for to save in: its first row is the new save
            Holds         holds = Holds::kNothing;
            std::uint32_t sent = 0;       // the rows of it the page has
            std::string   first;          // the text of the first of those rows
            std::string   last;           // and of the last
            double        processed = 0;  // the saves the game has read so far
            double        total = 0;      // the saves there are to read
            std::int32_t  asked = -1;     // the row the game was asked whether it may load (IsOKtoLoad)
            std::int32_t  mayLoad = -1;   // the row the game said it may (ConfirmOKToLoad)
            std::int32_t  detail = -1;    // the row the game was last asked to read the save of (PrepSaveGameScreenshot)
            bool          retryAllWithMaxId = false;  // retry All Characters with 0xFFFFFFFF if undefined id returned 0 saves
        };

        struct Panel;

        bool Find(Panel& a_panel);
        bool Has(bool a_saving, std::uint32_t a_row, Panel& a_panel);
        void Rows(Holds a_holds, bool a_whole);
        void Send(Core::Json a_message);
        void Refuse(std::string_view a_why);
        void Sound(const char* a_sound);

        Menu&                        _menu;
        std::string_view             _tag;
        mutable std::recursive_mutex _listLock;
        List                         _list;
    };
}
