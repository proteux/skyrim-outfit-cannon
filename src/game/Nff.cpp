#include "game/Nff.h"

#include "Debug.h"
#include "game/Papyrus.h"
#include "game/PapyrusNatives.h"
#include "game/PreviewStage.h"
#include "game/Session.h"
#include "game/Targets.h"
#include "model/Slots.h"

#include <unordered_set>

namespace outfitcannon::game {
    bool IsTempActorForm(RE::Actor* actor);

    namespace {
        constexpr const char* kNffEsp = "nwsFollowerFramework.esp";
        constexpr const char* kNdndEsp = "NewDayNewDuds.esp";
        constexpr RE::FormID kNdndQuest = 0x800;
        // NFF 2.8.x — verified against nwsFollowerFramework.esp EDIDs.
        constexpr RE::FormID kNffStoredFac = 0x487D2;   // nwsFF_storedFac
        constexpr RE::FormID kNffOutTypeFac = 0x4A09E1;  // nwsFF_OutTypeFac

        model::FormRef RefOf(RE::TESForm* form) {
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

        std::unordered_map<std::uint32_t, model::FormRef> FormsToOutfit(const std::vector<RE::TESForm*>& forms) {
            std::unordered_map<std::uint32_t, model::FormRef> map;
            for (auto* form : forms) {
                if (!form) {
                    continue;
                }
                auto* armor = form->As<RE::TESObjectARMO>();
                if (!armor) {
                    continue;
                }
                const auto mask = static_cast<std::uint32_t>(armor->GetSlotMask().get());
                const auto ref = RefOf(armor);
                if (ref.empty()) {
                    continue;
                }
                for (const auto& slot : model::AllSlots()) {
                    if ((mask & slot.bit) != 0) {
                        map[slot.ckIndex] = ref;
                    }
                }
            }
            return map;
        }

        // Papyrus VM often uppercases string returns ("ok" → "OK").
        bool IsPapyrusOk(std::string_view msg) {
            return msg.size() >= 2 && (msg[0] == 'o' || msg[0] == 'O') && (msg[1] == 'k' || msg[1] == 'K');
        }

        RE::Actor* RealFollowerOrNull(RE::Actor* actor) {
            if (!actor) {
                return nullptr;
            }
            if (IsTempActorForm(actor) || PreviewStage::Get().IsAnyCopy(actor)) {
                const auto realId = Session::Get().targetId();
                auto* real = realId != 0 ? ActorById(realId) : nullptr;
                if (real && !IsTempActorForm(real) && !PreviewStage::Get().IsAnyCopy(real)) {
                    OC_DEBUG("NFF remap clone {:08X} -> real {:08X}", actor->GetFormID(), realId);
                    return real;
                }
                logger::warn("NFF refused clone {:08X} (no real session target)", actor->GetFormID());
                return nullptr;
            }
            return actor;
        }
    }

    bool NffPresent() {
        auto* data = RE::TESDataHandler::GetSingleton();
        return data && data->LookupModByName(kNffEsp) != nullptr;
    }

    bool NdndPresent() {
        auto* data = RE::TESDataHandler::GetSingleton();
        return data && data->LookupForm(kNdndQuest, kNdndEsp) != nullptr;
    }

    bool IsNffFollower(RE::Actor* actor) {
        if (!actor || !NffPresent() || actor->IsPlayerRef() || IsTempActorForm(actor) ||
            PreviewStage::Get().IsAnyCopy(actor)) {
            return false;
        }
        auto* data = RE::TESDataHandler::GetSingleton();
        auto* stored = data ? data->LookupForm<RE::TESFaction>(kNffStoredFac, kNffEsp) : nullptr;
        return stored && actor->IsInFaction(stored);
    }

    // Matches Papyrus IsNffEligible: stored follower wearing Normal / Town / Home.
    bool IsNffOutfitEligible(RE::Actor* actor) {
        if (!IsNffFollower(actor)) {
            return false;
        }
        auto* data = RE::TESDataHandler::GetSingleton();
        auto* outType = data ? data->LookupForm<RE::TESFaction>(kNffOutTypeFac, kNffEsp) : nullptr;
        if (!outType) {
            return false;
        }
        const auto rank = actor->GetFactionRank(outType, false);
        return rank >= kOutfitNormal && rank <= kOutfitHome;
    }

