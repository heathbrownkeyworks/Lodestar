#include "core/Takeover.h"

#include "core/MenuShellRules.h"
#include "core/OStim.h"
#include "core/OStimRules.h"

namespace Lodestar::Core
{
    namespace
    {
        std::int64_t NowUs()
        {
            return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch())
                .count();
        }

        RE::UI::UIMenuEntry* TableEntry(std::string_view a_menu)
        {
            auto* ui = RE::UI::GetSingleton();
            if (!ui) {
                return nullptr;
            }
            const RE::BSFixedString name{ a_menu };
            const auto              it = ui->menuMap.find(name);
            return it != ui->menuMap.end() ? &it->second : nullptr;
        }

        // The movie is hidden from inside, not with its own SetVisible: a clip that is not visible is not
        // drawn and takes no mouse, but its timelines still run, and the engine waits on what they report.
        void SetRootVisible(RE::IMenu& a_menu, bool a_visible)
        {
            if (a_menu.uiMovie) {
                a_menu.uiMovie->SetVariable("_root._visible", RE::GFxValue{ a_visible });
            }
        }
    }

    bool Shadow::Install(RE::UI::Create_t* a_builder, WantsFn a_wants)
    {
        auto* entry = TableEntry(_menu);
        if (!entry || !entry->create) {
            SKSE::log::error("[takeover] the engine has no {} to take over", _menu);
            return false;
        }
        _wants = a_wants;
        if (!_builder) {
            _original = entry->create;
            _builder = a_builder;
            entry->create = a_builder;
        } else if (entry->create == _original) {
            entry->create = _builder;
        }
        _active = true;
        return true;
    }

    void Shadow::Remove()
    {
        _active = false;
        if (auto* entry = TableEntry(_menu); entry && _builder && entry->create == _builder) {
            entry->create = _original;
        }
        Reveal();
    }

    bool Shadow::HideIfWanted(RE::IMenu& a_menu)
    {
        auto* ui = RE::UI::GetSingleton();
        // A menu with no movie (one of Lodestar's own, as the mod configuration menu) has nothing of the game's
        // to show: it is hidden as soon as its page wants it. While ToggleMenus (`tm`) is hiding all UI, leave
        // the native menu alone (Skyrim already draws it invisible and keeps blind Console input working).
        // While an OStim scene is running, suppressed gameplay menus stay hidden until Core::OStim closes them,
        // preventing a one-frame flash of vanilla Flash UI.
        if (!_active || (ui && !ui->IsShowingMenus())) {
            return false;
        }
        bool hide = false;
        if (OStim::IsSceneRunning()) {
            if (OStimRules::ShouldSuppressMenuDuringScene(_menu)) {
                hide = true;
            } else if (OStimRules::AllowedWindowDuringScene("", _menu) && _wants && _wants(a_menu)) {
                hide = true;
            }
        } else if (_wants && _wants(a_menu)) {
            hide = true;
        }
        if (!hide) {
            return false;
        }
        SetRootVisible(a_menu, false);
        _hidden = true;
        return true;
    }

    RE::IMenu* Shadow::Build()
    {
        _builtUs = NowUs();
        _hidden = false;
        RE::IMenu* menu = _original();
        if (menu) {
            HideIfWanted(*menu);
        }
        return menu;
    }

    bool Shadow::OnReopen()
    {
        if (_hidden) {
            return true;
        }
        if (!_active) {
            return false;
        }
        auto*      ui = RE::UI::GetSingleton();
        const auto menu = ui ? ui->GetMenu(_menu) : nullptr;
        if (!menu || !MenuShellRules::CanRehideOnReopen(menu->menuFlags.underlying())) {
            return false;
        }
        _builtUs = NowUs();
        return HideIfWanted(*menu);
    }

    double Shadow::MsSinceBuilt() const
    {
        return (NowUs() - _builtUs) / 1000.0;
    }

    void Shadow::Reveal()
    {
        if (!_hidden.exchange(false)) {
            return;
        }
        auto* ui = RE::UI::GetSingleton();
        if (const auto menu = ui ? ui->GetMenu(_menu) : nullptr) {
            SetRootVisible(*menu, true);
        }
    }

    bool Shadow::HideAgain()
    {
        if (_heldShown) {
            return false;
        }
        auto*      ui = RE::UI::GetSingleton();
        const auto menu = _hidden && ui ? ui->GetMenu(_menu) : nullptr;
        RE::GFxValue visible;
        if (!menu || !menu->uiMovie || !menu->uiMovie->GetVariable(&visible, "_root._visible") || !visible.IsBool() || !visible.GetBool()) {
            return false;
        }
        SetRootVisible(*menu, false);
        return true;
    }

    bool Shadow::Call(const char* a_callback, std::span<const RE::GFxValue> a_arguments)
    {
        auto*      ui = RE::UI::GetSingleton();
        const auto menu = ui ? ui->GetMenu(_menu) : nullptr;
        if (!menu || !menu->fxDelegate || !menu->uiMovie) {
            return false;
        }
        // The first value of a call is the reply id the movie sends along; none of these calls reply.
        std::vector<RE::GFxValue> values(1);
        values.insert(values.end(), a_arguments.begin(), a_arguments.end());
        menu->fxDelegate->Callback(menu->uiMovie.get(), a_callback, values.data(), static_cast<std::uint32_t>(values.size()));
        return true;
    }

    bool Shadow::Adoptable() const
    {
        auto*      ui = RE::UI::GetSingleton();
        const auto menu = _active && !_hidden && ui && ui->IsShowingMenus() && ui->IsMenuOpen(_menu) ? ui->GetMenu(_menu) : nullptr;
        return menu && menu->uiMovie;
    }

    bool Shadow::Adopt()
    {
        if (!Adoptable()) {
            return false;
        }
        if (const auto menu = RE::UI::GetSingleton()->GetMenu(_menu)) {
            SetRootVisible(*menu, false);
            _hidden = true;
        }
        return _hidden;
    }
}
