#pragma once

#include "game/Catalog.h"

namespace outfitcannon::game {
    // Armor the player can give away; quest items are left out. Without includeFavorites, favorited copies aren't
    // counted, so a piece is listed only if there is another copy of it. Game thread.
    OwnedArmor PlayerArmor(bool includeFavorites);

    // Move one real item, keeping its tempering and enchantment. False if there was none to move. Game thread.
    // Giving picks the player's least valuable copy: not a favorite, not worn, not improved.
    bool GiveFromPlayer(RE::TESObjectARMO* armor, RE::TESObjectREFR* to);
    // Returning picks an improved copy first, and never one that belongs to the NPC's default outfit.
    bool ReturnToPlayer(RE::TESObjectARMO* armor, RE::TESObjectREFR* from);
}
