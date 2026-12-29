#pragma once

#include <cstdint>
#include <optional>

// Pure framing and crop-rectangle math for live camera-crop portraits (branch portrait-test).
// No game headers, so every rule is unit tested in tests/PortraitsTests.cpp.
namespace Lodestar::Portraits
{
    struct Vec3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    // Normalized screen projection as returned by NiCamera::WorldPtToScreenPt3:
    // x in [0, 1] left-to-right, y in [0, 1] bottom-to-top, front = in front of the camera.
    struct Projected
    {
        bool  front = false;
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    // Integer pixel crop square in top-down D3D11 backbuffer coordinates.
    struct CropRect
    {
        std::uint32_t left = 0;
        std::uint32_t top = 0;
        std::uint32_t side = 0;
        float         centerX = 0.0f;  // normalized [0, 1], left-to-right
        float         centerY = 0.0f;  // normalized [0, 1], top-to-bottom
    };

    inline constexpr float         kHalfHeight = 12.0f;          // tight face-centered crop half-height in game units (1.0x framing across HUD and menus)
    inline constexpr float         kEyeDrop = 2.0f;              // drop below NPCEyeBone to center on the nose/mid-face (eyes ~42%, nose ~51%, chin ~73%)
    inline constexpr float         kFaceLift = 1.7f;             // fallback lift above NPC Head [Head] when NPCEyeBone is absent (matches eye.z - kEyeDrop)
    inline constexpr float         kMinEyeOffset = 1.0f;         // minimum sane distance between NPC Head [Head] and NPCEyeBone
    inline constexpr float         kMaxEyeOffset = 25.0f;        // maximum sane distance (scaled) between NPC Head [Head] and NPCEyeBone
    inline constexpr float         kMinHeadScale = 0.65f;        // lower clamp for actor head bone scale
    inline constexpr float         kMaxHeadScale = 1.60f;        // upper clamp for actor head bone scale

    struct HeadFrame
    {
        Vec3  center{};
        float halfHeight = kHalfHeight;
    };

    inline constexpr float         kMinDistance = 18.0f;         // nearer risks near-plane clip or overflowing the screen
    inline constexpr float         kMaxDistance = 360.0f;        // ~5 m: beyond this the face is too small
    inline constexpr float         kMinFacingDot = 0.90f;        // within ~26 degrees of facing the camera (followers: front to slight turn)
    inline constexpr float         kPlayerMinFacingDot = 0.96f;  // within ~16 degrees of facing the camera (player: strictly front-facing, never side profile)
    inline constexpr float         kPlayerFrontDot = 0.35f;      // ~70 degrees: camera swung into the player's front arc, starting the adjustment window
    inline constexpr float         kMaxPitchSin = 0.43f;         // within ~25 degrees of eye level (accommodates SmoothCam shoulder elevation)
    inline constexpr float         kMaxFacePitchDiff = 0.50f;    // max vertical Z mismatch between camera ray and 3D face forward (~30 deg, accounts for XPMSSE +11 deg head rest tilt)
    inline constexpr std::uint32_t kMinCropPx = 96;              // minimum square crop size in backbuffer pixels
    inline constexpr std::uint32_t kEdgeMarginPx = 4;            // keep the square clear of screen edges
    inline constexpr float         kSteadyDrift = 0.020f;        // max normalized screen-center drift across the hold window
    inline constexpr float         kSteadyAngleDot = 0.9986f;    // max ~3.0 deg camera orbit or head turn across the hold window
    inline constexpr std::int64_t  kSteadyHoldMs = 250;          // follower pose must stay steady this long before snapping
    inline constexpr std::int64_t  kPlayerAdjustMs = 4000;       // player gets ~4-5 s after swinging the camera to the front to adjust framing
    inline constexpr std::int64_t  kPlayerSteadyHoldMs = 1000;   // player must hold camera & face steady this long before snapping
    inline constexpr std::int64_t  kPlayerAdjustResetMs = 1500;  // leaving the front arc this long resets the player's adjustment window
    inline constexpr int           kMinSteadyFrames = 3;         // minimum consecutive steady samples (guards against lag spikes)

