#pragma once

#include "game/Nff.h"
#include "game/Session.h"

#include <filesystem>
#include <functional>
#include <string>

namespace outfitcannon::game {
    // Persist outfit (NFF chest or direct assignment) and dress the actor when needed.
    // Shared by UI Apply and the Outfit Cannon power.
    // favIndex: kFavNone (default), kFavAppend, or a filled favorite index.
    void PersistOutfit(RE::Actor* actor, const OutfitMap& outfit, int chestKind,
                       const std::filesystem::path& dataDir,
                       std::function<void(bool ok, std::string message)> done,
                       int favIndex = kFavNone);
}
