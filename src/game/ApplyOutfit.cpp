#include "game/ApplyOutfit.h"

#include "Debug.h"
#include "game/Assignments.h"
#include "game/Nff.h"
#include "game/Targets.h"
#include "game/Task.h"
#include "model/OutfitKinds.h"

namespace outfitcannon::game {
    namespace {
        bool StartsWithIgnoreCase(std::string_view text, std::string_view prefix) {
            if (text.size() < prefix.size()) {
                return false;
            }
            for (std::size_t i = 0; i < prefix.size(); ++i) {
                char a = text[i];
                char b = prefix[i];
                if (a >= 'A' && a <= 'Z') {
                    a = static_cast<char>(a - 'A' + 'a');
                }
                if (b >= 'A' && b <= 'Z') {
                    b = static_cast<char>(b - 'A' + 'a');
                }
                if (a != b) {
                    return false;
                }
            }
            return true;
        }
    }

    void PersistOutfit(RE::Actor* actor, const OutfitMap& outfit, int chestKind,
                       std::function<void(bool ok, std::string message)> done, int favIndex, ChestItems others, bool wearNow) {
        if (!actor) {
            if (done) {
                done(false, "No target");
            }
            return;
        }
        const auto targetId = actor->GetFormID();
        const auto outfitCopy = outfit;

        auto saveDirect = [targetId, outfitCopy, done] {
            auto* a = ActorById(targetId);
            if (!a) {
                if (done) {
                    done(false, "No target");
                }
                return;
            }
            Assignments::Get().Assign(a, outfitCopy);
            logger::info("direct save {:08X} pieces={}", targetId, outfitCopy.size());
            if (done) {
                done(true, "Outfit applied, will be kept");
            }
        };

        // Always Papyrus first: NFF chests, house mannequins (ArmorSlot*), else direct-skip.
        int kind = chestKind;
        if (kind < 0) {
            kind = kOutfitNormal;
        }
        // The editor disables these, but the Cannon spell always saves to Normal.
        if (IsNffOutfitEligible(actor) && !model::HasOutfitKind(NffOutfitKinds(actor), kind)) {
            if (done) {
                done(false, std::format("{} has no {} outfit in NFF. Talk to them to create one first",
                                        actor->GetDisplayFullName(), OutfitKindName(kind)));
            }
            return;
        }
        SaveViaPapyrus(actor, kind, outfitCopy, favIndex, others, wearNow, [saveDirect, targetId, done](bool ok, std::string msg) {
            RunOnGame([saveDirect, targetId, done, ok, msg = std::move(msg)] {
                if (StartsWithIgnoreCase(msg, "ok:direct-skip")) {
                    saveDirect();
                    return;
                }
                if (ok) {
                    // NFF or the mannequin script keeps it now; don't fight it with an older assignment.
                    Assignments::Get().Forget(targetId);
                }
                if (done) {
                    done(ok, std::move(msg));
                }
            });
        });
    }
}
