#pragma once

#include "model/FormRef.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace outfitcannon::model {
    using OutfitMap = std::unordered_map<std::uint32_t, FormRef>;

    struct Assignment {
        OutfitMap slots;             // empty = deliberately undressed
        std::vector<FormRef> added;  // pieces we put in the NPC's inventory; Release removes only these
    };

    // Everything the co-save holds. Actor IDs are as of the save; the caller resolves them on load.
    struct AssignmentState {
        std::unordered_map<std::uint32_t, Assignment> actors;
        // The player's own items we moved onto an NPC or mannequin. One entry per item; they go back to the player,
        // never deleted. Kept apart from `actors` because mannequins have no Assignment.
        std::unordered_map<std::uint32_t, std::vector<FormRef>> given;
        bool legacyImported = false;
    };

    std::string SerializeAssignments(const AssignmentState& state);
    bool ParseAssignments(std::string_view text, AssignmentState& state, std::string& error);

    // Merge refs into an Assignment::added list without duplicates.
    void MergeRefs(std::vector<FormRef>& into, const std::vector<FormRef>& refs);

    // How worn gear differs from an outfit. One entry per piece, in no particular order.
    struct WornDiff {
        std::vector<FormRef> extra;      // not wanted, in a managed slot
        std::vector<FormRef> missing;    // wanted, not worn
        std::vector<FormRef> unchecked;  // not wanted, but only in slots we never strip
    };
    WornDiff DiffWorn(const OutfitMap& want, const OutfitMap& worn);

    // True when every wanted piece is worn and nothing else occupies a managed slot.
    bool WornMatches(const OutfitMap& want, const OutfitMap& worn);

    // Pre-0.4 global files: SKSE/Plugins/OutfitCannon/assignments/<runtime FormID>.json. Read-only.
    // Skips temp actors (FF......), empty outfits and unreadable files.
    std::unordered_map<std::uint32_t, OutfitMap> ReadLegacyAssignments(const std::filesystem::path& dataDir);
}
