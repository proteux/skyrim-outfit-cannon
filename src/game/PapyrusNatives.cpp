#include "game/PapyrusNatives.h"

#include "Debug.h"
#include "game/ApplyOutfit.h"
#include "game/Assignments.h"
#include "game/Clipboard.h"
#include "game/Nff.h"
#include "game/Papyrus.h"
#include "game/Session.h"
#include "game/Task.h"
#include "game/Targets.h"
#include "ui/App.h"

namespace outfitcannon::game {
    namespace {
        std::mutex g_pendingMutex;
        std::vector<RE::TESForm*> g_pendingPieces;

        std::mutex g_favMutex;
        FavMeta g_favMeta;
        std::vector<RE::TESForm*> g_favForms;

        void OpenComposer(RE::StaticFunctionTag*, RE::Actor* actor) {
            if (!actor) {
                return;
            }
            logger::info("OpenComposer request {:08X}", actor->GetFormID());
            RunOnGame([id = actor->GetFormID()] {
                auto* a = ActorById(id);
                if (!a) {
                    logger::warn("OpenComposer: actor {:08X} gone", id);
                    return;
                }
                std::string err;
                if (Session::Get().Begin(a, err)) {
                    logger::info("OpenComposer: session ok {:08X}", id);
                    ui::App::Get().OnSessionBegan();
                    ui::App::Get().OpenWindow();
                } else {
                    logger::warn("OpenComposer: {}", err);
                    if (auto* quest = QuestForm()) {
                        CallMethod(quest, "oc_MainQuest", "Note",
                                   [](const RE::BSScript::Variable&) {},
                                   RE::BSFixedString(err.empty() ? "Could not open editor" : err));
                    }
                }
            });
        }

        bool VacuumOutfit(RE::StaticFunctionTag*, RE::Actor* actor) {
            if (!actor) {
                return false;
            }
            Clipboard::Get().Set(Session::Get().CaptureWorn(actor));
            logger::info("VacuumOutfit {:08X} pieces={}", actor->GetFormID(), Clipboard::Get().map().size());
            return true;
        }

        void CannonApply(RE::FormID id, const OutfitMap& outfit, ChestItems othersChoice) {
            auto* a = ActorById(id);
            if (!a) {
                return;
            }
            // Pick-only: do not write into an NDND favorite slot.
            PersistOutfit(a, outfit, kOutfitNormal,
                          [id, outfit, othersChoice](bool ok, std::string msg) {
                              if (ok) {
                                  logger::info("CannonOutfit ok: {}", msg);
                                  return;
                              }
                              auto* quest = QuestForm();
                              if (const int others = ConfirmCount(msg); others > 0 && othersChoice == ChestItems::Ask) {
                                  CallMethod(quest, "oc_MainQuest", "ConfirmChestReplace",
                                             [id, outfit](const RE::BSScript::Variable& v) {
                                                 const auto choice =
                                                     v.IsInt() ? static_cast<ChestItems>(v.GetSInt()) : ChestItems::Ask;
                                                 if (choice == ChestItems::Keep || choice == ChestItems::Destroy) {
                                                     RunOnGame([id, outfit, choice] { CannonApply(id, outfit, choice); });
                                                 }
                                             },
                                             static_cast<std::int32_t>(others));
                                  return;
                              }
                              logger::warn("CannonOutfit failed: {}", msg);
                              if (quest) {
                                  CallMethod(quest, "oc_MainQuest", "Note", [](const RE::BSScript::Variable&) {},
                                             RE::BSFixedString(msg));
                              }
                          },
                          kFavNone, othersChoice);
        }

        bool CannonOutfit(RE::StaticFunctionTag*, RE::Actor* actor) {
            if (!actor || Clipboard::Get().empty()) {
                return false;
            }
            const auto outfit = Clipboard::Get().map();
            const auto id = actor->GetFormID();
            RunOnGame([id, outfit] { CannonApply(id, outfit, ChestItems::Ask); });
            return true;
        }

        void SetReapplyEnabled(RE::StaticFunctionTag*, bool on) { Assignments::Get().SetEnabled(on); }