    struct PoseCheck
    {
        bool        ok = false;
        const char* reject = nullptr;  // diagnostic reason when ok == false
        float       distance = 0.0f;
        float       facingDot = 0.0f;
        float       pitchSin = 0.0f;
        Vec3        toCam{};        // unit vector from head to camera
        Vec3        faceForward{};  // unit 3D face forward vector
        Vec3        cameraUp{};     // unit vector perpendicular to the view ray, aligned with world +Z
    };

    struct SteadyPose
    {
        float centerX = 0.0f;
        float centerY = 0.0f;
        Vec3  toCam{};
        Vec3  faceForward{};
    };

    // Computes the face-centered world anchor and crop half-height for a humanoid head.
    // Anchors on NPCEyeBone (shifted down by kEyeDrop) when it lies within a sane distance of NPC Head [Head],
    // keeping eyes/nose horizontally centered even when the head turns and vertically centered when the head pitches.
    [[nodiscard]] HeadFrame FrameHead(Vec3 a_headPos, std::optional<Vec3> a_eyePos, float a_headScale = 1.0f);

    // Checks distance, horizontal facing angle, vertical camera pitch, and vertical face pitch, and computes the
    // normalized view/face vectors and image-plane up axis.
    [[nodiscard]] PoseCheck CheckPose(Vec3 a_camPos, Vec3 a_headCenter, Vec3 a_faceForward,
        float a_minFacingDot = kMinFacingDot);

    // Computes a top-down square crop rect in backbuffer pixels from the projected head center and +/- halfHeight
    // points along cameraUp. Returns std::nullopt if off-screen, clipped at an edge, or smaller than kMinCropPx.
    [[nodiscard]] std::optional<CropRect> ComputeCrop(const Projected& a_center, const Projected& a_top, const Projected& a_bottom,
        std::uint32_t a_screenW, std::uint32_t a_screenH);

    // True when two projected centers stay within kSteadyDrift.
    [[nodiscard]] bool IsSteady(float a_prevX, float a_prevY, float a_currX, float a_currY);

    // True when two poses stay within kSteadyDrift on screen and within kSteadyAngleDot in both camera orbit
    // direction and head facing direction (catches mid-orbit and mid-head-turn motion where screen position barely moves).
    [[nodiscard]] bool IsPoseSteady(const SteadyPose& a_anchor, const SteadyPose& a_current);

    // Tracks how long a valid pose has remained steady relative to the start of the current hold window so orbiting
    // around the character or turning the head resets the timer instead of snapping mid-motion.
    class PoseHold
    {
    public:
        [[nodiscard]] bool Update(std::int64_t a_nowMs, const SteadyPose& a_pose, std::int64_t a_holdMs = kSteadyHoldMs);
        void               Reset();

    private:
        bool         _anchored = false;
        SteadyPose   _anchor{};
        std::int64_t _sinceMs = 0;
        int          _frames = 0;
    };

    // Tracks the player's 4-second adjustment window once the 3rd-person camera swings into the front arc, so the
    // shot never fires mid-spin before the player finishes centering and zooming on their face.
    class AdjustWindow
    {
    public:
        void                       NoteFrontArc(std::int64_t a_nowMs);
        void                       NoteAway(std::int64_t a_nowMs);
        [[nodiscard]] bool         Ready(std::int64_t a_nowMs, std::int64_t a_adjustMs = kPlayerAdjustMs) const;
        [[nodiscard]] std::int64_t RemainingMs(std::int64_t a_nowMs, std::int64_t a_adjustMs = kPlayerAdjustMs) const;
        void                       Reset();

    private:
        bool         _active = false;
        std::int64_t _sinceMs = 0;
        std::int64_t _lastSeenMs = 0;
    };
}
