#include "game/Nff.h"

#include "game/Papyrus.h"
#include "game/PapyrusNatives.h"

namespace outfitcannon::game {
    namespace {
        constexpr const char* kNffEsp = "nwsFollowerFramework.esp";
        constexpr const char* kNdndEsp = "NewDayNewDuds.esp";
        constexpr RE::FormID kNdndQuest = 0x800;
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
        return actor && NffPresent() && !actor->IsPlayerRef();
    }

    int WornOutfitKind(RE::Actor* actor) {
        if (!IsNffFollower(actor)) {
            return -1;
        }
        // UI default; Papyrus SaveOutfit validates real OutTypeFac rank.
        return kOutfitNormal;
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

    void SaveViaPapyrus(RE::Actor* actor, int kind, const std::unordered_map<std::uint32_t, model::FormRef>& draft,
        std::function<void(bool ok, std::string message)> done) {
        auto* quest = QuestForm();
        if (!quest || !actor) {
            if (done) {
                done(false, "Outfit Cannon quest missing");
            }
            return;
        }
        std::vector<RE::TESForm*> forms;
        auto* data = RE::TESDataHandler::GetSingleton();
        for (const auto& [ck, ref] : draft) {
            (void)ck;
            if (!data || ref.empty()) {
                continue;
            }
            if (auto* f = data->LookupForm(ref.localId, ref.plugin)) {
                forms.push_back(f);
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
                    ok = msg.rfind("ok", 0) == 0 || msg == "Saved";
                } else if (v.GetType().IsBool()) {
                    ok = v.GetBool();
                    msg = ok ? "ok" : "Save failed";
                }
                if (done) {
                    done(ok, std::move(msg));
                }
            },
            actor, static_cast<std::int32_t>(kind));
    }
}
