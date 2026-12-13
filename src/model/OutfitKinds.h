#pragma once

namespace outfitcannon::model {
    // Bit per outfit kind: 1 << 0 Normal, 1 << 1 Town, 1 << 2 Home.
    constexpr unsigned kAllOutfitKinds = 0b111;

    // NFF packs which outfits a follower has into one faction rank (nwsFF_OutfitFac).
    // An unknown rank counts as all kinds, so a different NFF version can't lock the player out.
    constexpr unsigned OutfitKindsFromRank(int rank) {
        constexpr unsigned kMasks[] = {0b001, 0b010, 0b100, 0b011, 0b101, 0b110, 0b111};
        return rank >= 0 && rank < 7 ? kMasks[rank] : kAllOutfitKinds;
    }

    constexpr bool HasOutfitKind(unsigned kinds, int kind) {
        return kind >= 0 && kind < 3 && (kinds & (1u << kind)) != 0;
    }

    // `kind` if the follower has it, else the nearest one they do have.
    constexpr int NearestOutfitKind(unsigned kinds, int kind) {
        if (HasOutfitKind(kinds, kind)) {
            return kind;
        }
        // Town first: NFF itself falls back from Home to Town.
        for (const int other : {1, 0, 2}) {
            if (HasOutfitKind(kinds, other)) {
                return other;
            }
        }
        return kind;
    }
}
