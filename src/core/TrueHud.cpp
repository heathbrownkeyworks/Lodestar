#include "core/TrueHud.h"

#include <atomic>
#include <cstring>
#include <filesystem>
#include <functional>
#include <mutex>
#include <queue>
#include <type_traits>
#include <unordered_set>

// Exact binary-compatible subset of ersh1/TrueHUD src/TrueHUDAPI.h.
// CRITICAL: IVTrueHUD1..IVTrueHUD4 intentionally have NO virtual destructor so all 37 vtable slots
// match upstream TrueHUD.dll verbatim.
namespace TRUEHUD_API
{
    enum class InterfaceVersion : std::uint8_t
    {
        V1,
        V2,
        V3,
        V4
    };

    enum class APIResult : std::uint8_t
    {
        OK,
        NotOwner,
        MustKeep,
        AlreadyGiven,
        AlreadyTaken,
        WidgetFailedToLoad,
        BadThread,
    };

    enum class WidgetRemovalMode : std::uint8_t
    {
        Immediate,
        Normal,
        Delayed
    };

    enum class PlayerWidgetBarType : std::uint8_t
    {
        HealthBar,
        MagickaBar,
        StaminaBar,
        SpecialBar
    };

    enum class BarColorType : std::uint8_t
    {
        BarColor,
        PhantomColor,
        BackgroundColor,
        PenaltyColor,
        FlashColor
    };

    using SpecialResourceCallback = std::function<float(RE::Actor* a_actor)>;
    using APIResultCallback = std::function<void(APIResult)>;

    class WidgetBase
    {
    public:
        using WidgetTask = std::function<void()>;
        using Lock = std::recursive_mutex;
        using Locker = std::lock_guard<Lock>;

        enum WidgetState : std::uint8_t
        {
            kActive = 0,
            kPendingHide = 1,
            kHidden = 2,
            kDelayedRemoval = 3,
            kPendingRemoval = 4,
            kRemoved = 5
        };

        WidgetBase() = default;
        virtual ~WidgetBase() = default;

        virtual void Update(float a_deltaTime) = 0;
        virtual void Initialize() = 0;
        virtual void Dispose() = 0;
        virtual void SetWidgetState(WidgetState a_newWidgetState) { _widgetState = a_newWidgetState; }

        RE::GPtr<RE::GFxMovieView> _view;
        RE::GFxValue               _object;
        std::uint32_t              _widgetID = 0;
        mutable Lock               _lock;
        std::queue<WidgetTask>     _taskQueue;
        WidgetState                _widgetState = WidgetState::kHidden;
        float                      _depth = 0.0f;
    };

