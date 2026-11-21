#include "game/ApplyOutfit.h"

#include "Debug.h"
#include "game/Nff.h"
#include "game/Targets.h"
#include "game/Task.h"
#include "model/Assignment.h"

namespace outfitcannon::game {
    void PersistOutfit(RE::Actor* actor, const OutfitMap& outfit, int chestKind,
                       const std::filesystem::path& dataDir,
                       std::function<void(bool ok, std::string message)> done, int favIndex) {
        if (!actor) {
            if (done) {
                done(false, "No target");
            }
            return;
        }
        const auto targetId = actor->GetFormID();
        const auto outfitCopy = outfit;

        auto saveDirect = [targetId, outfitCopy, dataDir, done] {
            auto* a = ActorById(targetId);
            if (!a) {
                if (done) {
                    done(false, "No target");
                }
                return;
            }
            std::string err;
            if (!model::SaveAssignment(dataDir, targetId, outfitCopy, err)) {
                if (done) {
                    done(false, err);
                }
                return;
            }
            Session::Get().DressActor(a, outfitCopy);
            logger::info("direct save {:08X} pieces={}", targetId, outfitCopy.size());
            if (done) {
                done(true, "Saved (direct assignment)");
            }
        };

        if (NffPresent()) {
            int kind = chestKind;
            if (kind < 0) {
                kind = kOutfitNormal;
            }
            SaveViaPapyrus(actor, kind, outfitCopy, favIndex, [saveDirect, done](bool ok, std::string msg) {
                RunOnGame([saveDirect, done, ok, msg = std::move(msg)] {
                    if (msg.rfind("ok:direct-skip", 0) == 0) {
                        saveDirect();
                        return;
                    }
                    if (done) {
                        done(ok, std::move(msg));
                    }
                });
            });
        } else {
            saveDirect();
        }
    }
}
