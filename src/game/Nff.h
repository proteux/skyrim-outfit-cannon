#pragma once

#include "model/FormRef.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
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

    // What to do with other items in the NFF chest. Same values as OTHERS_* in oc_MainQuest.
    enum class ChestItems : std::int32_t { Ask = 0, Keep = 1, Destroy = 2 };

    struct FavMeta {
        int count = 0;
        int max = 6;
        std::array<int, kMaxFavoritesLimit> pieceCounts{};
        std::array<int, 3> kindCounts{};  // Normal / Town / Home filled counts
        std::array<bool, 3> randomized{};  // NDND is on and set to randomize Normal / Town / Home
        int wornKind = -1;                // NFF OutTypeFac rank when queried
        bool valid = false;
    };

    bool NffPresent();
    bool NdndPresent();
    bool IsNffFollower(RE::Actor* actor);       // in nwsFF_storedFac
    bool IsNffOutfitEligible(RE::Actor* actor);  // stored + Normal/Town/Home worn
    bool NeedsNffOutfitSlot(RE::Actor* actor);   // recruited through NFF, but no outfit created yet
    // Outfit kinds an eligible follower has, as model::OutfitKinds bits. NFF never wears the others.
    unsigned NffOutfitKinds(RE::Actor* actor);
    bool IsTempActorForm(RE::Actor* actor);      // 0xFFxxxxxx preview / created refs
    void ResolveWornOutfitKind(RE::Actor* actor, std::function<void(int kind)> done);
    // Worn kind now (Normal/Town/Home), or -1 if not wearing an NFF outfit.
    int WornOutfitKind(RE::Actor* actor);
    std::string OutfitKindName(int kind);
    // Why `kind` can't be used for this follower, and how to create it.
    std::string MissingOutfitKindHelp(std::string_view name, int kind);

    // Query NDND favorite slot metadata for the UI (async Papyrus).
    void QueryFavorites(RE::Actor* actor, int kind, std::function<void(FavMeta meta)> done);

    // Load one favorite into an OutfitMap (async Papyrus → forms → biped slots).
    void ReadFavoriteAsOutfit(RE::Actor* actor, int kind, int index,
                              std::function<void(std::unordered_map<std::uint32_t, model::FormRef> map)> done);

    // Forget one NDND favorite; later ones move down a number. Their clothes don't change. Fails if the follower no
    // longer has `shown` favorites, because index may then be a different outfit. Async Papyrus.
    void DeleteFavorite(RE::Actor* actor, int kind, int index, int shown,
                        std::function<void(bool ok, std::string message)> done);

    // What the follower wears for a kind: its NFF chest, or NDND's pick from it. ok with an empty map = empty chest.
    void ReadKindAsOutfit(RE::Actor* actor, int kind,
                          std::function<void(bool ok, std::unordered_map<std::uint32_t, model::FormRef> map,
                                             std::string message)> done);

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
    // With ChestItems::Ask, fails with "confirm:<count>" if the NFF chest has other items in it.
    // Keep moves them to the player; Destroy deletes them.
    void SaveViaPapyrus(RE::Actor* actor, int kind, const std::unordered_map<std::uint32_t, model::FormRef>& draft,
                        int favIndex, ChestItems others, bool wearNow, std::function<void(bool ok, std::string message)> done);

    // True if msg says the outfit was saved to a kind they aren't wearing, so they were not dressed.
    bool StoredForLater(std::string_view msg);

    // Number of items at risk if msg is a "confirm:<count>" reply, else 0.
    int ConfirmCount(std::string_view msg);
}
