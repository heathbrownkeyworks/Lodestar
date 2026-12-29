#include "surfaces/notifications/Notifications.h"

#include "surfaces/notifications/NotificationSettings.h"
#include "surfaces/notifications/Page.h"
#include "surfaces/notifications/Tap.h"

namespace Lodestar::Notifications
{
    namespace
    {
        class NotificationsSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "notifications"; }
            Core::Json       Defaults() const override { return Notifications::Defaults(); }
            Core::Json       Panel() const override { return Notifications::Panel(); }

            bool Enable(const Core::Json& a_settings) override
            {
                if (!Page::Create()) {
                    return false;
                }
                Page::Configure(PageSettings(a_settings));
                return Tap::Install();
            }

            void Disable() override
            {
                Tap::Remove();
                Page::Hide();
            }

            void Configure(const Core::Json& a_settings) override { Page::Configure(PageSettings(a_settings)); }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<NotificationsSurface>();
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        using Message = SKSE::MessagingInterface;
        if (a_type == Message::kSaveGame) {
            Tap::Saved();
        } else if (a_type == Message::kPreLoadGame) {
            Tap::Loading();
        }
    }
}
