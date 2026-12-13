#pragma once

#include "game/Nff.h"
#include "game/Session.h"

#include <functional>
#include <string>

namespace outfitcannon::game {
    // Persist outfit (NFF chest, house mannequin inventory, or direct assignment).
    // Shared by UI Apply and the Outfit Cannon power.
    // favIndex: kFavNone (default), kFavAppend, or a filled favorite index.
    // With ChestItems::Ask, fails with a ConfirmCount() message and changes nothing if the NFF chest has
    // other items in it.
    // wearNow = false leaves an NFF follower dressed as they are unless chestKind is the kind they wear.
    void PersistOutfit(RE::Actor* actor, const OutfitMap& outfit, int chestKind,
                       std::function<void(bool ok, std::string message)> done,
                       int favIndex = kFavNone, ChestItems others = ChestItems::Ask, bool wearNow = true);
}
