#include "game/Targets.h"

#include "Debug.h"
#include "game/PreviewStage.h"

#include "RE/E/ExtraActivateRefChildren.h"
#include "RE/R/RefActivateData.h"

namespace outfitcannon::game {
    namespace {
        ActorInfo Info(RE::Actor* actor, const RE::NiPoint3& from) {
            ActorInfo i;
            i.id = actor->GetFormID();
            const char* name = actor->GetDisplayFullName();
            i.name = name && *name ? name : "Unnamed";
            i.player = actor->IsPlayerRef();
            i.distance = from.GetDistance(actor->GetPosition());
            if (auto* base = actor->GetActorBase()) {
                i.female = base->GetSex() == RE::SEX::kFemale;
            }
            return i;
        }

        bool Usable(RE::Actor* a) {
            return a && a->GetFormID() != 0 && !a->IsPlayerRef() && a->Is3DLoaded() && !a->IsDead() &&
                   !PreviewStage::Get().IsAnyCopy(a);
        }

        bool IsKnownMannequinBase(RE::TESNPC* base) {
            if (!base) {
                return false;
            }
            auto* data = RE::TESDataHandler::GetSingleton();
            if (!data) {
                return false;
            }
            static constexpr std::pair<RE::FormID, const char*> kBases[] = {
                {0x00089A85, "Skyrim.esm"},       // PlayerHouseMannequin
                {0x00015D5D, "HearthFires.esm"},  // BYOHHouseMannequin
                {0x00008B32, "HearthFires.esm"},  // PlayerHouseMannequinCOPY0000
                {0x0002A378, "Dragonborn.esm"},
                {0x0002A379, "Dragonborn.esm"},
                {0x0002A37A, "Dragonborn.esm"},
            };
            for (const auto& [localId, plugin] : kBases) {
                if (auto* known = data->LookupForm<RE::TESNPC>(localId, plugin); known && known == base) {
                    return true;
                }
            }
            return false;
        }

        RE::TESObjectREFR* ActivePickRef(RE::CrosshairPickData* pick) {
            if (!pick) {
                return nullptr;
            }
#if defined(EXCLUSIVE_SKYRIM_FLAT)
            if (auto actor = pick->targetActor.get()) {
                return actor.get();
            }
            return pick->target.get().get();
#else
            if (auto actor = pick->targetActor[0].get()) {
                return actor.get();
            }
            return pick->target[0].get().get();
#endif
        }

        RE::Actor* ActorFromActivateChildren(RE::TESObjectREFR* ref) {
            if (!ref) {
                return nullptr;
            }
            auto* extra = ref->extraList.GetByType<RE::ExtraActivateRefChildren>();
            if (!extra) {
                return nullptr;
            }
            for (auto* data : extra->children) {
                if (!data) {
                    continue;
                }
                if (auto child = data->activateRef.get()) {
                    if (auto* actor = child->As<RE::Actor>(); Usable(actor)) {
                        return actor;
                    }
                }
            }
            return nullptr;
        }

        RE::Actor* ClosestMannequinNear(const RE::NiPoint3& origin, float radius) {
            RE::Actor* best = nullptr;
            float bestDist = radius;
            if (auto* lists = RE::ProcessLists::GetSingleton()) {
                lists->ForAllActors([&](RE::Actor* a) {
                    if (!Usable(a) || !IsKnownMannequinBase(a->GetActorBase())) {
                        return RE::BSContainer::ForEachResult::kContinue;
                    }
                    const float d = origin.GetDistance(a->GetPosition());
                    if (std::isfinite(d) && d <= bestDist) {
                        bestDist = d;
                        best = a;
                    }
                    return RE::BSContainer::ForEachResult::kContinue;
                });
            }
            return best;
        }

        // MannequinActivateTrig has Parent Activate Only on the mannequin — no Linked Ref to it.
        // Resolve via activate children, linked/pose-marker chain, then nearest mannequin base.
        RE::Actor* ActorFromAimRef(RE::TESObjectREFR* ref) {
            if (!ref) {
                return nullptr;
            }
            if (auto* actor = ref->As<RE::Actor>(); Usable(actor)) {
                return actor;
            }
            if (auto* linked = ref->GetLinkedRef(nullptr)) {
                if (auto* actor = linked->As<RE::Actor>(); Usable(actor)) {
                    return actor;
                }
                if (auto* linked2 = linked->GetLinkedRef(nullptr)) {
                    if (auto* actor = linked2->As<RE::Actor>(); Usable(actor)) {
                        return actor;
                    }
                }
            }
            if (auto* child = ActorFromActivateChildren(ref)) {
                return child;
            }
            return ClosestMannequinNear(ref->GetPosition(), 256.0F);
        }
    }

    std::optional<ActorInfo> CrosshairActor() {
        auto* pick = RE::CrosshairPickData::GetSingleton();
        auto* ref = ActivePickRef(pick);
        auto* actor = ActorFromAimRef(ref);
        if (!Usable(actor)) {
            if (ref) {
                OC_DEBUG("CrosshairActor: aim {:08X} type={} -> none", ref->GetFormID(),
                         static_cast<int>(ref->GetFormType()));
            }
            return std::nullopt;
        }
        OC_DEBUG("CrosshairActor: {:08X} '{}'", actor->GetFormID(), actor->GetDisplayFullName());
        return Info(actor, RE::PlayerCharacter::GetSingleton()->GetPosition());
    }

    std::vector<ActorInfo> NearbyActors(float radius) {
        std::vector<ActorInfo> out;
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* lists = RE::ProcessLists::GetSingleton();
        if (!player || !lists) {
            return out;
        }
        const auto origin = player->GetPosition();
        lists->ForAllActors([&](RE::Actor* a) {
            if (Usable(a)) {
                const float d = origin.GetDistance(a->GetPosition());
                if (std::isfinite(d) && d <= radius) {
                    out.push_back(Info(a, origin));
                }
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });
        // Name order — distance sorting made the combo reshuffle under the cursor.
        std::sort(out.begin(), out.end(), [](const ActorInfo& a, const ActorInfo& b) {
            if (a.name != b.name) {
                return a.name < b.name;
            }
            return a.id < b.id;
        });
        return out;
    }

    RE::Actor* ActorById(RE::FormID id) {
        auto* form = RE::TESForm::LookupByID(id);
        return form ? form->As<RE::Actor>() : nullptr;
    }
}
