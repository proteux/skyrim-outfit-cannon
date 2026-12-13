#pragma once

#include "game/Nff.h"
#include "game/Session.h"

#include <functional>
#include <string>

namespace outfitcannon::game {
    // Persist outfit (NFF chest, house mannequin inventory, or direct assignment).
    // Shared by UI Apply and the Outfit Cannon power.
    // favIndex: kFavNone (default), kFavAppend, or a filled favorite index.
    // Without confirmed, fails with a ConfirmCount() message and changes nothing if other items in the
    // NFF chest would be destroyed.
    void PersistOutfit(RE::Actor* actor, const OutfitMap& outfit, int chestKind,
                       std::function<void(bool ok, std::string message)> done,
                       int favIndex = kFavNone, bool confirmed = false);
}
