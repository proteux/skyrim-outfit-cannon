#include "game/Session.h"

#include "Debug.h"
#include "game/Nff.h"
#include "game/Papyrus.h"
#include "game/PlayerItems.h"
#include "game/PreviewStage.h"
#include "game/Task.h"
#include "game/Targets.h"
#include "model/Assignment.h"

#include <unordered_set>

namespace outfitcannon::game {
    namespace {
        constexpr const char* kHoldKey = "oc_dontmove";
        RE::FormID g_heldId = 0;

        std::uint32_t MaskOf(RE::TESObjectARMO* armor) {
            return armor ? static_cast<std::uint32_t>(armor->GetSlotMask().get()) : 0;
        }

        void LogOutfit(const char* label, const OutfitMap& map) {
            OC_DEBUG("{}: {} piece(s)", label, map.size());
            for (const auto& [ck, ref] : map) {
                const auto* slot = model::FindSlot(ck);
                OC_DEBUG("  slot {} ({}) -> {}", ck, slot ? slot->name : "?", ref.key());
            }
        }

        std::vector<model::FormRef> UniqueRefs(const OutfitMap& map) {
            std::vector<model::FormRef> out;
            std::unordered_set<std::string> seen;
            for (const auto& [ck, ref] : map) {
                (void)ck;
                if (ref.empty() || !seen.insert(ref.key()).second) {
                    continue;
                }
                out.push_back(ref);
            }
            return out;
        }

        // Outfit items are tagged in the inventory, which keeps the exact pieces a leveled outfit rolled.
        std::vector<RE::TESObjectARMO*> DefaultOutfitItems(RE::Actor* actor) {
            std::vector<RE::TESObjectARMO*> items;
            for (const auto& [obj, data] : actor->GetInventory([](RE::TESBoundObject& o) { return o.IsArmor(); })) {
                const auto& entry = data.second;
                if (data.first <= 0 || !entry || !entry->extraLists) {
                    continue;
                }
                for (auto* extra : *entry->extraLists) {
                    if (extra && extra->HasType(RE::ExtraDataType::kOutfitItem)) {
                        items.push_back(obj->As<RE::TESObjectARMO>());
                        break;
                    }
                }
            }
            return items;
        }
    }

    Session& Session::Get() {
        static Session s;
        return s;
    }

    model::FormRef Session::RefOf(RE::TESForm* form) const {
        model::FormRef r;
        if (!form) {
            return r;
        }
        if (auto* file = form->GetFile(0)) {
            r.plugin = file->GetFilename();
            r.localId = form->GetLocalFormID() & 0xFFFFFFu;
        }
        return r;
    }

