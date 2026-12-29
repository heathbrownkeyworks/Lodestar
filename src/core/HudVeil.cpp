#include "core/HudVeil.h"

#include <chrono>

namespace Lodestar::Core
{
    namespace
    {
        constexpr std::uint32_t kSetMode = 23;  // HUD_MESSAGE_TYPE: HUD mode change
        constexpr std::int64_t  kReapplyIntervalMs = 500;

        std::int64_t NowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        bool IsSetModeMessage(const RE::UIMessage& a_message)
        {
            const auto* data = Hud::AsHudData(a_message);
            return data && data->type.underlying() == kSetMode;
        }
    }

    HudVeil::HudVeil(const char* a_who, std::initializer_list<const char*> a_clips) :
        _who(a_who)
    {
        _paths.reserve(a_clips.size());
        for (const char* clip : a_clips) {
            _paths.push_back(std::string{ "_root.HUDMovieBaseInstance." } + clip + "._alpha");
        }
    }

    bool HudVeil::Install()
    {
        _lastAppliedMs.store(0, std::memory_order_release);
        _state = State::kOn;
        if (!Hud::Use(*this)) {
            _state = State::kOff;
            return false;
        }
        return true;
    }

    void HudVeil::Remove()
    {
        State on = State::kOn;
        _state.compare_exchange_strong(on, State::kRemoving);
    }

    void HudVeil::Set(RE::HUDMenu& a_menu, double a_alpha)
    {
        auto* movie = a_menu.uiMovie.get();
        if (!movie) {
            return;
        }
        const bool tell = _told.exchange(movie, std::memory_order_acq_rel) != movie;
        for (const std::string& path : _paths) {
            if (!movie->SetVariable(path.c_str(), RE::GFxValue{ a_alpha }) && tell) {
                SKSE::log::warn("[{}] the HUD movie has no {}: the game draws it as well", _who, path);
            }
        }
    }

    // Runs inside HUDMenu::ProcessMessage, on whichever thread delivers the message.
    bool HudVeil::OnHudMessage(RE::HUDMenu& a_menu, RE::UIMessage& a_message)
    {
        State state = _state.load();
        if (state == State::kRemoving) {
            Set(a_menu, 100.0);
            _told.store(nullptr, std::memory_order_release);
            _lastAppliedMs.store(0, std::memory_order_release);
            // Unless the surface was switched on again in the meantime, this was the veil's last message. The
            // hook is given back on the game thread, where the surface is switched, so the two cannot cross.
            if (_state.compare_exchange_strong(state, State::kOff)) {
                SKSE::GetTaskInterface()->AddTask([this] {
                    if (_state == State::kOff) {
                        Hud::Unuse(*this);
                    }
                });
            }
        } else if (state == State::kOn) {
            auto* movie = a_menu.uiMovie.get();
            if (!movie) {
                return false;
            }
            const bool movieChanged = movie != _told.load(std::memory_order_acquire);
            const bool transition = a_message.type == RE::UI_MESSAGE_TYPE::kShow ||
                                    a_message.type == RE::UI_MESSAGE_TYPE::kReshow ||
                                    IsSetModeMessage(a_message);
            const auto nowMs = NowMs();
            if (movieChanged || transition ||
                (nowMs - _lastAppliedMs.load(std::memory_order_relaxed)) >= kReapplyIntervalMs) {
                // On show/reshow/mode transitions, leave _lastAppliedMs at 0 so the very next message after
                // g_original also re-veils immediately in case Flash reset a clip's _alpha during the transition.
                _lastAppliedMs.store(transition ? 0 : nowMs, std::memory_order_relaxed);
                Set(a_menu, 0.0);
            }
        }
        return false;
    }
}
