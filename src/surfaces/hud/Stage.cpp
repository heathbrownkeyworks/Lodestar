#include "surfaces/hud/Stage.h"

#include "core/Host.h"
#include "core/Hud.h"

namespace Lodestar::HudStage
{
    namespace
    {
        constexpr std::size_t kParts = static_cast<std::size_t>(Part::kTotal);

        // A part's channel: its surface's name, but for the prompt's. Magelight calls window[channel](text) when
        // the page's window has a function of that name, and then the page's listeners hear nothing; every
        // browser has a window.prompt, so the prompt's window goes on "rollover".
        constexpr std::array<const char*, kParts> kChannels{ "vitals", "crosshair", "rollover", "target", "party", "shout", "oxygen", "casting", "targetlock", "carryweight" };

        struct Slot
        {
            bool        joined = false;
            std::string wanted;  // what the part draws now
            std::string page;    // what the page has
        };

        const MAGELIGHT_API::MagelightApi4* g_api = nullptr;
        MAGELIGHT_API::ViewId               g_view = 0;
        bool                                g_ready = false;  // the page has mounted
        bool                                g_shown = false;
        bool                                g_modeEarOn = false;
        std::array<Slot, kParts>            g_parts;

        class ModeEar final : public Core::Hud::Tap
        {
        public:
            bool OnHudMessage(RE::HUDMenu&, RE::UIMessage&) override { return false; }
        };

        ModeEar g_modeEar;

        // Brings the page and the view in step with what the parts draw now.
        void Sync()
        {
            if (!g_view || !g_ready) {
                return;
            }
            bool any = false;
            for (std::size_t i = 0; i < kParts; ++i) {
                Slot& part = g_parts[i];
                if (part.wanted != part.page) {
                    g_api->InteropCall(g_view, kChannels[i], part.wanted.c_str());
                    part.page = part.wanted;
                }
                any = any || !part.page.empty();
            }
            if (any != g_shown) {
                Core::Host::ShowView(g_view, any);
                g_shown = any;
                SKSE::log::debug("[hud] the view is {}", any ? "shown" : "hidden");
            }
        }

        // Each time the page has mounted: it has nothing yet, whatever its predecessor had.
        void OnReady(MAGELIGHT_API::ViewId, void*)
        {
            g_ready = true;
            for (Slot& part : g_parts) {
                part.page.clear();
            }
            Sync();
        }
    }

    bool Join(Part a_part)
    {
        if (!g_view) {
            g_view = Core::Host::CreateView("hud", MAGELIGHT_API::Layer::Hud, { .fullscreen = true, .clickThrough = true },
                { .ready = OnReady });
            if (!g_view) {
                return false;
            }
            g_api = Core::Host::Api();
        }
        g_parts[static_cast<std::size_t>(a_part)].joined = true;
        if (!g_modeEarOn) {
            g_modeEarOn = Core::Hud::Use(g_modeEar);
        }
        return true;
    }

    void Leave(Part a_part)
    {
        Slot& part = g_parts[static_cast<std::size_t>(a_part)];
        part.joined = false;
        part.wanted.clear();
        if (g_modeEarOn && std::ranges::none_of(g_parts, &Slot::joined)) {
            Core::Hud::Unuse(g_modeEar);
            g_modeEarOn = false;
        }
        Sync();
    }

    void Set(Part a_part, std::string_view a_message)
    {
        Slot& part = g_parts[static_cast<std::size_t>(a_part)];
        if (!part.joined || part.wanted == a_message) {
            return;
        }
        part.wanted.assign(a_message);
        Sync();
    }

    bool InPlay()
    {
        auto* ui = RE::UI::GetSingleton();
        return ui && !ui->GameIsPaused() && Core::Hud::Visible();
    }
}
