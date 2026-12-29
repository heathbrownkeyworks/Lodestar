#pragma once

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <nlohmann/json.hpp>

// UIExtensions' list, text entry and wheel menus as a mod's script fills them (docs/design/07-uiextensions.md):
// what Lodestar's stand-ins for the movie's functions write into, what goes to the page (docs/contracts/uiext.md),
// and the mod events the movie would have sent for the player's answer.
//
// No game headers, so it is unit tested (tests/UiExtTests.cpp). Not thread safe: the owner locks.
namespace Lodestar::UiExt
{
    using Json = nlohmann::json;

    enum class Kind
    {
        kNone,
        kList,       // listmenu.swf, _root.listMenu
        kText,       // textentrymenu.swf, _root.textEntry
        kWheel,      // wheelmenu.swf, _root.WheelPhase.WheelBase
        // The Papyrus mods' movies (docs/design/13-custom-menus.md)
        kUiLibList,  // uilib/uilib_1_listmenu.swf, _root.listDialog: the page's list
        kUiLibText,  // uilib/uilib_1_textinputmenu.swf, _root.textInputDialog: the page's text entry
        kSquad,      // mfc_menu.swf, _root.QuickFollowerMenu_mc
        kItems,      // quickitemmenu.swf, _root.MenuHolder.Menu_mc
        kTraits,     // b612_traitsmenut.swf, _root.Traits_mc
        kHomeowner,  // homeowner.swf, _root.Menu_mc
        kMortgage,   // HomeownerPapers.swf, _root.Menu_mc
        kAltStart    // AlternatePerspectiveMenu.swf, _root.main
    };

    // The menu a movie file draws, from its file name ("Interface/listmenu.swf"); kNone for any other movie.
    [[nodiscard]] Kind KindOfFile(std::string_view a_url);

    // The page's name for a menu: "list", "text", "wheel", "squad", "items", "traits", "homeowner" or "mortgage".
    [[nodiscard]] std::string_view NameOf(Kind a_kind);

    [[nodiscard]] constexpr bool IsList(Kind a_kind) { return a_kind == Kind::kList || a_kind == Kind::kUiLibList; }
    [[nodiscard]] constexpr bool IsText(Kind a_kind) { return a_kind == Kind::kText || a_kind == Kind::kUiLibText; }

    // A form id as a movie passes one to skse.SendModEvent: a number, which can be negative for a form above
    // 0x7FFFFFFF (Papyrus' GetFormID is signed). 0 for none.
    [[nodiscard]] std::uint32_t FormIdOf(double a_number);
    [[nodiscard]] std::uint32_t FormIdOf(std::string_view a_decimal);

    // One list entry as the mod wrote it.
    struct Entry
    {
        std::string text;
        int         parent = -1;
        int         id = -1;
        std::string idText;  // the id as written: the movie sends it back as it has it
        int         callback = -1;
    };

    // "text;;parent;;id;;callback;;hasChildren", as UIListMenu writes each entry. Nullopt when the text is empty:
    // the movie left such entries out. A number that cannot be read is taken as 0, as for a field that is missing.
    [[nodiscard]] std::optional<Entry> ParseEntry(std::string_view a_line);

    // A place on the wheel. The colours are 0xRRGGBB.
    struct Option
    {
        std::string text;
        std::string label;
        std::string icon;
        int         iconColor = 0xFFFFFF;
        int         textColor = 0xFFFFFF;
        bool        enabled = true;  // a place is enabled in the movie until the mod says otherwise
    };

    inline constexpr std::size_t kPlaces = 8;

    // Turns a "$" key into the player's language. Called only with text that starts with "$".
    using Translate = std::function<std::string(const std::string&)>;

    // One follower of Swiftly Order Squad's menu.
    struct Follower
    {
        std::string name;
        std::string id;  // the form id as the mod wrote it, in decimal
        bool        enabled = true;
    };

