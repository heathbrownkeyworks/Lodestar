#pragma once

#include "core/GfxJson.h"
#include "core/MenuShell.h"
#include "core/Surfaces.h"
#include "core/Takeover.h"

namespace Lodestar::Items
{
    // One of the game's item menus (inventory, magic, container, barter and gift) with Lodestar's
    // page in front of it (docs/design/01-surface-map.md, sections 3 and 5). The game's own menu stays open
    // behind the page, hidden, and is driven through the callbacks its movie would call. All of them work the
    // same way, which is here; what a menu lists and what can be done with it is its own class's.
    //
    // The game acts on "the selected item", which it finds by asking the movie's list for its selectedIndex.
    // So the list is given a selectedIndex of its own that answers with the page's selection, whatever the
    // hidden list has selected.
    //
    // The page sends "items" for the list, when it comes up; "select|<index>" as its selection moves (-1 for
    // none), answered with the item's card; "use|<index>|<hand>" (hand -1 for the item's own way, else the
    // hand as the game numbers it); "favorite|<index>"; and what the menu's own class takes. An index is the
    // item's place in the game's list, which does not outlast the game listing its items again: the page is
    // sent the list anew then.
    //
    // Make the menu's class a static of its surface.
    class ItemMenu : public Core::MenuShell::Client
    {
    public:
        // a_id names the menu in the log and to the page, and is its view's name. All item menus show the
        // one page, "items".
        ItemMenu(const char* a_id, std::string_view a_menu);

        [[nodiscard]] const char* Id() const { return _id; }

        // a_builder and a_ready are plain functions of the surface's that return Build() and Ready(): the
        // engine's table holds bare functions. Game thread. False when the host refused the view or the engine
        // has no such menu.
        bool Start(RE::UI::Create_t* a_builder, Core::Shadow::WantsFn a_ready);
        void Stop();

        [[nodiscard]] RE::IMenu* Build() { return _shadow.Build(); }

        // The page has mounted. Until then the game's own menu opens.
        [[nodiscard]] bool Ready() const { return _shell.Ready(); }

        // Surface settings hooks (optional; menus without settings keep empty defaults/fields).
        [[nodiscard]] virtual Core::Json SettingDefaults() const { return Core::Json::object(); }
        [[nodiscard]] virtual Core::Json SettingFields() const { return Core::Json::array(); }
        virtual void                     ApplySettings(const Core::Json&) {}

        Core::Json State() final;
        void       OnPage(std::string_view a_message) final;
        void       Close() final;
        void       OnClosed() final;

    protected:
        ~ItemMenu() = default;

        // What the page is told about the menu each time it comes up, besides its id and the keys that close
        // it: "title", and what it can do: "drop", "hands", "favorite"; "transfer" for a menu whose items change
        // hands, with "verbs" (what that is called for an item that is not the player's, then for one that
        // is), "sides" when it lists both sides, "takeAll", and "weightless" when a plain press takes every one
        // of an item that weighs nothing. Called on the engine's input thread.
        [[nodiscard]] virtual Core::Json Page() const = 0;

        // The control that opens the menu from the Tab menu or during play, which also closes it. Null for a
        // menu the game opens another way, which has no Tab menu behind it.
        [[nodiscard]] virtual const RE::BSFixedString* OpenEvent(const RE::UserEvents& a_events) const = 0;

        // The movie's list, which the game asks for the selection. Null when the menu has none.
        [[nodiscard]] virtual RE::GFxValue* List(RE::IMenu& a_menu) = 0;

        // The items as the game listed them for its own movie, each with its place in that list as "index".
        [[nodiscard]] virtual Core::Json Rows(RE::IMenu& a_menu) = 0;

        [[nodiscard]] virtual bool Has(RE::IMenu& a_menu, std::uint32_t a_index) = 0;

        // What the game puts on the card of an item.
        [[nodiscard]] virtual Core::Json Card(RE::IMenu& a_menu, std::uint32_t a_index) = 0;

        // What the player has equipped where the item at a_index would go, for the Currently Equipped card.
        [[nodiscard]] virtual Core::Json Compared(RE::IMenu& a_menu, std::uint32_t a_index);