    bool IsTempActorForm(RE::Actor* actor) {
        if (!actor) {
            return false;
        }
        // Created/temp refs (PlaceAtMe clones) live in the 0xFF plugin index.
        return (actor->GetFormID() & 0xFF000000u) == 0xFF000000u;
    }

    int WornOutfitKind(RE::Actor* actor) {
        if (!IsNffFollower(actor)) {
            return -1;
        }
        // Prefer ResolveWornOutfitKind for the real OutTypeFac rank.
        return kOutfitNormal;
    }

    void ResolveWornOutfitKind(RE::Actor* actor, std::function<void(int kind)> done) {
        auto* quest = QuestForm();
        if (!quest || !actor || IsTempActorForm(actor)) {
            if (done) {
                done(-1);
            }
            return;
        }
        CallMethod(
            quest, "oc_MainQuest", "GetWornOutfitKind",
            [done = std::move(done)](const RE::BSScript::Variable& v) {
                int kind = -1;
                if (v.GetType().IsInt()) {
                    kind = v.GetSInt();
                }
                if (kind < kOutfitNormal || kind > kOutfitHome) {
                    kind = -1;
                }
                if (done) {
                    done(kind);
                }
            },
            actor);
    }

    void ResolveZoneOutfitKind(std::function<void(int kind)> done) {
        auto* quest = QuestForm();
        if (!quest) {
            if (done) {
                done(kOutfitNormal);
            }
            return;
        }
        CallMethod(
            quest, "oc_MainQuest", "GetPlayerZoneOutfitKind",
            [done = std::move(done)](const RE::BSScript::Variable& v) {
                int kind = kOutfitNormal;
                if (v.GetType().IsInt()) {
                    kind = v.GetSInt();
                }
                if (kind < kOutfitNormal || kind > kOutfitHome) {
                    kind = kOutfitNormal;
                }
                if (done) {
                    done(kind);
                }
            });
    }

    std::string OutfitKindName(int kind) {
        switch (kind) {
        case kOutfitHome:
            return "Home";
        case kOutfitTown:
            return "Town";
        case kOutfitNormal:
            return "Normal";
        default:
            return "None";
        }
    }

    std::unordered_map<std::uint32_t, model::FormRef> ReadChestAsOutfit(RE::Actor*, int) { return {}; }

    void QueryFavorites(RE::Actor* actor, int kind, std::function<void(FavMeta meta)> done) {
        actor = RealFollowerOrNull(actor);
        auto* quest = QuestForm();
        if (!quest || !actor || !NdndPresent()) {
            FavMeta empty;
            empty.valid = false;
            if (done) {
                done(empty);
            }
            return;
        }
        OC_DEBUG("QueryFavorites actor={:08X} kind={}", actor->GetFormID(), kind);
        ClearFavQuery();
        CallMethod(
            quest, "oc_MainQuest", "QueryFavoritesFromDll",
            [done = std::move(done), id = actor->GetFormID(), kind](const RE::BSScript::Variable& v) {
                FavMeta meta = TakeFavQuery();
                std::string msg;
                if (v.GetType().IsString()) {
                    msg = std::string(v.GetString());
                    meta.valid = IsPapyrusOk(msg);
                }
                OC_DEBUG("QueryFavorites result actor={:08X} kind={} msg='{}' count={}/{} kinds={}/{}/{}", id, kind,
                         msg, meta.count, meta.max, meta.kindCounts[0], meta.kindCounts[1], meta.kindCounts[2]);
                if (done) {
                    done(meta);
                }
            },
            actor, static_cast<std::int32_t>(kind));
    }

    void ReadFavoriteAsOutfit(RE::Actor* actor, int kind, int index,
                              std::function<void(std::unordered_map<std::uint32_t, model::FormRef> map)> done) {
        actor = RealFollowerOrNull(actor);
        auto* quest = QuestForm();
        if (!quest || !actor || index < 0) {
            if (done) {
                done({});
            }
            return;
        }
        ClearFavFormsBuffer();
        CallMethod(
            quest, "oc_MainQuest", "LoadFavoriteFormsFromDll",
            [done = std::move(done)](const RE::BSScript::Variable& v) {
                std::unordered_map<std::uint32_t, model::FormRef> map;
                bool ok = false;
                if (v.GetType().IsString()) {
                    const auto msg = std::string(v.GetString());
                    ok = IsPapyrusOk(msg);
                }
                if (ok) {
                    map = FormsToOutfit(TakeFavForms());
                } else {
                    ClearFavFormsBuffer();
                }
                if (done) {
                    done(std::move(map));
                }
            },
            actor, static_cast<std::int32_t>(kind), static_cast<std::int32_t>(index));
    }