    // One entry of Streamlined Fishing's quick list.
    struct Item
    {
        std::string text;
        std::string mod;    // the plugin the form is in
        int         id = 0;  // the form's local id
        int         equip = 0;  // 0 none, 1 worn, 2 left, 3 right, 4 both hands
    };

    // One trait of B612's pick.
    struct Trait
    {
        std::string title;
        std::string description;
        std::string image;  // as the mod gave it, under the game's Interface folder
    };

    // One house of Biggie Traits' homeowner screen.
    struct House
    {
        int price = 0;
        int weekly = 0;
    };

    // One selectable start choice in Alternate Perspective (a leaf origin or a sub-option under a category).
    struct StartOption
    {
        std::string   text;
        std::string   description;
        std::string   mod;         // plugin filename (e.g. "AlternatePerspective.esp")
        std::uint32_t id = 0;      // local FormID; 0 with isRandom means pick a sibling randomly
        bool          isRandom = false;
    };

    // One top-level entry in Alternate Perspective's start menu.
    struct StartCategory
    {
        std::string              text;
        std::string              description;
        std::string              mod;
        std::uint32_t            id = 0;
        bool                     isNone = false;
        bool                     isRandom = false;
        std::vector<StartOption> suboptions;
    };

    // True when a plugin filename is loaded in the active load order.
    using ModLoaded = std::function<bool(std::string_view)>;

    // The commands of Swiftly Order Squad's menu, as the movie sends them.
    [[nodiscard]] bool IsSquadCommand(std::string_view a_command);

    struct Answer;

    // What the movie would have been told, kept as the mod sends it.
    class Menu
    {
    public:
        // Starts over for a menu of a_kind that has just opened.
        void Reset(Kind a_kind);

        [[nodiscard]] Kind GetKind() const { return _kind; }

        // ---- The list ----

        // LM_AddTreeEntries: any number of entries per call, and any number of calls.
        void AddEntries(const std::vector<std::string>& a_lines);
        // Appends a pre-parsed entry (e.g. harvested from _root.listMenu._linearChildren after late attach).
        void AddParsedEntry(Entry a_entry)
        {
            if (!a_entry.text.empty()) {
                _entries.push_back(std::move(a_entry));
            }
        }
        void SetSort(bool a_sort) { _sort = a_sort; }

        [[nodiscard]] const std::vector<Entry>& Entries() const { return _entries; }

        // The entry at a_place has an entry whose parent is its id: choosing it opens them, as the movie did,
        // whatever the mod said with hasChildren.
        [[nodiscard]] bool HasChildren(std::size_t a_place) const;

        // ---- The text entry ----

        // setTextEntryMenuText.
        void SetText(std::string a_text) { _text = std::move(a_text); }

        // ---- The wheel ----

        enum class Strings
        {
            kText,
            kLabel,
            kIcon
        };

        // setWheelOptions, setWheelOptionLabels, setWheelOptionIcons: one value for each place from place 0. As
        // the movie did, a value's last space is dropped.
        void SetWheelStrings(Strings a_which, const std::vector<std::string>& a_values);

        // setWheelOptionIconColors (a_icon) and setWheelOptionTextColors.
        void SetWheelColors(bool a_icon, const std::vector<int>& a_values);

        // setWheelOptionsEnabled: a place whose value is below 1 cannot be chosen.
        void SetWheelEnabled(const std::vector<double>& a_values);

        // setWheelSelection: the place to highlight first.
        void SetWheelSelection(int a_place) { _selected = a_place; }

        // setWheelForm, as the page gets it: { "name", "actors" }, or null.
        void SetWheelForm(Json a_form) { _form = std::move(a_form); }

        [[nodiscard]] const std::array<Option, kPlaces>& Options() const { return _options; }

        // A place the player may choose.
        [[nodiscard]] bool Enabled(int a_place) const;

        // ---- UILib 1 ----

        // initListData: one string per option; the first empty one, or "None" in any case, ends the list.
        void SetUiLibOptions(const std::vector<std::string>& a_options);

