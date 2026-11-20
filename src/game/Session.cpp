#include "game/Session.h"

#include "Debug.h"
#include "game/Papyrus.h"
#include "game/Targets.h"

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
        LogOutfit("EquipMap want", map);
        UnequipRefs(actor, lastEquipped_);
        StripManaged(actor);
        std::unordered_set<std::string> seen;
        std::vector<model::FormRef> equipped;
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
                } else {
                    OC_DEBUG("inventory already has {} x{}", ref.key(), have);
                }
                OC_DEBUG("EquipObject {}", ref.key());
                mgr->EquipObject(actor, armor, nullptr, 1, nullptr, false, true, false, true);
                equipped.push_back(ref);
            }
        }
        lastEquipped_ = std::move(equipped);
        LogOutfit("EquipMap worn after", ReadWorn(actor));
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

    bool Session::Begin(RE::Actor* actor, std::string& error) {
        if (!actor || actor->IsPlayerRef()) {
            error = "Pick a non-player actor";
            OC_DEBUG("Begin rejected: {}", error);
            return false;
        }
        if (actor->IsDead()) {
            error = "Target is dead";
            OC_DEBUG("Begin rejected: {}", error);
            return false;
        }
        if (actor->IsInCombat() || actor->IsBleedingOut()) {
            error = "Target is in combat";
            OC_DEBUG("Begin rejected: {}", error);
            return false;
        }
        if (dirty_ && targetId_ != 0) {
            OC_DEBUG("Begin: cancelling dirty session {:08X}", targetId_);
            Cancel();
        }
        targetId_ = actor->GetFormID();
        const char* name = actor->GetDisplayFullName();
        targetName_ = name && *name ? name : "Unnamed";
        targetFemale_ = false;
        if (auto* base = actor->GetActorBase()) {
            targetFemale_ = base->GetSex() == RE::SEX::kFemale;
        }
        snapshot_ = ReadWorn(actor);
        draft_ = snapshot_;
        RememberEquipped(snapshot_);
        preview_ = {};
        previewMask_ = 0;
        dirty_ = false;
        selectedSlot_ = model::kFirstSlot;
        ++generation_;
        LogOutfit("Begin snapshot/draft", snapshot_);
        SetDontMove(true);
        logger::info("Session begin {} ({:08X}) worn={}", targetName_, targetId_, DraftPieceCount());
        return true;
    }

    void Session::Cancel() {
        OC_DEBUG("Cancel target={:08X}", targetId_);
        preview_ = {};
        previewMask_ = 0;
        auto* actor = ActorById(targetId_);
        if (actor) {
            EquipMap(actor, snapshot_);
        } else {
            OC_DEBUG("Cancel: actor {:08X} not found", targetId_);
        }
        SetDontMove(false);
        dirty_ = false;
        draft_.clear();
        snapshot_.clear();
        lastEquipped_.clear();
        targetId_ = 0;
        targetName_.clear();
        ++generation_;
        logger::info("Session cancelled / restored");
    }

    void Session::EndClean() {
        ClearPreview();
        SetDontMove(false);
        dirty_ = false;
        snapshot_ = draft_;
        RememberEquipped(draft_);
        ++generation_;
        LogOutfit("EndClean kept", snapshot_);
        logger::info("Session saved clean");
    }

    void Session::Assign(std::uint32_t ckSlot, RE::TESObjectARMO* armor) {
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

    void Session::ClearOutfit() {
        OC_DEBUG("ClearOutfit (was {} pieces)", DraftPieceCount());
        ClearPreview();
        // Strip only managed slots: drop those pieces everywhere they appear (multi-slot).
        std::unordered_set<std::string> kill;
        for (const auto& slot : model::ManagedSlots()) {
            if (auto it = draft_.find(slot.ckIndex); it != draft_.end() && !it->second.empty()) {
                kill.insert(it->second.key());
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
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::ApplyDraftToActor() {
        auto* actor = ActorById(targetId_);
        if (!actor) {
            OC_DEBUG("ApplyDraftToActor: actor {:08X} missing", targetId_);
            return;
        }
        OC_DEBUG("ApplyDraftToActor {} ({:08X}) preview={}", targetName_, targetId_, preview_.key());
        const auto visual = VisualOutfit();
        LogOutfit("visual", visual);
        EquipMap(actor, visual);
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
        auto* lists = RE::ProcessLists::GetSingleton();
        if (!lists) {
            return;
        }
        lists->ForAllActors([](RE::Actor* a) {
            if (!a) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            CallStatic(
                "StorageUtil", "GetIntValue",
                [a](const RE::BSScript::Variable& v) {
                    if (v.GetType().IsInt() && v.GetSInt() != 0) {
                        CallMethod(a, "Actor", "SetDontMove", [](const RE::BSScript::Variable&) {}, false);
                        CallStatic(
                            "StorageUtil", "UnsetIntValue", [](const RE::BSScript::Variable&) {},
                            static_cast<RE::TESForm*>(a), RE::BSFixedString(kHoldKey));
                    }
                },
                static_cast<RE::TESForm*>(a), RE::BSFixedString(kHoldKey), static_cast<std::int32_t>(0));
            return RE::BSContainer::ForEachResult::kContinue;
        });
    }
}
