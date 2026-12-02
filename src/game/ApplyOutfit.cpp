#include "game/ApplyOutfit.h"

#include "Debug.h"
#include "game/Nff.h"
#include "game/Targets.h"
#include "game/Task.h"
#include "model/Assignment.h"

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

        // Always Papyrus first: NFF chests, house mannequins (ArmorSlot*), else direct-skip.
        int kind = chestKind;
        if (kind < 0) {
            kind = kOutfitNormal;
        }
        SaveViaPapyrus(actor, kind, outfitCopy, favIndex, [saveDirect, done](bool ok, std::string msg) {
            RunOnGame([saveDirect, done, ok, msg = std::move(msg)] {
                if (StartsWithIgnoreCase(msg, "ok:direct-skip")) {
                    saveDirect();
                    return;
                }
                if (done) {
                    done(ok, std::move(msg));
                }
            });
        });
    }
}
