#include "core/ControlGroups.h"

#include <vector>

#include "surfaces/quickloot/Model.h"

namespace Lodestar::Core::ControlGroups
{
    namespace
    {
        using UEFlag = RE::UserEvents::USER_EVENT_FLAG;

        // The bits handed out and not given back.
        std::uint32_t g_reserved = 0;
    }

    UEFlag Reserve()
    {
        auto* controls = RE::ControlMap::GetSingleton();
        if (!controls) {
            return UEFlag::kNone;
        }
        // Whether the game has a bit switched on does not matter: it switches on only the groups it names, and a
        // caller switches its own off while it takes keys. INPUT_DEVICES::kTotal is VR's count in a build for every
        // runtime: a context of SE's or AE's holds fewer lists, and the runtime says how many.
        std::vector<std::uint32_t> groups{ g_reserved };
        const std::size_t          lists = RE::ControlMap::InputContext::GetNumDeviceMappings();
        for (std::uint32_t context = 0; context < RE::UserEvents::INPUT_CONTEXT_ID::kTotal; ++context) {
            const auto* mappings = controls->controlMap[context];
            for (std::size_t device = 0; mappings && device < lists; ++device) {
                for (const auto& mapping : mappings->deviceMappings[device]) {
                    groups.push_back(mapping.userEventGroupFlag.underlying());
                }
            }
        }
        const auto bit = QuickLoot::FreeGroupBit(groups);
        if (!bit) {
            return UEFlag::kNone;
        }
        g_reserved |= *bit;
        return static_cast<UEFlag>(*bit);
    }

    void Release(UEFlag a_bit)
    {
        g_reserved &= ~static_cast<std::uint32_t>(a_bit);
    }
}
