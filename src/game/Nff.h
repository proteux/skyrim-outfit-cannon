#pragma once

#include "model/FormRef.h"

#include <array>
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

    // Favorite write mode for SaveViaPapyrus / PersistOutfit.
    inline constexpr int kFavNone = -2;    // today's pick only (Cannon power)
    inline constexpr int kFavAppend = -1;  // next empty favorite slot

    inline constexpr int kMaxFavoritesLimit = 20;

    struct FavMeta {
        int count = 0;
        int max = 6;
        std::array<int, kMaxFavoritesLimit> pieceCounts{};
        std::array<int, 3> kindCounts{};  // Normal / Town / Home filled counts
        int wornKind = -1;                // NFF OutTypeFac rank when queried
        bool valid = false;
    };

    bool NffPresent();
    bool NdndPresent();
    bool IsNffFollower(RE::Actor* actor);       // in nwsFF_storedFac
    bool IsNffOutfitEligible(RE::Actor* actor);  // stored + Normal/Town/Home worn
    bool IsTempActorForm(RE::Actor* actor);      // 0xFFxxxxxx preview / created refs
    int WornOutfitKind(RE::Actor* actor);  // -1 if ineligible (stub; prefer ResolveWornOutfitKind)
    void ResolveWornOutfitKind(RE::Actor* actor, std::function<void(int kind)> done);
    // Player location → Normal/Town/Home (NFF-style keywords). Always 0–2.
    void ResolveZoneOutfitKind(std::function<void(int kind)> done);
    std::string OutfitKindName(int kind);

    // Import chest contents mapped onto managed slots (first form ID wins per slot).
    std::unordered_map<std::uint32_t, model::FormRef> ReadChestAsOutfit(RE::Actor* actor, int kind);

    // Query NDND favorite slot metadata for the UI (async Papyrus).
    void QueryFavorites(RE::Actor* actor, int kind, std::function<void(FavMeta meta)> done);

    // Load one favorite into an OutfitMap (async Papyrus → forms → biped slots).
    void ReadFavoriteAsOutfit(RE::Actor* actor, int kind, int index,
                              std::function<void(std::unordered_map<std::uint32_t, model::FormRef> map)> done);

    // Load NDND today's pick into an OutfitMap (async Papyrus → forms → biped slots).
    void ReadPickAsOutfit(RE::Actor* actor, int kind,
                          std::function<void(std::unordered_map<std::uint32_t, model::FormRef> map)> done);

    // NFF baseOutfits original, or ok:actorbase so the caller can read TESNPC::defaultOutfit.
    // SetOutfit for Home/Town/Normal overwrites ActorBase.defaultOutfit — do not trust it on NFF followers.
    void ReadDefaultAsOutfit(RE::Actor* actor,
                             std::function<void(std::unordered_map<std::uint32_t, model::FormRef> map, std::string message)> done);

    // NDND Surprise Me! for the worn category (must match kind). Async Papyrus.
    void SurpriseRandom(RE::Actor* actor, int kind, std::function<void(bool ok, std::string message)> done);

    // Calls Papyrus oc_MainQuest.SaveOutfitFromDll — NFF (+ NDND), house mannequin, or ok:direct-skip.
    // favIndex: kFavNone, kFavAppend, or a filled slot index to overwrite.
    void SaveViaPapyrus(RE::Actor* actor, int kind, const std::unordered_map<std::uint32_t, model::FormRef>& draft,
                        int favIndex, std::function<void(bool ok, std::string message)> done);
}
