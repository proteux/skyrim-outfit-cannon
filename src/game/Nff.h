#pragma once

#include "model/FormRef.h"

#include <cstdint>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace outfitcannon::game {
    // NFF OutTypeFac ranks
    inline constexpr int kOutfitNormal = 0;
    inline constexpr int kOutfitTown = 1;
    inline constexpr int kOutfitHome = 2;

    bool NffPresent();
    bool NdndPresent();
    bool IsNffFollower(RE::Actor* actor);
    int WornOutfitKind(RE::Actor* actor);  // -1 if ineligible
    std::string OutfitKindName(int kind);

    // Import chest contents mapped onto managed slots (first form ID wins per slot).
    std::unordered_map<std::uint32_t, model::FormRef> ReadChestAsOutfit(RE::Actor* actor, int kind);

    // Calls Papyrus oc_MainQuest.SaveOutfit — NFF (+ NDND when present).
    void SaveViaPapyrus(RE::Actor* actor, int kind, const std::unordered_map<std::uint32_t, model::FormRef>& draft,
        std::function<void(bool ok, std::string message)> done);
}