    class IVTrueHUD1
    {
    public:
        [[nodiscard]] virtual unsigned long     GetTrueHUDThreadId() const noexcept = 0;
        [[nodiscard]] virtual APIResult         RequestTargetControl(SKSE::PluginHandle a_myPluginHandle) noexcept = 0;
        [[nodiscard]] virtual APIResult         RequestSpecialResourceBarsControl(SKSE::PluginHandle a_myPluginHandle) noexcept = 0;
        virtual APIResult                       SetTarget(SKSE::PluginHandle a_myPluginHandle, RE::ActorHandle a_actorHandle) noexcept = 0;
        virtual APIResult                       SetSoftTarget(SKSE::PluginHandle a_myPluginHandle, RE::ActorHandle a_actorHandle) noexcept = 0;
        virtual void                            AddActorInfoBar(RE::ActorHandle a_actorHandle) noexcept = 0;
        virtual void                            RemoveActorInfoBar(RE::ActorHandle a_actorHandle, WidgetRemovalMode a_removalMode) noexcept = 0;
        virtual void                            AddBoss(RE::ActorHandle a_actorHandle) noexcept = 0;
        virtual void                            RemoveBoss(RE::ActorHandle a_actorHandle, WidgetRemovalMode a_removalMode) noexcept = 0;
        virtual void                            FlashActorValue(RE::ActorHandle a_actorHandle, RE::ActorValue a_actorValue, bool a_bLong) noexcept = 0;
        virtual APIResult                       FlashActorSpecialBar(SKSE::PluginHandle a_myPluginHandle, RE::ActorHandle a_actorHandle, bool a_bLong) noexcept = 0;
        virtual APIResult                       RegisterSpecialResourceFunctions(SKSE::PluginHandle a_myPluginHandle, SpecialResourceCallback&& a_getCurrentSpecialResource, SpecialResourceCallback&& a_getMaxSpecialResource, bool a_bSpecialMode, bool a_bDisplaySpecialForPlayer = true) noexcept = 0;
        virtual void                            LoadCustomWidgets(SKSE::PluginHandle a_myPluginHandle, std::string_view a_filePath, APIResultCallback&& a_successCallback) noexcept = 0;
        virtual void                            RegisterNewWidgetType(SKSE::PluginHandle a_myPluginHandle, std::uint32_t a_widgetType) noexcept = 0;
        virtual void                            AddWidget(SKSE::PluginHandle a_myPluginHandle, std::uint32_t a_widgetType, std::uint32_t a_widgetID, std::string_view a_symbolIdentifier, std::shared_ptr<WidgetBase> a_widget) noexcept = 0;
        virtual void                            RemoveWidget(SKSE::PluginHandle a_myPluginHandle, std::uint32_t a_widgetType, std::uint32_t a_widgetID, WidgetRemovalMode a_removalMode) noexcept = 0;
        virtual SKSE::PluginHandle              GetTargetControlOwner() const noexcept = 0;
        virtual SKSE::PluginHandle              GetPlayerWidgetBarColorsControlOwner() const noexcept = 0;
        virtual SKSE::PluginHandle              GetSpecialResourceBarControlOwner() const noexcept = 0;
        virtual APIResult                       ReleaseTargetControl(SKSE::PluginHandle a_myPluginHandle) noexcept = 0;
        virtual APIResult                       ReleaseSpecialResourceBarControl(SKSE::PluginHandle a_myPluginHandle) noexcept = 0;
    };

    class IVTrueHUD2 : public IVTrueHUD1
    {
    public:
        virtual void OverrideBarColor(RE::ActorHandle a_actorHandle, RE::ActorValue a_actorValue, BarColorType a_colorType, std::uint32_t a_color) noexcept = 0;
        virtual void OverrideSpecialBarColor(RE::ActorHandle a_actorHandle, BarColorType a_colorType, std::uint32_t a_color) noexcept = 0;
        virtual void RevertBarColor(RE::ActorHandle a_actorHandle, RE::ActorValue a_actorValue, BarColorType a_colorType) noexcept = 0;
        virtual void RevertSpecialBarColor(RE::ActorHandle a_actorHandle, BarColorType a_colorType) noexcept = 0;
    };