        void LogMessage(RE::StaticFunctionTag*, RE::BSFixedString text) {
            if (!text.empty()) {
                OC_DEBUG("{}", text.data());
            }
        }

#if OC_DEBUG_ENABLED
        std::string DescribeRef(RE::TESObjectREFR* ref) {
            if (!ref) {
                return "none";
            }
            const char* name = ref->GetDisplayFullName();
            return fmt::format("{} {:08X} {}", ref->As<RE::Actor>() ? "actor" : "ref", ref->GetFormID(),
                               name && *name ? name : "?");
        }
#endif

        void LogAim(RE::StaticFunctionTag*, [[maybe_unused]] RE::BSFixedString via,
                    [[maybe_unused]] RE::TESObjectREFR* cross, [[maybe_unused]] RE::Actor* picked) {
            OC_DEBUG("aim via={} mannequin={} cross=[{}] -> [{}]", via.c_str(), IsHouseMannequin(picked) ? "yes" : "no",
                     DescribeRef(cross), DescribeRef(picked));
        }

        RE::Actor* FindNearbyMannequinNative(RE::StaticFunctionTag*, RE::TESObjectREFR* center, float radius) {
            if (radius <= 0.0f) {
                radius = 512.0f;
            }
            return FindNearbyMannequin(center, radius);
        }

        bool CanWearOutfitNative(RE::StaticFunctionTag*, RE::Actor* actor) { return CanWearOutfit(actor); }

        RE::Actor* LookPickActorNative(RE::StaticFunctionTag*, float maxDistance) {
            return LookPickActor(maxDistance);
        }

        RE::TESForm* GetPendingPiece(RE::StaticFunctionTag*, std::int32_t index) {
            std::scoped_lock lock(g_pendingMutex);
            if (index < 0 || static_cast<std::size_t>(index) >= g_pendingPieces.size()) {
                return nullptr;
            }
            return g_pendingPieces[static_cast<std::size_t>(index)];
        }

        bool GivePiece(RE::StaticFunctionTag*, RE::Actor* target, RE::TESForm* piece, RE::TESObjectREFR* dest,
                       bool force) {
            return piece && Assignments::Get().GivePiece(target, piece->As<RE::TESObjectARMO>(), dest, force);
        }

        bool ReturnPiece(RE::StaticFunctionTag*, RE::Actor* target, RE::TESForm* piece) {
            return piece && Assignments::Get().ReturnPiece(target, piece->As<RE::TESObjectARMO>());
        }

        std::int32_t GetPendingPieceCount(RE::StaticFunctionTag*) {
            std::scoped_lock lock(g_pendingMutex);
            return static_cast<std::int32_t>(g_pendingPieces.size());
        }

        void ClearPendingPieces(RE::StaticFunctionTag*) {
            std::scoped_lock lock(g_pendingMutex);
            g_pendingPieces.clear();
        }

        void ReportFavMeta(RE::StaticFunctionTag*, std::int32_t count, std::int32_t max) {
            std::scoped_lock lock(g_favMutex);
            // Keep kindCounts — Papyrus reports those separately and may call this twice.
            g_favMeta.count = (std::max)(0, (std::min)(count, kMaxFavoritesLimit));
            g_favMeta.max = (std::max)(1, (std::min)(max, kMaxFavoritesLimit));
            g_favMeta.pieceCounts = {};
            g_favMeta.valid = true;
        }

        void ReportFavPieceCount(RE::StaticFunctionTag*, std::int32_t index, std::int32_t pieces) {
            std::scoped_lock lock(g_favMutex);
            if (index < 0 || index >= kMaxFavoritesLimit) {
                return;
            }
            g_favMeta.pieceCounts[static_cast<std::size_t>(index)] = (std::max)(0, pieces);
        }

        void ReportFavKindCount(RE::StaticFunctionTag*, std::int32_t kind, std::int32_t count) {
            std::scoped_lock lock(g_favMutex);
            if (kind < 0 || kind > 2) {
                return;
            }
            g_favMeta.kindCounts[static_cast<std::size_t>(kind)] = (std::max)(0, count);
        }

        void ReportKindRandomized(RE::StaticFunctionTag*, std::int32_t kind, bool randomized) {
            std::scoped_lock lock(g_favMutex);
            if (kind < kOutfitNormal || kind > kOutfitHome) {
                return;
            }
            g_favMeta.randomized[static_cast<std::size_t>(kind)] = randomized;
        }

