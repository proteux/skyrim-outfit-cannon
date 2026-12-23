#pragma once

#include "game/Catalog.h"

namespace outfitcannon::game {
    // Armor the player can give away; quest items are left out. Game thread.
    OwnedArmor PlayerArmor();

    // Move one real item, keeping its tempering and enchantment. False if there was none to move. Game thread.
    // Giving picks the player's least valuable copy: not worn, not a favorite, not improved.
    bool GiveFromPlayer(RE::TESObjectARMO* armor, RE::TESObjectREFR* to);
    // Returning picks an improved copy first, and never one that belongs to the NPC's default outfit.
    bool ReturnToPlayer(RE::TESObjectARMO* armor, RE::TESObjectREFR* from);
}
