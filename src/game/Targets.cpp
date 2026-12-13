#include "game/Targets.h"

#include "Debug.h"
#include "game/Papyrus.h"
#include "game/PreviewStage.h"

#include "RE/E/ExtraActivateRefChildren.h"
#include "RE/R/RefActivateData.h"

#include <cmath>

namespace outfitcannon::game {
    namespace {
        // ~18° half-angle. -Z camera axis was wrong so nothing ever matched; player/TPS angles fix that.
        constexpr float kLookMinDot = 0.95F;
        constexpr float kDefaultLookRange = 4096.0F;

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
                // Hylios Female Mannequins ESL extras
                {0x00000800, "HyliosFemaleMannequins.esp"},
                {0x00000801, "HyliosFemaleMannequins.esp"},
                {0x00000802, "HyliosFemaleMannequins.esp"},
                {0x00000803, "HyliosFemaleMannequins.esp"},
                {0x00000804, "HyliosFemaleMannequins.esp"},
                {0x00000805, "HyliosFemaleMannequins.esp"},
                {0x00000806, "HyliosFemaleMannequins.esp"},
                {0x00000807, "HyliosFemaleMannequins.esp"},
            };
            for (const auto& [localId, plugin] : kBases) {
                if (auto* known = data->LookupForm<RE::TESNPC>(localId, plugin); known && known == base) {
                    return true;
                }
            }
            if (auto* race = base->GetRace()) {
                if (const char* edid = race->GetFormEditorID();
                    edid && edid[0] != '\0' && std::string_view{edid}.starts_with("Manakin")) {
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

        bool HasMannequinScript(RE::Actor* a) {
            auto* vm = VM();
            if (!vm || !a) {
                return false;
            }
            const auto handle = HandleFor(a);
            if (!handle) {
                return false;
            }
            RE::BSTSmartPointer<RE::BSScript::Object> object;
            return vm->FindBoundObject(handle, "MannequinActivatorSCRIPT", object) && object;
        }

        bool LooksLikeMannequin(RE::Actor* a) { return Usable(a) && IsHouseMannequin(a); }

        RE::Actor* ClosestMannequinNear(const RE::NiPoint3& origin, float radius) {
            RE::Actor* best = nullptr;
            float bestDist = radius;
            if (auto* lists = RE::ProcessLists::GetSingleton()) {
                lists->ForAllActors([&](RE::Actor* a) {
                    if (!LooksLikeMannequin(a)) {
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
        // Resolve via activate children, linked/pose-marker chain, then nearest mannequin.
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
            return ClosestMannequinNear(ref->GetPosition(), 512.0F);
        }

        bool SameSpaceAsPlayer(RE::Actor* actor, RE::PlayerCharacter* player) {
            if (!actor || !player) {
                return false;
            }
            const auto* worldspace = actor->GetWorldspace();
            if (worldspace != player->GetWorldspace()) {
                return false;
            }
            return worldspace || actor->GetParentCell() == player->GetParentCell();
        }

        RE::NiPoint3 ActorAimPoint(RE::Actor* actor) {
            auto pos = actor->GetPosition();
            float height = actor->GetHeight();
            if (height < 10.0F) {
                height = 128.0F;
            }
            pos.z += height * 0.55F;
            return pos;
        }

        // Same convention as PreviewStage::Direction — Skyrim yaw around Z, pitch around X.
        RE::NiPoint3 LookDirection(float yaw, float pitch) {
            return {std::sin(yaw) * std::cos(pitch), std::cos(yaw) * std::cos(pitch), -std::sin(pitch)};
        }

        bool CameraLookRay(RE::NiPoint3& origin, RE::NiPoint3& forward) {
            auto* player = RE::PlayerCharacter::GetSingleton();
            auto* camera = RE::PlayerCamera::GetSingleton();
            if (!player) {
                return false;
            }

            origin = RE::PlayerCamera::GetActiveCameraPosition();
            if (!std::isfinite(origin.x) || origin.SqrLength() < 1.0F) {
                if (camera && camera->cameraRoot) {
                    origin = camera->cameraRoot->world.translate;
                } else {
                    origin = player->GetPosition();
                    origin.z += 120.0F;
                }
            }

            float yaw = player->GetAngleZ();
            float pitch = player->GetAngleX();
            // Third-person free look is camera-relative; player facing alone misses the reticle.
            if (camera && camera->currentState) {
                const auto stateId = camera->currentState->id;
                if (stateId == RE::CameraState::kThirdPerson || stateId == RE::CameraState::kMount) {
                    auto* tps = static_cast<RE::ThirdPersonState*>(camera->currentState.get());
                    if (tps) {
                        yaw += tps->freeRotation.x;
                        pitch += tps->freeRotation.y;
                    }
                }
            }

            forward = LookDirection(yaw, pitch);
            const float len = forward.Length();
            if (!std::isfinite(len) || len < 1.0e-3F) {
                return false;
            }
            forward /= len;
            return true;
        }
    }

    RE::Actor* LookPickActor(float maxDistance) {
        if (maxDistance <= 0.0F) {
            maxDistance = kDefaultLookRange;
        }
        RE::NiPoint3 origin{};
        RE::NiPoint3 forward{};
        if (!CameraLookRay(origin, forward)) {
            OC_DEBUG("LookPickActor: no camera/player");
            return nullptr;
        }
        auto* player = RE::PlayerCharacter::GetSingleton();
        auto* lists = RE::ProcessLists::GetSingleton();
        if (!player || !lists) {
            return nullptr;
        }

        RE::Actor* best = nullptr;
        RE::Actor* nearMiss = nullptr;
        float bestDot = -1.0F;
        float bestDist = maxDistance + 1.0F;
        float nearMissDot = -1.0F;
        float nearMissDist = maxDistance + 1.0F;
        std::uint32_t considered = 0;
        lists->ForAllActors([&](RE::Actor* a) {
            if (!Usable(a) || !SameSpaceAsPlayer(a, player)) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            const auto aim = ActorAimPoint(a);
            auto delta = aim - origin;
            const float dist = delta.Length();
            if (!std::isfinite(dist) || dist < 32.0F || dist > maxDistance) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            delta /= dist;
            const float dot = forward.Dot(delta);
            if (!std::isfinite(dot)) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            ++considered;
            // Near-miss diagnostics: still axis-ranked so logs show who was closest to center.
            if (dot > nearMissDot + 1.0e-4F || (std::fabs(dot - nearMissDot) <= 1.0e-4F && dist < nearMissDist)) {
                nearMissDot = dot;
                nearMissDist = dist;
                nearMiss = a;
            }
            if (dot < kLookMinDot || !CanWearOutfit(a)) {
                return RE::BSContainer::ForEachResult::kContinue;
            }
            // Nearest actor in the look cone wins — not the farthest dead-center silhouette.
            if (dist < bestDist - 1.0e-3F || (std::fabs(dist - bestDist) <= 1.0e-3F && dot > bestDot)) {
                bestDot = dot;
                bestDist = dist;
                best = a;
            }
            return RE::BSContainer::ForEachResult::kContinue;
        });

        if (best) {
            OC_DEBUG("LookPickActor {:08X} '{}' dist={:.0f} dot={:.4f} considered={}", best->GetFormID(),
                         best->GetDisplayFullName(), bestDist, bestDot, considered);
        } else if (nearMiss) {
            OC_DEBUG("LookPickActor miss best={:08X} '{}' dist={:.0f} dot={:.4f} need>={:.3f} considered={}",
                         nearMiss->GetFormID(), nearMiss->GetDisplayFullName(), nearMissDist, nearMissDot, kLookMinDot,
                         considered);
        } else {
            OC_DEBUG("LookPickActor miss none-in-range max={:.0f} fwd=({:.2f},{:.2f},{:.2f})", maxDistance,
                         forward.x, forward.y, forward.z);
        }
        return best;
    }

    bool IsHouseMannequin(RE::Actor* actor) {
        if (!actor) {
            return false;
        }
        if (IsKnownMannequinBase(actor->GetActorBase())) {
            return true;
        }
        if (auto* race = actor->GetRace()) {
            if (const char* edid = race->GetFormEditorID();
                edid && edid[0] != '\0' && std::string_view{edid}.starts_with("Manakin")) {
                return true;
            }
        }
        return HasMannequinScript(actor);
    }

    RE::Actor* FindNearbyMannequin(RE::TESObjectREFR* center, float radius) {
        if (!center) {
            return nullptr;
        }
        auto* found = ActorFromAimRef(center);
        if (!found) {
            found = ClosestMannequinNear(center->GetPosition(), radius);
        }
        OC_DEBUG("FindNearbyMannequin center={:08X} type={} -> {:08X}", center->GetFormID(),
                     static_cast<int>(center->GetFormType()), found ? found->GetFormID() : 0u);
        return found;
    }

    // Every race built like a person (incl. Dremora, vampires, mannequins) has a FaceGen head; animals and
    // creatures don't. ActorTypeNPC is close, but Miraak's race lacks it.
    bool CanWearOutfit(RE::Actor* actor) {
        if (!actor) {
            return false;
        }
        const auto* race = actor->GetRace();
        return (race && race->data.flags.any(RE::RACE_DATA::Flag::kFaceGenHead)) || IsHouseMannequin(actor);
    }

    std::optional<ActorInfo> CrosshairActor() {
        auto* pick = RE::CrosshairPickData::GetSingleton();
        auto* ref = ActivePickRef(pick);
        auto* actor = ActorFromAimRef(ref);
        if (!Usable(actor) || !CanWearOutfit(actor)) {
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
                if (std::isfinite(d) && d <= radius && CanWearOutfit(a)) {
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
