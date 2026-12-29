#include "core/Preview3D.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "core/Frame.h"

namespace Lodestar::Core::Preview3D
{
    namespace
    {
        // Binary-exact layouts of RE::MouseMoveEvent and RE::ThumbstickEvent with genuine engine vtables,
        // so we can invoke Inventory3DManager's native ProcessMouseMove / ProcessThumbstick handlers directly
        // while Magelight UI owns Win32/XInput input.
        struct SyntheticMouseMove
        {
            std::uintptr_t       vtable = REL::Relocation<std::uintptr_t>{ RE::VTABLE_MouseMoveEvent[0] }.address();
            RE::INPUT_DEVICE     device = RE::INPUT_DEVICE::kMouse;
            RE::INPUT_EVENT_TYPE eventType = RE::INPUT_EVENT_TYPE::kMouseMove;
            RE::InputEvent*      next = nullptr;
            RE::BSFixedString    userEvent;
            std::uint32_t        idCode = 0;
            std::uint32_t        pad24 = 0;
            std::int32_t         mouseInputX = 0;
            std::int32_t         mouseInputY = 0;
        };
        static_assert(sizeof(SyntheticMouseMove) == sizeof(RE::MouseMoveEvent));
        static_assert(offsetof(SyntheticMouseMove, mouseInputX) == offsetof(RE::MouseMoveEvent, mouseInputX));
        static_assert(offsetof(SyntheticMouseMove, mouseInputY) == offsetof(RE::MouseMoveEvent, mouseInputY));

        struct SyntheticThumbstick
        {
            std::uintptr_t       vtable = REL::Relocation<std::uintptr_t>{ RE::VTABLE_ThumbstickEvent[0] }.address();
            RE::INPUT_DEVICE     device = RE::INPUT_DEVICE::kGamepad;
            RE::INPUT_EVENT_TYPE eventType = RE::INPUT_EVENT_TYPE::kThumbstick;
            RE::InputEvent*      next = nullptr;
            RE::BSFixedString    userEvent;
            std::uint32_t        idCode = RE::ThumbstickEvent::InputType::kRightThumbstick;
            std::uint32_t        pad24 = 0;
            float                xValue = 0.0f;
            float                yValue = 0.0f;
        };
        static_assert(sizeof(SyntheticThumbstick) == sizeof(RE::ThumbstickEvent));
        static_assert(offsetof(SyntheticThumbstick, xValue) == offsetof(RE::ThumbstickEvent, xValue));
        static_assert(offsetof(SyntheticThumbstick, yValue) == offsetof(RE::ThumbstickEvent, yValue));

        void RotateModelFallback(RE::Inventory3DManager& a_mgr, float a_yawRad, float a_pitchRad)
        {
            auto& models = a_mgr.GetRuntimeData().loadedModels;
            if (models.empty()) {
                return;
            }
            auto* obj = models.back().spModel.get();
            if (!obj) {
                return;
            }
            RE::NiMatrix3 yaw;
            yaw.MakeZRotation(a_yawRad);
            RE::NiMatrix3 pitch;
            pitch.MakeXRotation(a_pitchRad);
            obj->local.rotate = pitch * yaw * obj->local.rotate;
        }

        constexpr float kStickDeadzone = 0.18f;

        class PadTicker final : public Frame::Tick
        {
        public:
            void OnFrame() override
            {
                if (!HasModel()) {
                    return;
                }
                auto* input = RE::BSInputDeviceManager::GetSingleton();
                auto* pad = input ? input->GetGamepad() : nullptr;
                if (!pad || !pad->IsEnabled()) {
                    return;
                }
                const auto* winPad = skyrim_cast<RE::BSWin32GamepadDevice*>(pad);
                if (!winPad) {
                    return;
                }
                const auto& rt = winPad->GetRuntimeData();
                const float rx = rt.currentRX;
                const float ry = rt.currentRY;
                if (std::hypot(rx, ry) > kStickDeadzone) {
                    RotateThumbstick(rx, ry);
                }
            }
        };

