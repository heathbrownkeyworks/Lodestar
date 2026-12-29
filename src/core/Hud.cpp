#include "core/Hud.h"

#include "core/HudModes.h"
#include "core/OStim.h"

namespace Lodestar::Core::Hud
{
    namespace
    {
        constexpr std::size_t   kProcessMessage = 0x4;  // HUDMenu vtable slot
        constexpr std::uint32_t kSetMode = 23;          // HUD_MESSAGE_TYPE: text is the mode's name

        // Read on whichever thread delivers a HUD message, written on the game thread.
        std::array<std::atomic<Tap*>, 32> g_taps{};

        std::mutex g_lock;  // the hook's state and the modes
        bool       g_hooked = false;
        HudModes   g_modes;

        RE::UI_MESSAGE_RESULTS Thunk(RE::HUDMenu* a_this, RE::UIMessage& a_message);
        REL::Relocation<decltype(&Thunk)> g_original;

        std::uintptr_t& Slot()
        {
            static REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_HUDMenu[0] };
            return reinterpret_cast<std::uintptr_t*>(vtable.address())[kProcessMessage];
        }

        void NoteMode(const RE::HUDData& a_data)
        {
            const char*       text = a_data.text.c_str();
            std::scoped_lock  lock(g_lock);
            const std::string before = g_modes.Current();
            g_modes.Note(text ? text : "", a_data.show);
            if (const std::string now = g_modes.Current(); now != before) {
                SKSE::log::info("[hud] mode \"{}\"", now);
            }
        }

        RE::UI_MESSAGE_RESULTS Thunk(RE::HUDMenu* a_this, RE::UIMessage& a_message)
        {
            if (const auto* data = AsHudData(a_message); data && data->type.underlying() == kSetMode) {
                NoteMode(*data);
            }
            for (const auto& slot : g_taps) {
                if (Tap* tap = slot.load(); tap && tap->OnHudMessage(*a_this, a_message)) {
                    return RE::UI_MESSAGE_RESULTS::kHandled;
                }
            }
            return g_original(a_this, a_message);
        }
    }

    bool Use(Tap& a_tap)
    {
        if (REL::Module::IsVR()) {
            SKSE::log::info("[hud] no hook on VR: its HUDMenu is laid out differently and is not covered yet");
            return false;
        }

        std::scoped_lock lock(g_lock);
        const auto       is = [](Tap* a_one) { return [a_one](const auto& a_slot) { return a_slot.load() == a_one; }; };
        auto             slot = std::ranges::find_if(g_taps, is(&a_tap));
        if (slot == g_taps.end()) {
            slot = std::ranges::find_if(g_taps, is(nullptr));
        }
        if (slot == g_taps.end()) {
            SKSE::log::error("[hud] no room for one more tap");
            return false;
        }
        if (!g_hooked) {
            REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_HUDMenu[0] };
            g_original = vtable.write_vfunc(kProcessMessage, Thunk);
            g_hooked = true;
            SKSE::log::info("[hud] hook installed");
        }
        *slot = &a_tap;
        return true;
    }

    void Unuse(Tap& a_tap)
    {
        std::scoped_lock lock(g_lock);
        bool             others = false;
        for (auto& slot : g_taps) {
            Tap* one = &a_tap;
            if (!slot.compare_exchange_strong(one, nullptr) && one) {
                others = true;
            }
        }
        if (others || !g_hooked) {
            return;
        }
        // If another plugin hooked the same slot after Lodestar, it calls on into this hook, so taking it out
        // would cut that plugin's chain. The hook then stays as a plain pass-through.
        if (Slot() != reinterpret_cast<std::uintptr_t>(&Thunk)) {
            SKSE::log::info("[hud] another hook sits on top: Lodestar's stays in and passes everything through");
            return;
        }
        REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_HUDMenu[0] };
        vtable.write_vfunc(kProcessMessage, g_original.address());
        g_hooked = false;
        g_modes.Clear();
        SKSE::log::info("[hud] hook removed");
    }

    const RE::HUDData* AsHudData(const RE::UIMessage& a_message)
    {
        if (a_message.type != RE::UI_MESSAGE_TYPE::kUpdate || !a_message.data) {
            return nullptr;
        }
        static const std::uintptr_t hudDataVtbl = RE::VTABLE_HUDData[0].address();
        if (*reinterpret_cast<const std::uintptr_t*>(a_message.data) != hudDataVtbl) {
            return nullptr;
        }
        return static_cast<const RE::HUDData*>(a_message.data);
    }

    namespace
    {
        // Whether an open menu stops the game drawing its HUD. The game draws only the highest menu flagged
        // topmost-rendered and those above it, so a mod's own full-screen menu with that flag (The Dragonborn's
        // Bestiary) hides the HUD without a HUD mode of its own; Magelight draws Lodestar's HUD pages after the
        // game's menus, so they have to be told. Magelight's own menus carry Lodestar's pages and do not count.
        bool Covered(RE::UI& a_ui, const RE::IMenu& a_hud)
        {
            for (const auto& [name, entry] : a_ui.menuMap) {
                const auto& menu = entry.menu;
                if (!menu || menu.get() == &a_hud || !menu->OnStack() || !menu->TopmostRenderedMenu() ||
                    menu->depthPriority < a_hud.depthPriority) {
                    continue;
                }
                const std::string_view menuName = name.c_str() ? name.c_str() : "";
                if (!menuName.starts_with("Magelight")) {
                    return true;
                }
            }
            return false;
        }
        bool g_inFrame = false;
        bool g_visValid = false;
        bool g_visCached = false;
    }

    bool Visible()
    {
        if (g_inFrame && g_visValid) {
            return g_visCached;
        }
        auto* ui = RE::UI::GetSingleton();
        bool  visible = false;
        if (ui && ui->IsShowingMenus() && !OStim::IsSceneRunning()) {
            const auto hud = ui->GetMenu(RE::HUDMenu::MENU_NAME);
            visible = hud && hud->OnStack() && !Covered(*ui, *hud);
        }
        if (g_inFrame) {
            g_visCached = visible;
            g_visValid = true;
        }
        return visible;
    }

    void BeginFrame()
    {
        g_inFrame = true;
        g_visValid = false;
    }

    void EndFrame()
    {
        g_inFrame = false;
        g_visValid = false;
    }

    std::string Mode()
    {
        std::scoped_lock lock(g_lock);
        return g_modes.Current();
    }

    void ResetModes()
    {
        std::scoped_lock lock(g_lock);
        g_modes.Clear();
    }
}
