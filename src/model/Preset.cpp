#include "model/Preset.h"

#include <algorithm>
#include <fstream>

namespace outfitcannon::model {
    namespace fs = std::filesystem;

    std::filesystem::path PresetDir(const std::filesystem::path& dataDir) {
        return dataDir / "SKSE" / "Plugins" / "OutfitCannon" / "presets";
    }

    std::vector<std::string> ListPresets(const std::filesystem::path& dataDir) {
        std::vector<std::string> names;
        const auto dir = PresetDir(dataDir);
        std::error_code ec;
        if (!fs::exists(dir, ec)) {
            return names;
        }
        for (const auto& e : fs::directory_iterator(dir, ec)) {
            if (e.is_regular_file() && e.path().extension() == ".json") {
                names.push_back(e.path().stem().string());
            }
        }
        std::sort(names.begin(), names.end());
        return names;
    }

    bool SavePreset(const std::filesystem::path& dataDir, const Preset& preset, std::string& error) {
        if (preset.name.empty()) {
            error = "Preset name is empty";
            return false;
        }
        const auto dir = PresetDir(dataDir);
        std::error_code ec;
        fs::create_directories(dir, ec);
        nlohmann::json slots = nlohmann::json::object();
        for (const auto& [ck, ref] : preset.slots) {
            if (!ref.empty()) {
                slots[std::to_string(ck)] = ref;
            }
        }
        nlohmann::json doc{ { "name", preset.name }, { "slots", slots } };
        const auto path = dir / (preset.name + ".json");
        std::ofstream out(path);
        if (!out) {
            error = "Could not write preset";
            return false;
        }
        out << doc.dump(2);
        return true;
    }

    bool LoadPreset(const std::filesystem::path& dataDir, const std::string& name, Preset& outPreset, std::string& error) {
        const auto path = PresetDir(dataDir) / (name + ".json");
        std::ifstream in(path);
        if (!in) {
            error = "Preset not found";
            return false;
        }
        nlohmann::json doc;
        try {
            in >> doc;
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
        outPreset.name = doc.value("name", name);
        outPreset.slots.clear();
        if (doc.contains("slots") && doc["slots"].is_object()) {
            for (auto it = doc["slots"].begin(); it != doc["slots"].end(); ++it) {
                const auto ck = static_cast<std::uint32_t>(std::stoul(it.key()));
                FormRef ref = it.value().get<FormRef>();
                if (!ref.empty()) {
                    outPreset.slots[ck] = std::move(ref);
                }
            }
        }
        return true;
    }

    bool DeletePreset(const std::filesystem::path& dataDir, const std::string& name, std::string& error) {
        const auto path = PresetDir(dataDir) / (name + ".json");
        std::error_code ec;
        if (!fs::remove(path, ec)) {
            error = "Could not delete preset";
            return false;
        }
        return true;
    }
}
