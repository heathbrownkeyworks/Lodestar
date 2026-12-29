#include "surfaces/compass/FloatingMarkers.h"
#include "surfaces/compass/FloatingMarkersRules.h"

namespace Lodestar::Compass::Floating
{
    namespace
    {
        constexpr std::size_t  kMaxTargets = 64;
        constexpr std::int32_t kOverlayDepthBase = 1000;
        constexpr const char*  kHaloUrl = "Lodestar/map/found-halo.dds";
        constexpr const char*  kQuestUrl = "Lodestar/markers/quest-marker.dds";
        constexpr const char*  kDoorUrl = "Lodestar/markers/map-door.dds";

        struct SlotState
        {
            bool       veiled = false;
            double     savedAlpha = 100.0;
            bool       hasLayout = false;
            MarkerKind layoutKind = MarkerKind::kQuest;
            bool       boundsWereValid = false;
            bool       haloPlaced = false;
            bool       iconPlaced = false;
        };

        std::atomic_bool                     g_hooked{ false };
        std::atomic_bool                     g_enabled{ false };
        std::atomic_bool                     g_resetRequested{ false };
        REL::Relocation<void(RE::HUDObject*)> g_origUpdate;

        // Touched only from FloatingQuestMarker::Update (HUD thread).
        RE::GFxMovie*        g_movie = nullptr;
        Bounds               g_boundsQuest{};
        Bounds               g_boundsDoor{};
        std::vector<SlotState> g_slots;
        bool                 g_loggedDress = false;

        [[nodiscard]] double Number(const RE::GFxValue& a_obj, const char* a_member)
        {
            RE::GFxValue value;
            return a_obj.GetMember(a_member, &value) && value.IsNumber() ? value.GetNumber() : 0.0;
        }

        [[nodiscard]] std::string TargetName(std::size_t a_index)
        {
            return "target" + std::to_string(a_index);
        }

        [[nodiscard]] std::string OverlayName(std::size_t a_index)
        {
            return "lodestar_target" + std::to_string(a_index);
        }

        void RemoveOverlay(RE::GFxValue& a_container, std::size_t a_index)
        {
            RE::GFxValue overlay;
            if (a_container.GetMember(OverlayName(a_index).c_str(), &overlay) && overlay.IsDisplayObject()) {
                overlay.Invoke("removeMovieClip");
            }
        }

        bool EnsureChild(RE::GFxValue& a_overlay, const char* a_childName, std::int32_t a_depth, const char* a_url, double a_alpha,
            RE::GFxValue& a_out)
        {
            if (a_overlay.GetMember(a_childName, &a_out) && a_out.IsDisplayObject()) {
                return true;
            }
            if (!a_overlay.CreateEmptyMovieClip(&a_out, a_childName, a_depth)) {
                return false;
            }
            if (a_alpha < 100.0) {
                RE::GFxValue::DisplayInfo info;
                info.SetAlpha(a_alpha);
                a_out.SetDisplayInfo(info);
            }
            const RE::GFxValue args[] = { RE::GFxValue{ a_url } };
            a_out.Invoke("loadMovie", nullptr, args, 1);
            return true;
        }

        bool EnsureOverlay(RE::GFxValue& a_container, std::size_t a_index, MarkerKind a_kind, RE::GFxValue& a_overlay)
        {
            const std::string name = OverlayName(a_index);
            if (!a_container.GetMember(name.c_str(), &a_overlay) || !a_overlay.IsDisplayObject()) {
                if (!a_container.CreateEmptyMovieClip(&a_overlay, name.c_str(), kOverlayDepthBase + static_cast<std::int32_t>(a_index))) {
                    return false;
                }
                a_overlay.SetMember("hitTestDisable", RE::GFxValue{ true });
            }
            RE::GFxValue child;
            EnsureChild(a_overlay, "halo", 1, kHaloUrl, kHaloAlpha, child);
            if (a_kind == MarkerKind::kDoor) {
                EnsureChild(a_overlay, "door", 3, kDoorUrl, 100.0, child);
            } else {
                EnsureChild(a_overlay, "quest", 2, kQuestUrl, 100.0, child);
            }
            return true;
        }

        bool IsClipLoaded(RE::GFxValue& a_clip)
        {
            RE::GFxValue::DisplayInfo info;
            a_clip.GetDisplayInfo(&info);
            using Flag = RE::GFxValue::DisplayInfo::Flag;
            if (info.IsFlagSet(Flag::kXScale) && info.GetXScale() <= 0.0) {
                return false;
            }
            RE::GFxValue width;
            return a_clip.GetMember("_width", &width) && width.IsNumber() && width.GetNumber() > 0.0;
        }

