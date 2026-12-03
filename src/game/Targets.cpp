#include "game/Targets.h"

#include "game/PreviewStage.h"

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

        RE::TESObjectREFR* ActivePickRef(RE::CrosshairPickData* pick) {
            if (!pick) {
                return nullptr;
            }
#if defined(EXCLUSIVE_SKYRIM_FLAT)
            auto actorHandle = pick->targetActor;
            if (auto actor = actorHandle.get()) {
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

        // MannequinActivateTrig (and similar) link to the mannequin actor.
        RE::Actor* ActorFromAimRef(RE::TESObjectREFR* ref) {
            if (!ref) {
                return nullptr;
            }
            if (auto* actor = ref->As<RE::Actor>()) {
                return actor;
            }
            if (auto* linked = ref->GetLinkedRef(nullptr)) {
                return linked->As<RE::Actor>();
            }
            return nullptr;
        }
    }

    std::optional<ActorInfo> CrosshairActor() {
        auto* pick = RE::CrosshairPickData::GetSingleton();
        auto* actor = ActorFromAimRef(ActivePickRef(pick));
        if (!Usable(actor)) {
            return std::nullopt;
        }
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