    class IVTrueHUD3 : public IVTrueHUD2
    {
    public:
        virtual void               DrawLine(const RE::NiPoint3& a_start, const RE::NiPoint3& a_end, float a_duration = 0.f, std::uint32_t a_color = 0xFF0000FF, float a_thickness = 1.f) noexcept = 0;
        virtual void               DrawPoint(const RE::NiPoint3& a_position, float a_size, float a_duration = 0.f, std::uint32_t a_color = 0xFF0000FF) noexcept = 0;
        virtual void               DrawArrow(const RE::NiPoint3& a_start, const RE::NiPoint3& a_end, float a_size = 10.f, float a_duration = 0.f, std::uint32_t a_color = 0xFF0000FF, float a_thickness = 1.f) noexcept = 0;
        virtual void               DrawBox(const RE::NiPoint3& a_center, const RE::NiPoint3& a_extent, const RE::NiQuaternion& a_rotation, float a_duration = 0.f, std::uint32_t a_color = 0xFF0000FF, float a_thickness = 1.f) noexcept = 0;
        virtual void               DrawCircle(const RE::NiPoint3& a_center, const RE::NiPoint3& a_x, const RE::NiPoint3& a_y, float a_radius, std::uint32_t a_segments, float a_duration = 0.f, std::uint32_t a_color = 0xFF0000FF, float a_thickness = 1.f) noexcept = 0;
        virtual void               DrawHalfCircle(const RE::NiPoint3& a_center, const RE::NiPoint3& a_x, const RE::NiPoint3& a_y, float a_radius, std::uint32_t a_segments, float a_duration = 0.f, std::uint32_t a_color = 0xFF0000FF, float a_thickness = 1.f) noexcept = 0;
        virtual void               DrawSphere(const RE::NiPoint3& a_origin, float a_radius, std::uint32_t a_segments = 16, float a_duration = 0.f, std::uint32_t a_color = 0xFF0000FF, float a_thickness = 1.f) noexcept = 0;
        virtual void               DrawCylinder(const RE::NiPoint3& a_start, const RE::NiPoint3& a_end, float a_radius, std::uint32_t a_segments, float a_duration = 0.f, std::uint32_t a_color = 0xFF0000FF, float a_thickness = 1.f) noexcept = 0;
        virtual void               DrawCone(const RE::NiPoint3& a_origin, const RE::NiPoint3& a_direction, float a_length, float a_angleWidth, float a_angleHeight, std::uint32_t a_segments, float a_duration = 0.f, std::uint32_t a_color = 0xFF0000FF, float a_thickness = 1.f) noexcept = 0;
        virtual void               DrawCapsule(const RE::NiPoint3& a_origin, float a_halfHeight, float a_radius, const RE::NiQuaternion& a_rotation, float a_duration = 0.f, std::uint32_t a_color = 0xFF0000FF, float a_thickness = 1.f) noexcept = 0;
        [[nodiscard]] virtual bool HasInfoBar(RE::ActorHandle a_actorHandle, bool a_bFloatingOnly = false) const noexcept = 0;
    };

    class IVTrueHUD4 : public IVTrueHUD3
    {
    public:
        virtual void DrawCapsule(const RE::NiPoint3& a_vertexA, const RE::NiPoint3& a_vertexB, float a_radius, float a_duration = 0.f, std::uint32_t a_color = 0xFF0000FF, float a_thickness = 1.f) noexcept = 0;
    };
}

namespace Lodestar::Core::TrueHud
{
    namespace
    {
        static_assert(sizeof(RE::ActorHandle) == 4 && !std::is_aggregate_v<RE::ActorHandle>);
        static_assert(sizeof(RE::ActorValue) == 4);
        static_assert(sizeof(TRUEHUD_API::InterfaceVersion) == 1);
        static_assert(sizeof(TRUEHUD_API::APIResult) == 1);
        static_assert(sizeof(TRUEHUD_API::BarColorType) == 1);
        static_assert(sizeof(TRUEHUD_API::WidgetRemovalMode) == 1);
        static_assert(SKSE::kInvalidPluginHandle == TrueHudRules::kNoOwner);

        using SetProviderFn = void (*)(void* (*)(std::uint8_t));

        std::atomic_bool                 g_realPresent{ false };
        std::atomic_bool                 g_active{ false };
        std::atomic_bool                 g_hasSpecial{ false };
        std::atomic<unsigned long>       g_mainThreadId{ 0 };
        HMODULE                          g_standIn = nullptr;

        std::mutex                            g_lock;
        TrueHudRules::RegistryState           g_state;
        TRUEHUD_API::SpecialResourceCallback  g_getCurrent;
        TRUEHUD_API::SpecialResourceCallback  g_getMax;
        bool                                  g_specialMode = false;
        bool                                  g_displayForPlayer = true;
        std::unordered_set<std::uint32_t>     g_visiblePlates;
        std::uint32_t                         g_visibleTarget = 0;

        TRUEHUD_API::APIResult ToApiResult(TrueHudRules::ControlResult a_res) noexcept
        {
            switch (a_res) {
            case TrueHudRules::ControlResult::kOk:
                return TRUEHUD_API::APIResult::OK;
            case TrueHudRules::ControlResult::kNotOwner:
                return TRUEHUD_API::APIResult::NotOwner;
            case TrueHudRules::ControlResult::kAlreadyGiven:
                return TRUEHUD_API::APIResult::AlreadyGiven;
            case TrueHudRules::ControlResult::kAlreadyTaken:
                return TRUEHUD_API::APIResult::AlreadyTaken;
            }
            return TRUEHUD_API::APIResult::NotOwner;
        }