        void ApplyPlacement(RE::GFxValue& a_clip, const Placement& a_placement, std::optional<double> a_alpha = std::nullopt)
        {
            RE::GFxValue::DisplayInfo info;
            info.SetPosition(a_placement.x, a_placement.y);
            info.SetScale(a_placement.scalePct, a_placement.scalePct);
            if (a_alpha) {
                info.SetAlpha(*a_alpha);
            }
            a_clip.SetDisplayInfo(info);
        }

        void UpdateThunk(RE::HUDObject* a_this)
        {
            if (!a_this || !a_this->view) {
                if (g_origUpdate.address()) {
                    g_origUpdate(a_this);
                }
                return;
            }

            RE::GFxValue container;
            bool         hasContainer = a_this->view->GetVariable(&container, "_root.HUDMovieBaseInstance.FloatingQuestMarkerInstance") &&
                                        container.IsDisplayObject();
            if (!hasContainer && a_this->root.IsDisplayObject()) {
                hasContainer = a_this->root.GetMember("FloatingQuestMarkerInstance", &container) && container.IsDisplayObject();
            }
            if (!hasContainer) {
                g_origUpdate(a_this);
                return;
            }

            if (g_movie != a_this->view.get() || g_resetRequested.exchange(false, std::memory_order_acq_rel)) {
                g_movie = a_this->view.get();
                g_boundsQuest = {};
                g_boundsDoor = {};
                g_slots.clear();
                g_loggedDress = false;
            }

            // Pre-update: restore vanilla _alpha so Skyrim's FloatingQuestMarker::Update() reads its own state.
            for (std::size_t i = 0; i < g_slots.size(); ++i) {
                if (!g_slots[i].veiled) {
                    continue;
                }
                RE::GFxValue target;
                if (container.GetMember(TargetName(i).c_str(), &target) && target.IsDisplayObject()) {
                    RE::GFxValue::DisplayInfo restore;
                    restore.SetAlpha(g_slots[i].savedAlpha);
                    target.SetDisplayInfo(restore);
                }
            }

            g_origUpdate(a_this);

            if (!g_enabled.load(std::memory_order_acquire)) {
                for (std::size_t i = 0; i < g_slots.size(); ++i) {
                    RemoveOverlay(container, i);
                }
                g_slots.clear();
                return;
            }

            // Post-update: veil vanilla target%i and mirror its transform onto lodestar_target%i.
            std::size_t missingStreak = 0;
            std::size_t highestSeen = 0;
            for (std::size_t i = 0; i < kMaxTargets; ++i) {
                RE::GFxValue target;
                if (!container.GetMember(TargetName(i).c_str(), &target) || !target.IsDisplayObject()) {
                    if (i < g_slots.size()) {
                        RemoveOverlay(container, i);
                        g_slots[i].veiled = false;
                        g_slots[i].hasLayout = false;
                    } else if (++missingStreak >= 4) {
                        break;
                    }
                    continue;
                }

                missingStreak = 0;
                highestSeen = i + 1;
                if (i >= g_slots.size()) {
                    g_slots.resize(i + 1);
                }
                SlotState& slot = g_slots[i];

                RE::GFxValue::DisplayInfo info;
                target.GetDisplayInfo(&info);
                using Flag = RE::GFxValue::DisplayInfo::Flag;
                const bool   visible = info.IsFlagSet(Flag::kVisible) ? info.GetVisible() : true;
                const double alpha = info.IsFlagSet(Flag::kAlpha) ? info.GetAlpha() : 100.0;
                const double x = info.IsFlagSet(Flag::kX) ? info.GetX() : 0.0;
                const double y = info.IsFlagSet(Flag::kY) ? info.GetY() : 0.0;
                const double xscale = info.IsFlagSet(Flag::kXScale) ? info.GetXScale() : 100.0;
                const double yscale = info.IsFlagSet(Flag::kYScale) ? info.GetYScale() : 100.0;

                RE::GFxValue frameVal;
                const int        frame = target.GetMember("_currentframe", &frameVal) && frameVal.IsNumber() ?
                                             static_cast<int>(frameVal.GetNumber()) :
                                             1;
                const MarkerKind kind = KindFromFrame(frame);
                Bounds&          cachedBounds = (kind == MarkerKind::kDoor) ? g_boundsDoor : g_boundsQuest;

                if (visible && !cachedBounds.valid) {
                    RE::GFxValue boundsObj;
                    RE::GFxValue space[] = { target };
                    if (target.Invoke("getBounds", &boundsObj, space, 1) && boundsObj.IsObject()) {
                        if (const auto measured = MeasureBounds(Number(boundsObj, "xMin"), Number(boundsObj, "yMin"),
                                Number(boundsObj, "xMax"), Number(boundsObj, "yMax"))) {
                            cachedBounds = *measured;
                        }
                    }
                }

                slot.savedAlpha = alpha;
                slot.veiled = true;
                RE::GFxValue::DisplayInfo hide;
                hide.SetAlpha(0.0);
                target.SetDisplayInfo(hide);

                RE::GFxValue overlay;
                if (!EnsureOverlay(container, i, kind, overlay)) {
                    continue;
                }

                const bool needLayout = !slot.hasLayout || slot.layoutKind != kind || (cachedBounds.valid && !slot.boundsWereValid);
                const bool isDoor = (kind == MarkerKind::kDoor);
                if (needLayout) {
                    slot.hasLayout = true;
                    slot.layoutKind = kind;
                    slot.boundsWereValid = cachedBounds.valid;
                    slot.haloPlaced = false;
                    slot.iconPlaced = false;
                }

                const OverlayLayout layout = LayoutFor(cachedBounds, kind);

                // Always keep the inactive clip hidden if it was previously created (e.g. slot changed kind),
                // so async Scaleform loadMovie completion can never resurrect it at default scale/visibility.
                RE::GFxValue inactive;
                if (overlay.GetMember(isDoor ? "quest" : "door", &inactive) && inactive.IsDisplayObject()) {
                    RE::GFxValue::DisplayInfo vis;
                    vis.SetVisible(false);
                    inactive.SetDisplayInfo(vis);
                }

                RE::GFxValue halo;
                if (overlay.GetMember("halo", &halo) && halo.IsDisplayObject()) {
                    const bool loaded = IsClipLoaded(halo);
                    if (needLayout || (loaded && !slot.haloPlaced)) {
                        ApplyPlacement(halo, layout.halo, kHaloAlpha);
                        if (loaded) {
                            slot.haloPlaced = true;
                        }
                    }
                }

                RE::GFxValue active;
                if (overlay.GetMember(isDoor ? "door" : "quest", &active) && active.IsDisplayObject()) {
                    const bool loaded = IsClipLoaded(active);
                    if (needLayout || (loaded && !slot.iconPlaced)) {
                        ApplyPlacement(active, layout.icon, 100.0);
                        if (loaded) {
                            slot.iconPlaced = true;
                        }
                    }
                    RE::GFxValue::DisplayInfo vis;
                    vis.SetVisible(true);
                    active.SetDisplayInfo(vis);
                }

                RE::GFxValue::DisplayInfo out;
                out.SetPosition(x, y);
                out.SetScale(xscale, yscale);
                out.SetAlpha(alpha);
                out.SetVisible(visible);
                overlay.SetDisplayInfo(out);

                if (!g_loggedDress) {
                    g_loggedDress = true;
                    SKSE::log::debug("[compass] dressed floating quest marker target{} (frame={}, kind={}, center={:.1f},{:.1f}, size={:.1f}, valid={})",
                        i, frame, kind == MarkerKind::kDoor ? "door" : "quest", cachedBounds.cx, cachedBounds.cy, cachedBounds.measured,
                        cachedBounds.valid);
                }
            }

            if (g_slots.size() > highestSeen) {
                g_slots.resize(highestSeen);
            }
        }

        void EnsureHookInstalled()
        {
            if (REL::Module::IsVR()) {
                return;
            }
            if (!g_hooked.exchange(true, std::memory_order_acq_rel)) {
                REL::Relocation<std::uintptr_t> vtable{ RE::VTABLE_FloatingQuestMarker[0] };
                g_origUpdate = vtable.write_vfunc(0x1, UpdateThunk);
                SKSE::log::info("[compass] installed FloatingQuestMarker::Update hook for Lodestar floating quest/door markers");
            }
        }
    }

    void SetEnabled(bool a_on)
    {
        g_enabled.store(a_on, std::memory_order_release);
        if (a_on) {
            EnsureHookInstalled();
        }
    }

    void Reset()
    {
        g_resetRequested.store(true, std::memory_order_release);
    }
}
