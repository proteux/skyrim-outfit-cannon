#include "model/Assignment.h"

#include <format>
#include <fstream>

namespace outfitcannon::model {
    namespace fs = std::filesystem;

    std::filesystem::path AssignmentDir(const std::filesystem::path& dataDir) {
        return dataDir / "SKSE" / "Plugins" / "OutfitCannon" / "assignments";
    }

    std::string ActorKey(std::uint32_t formId) { return std::format("{:08X}", formId); }

    bool SaveAssignment(const std::filesystem::path& dataDir, std::uint32_t formId, const OutfitMap& slots, std::string& error) {
        const auto dir = AssignmentDir(dataDir);
        std::error_code ec;
        fs::create_directories(dir, ec);
        nlohmann::json jslots = nlohmann::json::object();
        for (const auto& [ck, ref] : slots) {
            if (!ref.empty()) {
                jslots[std::to_string(ck)] = ref;
            }
        }
        nlohmann::json doc{ { "formId", ActorKey(formId) }, { "slots", jslots } };
        const auto path = dir / (ActorKey(formId) + ".json");
        std::ofstream out(path);
        if (!out) {
            error = "Could not write assignment";
            return false;
        }
        out << doc.dump(2);
        return true;
    }

    bool LoadAssignment(const std::filesystem::path& dataDir, std::uint32_t formId, OutfitMap& slots, std::string& error) {
        const auto path = AssignmentDir(dataDir) / (ActorKey(formId) + ".json");
        std::ifstream in(path);
        if (!in) {
            error = "No assignment";
            return false;
        }
        nlohmann::json doc;
        try {
            in >> doc;
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
        slots.clear();
        if (doc.contains("slots") && doc["slots"].is_object()) {
            for (auto it = doc["slots"].begin(); it != doc["slots"].end(); ++it) {
                const auto ck = static_cast<std::uint32_t>(std::stoul(it.key()));
                FormRef ref = it.value().get<FormRef>();
                if (!ref.empty()) {
                    slots[ck] = std::move(ref);
                }
            }
        }
        return true;
    }

    bool ClearAssignment(const std::filesystem::path& dataDir, std::uint32_t formId, std::string& error) {
        const auto path = AssignmentDir(dataDir) / (ActorKey(formId) + ".json");
        std::error_code ec;
        if (!fs::exists(path, ec)) {
            return true;
        }
        if (!fs::remove(path, ec)) {
            error = "Could not clear assignment";
            return false;
        }
        return true;
    }
}
