#include "game/Nff.h"

#include "Debug.h"
#include "game/Papyrus.h"
#include "game/PapyrusNatives.h"
#include "game/PreviewStage.h"
#include "game/Session.h"
#include "game/Targets.h"
#include "model/OutfitKinds.h"
#include "model/Slots.h"

#include <unordered_set>

namespace outfitcannon::game {
    bool IsTempActorForm(RE::Actor* actor);

    namespace {
        constexpr const char* kNffEsp = "nwsFollowerFramework.esp";
        constexpr const char* kNdndEsp = "NewDayNewDuds.esp";
        constexpr RE::FormID kNdndQuest = 0x800;
        // NFF 2.8.x — verified against nwsFollowerFramework.esp EDIDs.
        constexpr RE::FormID kNffFollowerFac = 0x16EB3;  // nwsFF_FollowerFac
        constexpr RE::FormID kNffStoredFac = 0x487D2;   // nwsFF_storedFac
        constexpr RE::FormID kNffOutfitFac = 0x49BA78;   // nwsFF_OutfitFac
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

        std::unordered_map<std::uint32_t, model::FormRef> FormsToOutfit(const std::vector<RE::TESForm*>& forms,
                                                                        std::uint16_t level = 1) {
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

            for (auto* form : forms) {
                collect(collect, form);
            }

            std::unordered_map<std::uint32_t, model::FormRef> map;
            for (auto* armor : armors) {
                const auto ref = RefOf(armor);
                if (ref.empty()) {
                    continue;
                }
                const auto mask = static_cast<std::uint32_t>(armor->GetSlotMask().get());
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
    bool IsNffOutfitEligible(RE::Actor* actor) { return WornOutfitKind(actor) >= 0; }

    int WornOutfitKind(RE::Actor* actor) {
        if (!IsNffFollower(actor)) {
            return -1;
        }
        auto* data = RE::TESDataHandler::GetSingleton();
        auto* outType = data ? data->LookupForm<RE::TESFaction>(kNffOutTypeFac, kNffEsp) : nullptr;
        if (!outType) {
            return -1;
        }
        const int rank = actor->GetFactionRank(outType, false);
        return rank >= kOutfitNormal && rank <= kOutfitHome ? rank : -1;
    }

    // NFF adds storedFac only when the player creates an outfit through the follower's dialogue.
    bool NeedsNffOutfitSlot(RE::Actor* actor) {
        if (!actor || !NffPresent() || actor->IsPlayerRef() || IsTempActorForm(actor) ||
            PreviewStage::Get().IsAnyCopy(actor)) {
            return false;
        }
        auto* data = RE::TESDataHandler::GetSingleton();
        auto* recruited = data ? data->LookupForm<RE::TESFaction>(kNffFollowerFac, kNffEsp) : nullptr;
        return recruited && actor->IsInFaction(recruited) && !IsNffFollower(actor);
    }

    unsigned NffOutfitKinds(RE::Actor* actor) {
        auto* data = RE::TESDataHandler::GetSingleton();
        auto* fac = data ? data->LookupForm<RE::TESFaction>(kNffOutfitFac, kNffEsp) : nullptr;
        if (!actor || !fac || !actor->IsInFaction(fac)) {
            return model::kAllOutfitKinds;
        }
        return model::OutfitKindsFromRank(actor->GetFactionRank(fac, false));
    }

    bool IsTempActorForm(RE::Actor* actor) {
        if (!actor) {
            return false;
        }
        // Created/temp refs (PlaceAtMe clones) live in the 0xFF plugin index.
        return (actor->GetFormID() & 0xFF000000u) == 0xFF000000u;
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

    std::string MissingOutfitKindHelp(std::string_view name, int kind) {
        // Quotes NFF's English dialogue ($FF_OutfitChangeMenu, then $FF_OutfitCreateBase/Town/Home).
        const char* line = kind == kOutfitHome ? "home" : kind == kOutfitTown ? "town" : "standard";
        return std::format("{} has no {} outfit in NFF, so NFF would never put it on them.\n"
                           "Talk to them, choose \"I'd like to change an outfit of yours,\"\n"
                           "then \"I'd like you to wear a {} outfit.\"",
                           name, OutfitKindName(kind), line);
    }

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
            [done = std::move(done), level = actor->GetLevel()](const RE::BSScript::Variable& v) {
                std::unordered_map<std::uint32_t, model::FormRef> map;
                bool ok = false;
                if (v.GetType().IsString()) {
                    const auto msg = std::string(v.GetString());
                    ok = IsPapyrusOk(msg);
                }
                if (ok) {
                    map = FormsToOutfit(TakeFavForms(), level);
                } else {
                    ClearFavFormsBuffer();
                }
                if (done) {
                    done(std::move(map));
                }
            },
            actor, static_cast<std::int32_t>(kind), static_cast<std::int32_t>(index));
    }

    void DeleteFavorite(RE::Actor* actor, int kind, int index, int shown,
                        std::function<void(bool ok, std::string message)> done) {
        actor = RealFollowerOrNull(actor);
        auto* quest = QuestForm();
        if (!quest || !actor || !NdndPresent()) {
            if (done) {
                done(false, !NdndPresent() ? "NDND missing" : (!actor ? "No real NFF target" : "Outfit Cannon quest missing"));
            }
            return;
        }
        OC_DEBUG("DeleteFavorite actor={:08X} kind={} index={} shown={}", actor->GetFormID(), kind, index, shown);
        CallMethod(
            quest, "oc_MainQuest", "DeleteFavoriteFromDll",
            [done = std::move(done)](const RE::BSScript::Variable& v) {
                std::string msg = v.GetType().IsString() ? std::string(v.GetString()) : "Could not delete favorite";
                const bool ok = IsPapyrusOk(msg);
                OC_DEBUG("DeleteFavorite result '{}'", msg);
                if (done) {
                    done(ok, std::move(msg));
                }
            },
            actor, static_cast<std::int32_t>(kind), static_cast<std::int32_t>(index), static_cast<std::int32_t>(shown));
    }

    void ReadKindAsOutfit(RE::Actor* actor, int kind,
                          std::function<void(bool ok, std::unordered_map<std::uint32_t, model::FormRef> map,
                                             std::string message)> done) {
        actor = RealFollowerOrNull(actor);
        auto* quest = QuestForm();
        if (!quest || !actor) {
            if (done) {
                done(false, {}, !actor ? "No real NFF target" : "Outfit Cannon quest missing");
            }
            return;
        }
        ClearFavFormsBuffer();
        CallMethod(
            quest, "oc_MainQuest", "LoadKindFormsFromDll",
            [done = std::move(done), level = actor->GetLevel()](const RE::BSScript::Variable& v) {
                std::string msg = v.GetType().IsString() ? std::string(v.GetString()) : "Could not load outfit";
                const auto forms = TakeFavForms();
                const bool ok = IsPapyrusOk(msg);
                if (done) {
                    done(ok, ok ? FormsToOutfit(forms, level) : std::unordered_map<std::uint32_t, model::FormRef>{},
                         std::move(msg));
                }
            },
            actor, static_cast<std::int32_t>(kind));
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
            [done = std::move(done), level = actor->GetLevel()](const RE::BSScript::Variable& v) {
                std::unordered_map<std::uint32_t, model::FormRef> map;
                bool ok = false;
                if (v.GetType().IsString()) {
                    const auto msg = std::string(v.GetString());
                    ok = IsPapyrusOk(msg);
                }
                if (ok) {
                    map = FormsToOutfit(TakeFavForms(), level);
                } else {
                    ClearFavFormsBuffer();
                }
                if (done) {
                    done(std::move(map));
                }
            },
            actor, static_cast<std::int32_t>(kind));
    }

