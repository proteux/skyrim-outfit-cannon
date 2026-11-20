#pragma once

namespace outfitcannon::game {
    bool RegisterPapyrusNatives(RE::BSScript::IVirtualMachine* vm);
    void RegisterPapyrus();

    // Pending save payload shared with oc_MainQuest.SaveOutfitFromDll
    void SetPendingPieces(const std::vector<RE::TESForm*>& forms);
    std::vector<RE::TESForm*> TakePendingPieces();
}
