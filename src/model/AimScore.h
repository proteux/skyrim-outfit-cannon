#pragma once

#include <algorithm>
#include <cmath>

namespace outfitcannon::model {
    struct AimVec {
        float x = 0.0F;
        float y = 0.0F;
        float z = 0.0F;
    };

    struct AimScore {
        float angle = 0.0F;     // radians between the crosshair and the edge of the body; 0 = on the body
        float distance = 0.0F;  // from the player
        bool ahead = false;
    };

    // Half-width of a standing person, in game units.
    constexpr float kAimBodyRadius = 28.0F;
    // Off the body, this much extra distance counts the same as one radian further from the crosshair
    // (about 1400 units per degree), so similar angles go to the closer actor.
    constexpr float kAimUnitsPerRadian = 80000.0F;

    // Aim ray (unit `forward`) against an upright body. `feet` is relative to the ray origin.
    // Measuring to the body, not its centre, keeps head and leg shots at close range on target.
    inline AimScore ScoreAim(const AimVec& feet, float height, const AimVec& forward, float playerDistance) {
        const float along0 = feet.x * forward.x + feet.y * forward.y + feet.z * forward.z;
        const float denom = 1.0F - forward.z * forward.z;
        const float lo = std::min(kAimBodyRadius, height * 0.5F);
        const float hi = std::max(lo, height - kAimBodyRadius);
        const float up = denom > 1.0e-4F ? std::clamp((along0 * forward.z - feet.z) / denom, lo, hi) : height * 0.5F;

        const float z = feet.z + up;
        const float along = along0 + up * forward.z;
        const float off = std::sqrt(std::max(0.0F, feet.x * feet.x + feet.y * feet.y + z * z - along * along));
        return {std::atan2(std::max(0.0F, off - kAimBodyRadius), along), playerDistance, along > 0.0F};
    }

    // An actor under the crosshair beats any that isn't. Between two under it, the closer wins.
    // Otherwise the one nearer the crosshair wins, with distance deciding between similar angles.
    inline bool BetterAim(const AimScore& a, const AimScore& b) {
        const bool aHit = a.angle <= 0.0F;
        const bool bHit = b.angle <= 0.0F;
        if (aHit != bHit) {
            return aHit;
        }
        return a.angle + a.distance / kAimUnitsPerRadian < b.angle + b.distance / kAimUnitsPerRadian;
    }
}
