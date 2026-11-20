#include "model/Slots.h"

#include <format>

namespace outfitcannon::model {
    namespace {
        const std::vector<SlotInfo> kSlots = {
            { 30, 1u << 0, "Head" },
            { 31, 1u << 1, "Hair" },
            { 32, 1u << 2, "Body" },
            { 33, 1u << 3, "Hands" },
            { 34, 1u << 4, "Forearms" },
            { 35, 1u << 5, "Amulet" },
            { 36, 1u << 6, "Ring" },
            { 37, 1u << 7, "Feet" },
            { 38, 1u << 8, "Calves" },
            { 39, 1u << 9, "Shield" },
            { 40, 1u << 10, "Tail" },
            { 41, 1u << 11, "LongHair" },
            { 42, 1u << 12, "Circlet" },
            { 43, 1u << 13, "Ears" },
        };
    }

    const std::vector<SlotInfo>& ManagedSlots() { return kSlots; }

    const SlotInfo* FindSlot(std::uint32_t ckIndex) {
        for (const auto& s : kSlots) {
            if (s.ckIndex == ckIndex) {
                return &s;
            }
        }
        return nullptr;
    }

    std::string DescribeMask(std::uint32_t mask) {
        std::string out;
        for (const auto& s : kSlots) {
            if (mask & s.bit) {
                if (!out.empty()) {
                    out += '+';
                }
                out += s.name;
            }
        }
        if (out.empty()) {
            out = std::format("0x{:X}", mask);
        }
        return out;
    }

    bool MaskTouchesManaged(std::uint32_t mask) {
        for (const auto& s : kSlots) {
            if (mask & s.bit) {
                return true;
            }
        }
        return false;
    }
}
