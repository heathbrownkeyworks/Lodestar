#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "surfaces/mcm/Memory.h"
#include "surfaces/mcm/Page.h"

// What the menu (Mcm.cpp) and SKI_ConfigBase's natives (Natives.cpp) share. Natives run on the VM's threads, the
// page's messages and the menu on the game thread: everything here is behind Lock().
namespace Lodestar::Mcm::Detail
{
    // One menu a mod's script registered (Lodestar_Register).
    struct Entry
    {
        RE::FormID               form = 0;
        RE::VMHandle             handle = 0;
        std::string              modName;  // ModName, as the script set it
        std::string              file;     // the plugin its quest is from
        std::vector<std::string> pages;    // Pages, as the script set it
    };

    // Lock ordering invariant: Detail::Lock() -> Recall's g_exclusionsLock.
    // g_exclusionsLock is ALWAYS a leaf lock and must never acquire Lock().
    std::recursive_mutex& Lock();

    // True while Lodestar's Mod Configuration menu is open. Any thread.
    [[nodiscard]] bool MenuUp();

    // Per-form ForcePageReset / PageBuilt / ShowMessage sequence counters (fixes global TOCTOU race).
    struct PageSeq
    {
        std::uint32_t resets = 0;
        std::uint32_t builds = 0;
        std::uint32_t messages = 0;
    };
    [[nodiscard]] PageSeq PageSeqOf(RE::FormID a_form);      // acquires Lock()
    [[nodiscard]] PageSeq PageSeqLocked(RE::FormID a_form);  // caller holds Lock()

    // Windows-safe atomic file write (flush + close + MoveFileExW with retry + temp cleanup). Implemented in Recall.cpp.
    bool WriteAtomicFile(const std::filesystem::path& a_path, std::string_view a_bytes);

    // True when a_form's placed control at a_place is an MCM Helper non-recordable control
    // (type == "text" with "action", or type == "keymap" without "valueOptions"). Takes Lock(). Implemented in HelperNatives.cpp.
    [[nodiscard]] bool IsHelperNonRecordable(RE::FormID a_form, int a_place);

    // ---- Calling scripts ----

    // Arguments built one by one, for a call that passes a script object or an array as it is. Made with new:
    // the VM deletes them.
    class Arguments final : public RE::BSScript::IFunctionArguments
    {
    public:
        std::vector<RE::BSScript::Variable> values;

        bool operator()(RE::BSScrapArray<RE::BSScript::Variable>& a_dst) const override;
    };

    // A function of a script on an object (by the class it is bound as, or one it extends) or a global one. a_then
    // runs on the VM's thread once it has returned, with what it returned. False when the object or the VM is gone.
    bool CallMethod(RE::VMHandle a_handle, std::string_view a_class, std::string_view a_function, RE::BSScript::IFunctionArguments* a_args,
        std::function<void(const RE::BSScript::Variable&)> a_then = {});
    bool CallStatic(std::string_view a_class, std::string_view a_function, RE::BSScript::IFunctionArguments* a_args,
        std::function<void(const RE::BSScript::Variable&)> a_then = {});

    // The script bound to an object as a_class, or as a script that extends it.
    [[nodiscard]] RE::BSTSmartPointer<RE::BSScript::Object> ObjectOf(RE::VMHandle a_handle, std::string_view a_class);

    // The registered menus. An entry's place is its id on the page. Cleared when a game is about to load: every
    // menu registers again once it has.
    [[nodiscard]] std::vector<Entry>& Entries();
    [[nodiscard]] Entry*              Find(RE::FormID a_form);

    // The page each menu's script builds, made when first asked for.
    [[nodiscard]] Page& PageOf(RE::FormID a_form);

    // A page as the menu gets it: Page::ToJson translated, and its picture's image (Logo.h) in its content as
    // url, width and height (url null for one the page cannot draw). Game thread, under the lock.
    [[nodiscard]] Json PageJson(RE::FormID a_form);

    // The game's text for a "$" key, or the text as it is. Game thread.
    [[nodiscard]] std::string Translated(const std::string& a_text);

    // Lodestar's menu is open and shows this mod. False while a script works a mod's page with no one looking
    // (MCM Recorder playing a recording). Any thread.
    [[nodiscard]] bool Showing(RE::FormID a_form);

    // ---- MCM Helper's menus (HelperNatives.cpp) ----

    // The script is MCM_ConfigBase, or extends it.
    [[nodiscard]] bool IsHelperMenu(const RE::BSTSmartPointer<RE::BSScript::Object>& a_object);

    // True when a_form is a loaded MCM Helper menu quest. Any thread.
    [[nodiscard]] bool IsHelperForm(RE::FormID a_form);

    // Pre-indexes Data/MCM/Config/* and Data/MCM/Settings/*.ini once on the game thread so Papyrus tasklet
    // natives (MCM.GetModSetting*/SetModSetting*) never touch RE::BSResourceNiBinaryStream off the game thread.
    void PreindexHelpers();

    // An MCM Helper menu's config and settings are read (once per load), its script's Pages set from them, and its
    // displayName returned for Lodestar's list (leaving ModName as the config folder name so BSAs still resolve on
    // later sessions). Empty for any other menu. VM thread.
    [[nodiscard]] std::optional<std::string> LoadHelper(RE::TESQuest* a_quest, const RE::BSTSmartPointer<RE::BSScript::Object>& a_object);

    // A game is about to load: every menu reads its config again as it registers.
    void ForgetHelpers();

    // ---- From the natives, on a VM thread ----

