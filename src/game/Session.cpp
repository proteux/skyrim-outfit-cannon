#include "game/Session.h"

#include "Debug.h"
#include "game/Papyrus.h"
#include "game/Targets.h"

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
        for (const auto& slot : model::ManagedSlots()) {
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
        for (const auto& [ck, ref] : worn) {
            (void)ck;
            if (auto* armor = ResolveArmor(ref)) {
                OC_DEBUG("UnequipObject {}", ref.key());
                // queue=false, force=true, silent, applyNow — safe for NPC outfit swaps
                mgr->UnequipObject(actor, armor, nullptr, 1, nullptr, false, true, false, true);
            }
        }
        LogOutfit("StripManaged after", ReadWorn(actor));
    }

    void Session::EquipMap(RE::Actor* actor, const OutfitMap& map) const {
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
        StripManaged(actor);
        for (const auto& [ck, ref] : map) {
            (void)ck;
            if (auto* armor = ResolveArmor(ref)) {
                const auto have = CountInInventory(actor, armor);
                if (have < 1) {
                    OC_DEBUG("AddObjectToContainer {} (was {})", ref.key(), have);
                    actor->AddObjectToContainer(armor, nullptr, 1, nullptr);
                } else {
                    OC_DEBUG("inventory already has {} x{}", ref.key(), have);
                }
                OC_DEBUG("EquipObject {}", ref.key());
                // AddWornItem null-derefs on some armors; EquipObject is the supported path
                mgr->EquipObject(actor, armor, nullptr, 1, nullptr, false, true, false, true);
            }
        }
        LogOutfit("EquipMap worn after", ReadWorn(actor));
    }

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
        dirty_ = false;
        selectedSlot_ = model::kFirstSlot;
        ++generation_;
        LogOutfit("Begin snapshot/draft", snapshot_);
        SetDontMove(true);
        logger::info("Session begin {} ({:08X}) worn={}", targetName_, targetId_, snapshot_.size());
        return true;
    }

    void Session::Cancel() {
        OC_DEBUG("Cancel target={:08X}", targetId_);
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
        targetId_ = 0;
        targetName_.clear();
        ++generation_;
        logger::info("Session cancelled / restored");
    }

    void Session::EndClean() {
        SetDontMove(false);
        dirty_ = false;
        snapshot_ = draft_;
        ++generation_;
        LogOutfit("EndClean kept", snapshot_);
        logger::info("Session saved clean");
    }

    void Session::Assign(std::uint32_t ckSlot, RE::TESObjectARMO* armor) {
        if (!armor || !model::FindSlot(ckSlot)) {
            OC_DEBUG("Assign skipped slot={} armor={}", ckSlot, armor ? armor->GetFormID() : 0u);
            return;
        }
        const auto mask = MaskOf(armor);
        const auto ref = RefOf(armor);
        OC_DEBUG("Assign slot {} <- {} mask={:08X}", ckSlot, ref.key(), mask);
        for (auto it = draft_.begin(); it != draft_.end();) {
            auto* other = ResolveArmor(it->second);
            if (other) {
                const auto otherMask = MaskOf(other);
                if ((otherMask & mask) != 0 && it->first != ckSlot) {
                    OC_DEBUG("Assign conflict erase slot {} ({})", it->first, it->second.key());
                    it = draft_.erase(it);
                    continue;
                }
            }
            ++it;
        }
        draft_[ckSlot] = ref;
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::ClearSlot(std::uint32_t ckSlot) {
        OC_DEBUG("ClearSlot {}", ckSlot);
        draft_.erase(ckSlot);
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::ClearOutfit() {
        OC_DEBUG("ClearOutfit (was {} pieces)", draft_.size());
        draft_.clear();
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::ImportWornFromSnapshot() {
        OC_DEBUG("ImportWornFromSnapshot");
        LogOutfit("snapshot", snapshot_);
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
        OC_DEBUG("ApplyDraftToActor {} ({:08X})", targetName_, targetId_);
        LogOutfit("draft", draft_);
        EquipMap(actor, draft_);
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