        std::optional<TrueHudRules::BarSlot> ToBarSlot(RE::ActorValue a_av) noexcept
        {
            switch (a_av) {
            case RE::ActorValue::kHealth:
                return TrueHudRules::BarSlot::kHealth;
            case RE::ActorValue::kMagicka:
                return TrueHudRules::BarSlot::kMagicka;
            case RE::ActorValue::kStamina:
                return TrueHudRules::BarSlot::kStamina;
            default:
                return std::nullopt;
            }
        }

        TrueHudRules::ColorKind ToColorKind(TRUEHUD_API::BarColorType a_type) noexcept
        {
            switch (a_type) {
            case TRUEHUD_API::BarColorType::BarColor:
                return TrueHudRules::ColorKind::kBar;
            case TRUEHUD_API::BarColorType::PhantomColor:
                return TrueHudRules::ColorKind::kPhantom;
            case TRUEHUD_API::BarColorType::BackgroundColor:
                return TrueHudRules::ColorKind::kBackground;
            case TRUEHUD_API::BarColorType::PenaltyColor:
                return TrueHudRules::ColorKind::kPenalty;
            case TRUEHUD_API::BarColorType::FlashColor:
                return TrueHudRules::ColorKind::kFlash;
            }
            return TrueHudRules::ColorKind::kBar;
        }

        RE::ActorHandle MakeActorHandle(std::uint32_t a_native) noexcept
        {
            RE::ActorHandle handle;
            std::memcpy(&handle, &a_native, sizeof(handle));
            return handle;
        }

        RE::NiPointer<RE::Actor> ResolveLiveActor(std::uint32_t a_native) noexcept
        {
            if (a_native == 0) {
                return nullptr;
            }
            auto actor = MakeActorHandle(a_native).get();
            if (!actor || actor->IsPlayerRef() || actor->IsDead() || !actor->Is3DLoaded()) {
                return nullptr;
            }
            return actor;
        }

