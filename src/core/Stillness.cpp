#include "core/Stillness.h"

#include "core/Frame.h"

namespace Lodestar::Stillness
{
    namespace
    {
        using Clock = std::chrono::steady_clock;

        Watch             g_watch;
        int               g_users = 0;
        bool              g_still = false;
        bool              g_logged = false;  // the log has said the camera could not be read
        Clock::time_point g_last{};          // the last frame sampled; never while the game is paused

        // Where the player stands and which way the camera looks. The camera's root node carries the view in
        // every mode: first person, third person turned freely around a player standing still, the horse.
        // False when the player is not there yet.
        bool Read(Pose& a_pose)
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return false;
            }
            const RE::NiPoint3 at = player->GetPosition();
            a_pose.at = { at.x, at.y, at.z };

            const auto* camera = RE::PlayerCamera::GetSingleton();
            const auto* root = camera ? camera->cameraRoot.get() : nullptr;
            if (root) {
                const auto& rotate = root->world.rotate;
                for (std::size_t row = 0; row < 3; ++row) {
                    for (std::size_t column = 0; column < 3; ++column) {
                        a_pose.turn[row * 3 + column] = rotate.entry[row][column];
                    }
                }
            } else {
                // Without the camera, the player's own heading and pitch stand for it: a turn in third person
                // around a player standing still goes unseen.
                // The heading's turn about the up axis times the pitch's about the side axis.
                const auto& angle = player->data.angle;
                const float c = std::cos(angle.z), s = std::sin(angle.z), cp = std::cos(angle.x), sp = std::sin(angle.x);
                a_pose.turn = { c, -s * cp, s * sp, s, c * cp, -c * sp, 0.0f, sp, cp };
                if (!g_logged) {
                    g_logged = true;
                    SKSE::log::warn("[stillness] the camera's root node is not there: the player's own angle stands for the camera");
                }
            }
            return true;
        }

        // Ready for a fight: the compass and crosshair stay up for as long as it lasts.
        bool Engaged()
        {
            auto* player = RE::PlayerCharacter::GetSingleton();
            if (!player) {
                return false;
            }
            const auto* state = player->AsActorState();
            return player->IsInCombat() || player->IsSneaking() || (state && state->IsWeaponDrawn());
        }

        class Tick final : public Core::Frame::Tick
        {
        public:
            void OnFrame() override
            {
                // A paused game (a menu, the console) stands as it was: the time is not counted, and the pose
                // is compared again when play goes on.
                auto* ui = RE::UI::GetSingleton();
                if (!ui || ui->GameIsPaused()) {
                    g_last = {};
                    return;
                }
                Pose pose;
                if (!Read(pose)) {
                    g_watch.Reset();
                    g_still = false;
                    g_last = {};
                    return;
                }
                const auto   now = Clock::now();
                const double seconds = g_last == Clock::time_point{} ? 0.0 : std::chrono::duration<double>(now - g_last).count();
                g_last = now;
                g_watch.Sample(pose, seconds, Engaged());
                if (g_watch.Still() != g_still) {
                    g_still = g_watch.Still();
                    SKSE::log::debug("[stillness] the player {}", g_still ? "stands still" : "moves");
                }
            }
        };

        Tick g_tick;
    }

    void Use()
    {
        if (g_users++ == 0) {
            g_watch.Reset();
            g_still = false;
            g_last = {};
            Core::Frame::Use(g_tick);
        }
    }

    void Unuse()
    {
        if (g_users > 0 && --g_users == 0) {
            Core::Frame::Unuse(g_tick);
            g_still = false;
        }
    }

    bool Still()
    {
        return g_users > 0 && g_still;
    }
}
