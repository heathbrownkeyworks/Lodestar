#include "surfaces/portraits/Crop.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace Lodestar::Portraits
{
    namespace
    {
        bool IsFiniteVec(const Vec3& a_v)
        {
            return std::isfinite(a_v.x) && std::isfinite(a_v.y) && std::isfinite(a_v.z);
        }

        float Dot(const Vec3& a_a, const Vec3& a_b)
        {
            return a_a.x * a_b.x + a_a.y * a_b.y + a_a.z * a_b.z;
        }
    }

    HeadFrame FrameHead(Vec3 a_headPos, std::optional<Vec3> a_eyePos, float a_headScale)
    {
        const float scale = std::isfinite(a_headScale) ? std::clamp(a_headScale, kMinHeadScale, kMaxHeadScale) : 1.0f;
        if (a_eyePos && IsFiniteVec(*a_eyePos)) {
            const float dx = a_eyePos->x - a_headPos.x;
            const float dy = a_eyePos->y - a_headPos.y;
            const float dz = a_eyePos->z - a_headPos.z;
            const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
            if (std::isfinite(dist) && dist >= kMinEyeOffset && dist <= kMaxEyeOffset * scale) {
                return { { a_eyePos->x, a_eyePos->y, a_eyePos->z - kEyeDrop * scale }, kHalfHeight * scale };
            }
        }
        return { { a_headPos.x, a_headPos.y, a_headPos.z + kFaceLift * scale }, kHalfHeight * scale };
    }

    PoseCheck CheckPose(Vec3 a_camPos, Vec3 a_headCenter, Vec3 a_faceForward, float a_minFacingDot)
    {
        PoseCheck out;
        const float dx = a_camPos.x - a_headCenter.x;
        const float dy = a_camPos.y - a_headCenter.y;
        const float dz = a_camPos.z - a_headCenter.z;
        const float dist = std::sqrt(dx * dx + dy * dy + dz * dz);
        out.distance = dist;

        const float fwdLen = std::sqrt(a_faceForward.x * a_faceForward.x + a_faceForward.y * a_faceForward.y + a_faceForward.z * a_faceForward.z);
        const float toCamXY = std::hypot(dx, dy);
        const float fwdXY = std::hypot(a_faceForward.x, a_faceForward.y);
        if (std::isfinite(fwdLen) && fwdLen >= 1e-4f && toCamXY >= 1e-4f && fwdXY >= 1e-4f) {
            out.faceForward = { a_faceForward.x / fwdLen, a_faceForward.y / fwdLen, a_faceForward.z / fwdLen };
            out.facingDot = (dx * a_faceForward.x + dy * a_faceForward.y) / (toCamXY * fwdXY);
        }

        if (!std::isfinite(dist) || dist < kMinDistance || dist > kMaxDistance) {
            out.reject = dist < kMinDistance ? "too close" : "too far";
            return out;
        }

        const float invDist = 1.0f / dist;
        const float toCamX = dx * invDist;
        const float toCamY = dy * invDist;
        const float toCamZ = dz * invDist;
        out.toCam = { toCamX, toCamY, toCamZ };
        out.pitchSin = std::abs(toCamZ);
        if (!std::isfinite(out.pitchSin) || out.pitchSin > kMaxPitchSin) {
            out.reject = "camera pitch too steep";
            return out;
        }

        if (!std::isfinite(fwdLen) || fwdLen < 1e-4f || toCamXY < 1e-4f || fwdXY < 1e-4f) {
            out.reject = "degenerate face vector";
            return out;
        }

        if (!std::isfinite(out.facingDot) || out.facingDot < a_minFacingDot) {
            out.reject = "not facing camera";
            return out;
        }

        // Reject bowed/tilted heads (e.g. looking at the ground while camera is above eye level).
        if (std::abs(toCamZ - out.faceForward.z) > kMaxFacePitchDiff) {
            out.reject = "head tilted away from camera";
            return out;
        }

        // Image-plane up: world +Z projected perpendicular to the view ray (from camera to head).
        const float vx = -toCamX;
        const float vy = -toCamY;
        const float vz = -toCamZ;
        const float ux = -vx * vz;
        const float uy = -vy * vz;
        const float uz = 1.0f - vz * vz;
        const float uLen = std::sqrt(ux * ux + uy * uy + uz * uz);
        if (uLen < 1e-4f) {
            out.cameraUp = { 0.0f, 0.0f, 1.0f };
        } else {
            out.cameraUp = { ux / uLen, uy / uLen, uz / uLen };
        }
        out.ok = true;
        return out;
    }

    std::optional<CropRect> ComputeCrop(const Projected& a_center, const Projected& a_top, const Projected& a_bottom,
        std::uint32_t a_screenW, std::uint32_t a_screenH)
    {
        if (a_screenW < kMinCropPx + 2 * kEdgeMarginPx || a_screenH < kMinCropPx + 2 * kEdgeMarginPx) {
            return std::nullopt;
        }
        if (a_screenW > static_cast<std::uint32_t>((std::numeric_limits<int>::max)()) ||
            a_screenH > static_cast<std::uint32_t>((std::numeric_limits<int>::max)())) {
            return std::nullopt;
        }
        if (!a_center.front || !a_top.front || !a_bottom.front) {
            return std::nullopt;
        }
        if (!std::isfinite(a_center.x) || !std::isfinite(a_center.y) || !std::isfinite(a_top.x) || !std::isfinite(a_top.y) ||
            !std::isfinite(a_bottom.x) || !std::isfinite(a_bottom.y)) {
            return std::nullopt;
        }
        if (a_center.x < 0.0f || a_center.x > 1.0f || a_center.y < 0.0f || a_center.y > 1.0f) {
            return std::nullopt;
        }

        const float w = static_cast<float>(a_screenW);
        const float h = static_cast<float>(a_screenH);
        const float cx = a_center.x;
        const float cy = 1.0f - a_center.y;
        const float cPxX = cx * w;
        const float cPxY = cy * h;
        const float tPxX = a_top.x * w;
        const float tPxY = (1.0f - a_top.y) * h;
        const float bPxX = a_bottom.x * w;
        const float bPxY = (1.0f - a_bottom.y) * h;

        const float span = std::hypot(bPxX - tPxX, bPxY - tPxY);
        const int   margin = static_cast<int>(kEdgeMarginPx);
        const int   screenW = static_cast<int>(a_screenW);
        const int   screenH = static_cast<int>(a_screenH);
        const int   maxSideInt = (std::min)(screenW, screenH) - 2 * margin;
        const float maxSide = static_cast<float>(maxSideInt);
        if (!std::isfinite(span) || span < static_cast<float>(kMinCropPx) || span > maxSide) {
            return std::nullopt;
        }

        const int side = static_cast<int>(std::lround(span));
        if (side < static_cast<int>(kMinCropPx) || side > maxSideInt) {
            return std::nullopt;
        }

        const int left = static_cast<int>(std::lround(cPxX - side * 0.5f));
        const int top = static_cast<int>(std::lround(cPxY - side * 0.5f));
        if (left < margin || top < margin || left > screenW - margin - side || top > screenH - margin - side) {
            return std::nullopt;
        }

        return CropRect{
            static_cast<std::uint32_t>(left),
            static_cast<std::uint32_t>(top),
            static_cast<std::uint32_t>(side),
            cx,
            cy,
        };
    }

    bool IsSteady(float a_prevX, float a_prevY, float a_currX, float a_currY)
    {
        if (!std::isfinite(a_prevX) || !std::isfinite(a_prevY) || !std::isfinite(a_currX) || !std::isfinite(a_currY)) {
            return false;
        }
        return std::hypot(a_currX - a_prevX, a_currY - a_prevY) <= kSteadyDrift;
    }

    bool IsPoseSteady(const SteadyPose& a_anchor, const SteadyPose& a_current)
    {
        if (!IsSteady(a_anchor.centerX, a_anchor.centerY, a_current.centerX, a_current.centerY)) {
            return false;
        }
        if (!IsFiniteVec(a_anchor.toCam) || !IsFiniteVec(a_current.toCam) ||
            !IsFiniteVec(a_anchor.faceForward) || !IsFiniteVec(a_current.faceForward)) {
            return false;
        }
        return Dot(a_anchor.toCam, a_current.toCam) >= kSteadyAngleDot &&
               Dot(a_anchor.faceForward, a_current.faceForward) >= kSteadyAngleDot;
    }

    bool PoseHold::Update(std::int64_t a_nowMs, const SteadyPose& a_pose, std::int64_t a_holdMs)
    {
        if (!_anchored || a_nowMs < _sinceMs || !IsPoseSteady(_anchor, a_pose)) {
            _anchored = true;
            _anchor = a_pose;
            _sinceMs = a_nowMs;
            _frames = 1;
            return false;
        }
        ++_frames;
        return _frames >= kMinSteadyFrames && (a_nowMs - _sinceMs) >= a_holdMs;
    }

    void PoseHold::Reset()
    {
        _anchored = false;
        _anchor = {};
        _sinceMs = 0;
        _frames = 0;
    }

    void AdjustWindow::NoteFrontArc(std::int64_t a_nowMs)
    {
        if (!_active || a_nowMs < _sinceMs || (a_nowMs - _lastSeenMs) >= kPlayerAdjustResetMs) {
            _active = true;
            _sinceMs = a_nowMs;
        }
        _lastSeenMs = a_nowMs;
    }

    void AdjustWindow::NoteAway(std::int64_t a_nowMs)
    {
        if (_active && (a_nowMs < _lastSeenMs || (a_nowMs - _lastSeenMs) >= kPlayerAdjustResetMs)) {
            Reset();
        }
    }

    bool AdjustWindow::Ready(std::int64_t a_nowMs, std::int64_t a_adjustMs) const
    {
        return _active && a_nowMs >= _sinceMs && (a_nowMs - _sinceMs) >= a_adjustMs;
    }

    std::int64_t AdjustWindow::RemainingMs(std::int64_t a_nowMs, std::int64_t a_adjustMs) const
    {
        if (!_active || a_nowMs < _sinceMs) {
            return a_adjustMs;
        }
        const std::int64_t elapsed = a_nowMs - _sinceMs;
        return elapsed >= a_adjustMs ? 0 : (a_adjustMs - elapsed);
    }

    void AdjustWindow::Reset()
    {
        _active = false;
        _sinceMs = 0;
        _lastSeenMs = 0;
    }
}