        // What a follower/NPC trading partner has equipped where the item at a_index would go, plus the
        // viewed item's stat as that actor would wield/wear it (below 0 if not weapon/armor).
        [[nodiscard]] virtual Core::Json TargetCompared(RE::IMenu&, std::uint32_t, double& a_viewedStat)
        {
            a_viewedStat = -1.0;
            return nullptr;
        }

        // For the Currently Equipped comparison: the item at a place in the game's list, and the game's card the
        // menu fills. Null for a menu that compares nothing (magic).
        [[nodiscard]] virtual RE::ItemList::Item* Listed(RE::IMenu&, std::uint32_t) { return nullptr; }
        [[nodiscard]] virtual RE::ItemCard*       ItemCardOf(RE::IMenu&) { return nullptr; }
        // The underlying form of a card for menus without an ItemList (Magic): used for LoreBox lore lookup.
        [[nodiscard]] virtual const RE::TESForm*  CardForm(RE::IMenu&, std::uint32_t) { return nullptr; }

        // The game shows a 3D model of the selected item.
        [[nodiscard]] virtual bool Model() const { return false; }

        // What goes to the page with the list besides the items.
        virtual void Also(RE::IMenu&, Core::Json&) {}

        // Hooks called when the menu's movie is prepared/restored, when list state is reset, or when closed.
        virtual void OnPrepare(RE::IMenu&) {}
        virtual void OnUnprepare(RE::IMenu&) {}
        virtual void OnClearState() {}
        virtual void OnMenuClosed() {}

        // Makes an item a favorite, or no longer one, and has the game list its items again.
        virtual void Favorite(RE::IMenu& a_menu, std::uint32_t a_index) = 0;

        // Uses an item as the game's own menu does: with a_hand below 0 the item's own way (equip, eat, read,
        // cast), else in the hand the player asked for, 0 the right and 1 the left.
        // a_fingerMod signals My Precious...es to open its finger selector when supported.
        virtual void Use(RE::IMenu& a_menu, std::uint32_t a_index, int a_hand, bool a_fingerMod = false);

        // A message from the page that is the menu's own, with the numbers after its name: none, or first an
        // item the menu has.
        virtual void Other(RE::IMenu&, std::string_view, std::span<const int>) {}

        // For the menus the game lists its items for in an ItemList: Rows(), and the item at a place in the
        // list or null.
        [[nodiscard]] static Core::Json          ListRows(RE::ItemList* a_list);
        [[nodiscard]] static RE::ItemList::Item* ListItem(RE::ItemList* a_list, std::uint32_t a_index);

        // For the menu's own messages: calls one of the callbacks the movie calls. Act tells the game first
        // that a_index is selected.
        void Tell(const char* a_callback, std::span<const RE::GFxValue> a_arguments = {});
        void Act(std::uint32_t a_index, const char* a_callback, std::span<const RE::GFxValue> a_arguments = {});

        void                        Send(const Core::Json& a_update) { _shell.Update(a_update); }
        [[nodiscard]] std::uint64_t Revision() const { return _revision.load(); }

        // Every plain value of an object the game hands its movie.
        [[nodiscard]] static Core::Json Plain(const RE::GFxValue& a_object) { return Core::Plain(a_object); }

    private:
        class SelectedHandler;
        class RefreshHandler;

        bool Prepare(RE::IMenu& a_menu);
        void Unprepare(RE::IMenu& a_menu);
        void SendRows(RE::IMenu& a_menu);
        void Select(RE::IMenu& a_menu, int a_index);
        void Relisted();

        const char*     _id;
        Core::Shadow    _shadow;
        Core::MenuShell _shell;

        // The item the game is told is selected: its place in the game's own list, or below 0 for none.
        std::atomic_bool                   _running{ false };
        std::atomic<double>                _selected{ -1.0 };
        std::atomic<std::uint64_t>         _revision{ 0 };  // bumped each time the game invalidates its list
        RE::GPtr<RE::GFxFunctionHandler>   _selectedHandler;  // made at the first open
        RE::GPtr<RE::GFxFunctionHandler>   _refreshHandler;
        bool                               _padHeld = false;
    };

    // The surface of an item menu: its id is the menu's, and switching it starts and stops the menu.
    [[nodiscard]] std::unique_ptr<Core::Surface> MakeSurface(ItemMenu& a_menu, const char* a_title, RE::UI::Create_t* a_builder,
        Core::Shadow::WantsFn a_ready);
}