        // initListParams: the title, the place that starts chosen, and the default entry's place.
        void SetUiLibParams(std::string a_title, int a_start, int a_default);

        // initData of the text entry: the title and the text it starts with.
        void SetUiLibText(std::string a_title, std::string a_text);

        // ---- Swiftly Order Squad ----

        // getFollowersFromString(every follower, the ones switched off): "Name,FormID,Name,FormID,...", split on
        // every comma as the movie did. A name left without an id, or an empty name, is left out.
        void SetFollowers(std::string_view a_all, std::string_view a_off);

        [[nodiscard]] const std::vector<Follower>& Followers() const { return _followers; }

        // ---- Streamlined Fishing ----

        // PushEntry(text, local form id, mod name, equip state).
        void AddItem(std::string a_text, double a_id, std::string a_mod, double a_equip);

        // SetSenderID(form id): the sender of the mod event that answers.
        void SetSender(double a_id) { _sender = FormIdOf(a_id); }

        [[nodiscard]] const std::vector<Item>& Items() const { return _items; }
        [[nodiscard]] std::uint32_t            Sender() const { return _sender; }
        [[nodiscard]] int                      Start() const { return _start; }

        // ---- B612's trait pick ----

        // addItem(title, description, image path), setMaxSelection, setMinSelection.
        void AddTrait(std::string a_title, std::string a_description, std::string a_image);
        void SetTraitLimits(int a_min, int a_max, bool a_setMin, bool a_setMax);

        [[nodiscard]] const std::vector<Trait>& Traits() const { return _traits; }
        [[nodiscard]] int                       Min() const { return _min; }
        [[nodiscard]] int                       Max() const { return _max; }

        // The image of a trait, which the page may ask for.
        [[nodiscard]] bool HasImage(std::string_view a_image) const;

        // ---- Biggie Traits' homeowner screens ----


        // setData("|price,weekly|price,weekly|..."): the first piece is empty, as the movie's loop began at 1.
        void SetHouses(std::string_view a_data);

        // The mortgage papers' setData: seven numbers, missing ones 0.
        void SetPapers(const std::vector<double>& a_values);

        [[nodiscard]] const std::vector<House>& Houses() const { return _houses; }
        [[nodiscard]] bool                       CanPay() const { return _payKey != 0; }

        // ---- Alternate Perspective ----

        // Parses one Data/SKSE/AlternatePerspective/*.json array and appends valid categories whose plugin is
        // loaded (all non-empty plugins when a_isLoaded is empty). The built-in None and Random categories are
        // seeded on Reset(Kind::kAltStart) and ResetAltStart().
        void ResetAltStart();
        void AddAltStartJson(std::string_view a_json, const ModLoaded& a_isLoaded = {});

        [[nodiscard]] const std::vector<StartCategory>& StartCategories() const { return _startCategories; }

        // ---- Whether the mod is done ----

        // A movie that says when it has been given everything (B612's render, Streamlined Fishing's Ready): the
        // mod sends dozens of calls over several frames, and a quiet frame between two is not the end.
        void Finish() { _finished = true; }

        // The menu is given whole, as far as the mod says: always for the movies that do not say.
        [[nodiscard]] bool Complete() const { return (_kind != Kind::kTraits && _kind != Kind::kItems) || _finished; }

        // ---- The page ----

        // The contract's "state" with a_serial: { "serial" } alone when no menu waits.
        [[nodiscard]] Json State(std::uint32_t a_serial, const Translate& a_translate) const;

        // What a taken answer that does not end the menu does to the menu: a follower switched, a follower hidden.
        void Apply(const Answer& a_answer);