        PadTicker g_padTicker;
        int       g_padRefs = 0;

        struct ZoomIniBackup
        {
            bool  captured = false;
            float zoomX = 0.0f;
            float zoomY = 0.0f;
            float zoomZ = 0.0f;
            float zoomScale = 1.0f;
        };

        ZoomIniBackup g_zoomIni;
        bool          g_loggedZoom = false;

        RE::Setting* GetIni(const char* a_name)
        {
            auto* ini = RE::INISettingCollection::GetSingleton();
            return ini ? ini->GetSetting(a_name) : nullptr;
        }

        void CaptureZoomIni()
        {
            if (g_zoomIni.captured) {
                return;
            }
            if (auto* sx = GetIni("fInventory3DItemZoomX:Interface")) {
                g_zoomIni.zoomX = sx->data.f;
            }
            if (auto* sy = GetIni("fInventory3DItemZoomY:Interface")) {
                g_zoomIni.zoomY = sy->data.f;
            }
            if (auto* sz = GetIni("fInventory3DItemZoomZ:Interface")) {
                g_zoomIni.zoomZ = sz->data.f;
            }
            if (auto* ss = GetIni("fInventory3DItemZoomScale:Interface")) {
                g_zoomIni.zoomScale = ss->data.f;
            }
            g_zoomIni.captured = true;
        }

        void ApplyInPlaceZoomIni(const RE::Inventory3DManager& a_mgr)
        {
            CaptureZoomIni();
            // Pin zoomed target coordinates to the item's current unzoomed position so
            // ToggleItemZoom scales the model in place instead of sliding it toward screen center.
            if (auto* sx = GetIni("fInventory3DItemZoomX:Interface")) {
                sx->data.f = a_mgr.itemPos.x;
            }
            if (auto* sy = GetIni("fInventory3DItemZoomY:Interface")) {
                sy->data.f = a_mgr.itemPos.y;
            }
            if (auto* sz = GetIni("fInventory3DItemZoomZ:Interface")) {
                sz->data.f = a_mgr.itemPos.z;
            }
            if (auto* ss = GetIni("fInventory3DItemZoomScale:Interface")) {
                const float baseScale = a_mgr.itemScale > 0.01f ? a_mgr.itemScale : 1.0f;
                ss->data.f = (std::max)(g_zoomIni.zoomScale, baseScale * 1.75f);
            }
        }

        void RestoreZoomIni()
        {
            if (!g_zoomIni.captured) {
                return;
            }
            if (auto* sx = GetIni("fInventory3DItemZoomX:Interface")) {
                sx->data.f = g_zoomIni.zoomX;
            }
            if (auto* sy = GetIni("fInventory3DItemZoomY:Interface")) {
                sy->data.f = g_zoomIni.zoomY;
            }
            if (auto* sz = GetIni("fInventory3DItemZoomZ:Interface")) {
                sz->data.f = g_zoomIni.zoomZ;
            }
            if (auto* ss = GetIni("fInventory3DItemZoomScale:Interface")) {
                ss->data.f = g_zoomIni.zoomScale;
            }
        }
    }

    bool HasModel()
    {
        auto* mgr = RE::Inventory3DManager::GetSingleton();
        return mgr && !mgr->GetRuntimeData().loadedModels.empty();
    }

    bool IsZoomed()
    {
        auto* mgr = RE::Inventory3DManager::GetSingleton();
        if (!mgr) {
            return false;
        }
        const auto& rt = mgr->GetRuntimeData();
        return !rt.loadedModels.empty() && rt.startedZoom;
    }

