#include "core/HudView.h"

namespace Lodestar::Core
{
    // Game thread, each time the page has mounted.
    void HudView::OnReady(MAGELIGHT_API::ViewId, void* a_view)
    {
        auto&  view = *static_cast<HudView*>(a_view);
        void (*callback)() = nullptr;
        {
            std::scoped_lock lock(view._lock);
            view._ready = true;
            callback = view._onReady;
            if (view._shown && view._channel) {
                view._api->InteropCall(view._view, view._channel, view._text.c_str());
            } else if (view._woken && !callback) {
                Host::ShowView(view._view, false);
                view._woken = false;
            }
        }
        if (callback) {
            callback();
            // If the view was woken empty and the ready callback chose not to show it, hide it again so it
            // does not sit visible and prevent hibernation.
            std::scoped_lock lock(view._lock);
            if (view._woken && !view._shown) {
                Host::ShowView(view._view, false);
                view._woken = false;
            }
        }
    }

    void HudView::OnMenusHidden(bool a_hidden, void* a_view)
    {
        auto& view = *static_cast<HudView*>(a_view);
        void (*callback)(bool) = nullptr;
        {
            std::scoped_lock lock(view._lock);
            callback = view._onMenusHidden;
        }
        if (callback) {
            callback(a_hidden);
        }
    }

    bool HudView::Create()
    {
        {
            std::scoped_lock lock(_lock);
            if (_view) {
                return true;
            }
        }
        // Not under the lock: the host may call OnReady from inside.
        const auto view = Host::CreateView(_name, MAGELIGHT_API::Layer::Hud, _options,
            { .ready = OnReady, .menusHidden = OnMenusHidden, .user = this });
        if (!view) {
            return false;
        }
        std::scoped_lock lock(_lock);
        _api = Host::Api();
        _view = view;
        if (_hibernateMs > 0) {
            _api->SetViewHibernate(view, _hibernateMs);
        }
        return true;
    }

    void HudView::Listen(const char* a_channel, MAGELIGHT_API::JsListenerFn4 a_heard)
    {
        std::scoped_lock lock(_lock);
        if (_view) {
            _api->RegisterJSListenerEx(_view, a_channel, a_heard, nullptr);
        }
    }

    void HudView::OnReadyDo(void (*a_callback)())
    {
        std::scoped_lock lock(_lock);
        _onReady = a_callback;
    }

    void HudView::OnMenusHiddenDo(void (*a_callback)(bool))
    {
        std::scoped_lock lock(_lock);
        _onMenusHidden = a_callback;
    }

    void HudView::Wake()
    {
        std::scoped_lock lock(_lock);
        if (_view && !_ready && !_woken) {
            Host::ShowView(_view, true);
            _woken = true;
        }
    }

    bool HudView::Ready() const
    {
        std::scoped_lock lock(_lock);
        return _view && _ready;
    }

    MAGELIGHT_API::ViewId HudView::Id() const
    {
        std::scoped_lock lock(_lock);
        return _view;
    }

    bool HudView::Show(const char* a_channel, std::string a_text)
    {
        std::scoped_lock lock(_lock);
        if (!_view || !_ready) {
            return false;
        }
        _channel = a_channel;
        _text = std::move(a_text);
        const bool revealing = !_shown || _woken;
        if (revealing && _hibernateMs > 0) {
            Host::SendTheme(_view);
        }
        _api->InteropCall(_view, _channel, _text.c_str());
        if (revealing) {
            Host::ShowView(_view, true);
            _shown = true;
            _woken = false;
        }
        return true;
    }

    bool HudView::ShowOrWake(const char* a_channel, std::string a_text)
    {
        std::scoped_lock lock(_lock);
        if (!_view) {
            return false;
        }
        _channel = a_channel;
        _text = std::move(a_text);
        const bool revealing = !_shown || _woken;
        if (_ready) {
            if (revealing && _hibernateMs > 0) {
                Host::SendTheme(_view);
            }
            _api->InteropCall(_view, _channel, _text.c_str());
            if (revealing) {
                Host::ShowView(_view, true);
                _shown = true;
                _woken = false;
            }
            return true;
        }
        _shown = true;
        _woken = true;
        Host::ShowView(_view, true);
        return true;
    }

    bool HudView::Send(const char* a_channel, const char* a_text)
    {
        std::scoped_lock lock(_lock);
        if (!_view || !_ready || !_shown) {
            return false;
        }
        _api->InteropCall(_view, a_channel, a_text);
        return true;
    }

    void HudView::Hide()
    {
        std::scoped_lock lock(_lock);
        if (!_shown && !_woken) {
            return;
        }
        _text.clear();
        if (_shown && _channel) {
            _api->InteropCall(_view, _channel, "");
        }
        Host::ShowView(_view, false);
        _shown = false;
        _woken = false;
    }
}