    private:
        Kind                         _kind = Kind::kNone;
        std::vector<Entry>           _entries;
        bool                         _sort = false;
        std::string                  _text;
        std::array<Option, kPlaces>  _options{};
        int                          _selected = -1;
        Json                         _form;  // null until the mod passes one
        std::string                  _title;
        int                          _start = -1;
        int                          _default = -1;
        std::vector<Follower>        _followers;
        std::vector<Item>            _items;
        std::uint32_t                _sender = 0;
        std::vector<Trait>           _traits;
        int                          _min = 0;  // the movie's own, until the mod says
        int                          _max = 1;
        bool                         _finished = false;
        std::vector<House>           _houses;
        std::array<int, 5>           _papers{};
        int                          _payKey = 0;
        std::vector<StartCategory>   _startCategories;
    };

    // What the page sends on "menu", short of the shell's own messages.
    struct Answer
    {
        enum class Type
        {
            kList,        // list|<serial>|<place>
            kText,        // text|<serial>|<accepted>|<text>
            kWheelFocus,  // wheelfocus|<serial>|<place>
            kWheel,       // wheel|<serial>|<place>
            kSquadCommand,  // squad|<serial>|command|<command>: text
            kSquadToggle,   // squad|<serial>|toggle|<place>|<on>: place, accepted
            kSquadHide,     // squad|<serial>|hide|<place>
            kSquadClose,    // squad|<serial>|close
            kItem,          // items|<serial>|<place>
            kTraits,        // traits|<serial>|<list>: text
            kHomeowner,     // homeowner|<serial>|<visit or purchase>|<house>: text, place
            kMortgagePay,   // mortgage|<serial>|pay
            kMortgageClose, // mortgage|<serial>|close
            kAltStart       // altstart|<serial>|<category>[|<sub>]: place, sub (-1 cancel)
        };

        Type          type = Type::kList;
        std::uint32_t serial = 0;
        int           place = -1;
        int           sub = -1;
        bool          accepted = false;
        std::string   text;

        // The answer ends the menu: all of them but a move of the wheel's highlight, a follower switched or hidden,
        // and a mortgage paid.
        [[nodiscard]] bool Final() const
        {
            return type != Type::kWheelFocus && type != Type::kSquadToggle && type != Type::kSquadHide && type != Type::kMortgagePay;
        }
    };

    // "picture|<key>": the page needs the picture of a trait.
    [[nodiscard]] std::optional<std::string> ParsePicture(std::string_view a_message);

    // Nullopt for a message that is none of these.
    [[nodiscard]] std::optional<Answer> ParseAnswer(std::string_view a_message);

    // One mod event, as the movie's skse.SendModEvent sent it.
    struct ModEvent
    {
        std::string   name;
        std::string   text;
        float         number = 0.0f;
        std::uint32_t form = 0;  // the sender: a form id, 0 for none

        bool operator==(const ModEvent&) const = default;
    };

    // What the plugin does for an answer, in the movie's place.
    struct Reply
    {
        std::vector<ModEvent> events;              // in this order
        const char*           sound = nullptr;     // the menu sound the movie played, if any
        bool                  textInputOff = false;  // the text movie turned the game's text input off
        bool                  close = false;       // then CustomMenu closes
    };

    // Nullopt when the answer does not fit the menu: a place that is not there, an entry that has children, a
    // wheel place that cannot be chosen, Accept with no text, or an answer for another kind of menu.
    [[nodiscard]] std::optional<Reply> ReplyTo(const Menu& a_menu, const Answer& a_answer);

    // The serial the page sends back with its answers: it changes with each show and update, and only the first
    // answer that ends the menu is taken for it.
    class Serial
    {
    public:
        // A new serial for a show or an update.
        std::uint32_t Next()
        {
            _answered = false;
            return ++_serial;
        }

        [[nodiscard]] std::uint32_t Current() const { return _serial; }

        // Is an answer with a_serial taken? One that ends the menu (a_final) is taken once.
        bool Take(std::uint32_t a_serial, bool a_final)
        {
            if (a_serial != _serial || _answered) {
                return false;
            }
            _answered = a_final;
            return true;
        }

        // Nothing more is taken until the next serial.
        void Close() { _answered = true; }

    private:
        std::uint32_t _serial = 0;
        bool          _answered = false;
    };
}