    bool RotateMouse(std::int32_t a_dx, std::int32_t a_dy)
    {
        if (a_dx == 0 && a_dy == 0) {
            return false;
        }
        auto* mgr = RE::Inventory3DManager::GetSingleton();
        if (!mgr) {
            return false;
        }
        auto& rt = mgr->GetRuntimeData();
        if (rt.loadedModels.empty()) {
            return false;
        }

        const bool hadInput = rt.enableUserInput;
        rt.enableUserInput = true;

        SyntheticMouseMove ev;
        if (auto* ue = RE::UserEvents::GetSingleton()) {
            ev.userEvent = ue->rotate;
        }
        ev.mouseInputX = a_dx;
        ev.mouseInputY = a_dy;

        RE::Inventory3DManager::SetMouseRotation(true);
        const bool handled = mgr->ProcessMouseMove(reinterpret_cast<RE::MouseMoveEvent*>(&ev));
        RE::Inventory3DManager::SetMouseRotation(false);

        if (!handled) {
            RotateModelFallback(*mgr, static_cast<float>(a_dx) * 0.008f, static_cast<float>(a_dy) * 0.008f);
        }

        rt.enableUserInput = hadInput;
        return true;
    }

    bool RotateThumbstick(float a_x, float a_y)
    {
        if (a_x == 0.0f && a_y == 0.0f) {
            return false;
        }
        auto* mgr = RE::Inventory3DManager::GetSingleton();
        if (!mgr) {
            return false;
        }
        auto& rt = mgr->GetRuntimeData();
        if (rt.loadedModels.empty()) {
            return false;
        }

        const bool hadInput = rt.enableUserInput;
        rt.enableUserInput = true;

        SyntheticThumbstick ev;
        if (auto* ue = RE::UserEvents::GetSingleton()) {
            ev.userEvent = ue->rotate;
        }
        ev.xValue = a_x;
        ev.yValue = a_y;

        const bool handled = mgr->ProcessThumbstick(reinterpret_cast<RE::ThumbstickEvent*>(&ev));
        if (!handled) {
            RotateModelFallback(*mgr, a_x * 0.055f, -a_y * 0.055f);
        }

        rt.enableUserInput = hadInput;
        return true;
    }

    bool ToggleZoom()
    {
        return SetZoom(!IsZoomed());
    }

    bool SetZoom(bool a_zoomed)
    {
        auto* mgr = RE::Inventory3DManager::GetSingleton();
        if (!mgr) {
            if (!a_zoomed) {
                RestoreZoomIni();
            }
            return false;
        }
        auto& rt = mgr->GetRuntimeData();
        if (rt.loadedModels.empty()) {
            if (!a_zoomed) {
                RestoreZoomIni();
            }
            return false;
        }
        if (rt.startedZoom == a_zoomed) {
            if (!a_zoomed) {
                RestoreZoomIni();
            }
            return rt.startedZoom;
        }

        if (a_zoomed) {
            ApplyInPlaceZoomIni(*mgr);
        }

        const bool hadInput = rt.enableUserInput;
        rt.enableUserInput = true;
        const bool ret = mgr->ToggleItemZoom();
        rt.enableUserInput = hadInput;

        const bool nowZoomed = rt.startedZoom;
        if (!nowZoomed) {
            RestoreZoomIni();
        }

        if (!g_loggedZoom) {
            g_loggedZoom = true;
            spdlog::info(
                "Preview3D zoom={} ret={} pos=({:.2f},{:.2f},{:.2f}) scale={:.2f} "
                "iniOrig=({:.2f},{:.2f},{:.2f},s={:.2f}) zoomDist={:.2f} zoomProg={:.2f} "
                "unk159={} startedZoom={}",
                nowZoomed, ret,
                mgr->itemPos.x, mgr->itemPos.y, mgr->itemPos.z, mgr->itemScale,
                g_zoomIni.zoomX, g_zoomIni.zoomY, g_zoomIni.zoomZ, g_zoomIni.zoomScale,
                rt.zoomDistance, rt.zoomProgress,
                rt.unk159, rt.startedZoom);
        }
        return nowZoomed;
    }

    void ResetZoom()
    {
        SetZoom(false);
    }

    void AcquirePad()
    {
        if (g_padRefs++ == 0) {
            Frame::Use(g_padTicker);
        }
    }

    void ReleasePad()
    {
        if (g_padRefs > 0 && --g_padRefs == 0) {
            Frame::Unuse(g_padTicker);
            RestoreZoomIni();
        }
    }
}
