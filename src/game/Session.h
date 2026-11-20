#pragma once

#include "model/FormRef.h"
#include "model/Slots.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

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
        void ApplyDraftToActor();  // live equip current draft (+ optional hover preview)

        // Temporary catalog hover — does not dirty the draft.
        void SetPreview(RE::TESObjectARMO* armor);
        void ClearPreview();
        bool hasPreview() const { return !preview_.empty(); }
        std::uint32_t previewMask() const { return previewMask_; }
        const model::FormRef& preview() const { return preview_; }

        void SetDontMove(bool on);
        void ReleaseHoldOnLoad();

        std::uint32_t generation() const { return generation_; }

        // Unique armor pieces in the draft (multi-slot counts once).
        std::size_t DraftPieceCount() const;

    private:
        OutfitMap ReadWorn(RE::Actor* actor) const;
        void StripManaged(RE::Actor* actor) const;
        void UnequipRefs(RE::Actor* actor, const std::vector<model::FormRef>& refs) const;
        void EquipMap(RE::Actor* actor, const OutfitMap& map);
        OutfitMap VisualOutfit() const;
        void RememberEquipped(const OutfitMap& map);
        std::int32_t CountInInventory(RE::Actor* actor, RE::TESBoundObject* obj) const;
        model::FormRef RefOf(RE::TESForm* form) const;
        RE::TESObjectARMO* ResolveArmor(const model::FormRef& ref) const;
        void WriteArmorToDraft(RE::TESObjectARMO* armor, const model::FormRef& ref);

        RE::FormID targetId_ = 0;
        std::string targetName_;
        bool targetFemale_ = false;
        bool dirty_ = false;
        bool holding_ = false;
        std::uint32_t selectedSlot_ = model::kFirstSlot;
        OutfitMap snapshot_;
        OutfitMap draft_;
        model::FormRef preview_;
        std::uint32_t previewMask_ = 0;
        std::vector<model::FormRef> lastEquipped_;
        std::uint32_t generation_ = 1;
    };
}