    void ReadPickAsOutfit(RE::Actor* actor, int kind,
                          std::function<void(std::unordered_map<std::uint32_t, model::FormRef> map)> done) {
        actor = RealFollowerOrNull(actor);
        auto* quest = QuestForm();
        if (!quest || !actor || !NdndPresent()) {
            if (done) {
                done({});
            }
            return;
        }
        ClearFavFormsBuffer();
        CallMethod(
            quest, "oc_MainQuest", "LoadPickFormsFromDll",
            [done = std::move(done)](const RE::BSScript::Variable& v) {
                std::unordered_map<std::uint32_t, model::FormRef> map;
                bool ok = false;
                if (v.GetType().IsString()) {
                    const auto msg = std::string(v.GetString());
                    ok = IsPapyrusOk(msg);
                }
                if (ok) {
                    map = FormsToOutfit(TakeFavForms());
                } else {
                    ClearFavFormsBuffer();
                }
                if (done) {
                    done(std::move(map));
                }
            },
            actor, static_cast<std::int32_t>(kind));
    }

    void SurpriseRandom(RE::Actor* actor, int kind, std::function<void(bool ok, std::string message)> done) {
        actor = RealFollowerOrNull(actor);
        auto* quest = QuestForm();
        if (!quest || !actor || !NdndPresent()) {
            if (done) {
                done(false, !NdndPresent() ? "NDND missing" : (!actor ? "No real NFF target" : "Outfit Cannon quest missing"));
            }
            return;
        }
        OC_DEBUG("SurpriseRandom actor={:08X} kind={}", actor->GetFormID(), kind);
        CallMethod(
            quest, "oc_MainQuest", "SurpriseRandomFromDll",
            [done = std::move(done)](const RE::BSScript::Variable& v) {
                bool ok = false;
                std::string msg = "Surprise failed";
                if (v.GetType().IsString()) {
                    msg = std::string(v.GetString());
                    ok = IsPapyrusOk(msg);
                }
                if (done) {
                    done(ok, std::move(msg));
                }
            },
            actor, static_cast<std::int32_t>(kind));
    }

    void SaveViaPapyrus(RE::Actor* actor, int kind, const std::unordered_map<std::uint32_t, model::FormRef>& draft,
                        int favIndex, std::function<void(bool ok, std::string message)> done) {
        actor = RealFollowerOrNull(actor);
        auto* quest = QuestForm();
        if (!quest || !actor) {
            if (done) {
                done(false, !actor ? "No real NFF target" : "Outfit Cannon quest missing");
            }
            return;
        }
        // Unique forms in CK slot order (body/head first) so mannequin's 10-piece cap keeps the core outfit.
        std::vector<RE::TESForm*> forms;
        std::unordered_set<RE::FormID> seen;
        auto* data = RE::TESDataHandler::GetSingleton();
        auto pushUnique = [&](const model::FormRef& ref) {
            if (!data || ref.empty()) {
                return;
            }
            auto* f = data->LookupForm(ref.localId, ref.plugin);
            if (!f || !seen.insert(f->GetFormID()).second) {
                return;
            }
            forms.push_back(f);
        };
        for (const auto& slot : model::AllSlots()) {
            if (const auto it = draft.find(slot.ckIndex); it != draft.end()) {
                pushUnique(it->second);
            }
        }
        for (const auto& [ck, ref] : draft) {
            if (!model::FindSlot(ck)) {
                pushUnique(ref);
            }
        }
        SetPendingPieces(forms);
        CallMethod(
            quest, "oc_MainQuest", "SaveOutfitFromDll",
            [done = std::move(done)](const RE::BSScript::Variable& v) {
                bool ok = false;
                std::string msg = "Save failed";
                if (v.GetType().IsString()) {
                    msg = std::string(v.GetString());
                    ok = IsPapyrusOk(msg) || msg == "Saved";
                } else if (v.GetType().IsBool()) {
                    ok = v.GetBool();
                    msg = ok ? "ok" : "Save failed";
                }
                if (done) {
                    done(ok, std::move(msg));
                }
            },
            actor, static_cast<std::int32_t>(kind), static_cast<std::int32_t>(favIndex));
    }
}
