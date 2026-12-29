#include "surfaces/hud/Crosshair.h"

#include <algorithm>
#include <cmath>

#include "core/Frame.h"
#include "core/Hud.h"
#include "core/HudVeil.h"
#include "core/Stillness.h"
#include "core/Tdm.h"
#include "surfaces/hud/Aim.h"
#include "surfaces/hud/Rules.h"
#include "surfaces/hud/Stage.h"

namespace Lodestar::Crosshair
{
    namespace
    {
        using HudRules::Piece;

        constexpr int kDefaultOpacity = 70;

        int ReadOpacity(const Core::Json& a_settings)
        {
            if (a_settings.is_object()) {
                if (const auto it = a_settings.find("opacity"); it != a_settings.end() && it->is_number()) {
                    return std::clamp(static_cast<int>(std::lround(it->get<double>())), 0, 100);
                }
            }
            return kDefaultOpacity;
        }

        bool ReadTargetLock(const Core::Json& a_settings)
        {
            if (a_settings.is_object()) {
                if (const auto it = a_settings.find("targetLock"); it != a_settings.end() && it->is_boolean()) {
                    return it->get<bool>();
                }
            }
            return true;
        }

        // The game's crosshair, in both of its forms, and its stealth meter with the word under it. Their
        // timelines run on under the veil, which is what the eye is read from.
        Core::HudVeil g_veil{ "crosshair", { "CrosshairInstance", "CrosshairAlert", "StealthMeterInstance" } };

        int           g_opacity = kDefaultOpacity;
        bool          g_targetLock = true;
        std::uint64_t g_serial = ~0ull;  // of g_told
        HudAim::Told  g_told;
        std::string   g_logged;  // the eye as last written to the log

        struct LockSnapshot
        {
            std::uint32_t    id = 0;
            int              x = 0;
            int              y = 0;
            int              scale = 0;
            std::string_view tone;

            bool operator==(const LockSnapshot&) const = default;
        };

        LockSnapshot g_lastLock;
        bool         g_hasLock = false;

        struct Snapshot
        {
            bool        on = false;
            bool        sneak = false;
            double      seen = 0.0;
            std::string word;
            bool        still = false;
            int         opacity = kDefaultOpacity;

            bool operator==(const Snapshot&) const = default;
        };

        Snapshot g_last;
        bool     g_hasLast = false;

        // The game's own stealth meter as it stands now.
        struct Eye
        {
            double      frame = 0.0;   // the frame its eye stands on
            double      frames = 0.0;  // of this many
            std::string word;          // the word under it, in the game's language
        };

        // The game's HUD menu drives its stealth meter itself: no function of the movie is called for it.
        // So the meter is read where the game keeps it, in the object the menu holds for it: the clip of
        // the eye and the text field of the word.
        // Beliefs, not seen running: the eye's clip is a timeline that the game stops on a frame for how
        // nearly found the player is, shut on the first and wide on the last; the text field holds the word
        // the game shows ("Hidden", "Detected") for as long as the player sneaks; and the movie's values may
        // be read here, on the game thread, between the game's own calls to it.
        Eye ReadEye()
        {
            Eye         eye;
            auto*       ui = RE::UI::GetSingleton();
            const auto  hud = ui ? ui->GetMenu<RE::HUDMenu>() : nullptr;
            if (!hud) {
                return eye;
            }
            static const std::uintptr_t kind = RE::VTABLE_StealthMeter[0].address();
            for (auto* object : hud->GetRuntimeData().objects) {
                if (!object || *reinterpret_cast<const std::uintptr_t*>(object) != kind) {
                    continue;
                }
                const auto&  meter = *static_cast<const RE::StealthMeter*>(object);
                RE::GFxValue value;
                if (meter.sneakAnim.IsDisplayObject()) {
                    if (meter.sneakAnim.GetMember("_currentframe", &value) && value.IsNumber()) {
                        eye.frame = value.GetNumber();
                    }
                    if (meter.sneakAnim.GetMember("_totalframes", &value) && value.IsNumber()) {
                        eye.frames = value.GetNumber();
                    }
                }
                if (meter.sneakText.IsDisplayObject() && meter.sneakText.GetMember("text", &value) && value.IsString()) {
                    if (const char* text = value.GetString()) {
                        const std::string_view word{ text };
                        const auto             first = word.find_first_not_of(" \t\r\n");
                        const auto             last = word.find_last_not_of(" \t\r\n");
                        eye.word = first == std::string_view::npos ? std::string{} : std::string{ word.substr(first, last - first + 1) };
                    }
                }
                break;
            }
            return eye;
        }

        void ClearTargetLock()
        {
            if (g_hasLock) {
                g_hasLock = false;
                HudStage::Set(HudStage::Part::kTargetLock, {});
            }
        }

        // True Directional Movement (TDM) target-lock reticle: drawn on the locked target even while
        // TDM's bTargetLockHideCrosshair hides the center crosshair.
        void UpdateTargetLock(RE::PlayerCharacter& a_player, const std::string& a_mode)
        {
            if (!g_targetLock || !HudRules::Shows(Piece::kCrosshair, a_mode)) {
                ClearTargetLock();
                return;
            }
            const auto locked = Core::Tdm::Target();
            if (!locked) {
                ClearTargetLock();
                return;
            }
            const auto spot = Core::Tdm::Project(*locked);
            if (!spot) {
                ClearTargetLock();
                return;
            }
            LockSnapshot snap;
            snap.id = locked->GetFormID();
            snap.x = TdmRules::QuantizeCoord(spot->x);
            snap.y = TdmRules::QuantizeCoord(spot->y);
            snap.scale = TdmRules::QuantizeScale(spot->scale);
            snap.tone = TdmRules::Tone(locked->IsHostileToActor(&a_player), locked->IsPlayerTeammate());
            if (g_hasLock && snap == g_lastLock) {
                return;
            }
            g_lastLock = snap;
            g_hasLock = true;
            Core::Json message{
                { "id", snap.id },
                { "x", static_cast<double>(snap.x) / 2000.0 },
                { "y", static_cast<double>(snap.y) / 2000.0 },
                { "s", static_cast<double>(snap.scale) / 1000.0 },
                { "t", snap.tone },
            };
            HudStage::Set(HudStage::Part::kTargetLock, message.dump(-1, ' ', false, Core::Json::error_handler_t::replace));
        }

