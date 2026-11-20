#pragma once

#include "model/FormRef.h"
#include "model/Slots.h"

#include <cstdint>
#include <string>
#include <unordered_map>

namespace outfitcannon::game {
    using OutfitMap = std::unordered_map<std::uint32_t, model::FormRef>;

    class Session {
    public:
        static Session& Get();

        bool active() const { return targetId_ != 0; }
        bool dirty() const { return dirty_; }
        RE::FormID targetId() const { return targetId_; }
        const std::string& targetName() const { return targetName_; }
        bool targetFemale() const { return targetFemale_; }
        std::uint32_t selectedSlot() const { return selectedSlot_; }
        void SetSelectedSlot(std::uint32_t ck) { selectedSlot_ = ck; }
        const OutfitMap& draft() const { return draft_; }
        const OutfitMap& snapshot() const { return snapshot_; }

        // Start session: snapshot worn gear into draft (no strip).
        bool Begin(RE::Actor* actor, std::string& error);
        void Cancel();  // restore snapshot
        void EndClean();  // after successful save

        void Assign(std::uint32_t ckSlot, RE::TESObjectARMO* armor);
        void ClearSlot(std::uint32_t ckSlot);
        void ClearOutfit();
        void ImportWornFromSnapshot();
        void ApplyDraftToActor();  // live equip current draft from nude base of managed slots

        void SetDontMove(bool on);
        void ReleaseHoldOnLoad();

        std::uint32_t generation() const { return generation_; }

    private:
        OutfitMap ReadWorn(RE::Actor* actor) const;
        void StripManaged(RE::Actor* actor) const;
        void EquipMap(RE::Actor* actor, const OutfitMap& map) const;
        std::int32_t CountInInventory(RE::Actor* actor, RE::TESBoundObject* obj) const;
        model::FormRef RefOf(RE::TESForm* form) const;
        RE::TESObjectARMO* ResolveArmor(const model::FormRef& ref) const;

        RE::FormID targetId_ = 0;
        std::string targetName_;
        bool targetFemale_ = false;
        bool dirty_ = false;
        bool holding_ = false;
        std::uint32_t selectedSlot_ = model::kFirstSlot;
        OutfitMap snapshot_;
        OutfitMap draft_;
        std::uint32_t generation_ = 1;
    };
}