    RE::TESObjectARMO* Session::ResolveArmor(const model::FormRef& ref) const {
        if (ref.empty()) {
            OC_DEBUG("ResolveArmor: empty ref");
            return nullptr;
        }
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            OC_DEBUG("ResolveArmor: no TESDataHandler for {}", ref.key());
            return nullptr;
        }
        auto* form = data->LookupForm(ref.localId, ref.plugin);
        if (!form) {
            OC_DEBUG("ResolveArmor: LookupForm missed {}", ref.key());
            return nullptr;
        }
        auto* armor = form->As<RE::TESObjectARMO>();
        if (!armor) {
            OC_DEBUG("ResolveArmor: {} is formType {} not ARMO", ref.key(), static_cast<int>(form->GetFormType()));
        }
        return armor;
    }

    OutfitMap Session::ReadWorn(RE::Actor* actor) const {
        OutfitMap map;
        if (!actor) {
            return map;
        }
        using Slot = RE::BGSBipedObjectForm::BipedObjectSlot;
        for (const auto& slot : model::AllSlots()) {
            auto* armor = actor->GetWornArmor(static_cast<Slot>(slot.bit));
            if (armor) {
                map[slot.ckIndex] = RefOf(armor);
            }
        }
        return map;
    }

    OutfitMap Session::ReadActorBaseOutfit(RE::Actor* actor) const {
        OutfitMap map;
        if (!actor) {
            return map;
        }
        auto* base = actor->GetActorBase();
        if (!base || !base->defaultOutfit) {
            OC_DEBUG("ReadActorBaseOutfit: no defaultOutfit on {:08X}", actor->GetFormID());
            return map;
        }

        const auto level = actor->GetLevel();
        std::vector<RE::TESObjectARMO*> armors;
        std::unordered_set<RE::FormID> visiting;

        const auto collect = [&](auto&& self, RE::TESForm* form) -> void {
            if (!form || !visiting.insert(form->GetFormID()).second) {
                return;
            }
            if (auto* armor = form->As<RE::TESObjectARMO>()) {
                armors.push_back(armor);
                return;
            }
            auto* lev = form->As<RE::TESLevItem>();
            if (!lev) {
                return;
            }
            const bool useAll = (lev->llFlags & RE::TESLeveledList::kUseAll) != 0;
            if (useAll) {
                for (std::uint8_t i = 0; i < lev->numEntries; ++i) {
                    self(self, lev->entries[i].form);
                }
                return;
            }
            // Prefer the engine's level-aware roll so conflicting LL options don't all land.
            RE::BSScrapArray<RE::CALCED_OBJECT> calced;
            lev->CalculateCurrentFormList(level, 1, calced, 0, false);
            if (!calced.empty()) {
                for (auto& obj : calced) {
                    self(self, obj.form);
                }
                return;
            }
            for (std::uint8_t i = 0; i < lev->numEntries; ++i) {
                const auto& entry = lev->entries[i];
                if (entry.level > level) {
                    continue;
                }
                self(self, entry.form);
            }
        };

        base->defaultOutfit->ForEachItem([&](RE::TESForm* item) {
            collect(collect, item);
            return RE::BSContainer::ForEachResult::kContinue;
        });

        for (auto* armor : armors) {
            const auto ref = RefOf(armor);
            if (ref.empty()) {
                continue;
            }
            const auto mask = MaskOf(armor);
            for (const auto& slot : model::AllSlots()) {
                if ((mask & slot.bit) != 0) {
                    map[slot.ckIndex] = ref;
                }
            }
        }
        OC_DEBUG("ReadActorBaseOutfit {:08X} outfit={:08X} pieces={}", actor->GetFormID(),
                 base->defaultOutfit->GetFormID(), UniqueRefs(map).size());
        return map;
    }

    std::int32_t Session::CountInInventory(RE::Actor* actor, RE::TESBoundObject* obj) const {
        if (!actor || !obj) {
            return 0;
        }
        const auto counts = actor->GetInventoryCounts();
        if (const auto it = counts.find(obj); it != counts.end()) {
            return it->second;
        }
        return 0;
    }

    void Session::UnequipRefs(RE::Actor* actor, const std::vector<model::FormRef>& refs) const {
        if (!actor) {
            return;
        }
        auto* mgr = RE::ActorEquipManager::GetSingleton();
        if (!mgr) {
            return;
        }
        for (const auto& ref : refs) {
            if (auto* armor = ResolveArmor(ref)) {
                OC_DEBUG("UnequipObject {}", ref.key());
                mgr->UnequipObject(actor, armor, nullptr, 1, nullptr, false, true, false, true);
            }
        }
    }

    void Session::StripManaged(RE::Actor* actor) const {
        if (!actor) {
            OC_DEBUG("StripManaged: null actor");
            return;
        }
        auto* mgr = RE::ActorEquipManager::GetSingleton();
        if (!mgr) {
            OC_DEBUG("StripManaged: no ActorEquipManager");
            return;
        }
        const auto worn = ReadWorn(actor);
        LogOutfit("StripManaged before", worn);
        std::unordered_set<std::string> seen;
        for (const auto& [ck, ref] : worn) {
            if (!model::IsManagedSlot(ck)) {
                continue;
            }
            if (!seen.insert(ref.key()).second) {
                continue;
            }
            if (auto* armor = ResolveArmor(ref)) {
                OC_DEBUG("UnequipObject {}", ref.key());
                mgr->UnequipObject(actor, armor, nullptr, 1, nullptr, false, true, false, true);
            }
        }
        LogOutfit("StripManaged after", ReadWorn(actor));
    }

    void Session::LogWornDiff(RE::Actor* actor, const model::WornDiff& diff) const {
        const auto outfitItems = DefaultOutfitItems(actor);
        const auto logPieces = [&](const char* label, const std::vector<model::FormRef>& refs) {
            for (const auto& ref : refs) {
                auto* armor = ResolveArmor(ref);
                const bool isDefault = armor && std::ranges::find(outfitItems, armor) != outfitItems.end();
                logger::info("  {}: {} ({}) slots {}, {} in inventory{}", label, armor ? armor->GetName() : "?",
                             ref.key(), model::DescribeMask(MaskOf(armor)), CountInInventory(actor, armor),
                             isDefault ? ", default outfit" : "");
            }
        };
        const char* name = actor->GetDisplayFullName();
        logger::info("{} ({:08X}) differs from saved outfit: {} extra, {} missing, {} in unchecked slots",
                     name && *name ? name : "?", actor->GetFormID(), diff.extra.size(), diff.missing.size(),
                     diff.unchecked.size());
        logPieces("extra", diff.extra);
        logPieces("missing", diff.missing);
        logPieces("unchecked", diff.unchecked);
    }

    void Session::RememberEquipped(const OutfitMap& map) { lastEquipped_ = UniqueRefs(map); }

    void Session::EquipMap(RE::Actor* actor, const OutfitMap& map) {
        if (!actor) {
            OC_DEBUG("EquipMap: null actor");
            return;
        }
        auto* mgr = RE::ActorEquipManager::GetSingleton();
        if (!mgr) {
            OC_DEBUG("EquipMap: no ActorEquipManager");
            return;
        }
        UnequipRefs(actor, lastEquipped_);
        DressActor(actor, map);
        RememberEquipped(map);
    }

    void Session::DressClone(RE::Actor* clone, const OutfitMap& map) {
        auto* mgr = RE::ActorEquipManager::GetSingleton();
        if (!clone || !mgr) {
            return;
        }
        std::unordered_set<std::string> wanted;
        for (const auto& ref : UniqueRefs(map)) {
            wanted.insert(ref.key());
        }
        std::unordered_set<std::string> ours;
        for (const auto& ref : lastEquipped_) {
            ours.insert(ref.key());
        }

        std::unordered_set<std::string> dropped;
        std::vector<model::FormRef> drop;
        for (const auto& [ck, ref] : ReadWorn(clone)) {
            const auto key = ref.key();
            // Leave pieces in unmanaged slots alone unless we put them there.
            if (ref.empty() || wanted.contains(key) || (!model::IsManagedSlot(ck) && !ours.contains(key))) {
                continue;
            }
            if (dropped.insert(key).second) {
                drop.push_back(ref);
            }
        }
        UnequipRefs(clone, drop);

        std::unordered_set<std::string> worn;
        for (const auto& ref : UniqueRefs(ReadWorn(clone))) {
            worn.insert(ref.key());
        }
        std::size_t equipped = 0;
        for (const auto& ref : UniqueRefs(map)) {
            auto* armor = worn.contains(ref.key()) ? nullptr : ResolveArmor(ref);
            if (!armor) {
                continue;
            }
            if (CountInInventory(clone, armor) < 1) {
                clone->AddObjectToContainer(armor, nullptr, 1, nullptr);
            }
            OC_DEBUG("EquipObject {}", ref.key());
            mgr->EquipObject(clone, armor, nullptr, 1, nullptr, false, true, false, true);
            ++equipped;
        }
        OC_DEBUG("DressClone {:08X}: {} taken off, {} put on, {} wanted", clone->GetFormID(), drop.size(), equipped,
                 wanted.size());
        RememberEquipped(map);
    }

    std::vector<model::FormRef> Session::DressActor(RE::Actor* actor, const OutfitMap& map) const {
        std::vector<model::FormRef> added;
        auto* mgr = RE::ActorEquipManager::GetSingleton();
        if (!actor || !mgr) {
            return added;
        }
        LogOutfit("DressActor want", map);
        StripManaged(actor);
        std::unordered_set<std::string> seen;
        for (const auto& [ck, ref] : map) {
            (void)ck;
            if (ref.empty() || !seen.insert(ref.key()).second) {
                continue;
            }
            if (auto* armor = ResolveArmor(ref)) {
                const auto have = CountInInventory(actor, armor);
                if (have < 1) {
                    OC_DEBUG("AddObjectToContainer {} (was {})", ref.key(), have);
                    actor->AddObjectToContainer(armor, nullptr, 1, nullptr);
                    added.push_back(ref);
                } else {
                    OC_DEBUG("inventory already has {} x{}", ref.key(), have);
                }
                OC_DEBUG("EquipObject {}", ref.key());
                mgr->EquipObject(actor, armor, nullptr, 1, nullptr, false, true, false, true);
            }
        }
        LogOutfit("DressActor worn after", ReadWorn(actor));
        return added;
    }

    std::optional<std::vector<model::FormRef>> Session::RedressIfChanged(RE::Actor* actor, const OutfitMap& map) const {
        // Pieces from removed plugins can never be worn; leave them out or every check would mismatch.
        OutfitMap want;
        for (const auto& [ck, ref] : map) {
            if (ResolveArmor(ref)) {
                want[ck] = ref;
            }
        }
        if (want.empty() && !map.empty()) {
            return std::nullopt;  // nothing left of the outfit: don't strip them for it
        }
        if (!actor) {
            return std::nullopt;
        }
        const auto diff = model::DiffWorn(want, ReadWorn(actor));
        if (diff.extra.empty() && diff.missing.empty()) {
            return std::nullopt;
        }
        LogWornDiff(actor, diff);
        return DressActor(actor, want);
    }

    void Session::RestoreDefaultOutfit(RE::Actor* actor, const OutfitMap& assigned,
                                       const std::vector<model::FormRef>& added,
                                       const std::vector<model::FormRef>& given) const {
        auto* mgr = RE::ActorEquipManager::GetSingleton();
        if (!actor || !mgr) {
            return;
        }
        UnequipRefs(actor, UniqueRefs(assigned));
        // Before deleting `added`: both can name the same piece, and the player's item must win.
        for (const auto& ref : given) {
            ReturnToPlayer(ResolveArmor(ref), actor);
        }
        for (const auto& ref : added) {
            if (auto* armor = ResolveArmor(ref); armor && CountInInventory(actor, armor) > 0) {
                actor->RemoveItem(armor, 1, RE::ITEM_REMOVE_REASON::kRemove, nullptr, nullptr);
            }
        }
        const auto outfitItems = DefaultOutfitItems(actor);
        if (outfitItems.empty()) {
            if (const auto base = ReadActorBaseOutfit(actor); !base.empty()) {
                DressActor(actor, base);
            }
            return;
        }
        for (auto* armor : outfitItems) {
            mgr->EquipObject(actor, armor, nullptr, 1, nullptr, false, false, false, true);
        }
    }

    OutfitMap Session::VisualOutfit() const {
        OutfitMap visual = draft_;
        if (preview_.empty()) {
            return visual;
        }
        auto* armor = ResolveArmor(preview_);
        const auto mask = previewMask_ ? previewMask_ : MaskOf(armor);
        for (auto it = visual.begin(); it != visual.end();) {
            auto* other = ResolveArmor(it->second);
            if (other && (MaskOf(other) & mask) != 0) {
                it = visual.erase(it);
            } else {
                ++it;
            }
        }
        if (armor) {
            for (const auto& slot : model::AllSlots()) {
                if (mask & slot.bit) {
                    visual[slot.ckIndex] = preview_;
                }
            }
        }
        return visual;
    }

    void Session::WriteArmorToDraft(RE::TESObjectARMO* armor, const model::FormRef& ref) {
        const auto mask = MaskOf(armor);
        for (auto it = draft_.begin(); it != draft_.end();) {
            auto* other = ResolveArmor(it->second);
            if (other && (MaskOf(other) & mask) != 0) {
                OC_DEBUG("Assign conflict erase slot {} ({})", it->first, it->second.key());
                it = draft_.erase(it);
            } else {
                ++it;
            }
        }
        for (const auto& slot : model::AllSlots()) {
            if (mask & slot.bit) {
                draft_[slot.ckIndex] = ref;
            }
        }
    }

    std::size_t Session::DraftPieceCount() const { return UniqueRefs(draft_).size(); }

    std::size_t Session::InventoryPieceCount() const {
        return static_cast<std::size_t>(std::ranges::count_if(
            UniqueRefs(draft_), [&](const model::FormRef& ref) { return inventoryPicks_.contains(ref.key()); }));
    }

    std::size_t Session::CopyDraftToPlayer() const {
        auto* player = RE::PlayerCharacter::GetSingleton();
        if (!player) {
            return 0;
        }
        std::size_t added = 0;
        for (const auto& ref : UniqueRefs(draft_)) {
            if (auto* armor = ResolveArmor(ref)) {
                player->AddObjectToContainer(armor, nullptr, 1, nullptr);
                ++added;
            }
        }
        logger::info("Copied {} piece(s) to the player", added);
        return added;
    }

    RE::Actor* Session::PreviewSubject() const {
        if (usingClone_) {
            if (auto* copy = PreviewStage::Get().CopyActor()) {
                return copy;
            }
            if (previewId_ != 0) {
                if (auto* copy = ActorById(previewId_)) {
                    return copy;
                }
            }
            return nullptr;
        }
        return ActorById(targetId_);
    }

    void Session::TeardownPreview() {
        PreviewStage::Get().End();
        previewId_ = 0;
        usingClone_ = false;
    }

    void Session::FallbackToLiveTarget(const char* reason) {
        logger::warn("Session: {} — previewing live NPC with SetDontMove", reason);
        previewId_ = 0;
        usingClone_ = false;
        dressedPreviewId_ = 0;
        PreviewStage::Get().End();
        SetDontMove(true);
        lastEquipped_ = UniqueRefs(ReadWorn(ActorById(targetId_)));
        ApplyDraftToActor();
    }

    void Session::TickPreview() {
        if (!active()) {
            return;
        }
        PreviewStage::Get().Update();
        if (usingClone_ && PreviewStage::Get().failed()) {
            FallbackToLiveTarget("clone preview failed");
            return;
        }
        // Dress the clone once its 3D is ready; ApplyDraftToActor skips it until then.
        if (usingClone_ && PreviewStage::Get().ready()) {
            const auto id = PreviewStage::Get().copyId();
            if (id != 0 && id != dressedPreviewId_) {
                dressedPreviewId_ = id;
                ApplyDraftToActor();
            }
        }
    }

    void Session::CommitDraftToReal() {
        auto* real = ActorById(targetId_);
        if (!real) {
            OC_DEBUG("CommitDraftToReal: real {:08X} missing", targetId_);
            return;
        }
        // lastEquipped_ tracks the clone; reset from the real NPC's current managed gear.
        lastEquipped_ = UniqueRefs(ReadWorn(real));
        EquipMap(real, draft_);
        LogOutfit("CommitDraftToReal", draft_);
    }

    bool Session::Begin(RE::Actor* actor, std::string& error) {
        if (!actor || actor->IsPlayerRef()) {
            error = "Pick a non-player actor";
            OC_DEBUG("Begin rejected: {}", error);
            return false;
        }
        if (PreviewStage::Get().IsAnyCopy(actor)) {
            error = "Pick a real NPC, not the preview clone";
            OC_DEBUG("Begin rejected: {}", error);
            return false;
        }
        if (actor->IsDead()) {
            error = "Target is dead";
            OC_DEBUG("Begin rejected: {}", error);
            return false;
        }
        // Combat / bleed-out is fine for open: preview is a clone. Save still refuses
        // SetOutfit while the real NPC is fighting (Papyrus WriteList).
        if (targetId_ != 0) {
            OC_DEBUG("Begin: ending prior session {:08X} dirty={}", targetId_, dirty_);
            TeardownPreview();
            if (holding_) {
                SetDontMove(false);
            }
            dirty_ = false;
            draft_.clear();
            inventoryPicks_.clear();
            snapshot_.clear();
            lockedSlots_.clear();
            lastEquipped_.clear();
            targetId_ = 0;
            previewId_ = 0;
            usingClone_ = false;
            dressedPreviewId_ = 0;
            targetName_.clear();
            preview_ = {};
            previewMask_ = 0;
        }

        snapshot_ = ReadWorn(actor);
        draft_ = snapshot_;
        lockedSlots_.clear();
        lastEquipped_.clear();
        preview_ = {};
        previewMask_ = 0;
        dirty_ = false;
        selectedSlot_ = model::kFirstSlot;

        if (!PreviewStage::Get().Begin(actor, error)) {
            OC_DEBUG("Begin rejected: preview stage {}", error);
            snapshot_.clear();
            draft_.clear();
            inventoryPicks_.clear();
            return false;
        }

        targetId_ = actor->GetFormID();
        const char* name = actor->GetDisplayFullName();
        targetName_ = name && *name ? name : "Unnamed";
        targetFemale_ = false;
        if (auto* base = actor->GetActorBase()) {
            targetFemale_ = base->GetSex() == RE::SEX::kFemale;
        }
        previewId_ = PreviewStage::Get().copyId();
        usingClone_ = previewId_ != 0;
        dressedPreviewId_ = 0;
        ++generation_;
        LogOutfit("Begin snapshot/draft", snapshot_);
        ApplyDraftToActor();
        logger::info("Session begin {} ({:08X}) preview={:08X} worn={}", targetName_, targetId_, previewId_,
                     DraftPieceCount());
        return true;
    }

    void Session::Cancel() {
        OC_DEBUG("Cancel target={:08X} preview={:08X} usingClone={}", targetId_, previewId_, usingClone_);
        preview_ = {};
        previewMask_ = 0;
        if (usingClone_) {
            // Real NPC was never mutated during clone preview.
            TeardownPreview();
        } else {
            // Live fallback: restore snapshot on the real NPC.
            if (auto* actor = ActorById(targetId_)) {
                EquipMap(actor, snapshot_);
            }
            TeardownPreview();
        }
        if (holding_) {
            SetDontMove(false);
        }
        dirty_ = false;
        draft_.clear();
        inventoryPicks_.clear();
        snapshot_.clear();
        lockedSlots_.clear();
        lastEquipped_.clear();
        targetId_ = 0;
        previewId_ = 0;
        usingClone_ = false;
        targetName_.clear();
        ++generation_;
        logger::info("Session cancelled");
    }

    void Session::MarkStored() {
        ClearPreview();
        // snapshot_ stays: it is still what the real NPC wears.
        dirty_ = false;
        ++generation_;
        logger::info("Session stored for later");
    }

    void Session::EndClean() {
        ClearPreview();
        if (usingClone_) {
            auto* real = ActorById(targetId_);
            // Papyrus SaveMannequin already AddItem/EquipItem'd. A second EquipMap
            // AddObjectToContainer re-enters OnItemAdded → USSEP full/duplicate bounce
            // silently dumps the outfit into the player inventory.
            if (real && IsHouseMannequin(real)) {
                OC_DEBUG("EndClean: skip CommitDraftToReal for mannequin {:08X}", targetId_);
            } else {
                CommitDraftToReal();
            }
        }
        // Live fallback already wears the draft on the real NPC.
        dirty_ = false;
        snapshot_ = draft_;
        if (auto* subject = PreviewSubject()) {
            lastEquipped_ = UniqueRefs(ReadWorn(subject));
        } else {
            RememberEquipped(draft_);
        }
        ++generation_;
        LogOutfit("EndClean kept", snapshot_);
        logger::info("Session saved clean");
    }

    void Session::Assign(std::uint32_t ckSlot, RE::TESObjectARMO* armor, bool fromInventory) {
        const auto* slot = model::FindSlot(ckSlot);
        if (!armor || (!slot && !model::IsAnySlot(ckSlot))) {
            OC_DEBUG("Assign skipped slot={} armor={}", ckSlot, armor ? armor->GetFormID() : 0u);
            return;
        }
        const auto mask = MaskOf(armor);
        if (slot && (mask & slot->bit) == 0 && mask != 0) {
            // Still allow — selected slot filters catalog; armor may be multi-slot that includes it.
            OC_DEBUG("Assign note: armor mask {:08X} may not include selected slot {}", mask, ckSlot);
        }
        const auto ref = RefOf(armor);
        if (model::IsAnySlot(ckSlot)) {
            OC_DEBUG("Assign Any <- {} mask={:08X}", ref.key(), mask);
        } else {
            OC_DEBUG("Assign slot {} <- {} mask={:08X}", ckSlot, ref.key(), mask);
        }
        ClearPreview();
        WriteArmorToDraft(armor, ref);
        if (fromInventory) {
            inventoryPicks_.insert(ref.key());
        } else {
            inventoryPicks_.erase(ref.key());
        }
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::ClearSlot(std::uint32_t ckSlot) {
        OC_DEBUG("ClearSlot {}", ckSlot);
        auto it = draft_.find(ckSlot);
        if (it == draft_.end() || it->second.empty()) {
            return;
        }
        const auto key = it->second.key();
        ClearPreview();
        for (auto i = draft_.begin(); i != draft_.end();) {
            if (i->second.key() == key) {
                i = draft_.erase(i);
            } else {
                ++i;
            }
        }
        dirty_ = true;
        ApplyDraftToActor();
    }

    bool Session::IsSlotLocked(std::uint32_t ckSlot) const { return lockedSlots_.contains(ckSlot); }

    void Session::SetSlotLocked(std::uint32_t ckSlot, bool locked) {
        if (!model::FindSlot(ckSlot)) {
            return;
        }
        if (locked) {
            lockedSlots_.insert(ckSlot);
        } else {
            lockedSlots_.erase(ckSlot);
        }
        OC_DEBUG("SetSlotLocked {} -> {}", ckSlot, locked);
    }

    void Session::ToggleSlotLocked(std::uint32_t ckSlot) { SetSlotLocked(ckSlot, !IsSlotLocked(ckSlot)); }

    void Session::ClearOutfit() {
        OC_DEBUG("ClearOutfit (was {} pieces, {} locked)", DraftPieceCount(), lockedSlots_.size());
        ClearPreview();
        // Strip every unlocked slot; multi-slot pieces that touch a locked slot stay.
        std::unordered_set<std::string> kill;
        for (const auto& [ck, ref] : draft_) {
            if (ref.empty() || IsSlotLocked(ck)) {
                continue;
            }
            kill.insert(ref.key());
        }
        for (const auto& [ck, ref] : draft_) {
            if (IsSlotLocked(ck) && !ref.empty()) {
                kill.erase(ref.key());
            }
        }
        for (auto i = draft_.begin(); i != draft_.end();) {
            if (kill.contains(i->second.key())) {
                i = draft_.erase(i);
            } else {
                ++i;
            }
        }
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::ImportWornFromSnapshot() {
        OC_DEBUG("ImportWornFromSnapshot");
        LogOutfit("snapshot", snapshot_);
        ClearPreview();
        draft_ = snapshot_;
        inventoryPicks_.clear();
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::ImportOutfit(const OutfitMap& map) {
        OC_DEBUG("ImportOutfit pieces={}", map.size());
        LogOutfit("import", map);
        ClearPreview();
        draft_ = map;
        inventoryPicks_.clear();
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::LoadSavedOutfit(const OutfitMap& map) {
        ImportOutfit(map);
        dirty_ = false;
    }

    bool Session::ImportActorBaseOutfit() {
        auto* actor = ActorById(targetId_);
        if (!actor) {
            OC_DEBUG("ImportActorBaseOutfit: target {:08X} missing", targetId_);
            return false;
        }
        const auto map = ReadActorBaseOutfit(actor);
        if (map.empty()) {
            OC_DEBUG("ImportActorBaseOutfit: empty default outfit");
            return false;
        }
        ImportOutfit(map);
        return true;
    }

    void Session::ImportDefaultOutfit(std::function<void(bool ok, std::string message)> done) {
        auto* actor = ActorById(targetId_);
        if (!actor) {
            if (done) {
                done(false, "No target");
            }
            return;
        }
        const auto tid = targetId_;
        ReadDefaultAsOutfit(actor, [this, tid, done = std::move(done)](OutfitMap map, std::string msg) {
            RunOnGame([this, tid, done = std::move(done), map = std::move(map), msg = std::move(msg)] {
                if (targetId_ != tid) {
                    return;
                }
                if (msg == "ok:actorbase") {
                    if (ImportActorBaseOutfit()) {
                        if (done) {
                            done(true, "Loaded ActorBase default outfit");
                        }
                    } else if (done) {
                        done(false, "No ActorBase default outfit");
                    }
                    return;
                }
                if (map.empty()) {
                    if (done) {
                        done(false, msg.empty() ? "No default outfit" : std::move(msg));
                    }
                    return;
                }
                ImportOutfit(map);
                if (done) {
                    done(true, msg.empty() ? "Loaded default outfit" : std::move(msg));
                }
            });
        });
    }

    void Session::ApplyDraftToActor() {
        auto* actor = PreviewSubject();
        if (!actor) {
            OC_DEBUG("ApplyDraftToActor: preview subject missing (target={:08X} preview={:08X})", targetId_,
                     previewId_);
            return;
        }
        // Swapping gear while the clone's body is still attaching can crash RaceMenu's overlay install.
        if (usingClone_ && !PreviewStage::Get().ready()) {
            OC_DEBUG("ApplyDraftToActor: clone {:08X} still loading, dressing it later", actor->GetFormID());
            dressedPreviewId_ = 0;  // TickPreview dresses it once it's ready
            return;
        }
        OC_DEBUG("ApplyDraftToActor {} clone={:08X} hover={}", targetName_, actor->GetFormID(), preview_.key());
        const auto visual = VisualOutfit();
        LogOutfit("visual", visual);
        if (usingClone_) {
            DressClone(actor, visual);
        } else {
            EquipMap(actor, visual);
        }
    }

    void Session::SetPreview(RE::TESObjectARMO* armor) {
        if (!armor) {
            ClearPreview();
            return;
        }
        const auto ref = RefOf(armor);
        const auto mask = MaskOf(armor);
        if (ref.key() == preview_.key() && mask == previewMask_) {
            return;
        }
        preview_ = ref;
        previewMask_ = mask;
        OC_DEBUG("SetPreview {} mask={:08X}", ref.key(), mask);
        ApplyDraftToActor();
    }

    void Session::ClearPreview() {
        if (preview_.empty()) {
            return;
        }
        OC_DEBUG("ClearPreview {}", preview_.key());
        preview_ = {};
        previewMask_ = 0;
        ApplyDraftToActor();
    }

    void Session::SetDontMove(bool on) {
        auto* actor = ActorById(targetId_);
        if (!actor) {
            g_heldId = 0;
            holding_ = false;
            return;
        }
        if (on) {
            g_heldId = targetId_;
            CallStatic(
                "StorageUtil", "SetIntValue", [](const RE::BSScript::Variable&) {}, static_cast<RE::TESForm*>(actor),
                RE::BSFixedString(kHoldKey), static_cast<std::int32_t>(1));
            CallMethod(actor, "Actor", "SetDontMove", [](const RE::BSScript::Variable&) {}, true);
            holding_ = true;
        } else {
            CallMethod(actor, "Actor", "SetDontMove", [](const RE::BSScript::Variable&) {}, false);
            CallStatic(
                "StorageUtil", "UnsetIntValue", [](const RE::BSScript::Variable&) {}, static_cast<RE::TESForm*>(actor),
                RE::BSFixedString(kHoldKey));
            if (g_heldId == targetId_) {
                g_heldId = 0;
            }
            holding_ = false;
        }
    }

    void Session::ReleaseHoldOnLoad() {
        PreviewStage::Get().Abandon();
        previewId_ = 0;
        targetId_ = 0;
        usingClone_ = false;
        dressedPreviewId_ = 0;
        targetName_.clear();
        dirty_ = false;
        draft_.clear();
        inventoryPicks_.clear();
        snapshot_.clear();
        lastEquipped_.clear();
        preview_ = {};
        previewMask_ = 0;
        holding_ = false;
        g_heldId = 0;

        // Defer the PapyrusUtil sweep: doing it in the same PostLoadGame burst as
        // other mods' load work (and Magelight UI-mode entry) crashed inside
        // PapyrusUtil with a bad Form* (see crash-2026-11-29-20-51-15).
        auto* task = SKSE::GetTaskInterface();
        if (!task) {
            return;
        }
        task->AddTask([] {
            SKSE::GetTaskInterface()->AddTask([] {
                auto* lists = RE::ProcessLists::GetSingleton();
                if (!lists) {
                    return;
                }
                lists->ForAllActors([](RE::Actor* a) {
                    if (!a) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                    const auto id = a->GetFormID();
                    CallStatic(
                        "StorageUtil", "GetIntValue",
                        [id](const RE::BSScript::Variable& v) {
                            if (!v.GetType().IsInt() || v.GetSInt() == 0) {
                                return;
                            }
                            auto* actor = RE::TESForm::LookupByID<RE::Actor>(id);
                            if (!actor) {
                                return;
                            }
                            CallMethod(actor, "Actor", "SetDontMove", [](const RE::BSScript::Variable&) {}, false);
                            CallStatic(
                                "StorageUtil", "UnsetIntValue", [](const RE::BSScript::Variable&) {},
                                static_cast<RE::TESForm*>(actor), RE::BSFixedString(kHoldKey));
                        },
                        static_cast<RE::TESForm*>(a), RE::BSFixedString(kHoldKey), static_cast<std::int32_t>(0));
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            });
        });
    }

    void Session::OnSaveGame() {
        // Drop temporary copies so they are not written into the save.
        if (active()) {
            logger::info("Session OnSaveGame: ending preview for target {:08X}", targetId_);
            preview_ = {};
            previewMask_ = 0;
            TeardownPreview();
            if (holding_) {
                SetDontMove(false);
            }
            dirty_ = false;
            draft_.clear();
            inventoryPicks_.clear();
            snapshot_.clear();
            lastEquipped_.clear();
            targetId_ = 0;
            previewId_ = 0;
            usingClone_ = false;
            targetName_.clear();
            ++generation_;
        }
        PreviewStage::Get().OnSave();
    }
}
