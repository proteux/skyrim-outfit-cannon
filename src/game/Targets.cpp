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
    }

    std::optional<ActorInfo> CrosshairActor() {
        auto* pick = RE::CrosshairPickData::GetSingleton();
        if (!pick) {
            return std::nullopt;
        }
        auto ref = pick->targetActor[0].get();
        auto* actor = ref ? ref->As<RE::Actor>() : nullptr;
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
