#pragma once

#include <array>
#include <string>
#include <string_view>

// The HUD widgets' IDs, as SkyUI's widget manager gave them (docs/design/04-hud-widgets.md). No game headers here,
// so the unit tests build it on its own.
namespace Lodestar::Widgets
{
    // Extracts a load-order-independent quest identifier from a Papyrus client string such as
    // "[Osexbar <OSexIntegrationFirstBarQuest (05000E3F)>]" -> "OSexIntegrationFirstBarQuest".
    [[nodiscard]] std::string QuestTagOf(std::string_view a_client);

    // The widget's placement key: "<script>|<source>" for single-instance widgets (preserving existing saved
    // places), and "<script>|<source>|<questTag>" when multiple widgets share the same script and movie
    // (such as OStim Standalone's three OSexBar quests).
    [[nodiscard]] std::string WidgetKeyOf(std::string_view a_script, std::string_view a_source, std::string_view a_client, bool a_duplicate);

    class Ids
    {
    public:
        static constexpr int kCount = 128;  // SkyUI's limit: IDs 0 to 127

        // The ID for the widget a_key names. The same key again gets the same ID. A new key gets a_saved (the ID
        // in its save) when that is free, so its path in the HUD stays the same from one load to the next, or
        // else the first free ID; -1 when all are taken.
        int Take(const std::string& a_key, int a_saved);

        // Every ID free again: before a game is loaded.
        void Clear();

        // Who holds a_id; empty when no one does.
        [[nodiscard]] const std::string& Holder(int a_id) const;

    private:
        std::array<std::string, kCount> _holders{};  // empty: free
    };
}
