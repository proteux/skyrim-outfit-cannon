#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace outfitcannon::model {
    // Creation Kit biped indices: 30–61 (32 bits).
    // UI-only: catalog searches every slot; Assign still writes by armor mask.
    inline constexpr std::uint32_t kAnySlot = 0;
    inline constexpr std::uint32_t kFirstSlot = 30;
    inline constexpr std::uint32_t kLastSlot = 61;
    inline constexpr std::uint32_t kLastManagedSlot = 43;
    inline constexpr std::uint32_t kSlotCount = kLastSlot - kFirstSlot + 1;
    inline constexpr std::uint32_t kRingSlot = 36;

    inline bool IsAnySlot(std::uint32_t ckIndex) { return ckIndex == kAnySlot; }

    struct SlotInfo {
        std::uint32_t ckIndex = 0;  // 30–61
        std::uint32_t bit = 0;      // 1u << (ckIndex - 30)
        const char* name = "";
        bool managed = false;       // strip / ClearOutfit scope
    };

    const std::vector<SlotInfo>& AllSlots();
    const std::vector<SlotInfo>& ManagedSlots();
    const SlotInfo* FindSlot(std::uint32_t ckIndex);
    bool IsManagedSlot(std::uint32_t ckIndex);
    std::string DescribeMask(std::uint32_t mask);
    bool MaskTouchesManaged(std::uint32_t mask);
}