        void ReportWornKind(RE::StaticFunctionTag*, std::int32_t kind) {
            std::scoped_lock lock(g_favMutex);
            if (kind < kOutfitNormal || kind > kOutfitHome) {
                g_favMeta.wornKind = -1;
            } else {
                g_favMeta.wornKind = kind;
            }
        }

        void ClearFavFormsNative(RE::StaticFunctionTag*) {
            std::scoped_lock lock(g_favMutex);
            g_favForms.clear();
        }

        void AddFavForm(RE::StaticFunctionTag*, RE::TESForm* form) {
            if (!form) {
                return;
            }
            std::scoped_lock lock(g_favMutex);
            g_favForms.push_back(form);
        }
    }

    void SetPendingPieces(const std::vector<RE::TESForm*>& forms) {
        std::scoped_lock lock(g_pendingMutex);
        g_pendingPieces = forms;
    }

    std::vector<RE::TESForm*> TakePendingPieces() {
        std::scoped_lock lock(g_pendingMutex);
        return std::exchange(g_pendingPieces, {});
    }

    void ClearFavQuery() {
        std::scoped_lock lock(g_favMutex);
        g_favMeta = {};
    }

    FavMeta TakeFavQuery() {
        std::scoped_lock lock(g_favMutex);
        return std::exchange(g_favMeta, FavMeta{});
    }

    void ClearFavFormsBuffer() {
        std::scoped_lock lock(g_favMutex);
        g_favForms.clear();
    }

    std::vector<RE::TESForm*> TakeFavForms() {
        std::scoped_lock lock(g_favMutex);
        return std::exchange(g_favForms, {});
    }

    bool RegisterPapyrusNatives(RE::BSScript::IVirtualMachine* vm) {
        if (!vm) {
            return false;
        }
        vm->RegisterFunction("OpenComposer", "OutfitCannon", OpenComposer);
        vm->RegisterFunction("VacuumOutfit", "OutfitCannon", VacuumOutfit);
        vm->RegisterFunction("CannonOutfit", "OutfitCannon", CannonOutfit);
        vm->RegisterFunction("SetReapplyEnabled", "OutfitCannon", SetReapplyEnabled);
        vm->RegisterFunction("LogMessage", "OutfitCannon", LogMessage);
        vm->RegisterFunction("LogAim", "OutfitCannon", LogAim);
        vm->RegisterFunction("FindNearbyMannequin", "OutfitCannon", FindNearbyMannequinNative);
        vm->RegisterFunction("CanWearOutfit", "OutfitCannon", CanWearOutfitNative);
        vm->RegisterFunction("LookPickActor", "OutfitCannon", LookPickActorNative);
        vm->RegisterFunction("GetPendingPiece", "OutfitCannon", GetPendingPiece);
        vm->RegisterFunction("GetPendingPieceCount", "OutfitCannon", GetPendingPieceCount);
        vm->RegisterFunction("ClearPendingPieces", "OutfitCannon", ClearPendingPieces);
        vm->RegisterFunction("GivePiece", "OutfitCannon", GivePiece);
        vm->RegisterFunction("ReturnPiece", "OutfitCannon", ReturnPiece);
        vm->RegisterFunction("ReportFavMeta", "OutfitCannon", ReportFavMeta);
        vm->RegisterFunction("ReportFavPieceCount", "OutfitCannon", ReportFavPieceCount);
        vm->RegisterFunction("ReportFavKindCount", "OutfitCannon", ReportFavKindCount);
        vm->RegisterFunction("ReportWornKind", "OutfitCannon", ReportWornKind);
        vm->RegisterFunction("ReportKindRandomized", "OutfitCannon", ReportKindRandomized);
        vm->RegisterFunction("ClearFavForms", "OutfitCannon", ClearFavFormsNative);
        vm->RegisterFunction("AddFavForm", "OutfitCannon", AddFavForm);
        return true;
    }

    void RegisterPapyrus() {
        auto* papyrus = SKSE::GetPapyrusInterface();
        if (papyrus) {
            papyrus->Register(RegisterPapyrusNatives);
        }
    }
}
