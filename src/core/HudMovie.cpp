#include "core/HudMovie.h"

#include <chrono>

namespace Lodestar::Core
{
    namespace
    {
        constexpr int          kMaxAttempts = 200;
        constexpr std::int64_t kVerifyIntervalMs = 1000;
        constexpr const char*  kOwnTag = "__lodestarTap";

        std::int64_t NowMs()
        {
            return std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now().time_since_epoch()).count();
        }

        bool IsOwnStandIn(const RE::GFxValue& a_fn)
        {
            RE::GFxValue tag;
            return a_fn.IsObject() && a_fn.GetMember(kOwnTag, &tag) && tag.IsBool() && tag.GetBool();
        }
    }

    // Stands in for one of the movie's functions.
    class MovieTap::Handler : public RE::GFxFunctionHandler
    {
    public:
        Handler(MovieTap& a_tap, std::size_t a_function) :
            _tap(a_tap), _function(a_function)
        {}

        void Call(Params& a_params) override
        {
            const Entry& entry = _tap._entries[_function];
            if (_tap._state == State::kOn && entry.take(a_params)) {
                return;
            }
            if (!a_params.thisPtr ||
                !a_params.thisPtr->Invoke(entry.kept.c_str(), a_params.retVal, a_params.args, a_params.argCount)) {
                SKSE::log::error("[{}] the game's {} could not be called: one call was lost", _tap._who, entry.name);
            }
        }

    private:
        MovieTap&   _tap;
        std::size_t _function;
    };

    MovieTap::MovieTap(const char* a_who, std::initializer_list<Function> a_functions, const char* a_object,
        bool a_optional) :
        _who(a_who), _object(a_object), _optional(a_optional)
    {
        _entries.reserve(a_functions.size());
        for (const Function& fn : a_functions) {
            _entries.push_back({ fn.name, fn.take, std::string{ "Lodestar" } + fn.name });
        }
    }

    MovieTap::~MovieTap() = default;

    bool MovieTap::Install()
    {
        _attempts.store(0, std::memory_order_release);
        _lastVerifyMs.store(0, std::memory_order_release);
        _state = State::kOn;
        if (!Hud::Use(*this)) {
            _state = State::kOff;
            return false;
        }
        return true;
    }

    void MovieTap::Remove()
    {
        State on = State::kOn;
        _state.compare_exchange_strong(on, State::kRemoving);
    }

    void MovieTap::Wrap(RE::HUDMenu& a_menu, RE::UIMessage& a_message)
    {
        auto* movie = a_menu.uiMovie.get();
        if (!movie) {
            return;
        }
        const bool forceCheck =
            a_message.type == RE::UI_MESSAGE_TYPE::kShow || a_message.type == RE::UI_MESSAGE_TYPE::kReshow;
        const auto nowMs = NowMs();
        if (_lastMovie.exchange(movie, std::memory_order_acq_rel) != movie) {
            _attempts.store(0, std::memory_order_release);
        }
        if (_attempts.load(std::memory_order_acquire) >= kMaxAttempts) {
            // Optional taps watch for late-injected SWF methods (e.g. Experience's HUDHooks.swf).
            if (!_optional || (!forceCheck && (nowMs - _lastVerifyMs.load(std::memory_order_relaxed)) < kVerifyIntervalMs)) {
                return;
            }
            _lastVerifyMs.store(nowMs, std::memory_order_relaxed);
            _attempts.store(kMaxAttempts - 1, std::memory_order_release);
        }
        if (movie == _wrapped.load(std::memory_order_acquire)) {
            // Re-verify our stand-in only on kShow/kReshow or on a coarse cadence so steady-state HUD
            // messages do not run Scaleform GetVariable/GetMember lookups on every tick.
            if (!forceCheck && (nowMs - _lastVerifyMs.load(std::memory_order_relaxed)) < kVerifyIntervalMs) {
                return;
            }
            _lastVerifyMs.store(nowMs, std::memory_order_relaxed);
            RE::GFxValue hud;
            bool         intact = movie->GetVariable(&hud, _object) && hud.IsObject();
            for (std::size_t i = 0; intact && i < _entries.size(); ++i) {
                RE::GFxValue cur;
                RE::GFxValue kept;
                intact = hud.GetMember(_entries[i].name, &cur) && IsOwnStandIn(cur) &&
                         hud.GetMember(_entries[i].kept.c_str(), &kept) && !kept.IsUndefined();
            }
            if (intact) {
                return;
            }
            SKSE::log::debug("[{}] HUD movie replaced a wrapped function on {}: re-wrapping", _who, _object);
            _wrapped = nullptr;
            _attempts = 0;
        }
        const int attempt = ++_attempts;

        // All of them or none: a movie that has only some is not one this tap knows.
        RE::GFxValue              hud;
        std::vector<RE::GFxValue> own(_entries.size());
        bool                      whole = movie->GetVariable(&hud, _object) && hud.IsObject();
        for (std::size_t i = 0; whole && i < _entries.size(); ++i) {
            whole = hud.GetMember(_entries[i].name, &own[i]) && !own[i].IsUndefined();
        }
        if (!whole) {
            if (attempt == kMaxAttempts) {
                _lastVerifyMs.store(nowMs, std::memory_order_relaxed);
                if (!_optional) {
                    SKSE::log::warn("[{}] the HUD movie lacks a function to stand in for: the game draws these itself", _who);
                }
            }
            return;
        }

        if (_handlers.empty()) {
            _handlers.reserve(_entries.size());
            for (std::size_t i = 0; i < _entries.size(); ++i) {
                _handlers.push_back(RE::make_gptr<Handler>(*this, i));
            }
        }
        for (std::size_t i = 0; i < _entries.size(); ++i) {
            if (IsOwnStandIn(own[i])) {
                continue;
            }
            RE::GFxValue standIn;
            movie->CreateFunction(&standIn, _handlers[i].get());
            standIn.SetMember(kOwnTag, RE::GFxValue{ true });
            if (hud.SetMember(_entries[i].kept.c_str(), own[i])) {
                hud.SetMember(_entries[i].name, standIn);
            }
        }
        _wrapped = movie;
        _attempts = 0;
        _lastVerifyMs.store(nowMs, std::memory_order_relaxed);
        SKSE::log::debug("[{}] standing in for {} of the HUD movie's functions", _who, _entries.size());
    }

    void MovieTap::Unwrap(RE::HUDMenu& a_menu)
    {
        auto*        movie = a_menu.uiMovie.get();
        RE::GFxValue hud;
        if (movie && movie == _wrapped.load(std::memory_order_acquire) && movie->GetVariable(&hud, _object) && hud.IsObject()) {
            for (const Entry& entry : _entries) {
                RE::GFxValue own;
                if (hud.GetMember(entry.kept.c_str(), &own) && !own.IsUndefined()) {
                    hud.SetMember(entry.name, own);
                    hud.DeleteMember(entry.kept.c_str());
                }
            }
        }
        _wrapped = nullptr;
        _lastMovie = nullptr;
        _attempts = 0;
        _lastVerifyMs.store(0, std::memory_order_release);
    }

    // Runs inside HUDMenu::ProcessMessage, on whichever thread delivers the message.
    bool MovieTap::OnHudMessage(RE::HUDMenu& a_menu, RE::UIMessage& a_message)
    {
        State state = _state.load();
        if (state == State::kRemoving) {
            Unwrap(a_menu);
            // Unless the surface was switched on again in the meantime, this was the tap's last message. The
            // hook is given back on the game thread, where the surface is switched, so the two cannot cross.
            if (_state.compare_exchange_strong(state, State::kOff)) {
                SKSE::GetTaskInterface()->AddTask([this] {
                    if (_state == State::kOff) {
                        Hud::Unuse(*this);
                    }
                });
            }
        } else if (state == State::kOn) {
            Wrap(a_menu, a_message);
        }
        return false;  // the stand-ins do the taking
    }
}
