#pragma once

#include "game/Nff.h"

#include <vector>

namespace outfitcannon::game {
    bool RegisterPapyrusNatives(RE::BSScript::IVirtualMachine* vm);
    void RegisterPapyrus();

    // Pending save payload shared with oc_MainQuest.SaveOutfitFromDll
    void SetPendingPieces(const std::vector<RE::TESForm*>& forms);
    std::vector<RE::TESForm*> TakePendingPieces();

    // Favorite-query / import buffers filled by Papyrus natives.
    void ClearFavQuery();
    FavMeta TakeFavQuery();
    void ClearFavFormsBuffer();
    std::vector<RE::TESForm*> TakeFavForms();
}
