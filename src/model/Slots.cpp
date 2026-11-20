#include "model/Slots.h"

#include <format>

namespace outfitcannon::model {
    namespace {
        // Names follow CK biped flags / CommonLibSSE BipedObjectSlot.
        const std::vector<SlotInfo> kAllSlots = {
            { 30, 1u << 0, "Head", true },
            { 31, 1u << 1, "Hair", true },
            { 32, 1u << 2, "Body", true },
            { 33, 1u << 3, "Hands", true },
            { 34, 1u << 4, "Forearms", true },
            { 35, 1u << 5, "Amulet", true },
            { 36, 1u << 6, "Ring", true },
            { 37, 1u << 7, "Feet", true },
            { 38, 1u << 8, "Calves", true },
            { 39, 1u << 9, "Shield", true },
            { 40, 1u << 10, "Tail", true },
            { 41, 1u << 11, "LongHair", true },
            { 42, 1u << 12, "Circlet", true },
            { 43, 1u << 13, "Ears", true },
            { 44, 1u << 14, "Mouth", false },
            { 45, 1u << 15, "Neck", false },
            { 46, 1u << 16, "Chest", false },
            { 47, 1u << 17, "Back", false },
            { 48, 1u << 18, "Misc1", false },
            { 49, 1u << 19, "Pelvis", false },
            { 50, 1u << 20, "DecapHead", false },
            { 51, 1u << 21, "Decapitate", false },
            { 52, 1u << 22, "Pelvis2", false },
            { 53, 1u << 23, "LegRight", false },
            { 54, 1u << 24, "LegLeft", false },
            { 55, 1u << 25, "FaceJewelry", false },
            { 56, 1u << 26, "Chest2", false },
            { 57, 1u << 27, "Shoulder", false },
            { 58, 1u << 28, "ArmLeft", false },
            { 59, 1u << 29, "ArmRight", false },
            { 60, 1u << 30, "Misc2", false },
            { 61, 1u << 31, "FX01", false },
        };

        std::vector<SlotInfo> kManaged;
        bool kManagedInit = false;

        const std::vector<SlotInfo>& ManagedCached() {
            if (!kManagedInit) {
                for (const auto& s : kAllSlots) {
                    if (s.managed) {
                        kManaged.push_back(s);
                    }
                }
                kManagedInit = true;
            }
            return kManaged;
        }
    }

    const std::vector<SlotInfo>& AllSlots() { return kAllSlots; }

    const std::vector<SlotInfo>& ManagedSlots() { return ManagedCached(); }

    const SlotInfo* FindSlot(std::uint32_t ckIndex) {
        for (const auto& s : kAllSlots) {
            if (s.ckIndex == ckIndex) {
                return &s;
            }
        }
        return nullptr;
    }

    bool IsManagedSlot(std::uint32_t ckIndex) {
        const auto* s = FindSlot(ckIndex);
        return s && s->managed;
    }

    std::string DescribeMask(std::uint32_t mask) {
        std::string out;
        for (const auto& s : kAllSlots) {
            if (mask & s.bit) {
                if (!out.empty()) {
                    out += '+';
                }
                out += std::format("{}", s.ckIndex);
            }
        }
        if (out.empty()) {
            out = std::format("0x{:X}", mask);
        }
        return out;
    }

    bool MaskTouchesManaged(std::uint32_t mask) {
        for (const auto& s : kAllSlots) {
            if (s.managed && (mask & s.bit)) {
                return true;
            }
        }
        return false;
    }
}
