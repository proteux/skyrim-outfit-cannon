#pragma once

#include <cstdint>
#include <span>

namespace outfitcannon::ui::paperdoll {
    // Region hub placement relative to the body image rect (0–1 UV).
    enum class Side : std::uint8_t { Left, Center, Right };

    inline constexpr int kMaxSlotsPerRegion = 8;

    struct Region {
        const char* id = "";
        const char* label = "";
        float nx = 0.5f;
        float ny = 0.5f;
        Side side = Side::Center;
        // Fan center angle + sweep (degrees). ImGui Y-down: 0 = right, 90 = down, -90/270 = up.
        // Edge hubs use a directed arc so chips stay inside the panel.
        float fanDeg = 90.f;
        float fanSweep = 360.f;
        std::uint32_t slots[kMaxSlotsPerRegion]{};
        int slotCount = 0;
    };

    // Few hubs on the figure; click a hub to fan its biped slots.
    inline constexpr Region kRegions[] = {
        // Head is near the top — open downward only (0°…180°, never above the hub).
        { "head", "Head", 0.50f, 0.10f, Side::Center, 90.f, 180.f, { 30, 31, 41, 42, 43, 44, 55 }, 7 },
        { "upper", "Upper", 0.50f, 0.34f, Side::Center, 90.f, 280.f, { 45, 35, 32, 46, 56, 47, 57 }, 7 },
        // Arms on the right — open left into the figure.
        { "arms", "Arms", 0.82f, 0.42f, Side::Right, 180.f, 200.f, { 34, 58, 59, 33, 36, 39 }, 6 },
        // Lower — between the knees; fan mostly downward / sides.
        { "lower", "Lower", 0.50f, 0.655f, Side::Center, 90.f, 260.f, { 49, 52, 54, 53, 38, 37, 40 }, 7 },
        // Other — centered between the feet (same vertical as before).
        { "other", "Other", 0.50f, 0.90f, Side::Center, -90.f, 180.f, { 48, 50, 51, 60, 61 }, 5 },
    };

    inline std::span<const Region> Regions() { return kRegions; }

    inline constexpr int MaxSlotsInAnyRegion() {
        int m = 0;
        for (const auto& r : kRegions) {
            if (r.slotCount > m) {
                m = r.slotCount;
            }
        }
        return m;
    }

    inline constexpr const char* kTextureRelPath = "Interface/OutfitCannon/paperdoll.png";
}