    void ReadDefaultAsOutfit(RE::Actor* actor,
                             std::function<void(std::unordered_map<std::uint32_t, model::FormRef> map, std::string message)> done) {
        actor = RealFollowerOrNull(actor);
        auto* quest = QuestForm();
        if (!quest || !actor) {
            if (done) {
                done({}, !actor ? "No real target" : "Outfit Cannon quest missing");
            }
            return;
        }
        ClearFavFormsBuffer();
        const auto level = actor->GetLevel();
        CallMethod(
            quest, "oc_MainQuest", "LoadDefaultOutfitFormsFromDll",
            [done = std::move(done), level](const RE::BSScript::Variable& v) {
                std::string msg = "Load failed";
                if (v.GetType().IsString()) {
                    msg = std::string(v.GetString());
                }
                std::unordered_map<std::uint32_t, model::FormRef> map;
                if (IsPapyrusOk(msg)) {
                    // ok:nff → forms in buffer. ok:actorbase → empty buffer; caller uses ActorBase.
                    std::string lower = msg;
                    for (char& c : lower) {
                        if (c >= 'A' && c <= 'Z') {
                            c = static_cast<char>(c - 'A' + 'a');
                        }
                    }
                    if (lower.find("actorbase") != std::string::npos) {
                        ClearFavFormsBuffer();
                        if (done) {
                            done({}, "ok:actorbase");
                        }
                        return;
                    }
                    map = FormsToOutfit(TakeFavForms(), level);
                    if (done) {
                        done(std::move(map), map.empty() ? "NFF original outfit empty" : "Loaded NFF original default");
                    }
                    return;
                }
                ClearFavFormsBuffer();
                if (done) {
                    done({}, std::move(msg));
                }
            },
            actor);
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
                        int favIndex, ChestItems others, bool wearNow,
                        std::function<void(bool ok, std::string message)> done) {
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
            actor, static_cast<std::int32_t>(kind), static_cast<std::int32_t>(favIndex), static_cast<std::int32_t>(others),
            static_cast<bool>(wearNow));
    }

    namespace {
        // The VM's string cache ignores case, so the reply may not be cased as written in the script.
        bool ReplyStartsWith(std::string_view msg, std::string_view lowerPrefix) {
            return msg.size() >= lowerPrefix.size() &&
                   std::equal(lowerPrefix.begin(), lowerPrefix.end(), msg.begin(),
                              [](char a, char b) { return a == std::tolower(static_cast<unsigned char>(b)); });
        }
    }

    bool StoredForLater(std::string_view msg) { return ReplyStartsWith(msg, "ok:stored"); }

    int ConfirmCount(std::string_view msg) {
        constexpr std::string_view kPrefix = "confirm:";
        if (!ReplyStartsWith(msg, kPrefix)) {
            return 0;
        }
        int count = 0;
        std::from_chars(msg.data() + kPrefix.size(), msg.data() + msg.size(), count);
        return count;
    }
}