        std::filesystem::path OwnFolder()
        {
            HMODULE self = nullptr;
            if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                    reinterpret_cast<LPCWSTR>(&OwnFolder), &self)) {
                return {};
            }
            std::wstring path(MAX_PATH, L'\0');
            DWORD        length = 0;
            while ((length = GetModuleFileNameW(self, path.data(), static_cast<DWORD>(path.size()))) == path.size()) {
                path.resize(path.size() * 2);
            }
            path.resize(length);
            return std::filesystem::path(path).parent_path();
        }

        class Provider final : public TRUEHUD_API::IVTrueHUD4
        {
        public:
            static Provider* GetSingleton() noexcept
            {
                static Provider instance;
                return &instance;
            }

            // IVTrueHUD1
            unsigned long GetTrueHUDThreadId() const noexcept override
            {
                return g_mainThreadId.load(std::memory_order_acquire);
            }

            TRUEHUD_API::APIResult RequestTargetControl(SKSE::PluginHandle a_myPluginHandle) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                return ToApiResult(g_state.RequestTargetControl(a_myPluginHandle));
            }

            TRUEHUD_API::APIResult RequestSpecialResourceBarsControl(SKSE::PluginHandle a_myPluginHandle) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                const auto             res = g_state.RequestSpecialControl(a_myPluginHandle);
                if (res == TrueHudRules::ControlResult::kOk) {
                    SKSE::log::info("[truehud] special resource bar control granted to plugin handle {}", a_myPluginHandle);
                }
                return ToApiResult(res);
            }

            TRUEHUD_API::APIResult SetTarget(SKSE::PluginHandle a_myPluginHandle, RE::ActorHandle a_actorHandle) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                return ToApiResult(g_state.SetTarget(a_myPluginHandle, a_actorHandle.native_handle()));
            }

            TRUEHUD_API::APIResult SetSoftTarget(SKSE::PluginHandle a_myPluginHandle, RE::ActorHandle a_actorHandle) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                return ToApiResult(g_state.SetSoftTarget(a_myPluginHandle, a_actorHandle.native_handle()));
            }

            void AddActorInfoBar(RE::ActorHandle a_actorHandle) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                g_state.AddInfoBar(a_actorHandle.native_handle());
            }

            void RemoveActorInfoBar(RE::ActorHandle a_actorHandle, TRUEHUD_API::WidgetRemovalMode) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                g_state.RemoveInfoBar(a_actorHandle.native_handle());
            }

            void AddBoss(RE::ActorHandle a_actorHandle) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                g_state.AddBoss(a_actorHandle.native_handle());
            }

            void RemoveBoss(RE::ActorHandle a_actorHandle, TRUEHUD_API::WidgetRemovalMode) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                g_state.RemoveBoss(a_actorHandle.native_handle());
            }

            void FlashActorValue(RE::ActorHandle a_actorHandle, RE::ActorValue a_actorValue, bool a_bLong) noexcept override
            {
                const auto slot = ToBarSlot(a_actorValue);
                if (!slot) {
                    return;
                }
                const std::scoped_lock lock{ g_lock };
                g_state.RecordFlash(a_actorHandle.native_handle(), *slot, a_bLong);
            }

            TRUEHUD_API::APIResult FlashActorSpecialBar(SKSE::PluginHandle a_myPluginHandle, RE::ActorHandle a_actorHandle, bool a_bLong) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                if (g_state.SpecialOwner() != a_myPluginHandle) {
                    return TRUEHUD_API::APIResult::NotOwner;
                }
                g_state.RecordFlash(a_actorHandle.native_handle(), TrueHudRules::BarSlot::kSpecial, a_bLong);
                return TRUEHUD_API::APIResult::OK;
            }

            TRUEHUD_API::APIResult RegisterSpecialResourceFunctions(SKSE::PluginHandle a_myPluginHandle,
                TRUEHUD_API::SpecialResourceCallback&&                                 a_getCurrentSpecialResource,
                TRUEHUD_API::SpecialResourceCallback&&                                 a_getMaxSpecialResource,
                bool                                                                   a_bSpecialMode,
                bool                                                                   a_bDisplaySpecialForPlayer) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                if (g_state.SpecialOwner() != a_myPluginHandle) {
                    return TRUEHUD_API::APIResult::NotOwner;
                }
                g_getCurrent = std::move(a_getCurrentSpecialResource);
                g_getMax = std::move(a_getMaxSpecialResource);
                g_specialMode = a_bSpecialMode;
                g_displayForPlayer = a_bDisplaySpecialForPlayer;
                const bool ready = static_cast<bool>(g_getCurrent) && static_cast<bool>(g_getMax);
                g_hasSpecial.store(ready, std::memory_order_release);
                SKSE::log::info("[truehud] special resource provider registered (owner={}, specialMode={}, displayForPlayer={}, ready={})",
                    a_myPluginHandle, a_bSpecialMode, a_bDisplaySpecialForPlayer, ready);
                return TRUEHUD_API::APIResult::OK;
            }

            void LoadCustomWidgets(SKSE::PluginHandle, std::string_view, TRUEHUD_API::APIResultCallback&& a_successCallback) noexcept override
            {
                if (a_successCallback) {
                    try {
                        a_successCallback(TRUEHUD_API::APIResult::WidgetFailedToLoad);
                    } catch (...) {
                    }
                }
            }

            void RegisterNewWidgetType(SKSE::PluginHandle, std::uint32_t) noexcept override {}
            void AddWidget(SKSE::PluginHandle, std::uint32_t, std::uint32_t, std::string_view, std::shared_ptr<TRUEHUD_API::WidgetBase>) noexcept override {}
            void RemoveWidget(SKSE::PluginHandle, std::uint32_t, std::uint32_t, TRUEHUD_API::WidgetRemovalMode) noexcept override {}

            SKSE::PluginHandle GetTargetControlOwner() const noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                return g_state.TargetOwner();
            }

            SKSE::PluginHandle GetPlayerWidgetBarColorsControlOwner() const noexcept override
            {
                return SKSE::kInvalidPluginHandle;
            }

            SKSE::PluginHandle GetSpecialResourceBarControlOwner() const noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                return g_state.SpecialOwner();
            }

            TRUEHUD_API::APIResult ReleaseTargetControl(SKSE::PluginHandle a_myPluginHandle) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                return ToApiResult(g_state.ReleaseTargetControl(a_myPluginHandle));
            }

            TRUEHUD_API::APIResult ReleaseSpecialResourceBarControl(SKSE::PluginHandle a_myPluginHandle) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                const auto             res = g_state.ReleaseSpecialControl(a_myPluginHandle);
                if (res == TrueHudRules::ControlResult::kOk) {
                    g_getCurrent = nullptr;
                    g_getMax = nullptr;
                    g_specialMode = false;
                    g_displayForPlayer = true;
                    g_hasSpecial.store(false, std::memory_order_release);
                    SKSE::log::info("[truehud] special resource bar control released by plugin handle {}", a_myPluginHandle);
                }
                return ToApiResult(res);
            }

            // IVTrueHUD2
            void OverrideBarColor(RE::ActorHandle a_actorHandle, RE::ActorValue a_actorValue, TRUEHUD_API::BarColorType a_colorType, std::uint32_t a_color) noexcept override
            {
                const auto slot = ToBarSlot(a_actorValue);
                if (!slot) {
                    return;
                }
                const std::scoped_lock lock{ g_lock };
                g_state.OverrideColor(a_actorHandle.native_handle(), *slot, ToColorKind(a_colorType), a_color);
            }

            void OverrideSpecialBarColor(RE::ActorHandle a_actorHandle, TRUEHUD_API::BarColorType a_colorType, std::uint32_t a_color) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                g_state.OverrideColor(a_actorHandle.native_handle(), TrueHudRules::BarSlot::kSpecial, ToColorKind(a_colorType), a_color);
            }

            void RevertBarColor(RE::ActorHandle a_actorHandle, RE::ActorValue a_actorValue, TRUEHUD_API::BarColorType a_colorType) noexcept override
            {
                const auto slot = ToBarSlot(a_actorValue);
                if (!slot) {
                    return;
                }
                const std::scoped_lock lock{ g_lock };
                g_state.RevertColor(a_actorHandle.native_handle(), *slot, ToColorKind(a_colorType));
            }

            void RevertSpecialBarColor(RE::ActorHandle a_actorHandle, TRUEHUD_API::BarColorType a_colorType) noexcept override
            {
                const std::scoped_lock lock{ g_lock };
                g_state.RevertColor(a_actorHandle.native_handle(), TrueHudRules::BarSlot::kSpecial, ToColorKind(a_colorType));
            }

            // IVTrueHUD3 (debug drawing: safe no-ops)
            void DrawLine(const RE::NiPoint3&, const RE::NiPoint3&, float, std::uint32_t, float) noexcept override {}
            void DrawPoint(const RE::NiPoint3&, float, float, std::uint32_t) noexcept override {}
            void DrawArrow(const RE::NiPoint3&, const RE::NiPoint3&, float, float, std::uint32_t, float) noexcept override {}
            void DrawBox(const RE::NiPoint3&, const RE::NiPoint3&, const RE::NiQuaternion&, float, std::uint32_t, float) noexcept override {}
            void DrawCircle(const RE::NiPoint3&, const RE::NiPoint3&, const RE::NiPoint3&, float, std::uint32_t, float, std::uint32_t, float) noexcept override {}
            void DrawHalfCircle(const RE::NiPoint3&, const RE::NiPoint3&, const RE::NiPoint3&, float, std::uint32_t, float, std::uint32_t, float) noexcept override {}
            void DrawSphere(const RE::NiPoint3&, float, std::uint32_t, float, std::uint32_t, float) noexcept override {}
            void DrawCylinder(const RE::NiPoint3&, const RE::NiPoint3&, float, std::uint32_t, float, std::uint32_t, float) noexcept override {}
            void DrawCone(const RE::NiPoint3&, const RE::NiPoint3&, float, float, float, std::uint32_t, float, std::uint32_t, float) noexcept override {}
            void DrawCapsule(const RE::NiPoint3&, float, float, const RE::NiQuaternion&, float, std::uint32_t, float) noexcept override {}

            bool HasInfoBar(RE::ActorHandle a_actorHandle, bool a_bFloatingOnly) const noexcept override
            {
                const std::uint32_t    h = a_actorHandle.native_handle();
                const std::scoped_lock lock{ g_lock };
                if (g_visiblePlates.contains(h) || g_state.HasPinnedInfoBar(h)) {
                    return true;
                }
                if (!a_bFloatingOnly && (h == g_visibleTarget || g_state.HasBoss(h))) {
                    return true;
                }
                return false;
            }

            // IVTrueHUD4
            void DrawCapsule(const RE::NiPoint3&, const RE::NiPoint3&, float, float, std::uint32_t, float) noexcept override {}
        };

        void* ProvideApi(std::uint8_t a_interfaceVersion) noexcept
        {
            const auto version = static_cast<TRUEHUD_API::InterfaceVersion>(a_interfaceVersion);
            if (version > TRUEHUD_API::InterfaceVersion::V4) {
                return nullptr;
            }
            return Provider::GetSingleton();
        }
    }

    void Announce()
    {
        g_mainThreadId.store(GetCurrentThreadId(), std::memory_order_release);

        if (GetModuleHandleW(L"TrueHUD.dll") != nullptr) {
            g_realPresent.store(true, std::memory_order_release);
            SKSE::log::info("[truehud] TrueHUD.dll is already loaded: leaving TrueHUD API to it");
            return;
        }

        const auto      own = OwnFolder();
        std::error_code ec;
        if (!own.empty() && std::filesystem::exists(own / L"TrueHUD.dll", ec)) {
            g_realPresent.store(true, std::memory_order_release);
            SKSE::log::info("[truehud] SKSE\\Plugins\\TrueHUD.dll is present: leaving TrueHUD API to it");
            return;
        }

        const auto standInPath = own / L"Lodestar" / L"TrueHUD.dll";
        if (!std::filesystem::exists(standInPath, ec)) {
            SKSE::log::warn("[truehud] stand-in {} not found: TrueHUD API compatibility disabled", standInPath.string());
            return;
        }

        g_standIn = LoadLibraryW(standInPath.c_str());
        if (!g_standIn) {
            SKSE::log::warn("[truehud] could not load {} ({}): TrueHUD API compatibility disabled", standInPath.string(), GetLastError());
            return;
        }

        const auto setProvider = reinterpret_cast<SetProviderFn>(GetProcAddress(g_standIn, "LodestarSetTrueHUDProvider"));
        if (!setProvider) {
            SKSE::log::warn("[truehud] stand-in DLL missing LodestarSetTrueHUDProvider export");
            return;
        }
        setProvider(&ProvideApi);
        g_active.store(true, std::memory_order_release);
        SKSE::log::info("[truehud] TrueHUD.dll stand-in loaded: native TrueHUD API v1-v4 active");
    }

    bool RealDllPresent()
    {
        return g_realPresent.load(std::memory_order_acquire);
    }

    bool Active()
    {
        return g_active.load(std::memory_order_acquire);
    }

    void OnGameMessage(std::uint32_t a_type)
    {
        if (a_type == SKSE::MessagingInterface::kDataLoaded) {
            g_mainThreadId.store(GetCurrentThreadId(), std::memory_order_release);
            return;
        }
        if (a_type == SKSE::MessagingInterface::kPreLoadGame || a_type == SKSE::MessagingInterface::kNewGame) {
            const std::scoped_lock lock{ g_lock };
            g_state.ClearSession();
            g_visiblePlates.clear();
            g_visibleTarget = 0;
        }
    }

    bool HasSpecialProvider()
    {
        return g_hasSpecial.load(std::memory_order_acquire);
    }

    SpecialBar QuerySpecial(RE::Actor& a_actor, bool a_isPlayer, bool a_inCombat, bool a_alwaysShow)
    {
        if (!g_hasSpecial.load(std::memory_order_acquire)) {
            return {};
        }

        TRUEHUD_API::SpecialResourceCallback getCurr;
        TRUEHUD_API::SpecialResourceCallback getMax;
        bool                                 specialMode = false;
        bool                                 displayForPlayer = true;
        TrueHudRules::BarVisual              visual;
        {
            const std::scoped_lock lock{ g_lock };
            if (!g_getCurrent || !g_getMax) {
                return {};
            }
            if (a_isPlayer && !g_displayForPlayer) {
                return {};
            }
            getCurr = g_getCurrent;
            getMax = g_getMax;
            specialMode = g_specialMode;
            displayForPlayer = g_displayForPlayer;
            visual = g_state.VisualOf(a_actor.GetHandle().native_handle(), TrueHudRules::BarSlot::kSpecial);
        }

        float current = 0.0f;
        float max = 0.0f;
        try {
            current = getCurr(&a_actor);
            max = getMax(&a_actor);
        } catch (...) {
            return {};
        }

        const auto metrics = TrueHudRules::EvaluateSpecial(current, max, specialMode, a_inCombat, a_alwaysShow);
        if (!metrics.visible) {
            return {};
        }
        return { metrics.value, metrics.max, metrics.share, true, specialMode, visual };
    }

    TrueHudRules::BarVisual QueryBarVisual(RE::ActorHandle a_handle, RE::ActorValue a_av)
    {
        if (!g_active.load(std::memory_order_acquire)) {
            return {};
        }
        const auto slot = ToBarSlot(a_av);
        if (!slot) {
            return {};
        }
        const std::scoped_lock lock{ g_lock };
        return g_state.VisualOf(a_handle.native_handle(), *slot);
    }

    RE::NiPointer<RE::Actor> TargetOverride()
    {
        if (!g_active.load(std::memory_order_acquire)) {
            return nullptr;
        }
        std::uint32_t handle = 0;
        {
            const std::scoped_lock lock{ g_lock };
            handle = g_state.Target();
        }
        return ResolveLiveActor(handle);
    }

    RE::NiPointer<RE::Actor> BossFallback()
    {
        if (!g_active.load(std::memory_order_acquire)) {
            return nullptr;
        }
        std::vector<std::uint32_t> bosses;
        {
            const std::scoped_lock lock{ g_lock };
            bosses = g_state.Bosses();
        }
        for (const std::uint32_t handle : bosses) {
            if (auto actor = ResolveLiveActor(handle)) {
                return actor;
            }
        }
        return nullptr;
    }

    bool IsBoss(RE::ActorHandle a_handle)
    {
        if (!g_active.load(std::memory_order_acquire)) {
            return false;
        }
        const std::scoped_lock lock{ g_lock };
        return g_state.HasBoss(a_handle.native_handle());
    }

    std::vector<RE::ActorHandle> PinnedInfoBars()
    {
        std::vector<RE::ActorHandle> out;
        if (!g_active.load(std::memory_order_acquire)) {
            return out;
        }
        const std::scoped_lock lock{ g_lock };
        const auto&            pinned = g_state.PinnedInfoBars();
        out.reserve(pinned.size());
        for (const std::uint32_t h : pinned) {
            out.push_back(MakeActorHandle(h));
        }
        return out;
    }

    void NoteVisiblePlates(std::span<const std::uint32_t> a_plateHandles)
    {
        const std::scoped_lock lock{ g_lock };
        g_visiblePlates.clear();
        for (const std::uint32_t h : a_plateHandles) {
            g_visiblePlates.insert(h);
        }
    }

    void NoteTargetHandle(std::uint32_t a_targetHandle)
    {
        const std::scoped_lock lock{ g_lock };
        g_visibleTarget = a_targetHandle;
    }
}
