#include "game/Session.h"

#include "game/Papyrus.h"
#include "game/Targets.h"

namespace outfitcannon::game {
    namespace {
        constexpr const char* kHoldKey = "oc_dontmove";
        RE::FormID g_heldId = 0;

        std::uint32_t MaskOf(RE::TESObjectARMO* armor) {
            return armor ? static_cast<std::uint32_t>(armor->GetSlotMask().get()) : 0;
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
            return nullptr;
        }
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            return nullptr;
        }
        auto* form = data->LookupForm(ref.localId, ref.plugin);
        return form ? form->As<RE::TESObjectARMO>() : nullptr;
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

    void Session::StripManaged(RE::Actor* actor) const {
        if (!actor) {
            return;
        }
        const auto worn = ReadWorn(actor);
        for (const auto& [ck, ref] : worn) {
            (void)ck;
            if (auto* armor = ResolveArmor(ref)) {
                actor->UnequipItem(0, armor);
            }
        }
    }

    void Session::EquipMap(RE::Actor* actor, const OutfitMap& map) const {
        if (!actor) {
            return;
        }
        StripManaged(actor);
        for (const auto& [ck, ref] : map) {
            (void)ck;
            if (auto* armor = ResolveArmor(ref)) {
                actor->AddObjectToContainer(armor, nullptr, 1, nullptr);
                actor->AddWornItem(armor, 1, true, 0, 0);
            }
        }
    }

    bool Session::Begin(RE::Actor* actor, std::string& error) {
        if (!actor || actor->IsPlayerRef()) {
            error = "Pick a non-player actor";
            return false;
        }
        if (actor->IsDead()) {
            error = "Target is dead";
            return false;
        }
        if (actor->IsInCombat() || actor->IsBleedingOut()) {
            error = "Target is in combat";
            return false;
        }
        if (dirty_ && targetId_ != 0) {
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
        draft_.clear();
        dirty_ = false;
        selectedSlot_ = model::kFirstSlot;
        ++generation_;
        StripManaged(actor);
        SetDontMove(true);
        logger::info("Session begin {} ({:08X}) snapshot={}", targetName_, targetId_, snapshot_.size());
        return true;
    }

    void Session::Cancel() {
        auto* actor = ActorById(targetId_);
        if (actor) {
            EquipMap(actor, snapshot_);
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
        logger::info("Session saved clean");
    }

    void Session::Assign(std::uint32_t ckSlot, RE::TESObjectARMO* armor) {
        if (!armor || !model::FindSlot(ckSlot)) {
            return;
        }
        const auto mask = MaskOf(armor);
        for (auto it = draft_.begin(); it != draft_.end();) {
            auto* other = ResolveArmor(it->second);
            if (other) {
                const auto otherMask = MaskOf(other);
                if ((otherMask & mask) != 0 && it->first != ckSlot) {
                    it = draft_.erase(it);
                    continue;
                }
            }
            ++it;
        }
        draft_[ckSlot] = RefOf(armor);
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::ClearSlot(std::uint32_t ckSlot) {
        draft_.erase(ckSlot);
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::ClearOutfit() {
        draft_.clear();
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::ImportWornFromSnapshot() {
        draft_ = snapshot_;
        dirty_ = true;
        ApplyDraftToActor();
    }

    void Session::ApplyDraftToActor() {
        auto* actor = ActorById(targetId_);
        if (!actor) {
            return;
        }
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