    // A menu registered, or registered again after a load. Read from its script just now.
    void Registered(RE::FormID a_form, RE::VMHandle a_handle, std::string a_modName, std::string a_file, std::vector<std::string> a_pages);

    // Sends the page a message built on the game thread, under the lock, if the menu shows this mod then.
    void Tell(RE::FormID a_form, std::function<Json()> a_build);

    // The mod's OnPageReset has returned: the page goes to the menu, and to MCM Recorder.
    void PageBuilt(RE::FormID a_form);

    // Options at these places changed. With a_send, they and every other changed one go to the menu.
    void OptionsChanged(RE::FormID a_form, int a_place, bool a_send);

    // The mod's highlight event has returned: its info text goes to the menu.
    void HighlightDone(RE::FormID a_form);

    // The mod's Open event has returned: the dialog goes to the menu.
    void DialogDone(RE::FormID a_form);

    // ForcePageReset with the mod shown: the page is built again.
    void ResetPage(RE::FormID a_form);

    // ShowMessage: the question goes up. False when one is already up.
    bool OpenMessage(RE::FormID a_form, std::string a_text, bool a_withCancel, std::string a_accept, std::string a_cancel);
    [[nodiscard]] bool MessageOpen();
    [[nodiscard]] bool MessageResult();

    // ---- SkyUI's config panel, for the mods that reach into it (Panel.cpp) ----

    // The mod Lodestar's menu shows: 0 for the list, or with the menu closed.
    [[nodiscard]] RE::FormID ShownForm();

    // What the panel's functions ask of the menu (Mcm.cpp). Game thread.
    void PanelOpen(RE::FormID a_form);  // ConfigPanelOpen (0: the list) and the mod list's onItemPress (that mod)
    void PanelClose();                  // ConfigPanelClose: the menu closes
    void PanelShowList();               // showList: from the mod back to the list
    void PanelSelectPage(int a_index);  // the page list's onItemPress: the mod's page a_index
    void PanelSetPages(std::vector<std::string> a_pages);  // setPageNames: the mod shown has these pages

    // ---- The MCM memory (Recall.cpp; the pure part is Memory.h) ----

    // The memory's state goes to the page, if it is up. Game thread.
    void SendMemory();

    // A mod's remembered settings go to the page ({ remembered }), if it is up. Game thread.
    void SendRemembered(Json a_remembered);

    namespace Recall
    {
        // Starts/stops the game-thread frame tick that watches a restore and a new game's start. Game thread.
        void Start();
        void Stop();

        // Controls when MCM memory restores automatically (New game & load, New game only, or Manual only).
        void SetAutoRestore(Memory::AutoRestore a_mode);

        // The page's memory object (docs/contracts/mcm.md). Game thread; takes the lock.
        [[nodiscard]] Json State();

        // Settings are being put back: no mod opens meanwhile.
        [[nodiscard]] bool Restoring();

        // The option at a_place of the mod's page as it is now, taken before the mod hears of a change to it: what
        // Changed finds it by again, and its value before. Nothing for one that cannot be remembered. Takes the lock.
        [[nodiscard]] std::optional<Memory::Setting> OptionAt(RE::FormID a_form, int a_place);

        struct ChangeInfo
        {
            std::optional<float>       number;           // menuAccept index
            std::optional<std::string> textFallback;     // dialog.menuOptions[index] when mod leaves strValue empty
            std::uint32_t              preResets = 0;    // PageSeq::resets captured before CallMethod
            std::uint32_t              preBuilds = 0;    // PageSeq::builds captured before CallMethod
            std::uint32_t              preMessages = 0;  // PageSeq::messages captured before CallMethod
            bool                       hasSeq = false;         // true when pre* were captured before CallMethod
            int                        place = -1;             // option place before CallMethod (0..127)
            bool                       nonRecordable = false;  // Detail::IsHelperNonRecordable captured before CallMethod
        };

        // The mod's script has heard of a change the player made to an option (taken by OptionAt): it is remembered
        // with the value it shows once its page is built again, as a mod may show its new value only then
        // (ForcePageReset). A text option that keeps its value is a button, not remembered. Any thread.
        void Changed(RE::FormID a_form, std::optional<Memory::Setting> a_option, ChangeInfo a_info = {});
        void OnPageBuilt(RE::FormID a_form);
        void FlushPending(RE::FormID a_form);  // invokes & clears queued Changed() readers (ResetPage abort / Leave)
        void ClearPending(RE::FormID a_form);

        // A menu registered: a game waits for them to stop before it restores.
        void Registered();

        // The Mod Configuration menu is opening: a restore still waiting after a new game or a load starts now, so
        // the player never sees the save's values in it. Game thread.
        void MenuOpened();

        // A new game started or a save is loading/loaded: GameLoading stops an active restore on kPreLoadGame without
        // starting the auto-restore countdown until GameLoaded runs on kPostLoadGame.
        void NewGame();
        void GameLoading();
        void GameLoaded();

        // The page's memory messages (memoryRestore, memoryRetryFailed, memoryForget, memoryForgetUnavailable,
        // memoryForgetFailed, memorySettings, memoryForgetSetting, memoryClear, memoryProfile, memoryDelete,
        // memoryExclude, memoryInclude). False for any other. Game thread.
        bool OnMessage(std::string_view a_what, std::string_view a_rest);
    }

    namespace Panel
    {
        // The panel goes into the Journal's movie each time the Journal opens. Game thread.
        void Start();
        void Stop();

        // The panel's values again from the menu: the mod shown's name, a question up, how many menus. Game thread.
        void Update();

        // The option at a_place of the mod's page is the one the mod is about to hear of. Game thread.
        void Cursor(RE::FormID a_form, int a_place);
    }
}
