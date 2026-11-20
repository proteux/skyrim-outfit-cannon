#pragma once

#include "model/FormRef.h"
#include "model/Slots.h"

#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

namespace outfitcannon::model {
    // ckIndex -> armor form ref
    using OutfitMap = std::unordered_map<std::uint32_t, FormRef>;

    struct Preset {
        std::string name;
        OutfitMap slots;
    };

    std::filesystem::path PresetDir(const std::filesystem::path& dataDir);
    std::vector<std::string> ListPresets(const std::filesystem::path& dataDir);
    bool SavePreset(const std::filesystem::path& dataDir, const Preset& preset, std::string& error);
    bool LoadPreset(const std::filesystem::path& dataDir, const std::string& name, Preset& out, std::string& error);
    bool DeletePreset(const std::filesystem::path& dataDir, const std::string& name, std::string& error);
}
