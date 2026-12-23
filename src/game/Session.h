#pragma once

#include "model/Assignment.h"
#include "model/FormRef.h"
#include "model/Slots.h"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace outfitcannon::game {
    using OutfitMap = std::unordered_map<std::uint32_t, model::FormRef>;

    class Session {
    public:
        static Session& Get();

        bool active() const { return targetId_ != 0; }
        bool dirty() const { return dirty_; }
        RE::FormID targetId() const { return targetId_; }
        RE::FormID previewId() const { return previewId_; }
        const std::string& targetName() const { return targetName_; }
        bool targetFemale() const { return targetFemale_; }
        std::uint32_t selectedSlot() const { return selectedSlot_; }
        void SetSelectedSlot(std::uint32_t ck) { selectedSlot_ = ck; }
        const OutfitMap& draft() const { return draft_; }
        const OutfitMap& snapshot() const { return snapshot_; }

        // Start session: snapshot worn gear into draft; spawn preview clone at player.
        bool Begin(RE::Actor* actor, std::string& error);
        void Cancel();  // tear down clone; real NPC untouched
        // After successful save — dress real NPC (skipped for house mannequins; Papyrus owns that).
        // Clone stays for further edits.
        void EndClean();
        void MarkStored();  // draft was saved for later: the real NPC keeps what they wear

        // fromInventory: Apply moves the player's own item to them instead of making a copy.
        void Assign(std::uint32_t ckSlot, RE::TESObjectARMO* armor, bool fromInventory = false);
        void ClearSlot(std::uint32_t ckSlot);
        void ClearOutfit();  // strip all unlocked slots (locked pieces stay)
        void ImportWornFromSnapshot();
        void LoadSavedOutfit(const OutfitMap& map);  // replace draft with a stored outfit; not an edit
        void ImportOutfit(const OutfitMap& map);  // replace draft (clipboard paste / load)
        // Load TESNPC::defaultOutfit into the draft (non-NFF). Returns false if missing/empty.
        bool ImportActorBaseOutfit();
        // NFF: baseOutfits original; else ActorBase.defaultOutfit. Async via Papyrus when NFF.
        void ImportDefaultOutfit(std::function<void(bool ok, std::string message)> done);
        void ApplyDraftToActor();  // live equip on clone (or real NPC if clone failed)

        bool IsSlotLocked(std::uint32_t ckSlot) const;
        void SetSlotLocked(std::uint32_t ckSlot, bool locked);
        void ToggleSlotLocked(std::uint32_t ckSlot);

        OutfitMap CaptureWorn(RE::Actor* actor) const { return ReadWorn(actor); }
        // Dress any NPC without touching editor state. Returns pieces that had to be added to their inventory.
        std::vector<model::FormRef> DressActor(RE::Actor* actor, const OutfitMap& map) const;
        // As DressActor, but nullopt (and no equip calls) when they already wear it.
        std::optional<std::vector<model::FormRef>> RedressIfChanged(RE::Actor* actor, const OutfitMap& map) const;
        // Take off an assigned outfit, return `given` to the player, delete the pieces we added, wear the default
        // outfit again.
        void RestoreDefaultOutfit(RE::Actor* actor, const OutfitMap& assigned,
                                  const std::vector<model::FormRef>& added,
                                  const std::vector<model::FormRef>& given) const;

        // Temporary catalog hover — does not dirty the draft.
        void SetPreview(RE::TESObjectARMO* armor);
        void ClearPreview();
        bool hasPreview() const { return !preview_.empty(); }
        std::uint32_t previewMask() const { return previewMask_; }
        const model::FormRef& preview() const { return preview_; }
        bool usingClone() const { return usingClone_; }

        void SetDontMove(bool on);
        void ReleaseHoldOnLoad();
        void OnSaveGame();
        void TickPreview();  // poll clone readiness / fallback each UI frame

        // FormRef keys of draft pieces that Apply will take from the player. Loading an outfit clears them.
        const std::unordered_set<std::string>& inventoryPicks() const { return inventoryPicks_; }
        void AddInventoryPicks(const std::unordered_set<std::string>& keys) { inventoryPicks_.insert(keys.begin(), keys.end()); }
        // Hands the picks to a save in progress, so applying twice can't take two items.
        std::unordered_set<std::string> TakeInventoryPicks() { return std::exchange(inventoryPicks_, {}); }
        std::size_t InventoryPieceCount() const;  // draft pieces among inventoryPicks

        model::FormRef RefOf(RE::TESForm* form) const;
        RE::TESObjectARMO* ResolveArmor(const model::FormRef& ref) const;

        std::uint32_t generation() const { return generation_; }

        // Unique armor pieces in the draft (multi-slot counts once).
        std::size_t DraftPieceCount() const;
        std::size_t CopyDraftToPlayer() const;  // adds one new copy of each piece; returns how many

    private:
        OutfitMap ReadWorn(RE::Actor* actor) const;
        OutfitMap ReadActorBaseOutfit(RE::Actor* actor) const;
        void StripManaged(RE::Actor* actor) const;
        void UnequipRefs(RE::Actor* actor, const std::vector<model::FormRef>& refs) const;
        void EquipMap(RE::Actor* actor, const OutfitMap& map);
        void DressClone(RE::Actor* clone, const OutfitMap& map);  // swaps only the pieces that differ
        OutfitMap VisualOutfit() const;
        void RememberEquipped(const OutfitMap& map);
        void LogWornDiff(RE::Actor* actor, const model::WornDiff& diff) const;
        std::int32_t CountInInventory(RE::Actor* actor, RE::TESBoundObject* obj) const;
        void WriteArmorToDraft(RE::TESObjectARMO* armor, const model::FormRef& ref);
        RE::Actor* PreviewSubject() const;
        void TeardownPreview();
        void CommitDraftToReal();
        void FallbackToLiveTarget(const char* reason);

        RE::FormID targetId_ = 0;
        RE::FormID previewId_ = 0;
        std::string targetName_;
        bool targetFemale_ = false;
        bool dirty_ = false;
        bool holding_ = false;
        bool usingClone_ = false;
        RE::FormID dressedPreviewId_ = 0;
        std::uint32_t selectedSlot_ = model::kFirstSlot;
        OutfitMap snapshot_;
        OutfitMap draft_;
        std::unordered_set<std::uint32_t> lockedSlots_;
        std::unordered_set<std::string> inventoryPicks_;
        model::FormRef preview_;
        std::uint32_t previewMask_ = 0;
        std::vector<model::FormRef> lastEquipped_;
        std::uint32_t generation_ = 1;
    };
}
