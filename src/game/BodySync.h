#pragma once

namespace outfitcannon::game {
    // Soft-dep RaceMenu/SKEE BodyMorph + OBody NG so preview clones match the real NPC.
    // Call InitBodySync from kPostLoad (SKEE exchange) and InitBodySyncPostPostLoad after that
    // (OBody plugin interface). SyncCloneBody is safe when either/both are missing.
    void InitBodySync();
    void InitBodySyncPostPostLoad();

    // Copy body morphs (and OBody preset when available) from target onto the preview clone.
    // Call at spawn, when 3D is ready, and once more shortly after (OBody may assign late on temp FormIDs).
    void SyncCloneBody(RE::Actor* target, RE::Actor* clone, bool mirrorOBody = true);
}
