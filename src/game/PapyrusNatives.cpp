#include "game/PapyrusNatives.h"

#include "Debug.h"
#include "game/ApplyOutfit.h"
#include "game/Clipboard.h"
#include "game/Nff.h"
#include "game/Session.h"
#include "game/Task.h"
#include "game/Targets.h"
#include "ui/App.h"

namespace outfitcannon::game {
    namespace {
        std::mutex g_pendingMutex;
        std::vector<RE::TESForm*> g_pendingPieces;

        void OpenComposer(RE::StaticFunctionTag*, RE::Actor* actor) {
            if (!actor) {
                return;
            }
            RunOnGame([id = actor->GetFormID()] {
                auto* a = ActorById(id);
                if (!a) {
                    return;
                }
                std::string err;
                if (Session::Get().Begin(a, err)) {
                    ui::App::Get().OpenWindow();
                } else {
                    logger::warn("OpenComposer: {}", err);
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

        bool CannonOutfit(RE::StaticFunctionTag*, RE::Actor* actor) {
            if (!actor || Clipboard::Get().empty()) {
                return false;
            }
            const auto outfit = Clipboard::Get().map();
            const auto id = actor->GetFormID();
            RunOnGame([id, outfit] {
                auto* a = ActorById(id);
                if (!a) {
                    return;
                }
                PersistOutfit(a, outfit, kOutfitNormal, ui::GameDataDir(), [](bool ok, std::string msg) {
                    if (ok) {
                        logger::info("CannonOutfit ok: {}", msg);
                    } else {
                        logger::warn("CannonOutfit failed: {}", msg);
                    }
                });
            });
            return true;
        }

        RE::TESForm* GetPendingPiece(RE::StaticFunctionTag*, std::int32_t index) {
            std::scoped_lock lock(g_pendingMutex);
            if (index < 0 || static_cast<std::size_t>(index) >= g_pendingPieces.size()) {
                return nullptr;
            }
            return g_pendingPieces[static_cast<std::size_t>(index)];
        }

        std::int32_t GetPendingPieceCount(RE::StaticFunctionTag*) {
            std::scoped_lock lock(g_pendingMutex);
            return static_cast<std::int32_t>(g_pendingPieces.size());
        }

        void ClearPendingPieces(RE::StaticFunctionTag*) {
            std::scoped_lock lock(g_pendingMutex);
            g_pendingPieces.clear();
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

    bool RegisterPapyrusNatives(RE::BSScript::IVirtualMachine* vm) {
        if (!vm) {
            return false;
        }
        vm->RegisterFunction("OpenComposer", "OutfitCannon", OpenComposer);
        vm->RegisterFunction("VacuumOutfit", "OutfitCannon", VacuumOutfit);
        vm->RegisterFunction("CannonOutfit", "OutfitCannon", CannonOutfit);
        vm->RegisterFunction("GetPendingPiece", "OutfitCannon", GetPendingPiece);
        vm->RegisterFunction("GetPendingPieceCount", "OutfitCannon", GetPendingPieceCount);
        vm->RegisterFunction("ClearPendingPieces", "OutfitCannon", ClearPendingPieces);
        return true;
    }

    void RegisterPapyrus() {
        auto* papyrus = SKSE::GetPapyrusInterface();
        if (papyrus) {
            papyrus->Register(RegisterPapyrusNatives);
        }
    }
}