        // Game thread, once a frame.
        void Update()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player || !HudStage::InPlay()) {
                g_hasLast = false;
                HudStage::Set(HudStage::Part::kCrosshair, {});
                ClearTargetLock();
                return;
            }
            if (const auto serial = HudAim::Serial(); serial != g_serial) {
                g_serial = serial;
                g_told = HudAim::Read();
            }
            const std::string mode = Core::Hud::Mode();
            UpdateTargetLock(*player, mode);
            const bool        cross = HudRules::Shows(Piece::kCrosshair, mode) && g_told.enabled && g_told.showCrosshair;
            const bool        sneak = player->IsSneaking() && HudRules::Shows(Piece::kStealth, mode);
            if (!cross && !sneak) {
                g_hasLast = false;
                HudStage::Set(HudStage::Part::kCrosshair, {});
                return;
            }

            Snapshot snap;
            snap.on = g_told.activate;
            snap.sneak = sneak;
            if (sneak) {
                const Eye eye = ReadEye();
                snap.seen = HudRules::Seen(eye.frame, eye.frames);
                snap.word = eye.word;
                if (eye.word != g_logged) {
                    SKSE::log::debug("[crosshair] the game's eye: \"{}\" on frame {} of {}", eye.word, eye.frame, eye.frames);
                    g_logged = eye.word;
                }
            }
            snap.still = Stillness::Still();
            snap.opacity = g_opacity;
            if (g_hasLast && snap == g_last) {
                return;
            }
            g_last = snap;
            g_hasLast = true;

            Core::Json message{ { "on", snap.on }, { "sneak", snap.sneak }, { "seen", snap.seen }, { "word", snap.word },
                { "opacity", snap.opacity } };
            // Sent only while it holds: the page fades the crosshair while the player stands still.
            if (snap.still) {
                message["still"] = true;
            }
            HudStage::Set(HudStage::Part::kCrosshair, message.dump(-1, ' ', false, Core::Json::error_handler_t::replace));
        }

        class Clock final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override { Update(); }
        };

        Clock g_clock;

        class CrosshairSurface : public Core::Surface
        {
        public:
            std::string_view Id() const override { return "crosshair"; }
            Core::Json       Defaults() const override { return { { "opacity", kDefaultOpacity }, { "targetLock", true } }; }
            Core::Json       Panel() const override
            {
                using Core::Json;
                const Json opacity{ { "key", "opacity" }, { "label", "Opacity" }, { "min", 0 }, { "max", 100 }, { "step", 5 }, { "unit", "%" } };
                const Json targetLock{ { "key", "targetLock" }, { "label", "Target lock reticle" } };
                return { { "title", "Crosshair and stealth" }, { "fields", Json::array({ opacity, targetLock }) } };
            }

            // Without the veil the game's crosshair would be drawn under the page's, so then the game keeps it.
            bool Enable(const Core::Json& a_settings) override
            {
                if (!HudStage::Join(HudStage::Part::kCrosshair)) {
                    return false;
                }
                if (!HudStage::Join(HudStage::Part::kTargetLock)) {
                    HudStage::Leave(HudStage::Part::kCrosshair);
                    return false;
                }
                if (!g_veil.Install()) {
                    HudStage::Leave(HudStage::Part::kTargetLock);
                    HudStage::Leave(HudStage::Part::kCrosshair);
                    return false;
                }
                if (!HudAim::Use(HudAim::User::kCrosshair)) {
                    g_veil.Remove();
                    HudStage::Leave(HudStage::Part::kTargetLock);
                    HudStage::Leave(HudStage::Part::kCrosshair);
                    return false;
                }
                g_opacity = ReadOpacity(a_settings);
                g_targetLock = ReadTargetLock(a_settings);
                g_serial = ~0ull;
                g_hasLast = false;
                g_hasLock = false;
                Stillness::Use();
                Core::Frame::Use(g_clock);
                return true;
            }

            void Disable() override
            {
                Core::Frame::Unuse(g_clock);
                Stillness::Unuse();
                g_hasLast = false;
                g_hasLock = false;
                HudAim::Unuse(HudAim::User::kCrosshair);
                g_veil.Remove();
                HudStage::Leave(HudStage::Part::kTargetLock);
                HudStage::Leave(HudStage::Part::kCrosshair);
            }

            void Configure(const Core::Json& a_settings) override
            {
                const int next = ReadOpacity(a_settings);
                if (next != g_opacity) {
                    g_opacity = next;
                    g_hasLast = false;
                }
                const bool nextLock = ReadTargetLock(a_settings);
                if (nextLock != g_targetLock) {
                    g_targetLock = nextLock;
                    if (!g_targetLock) {
                        ClearTargetLock();
                    }
                }
            }
        };
    }

    std::unique_ptr<Core::Surface> MakeSurface()
    {
        return std::make_unique<CrosshairSurface>();
    }
}
