#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace outfitcannon::model {
    // Creation Kit biped indices managed in v1 (Head … Ears).
    inline constexpr std::uint32_t kFirstSlot = 30;
    inline constexpr std::uint32_t kLastSlot = 43;
    inline constexpr std::uint32_t kSlotCount = kLastSlot - kFirstSlot + 1;
    inline constexpr std::uint32_t kRingSlot = 36;

    struct SlotInfo {
        std::uint32_t ckIndex = 0;  // 30–43
        std::uint32_t bit = 0;      // 1u << (ckIndex - 30)
        const char* name = "";
    };

    const std::vector<SlotInfo>& ManagedSlots();
    const SlotInfo* FindSlot(std::uint32_t ckIndex);
    std::string DescribeMask(std::uint32_t mask);
    bool MaskTouchesManaged(std::uint32_t mask);
}
