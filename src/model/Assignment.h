#pragma once

#include "model/FormRef.h"

#include <cstdint>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace outfitcannon::model {
    using OutfitMap = std::unordered_map<std::uint32_t, FormRef>;

    std::filesystem::path AssignmentDir(const std::filesystem::path& dataDir);
    std::string ActorKey(std::uint32_t formId);
    bool SaveAssignment(const std::filesystem::path& dataDir, std::uint32_t formId, const OutfitMap& slots, std::string& error);
    bool LoadAssignment(const std::filesystem::path& dataDir, std::uint32_t formId, OutfitMap& slots, std::string& error);
    bool ClearAssignment(const std::filesystem::path& dataDir, std::uint32_t formId, std::string& error);
}
