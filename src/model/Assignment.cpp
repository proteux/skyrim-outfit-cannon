#include "model/Assignment.h"

#include "model/Slots.h"

#include <charconv>
#include <fstream>
#include <unordered_set>

namespace outfitcannon::model {
    namespace {
        nlohmann::json SlotsToJson(const OutfitMap& slots) {
            auto out = nlohmann::json::object();
            for (const auto& [ck, ref] : slots) {
                if (!ref.empty()) {
                    out[std::to_string(ck)] = ref;
                }
            }
            return out;
        }

        OutfitMap SlotsFromJson(const nlohmann::json& doc) {
            OutfitMap slots;
            const auto it = doc.find("slots");
            if (it == doc.end() || !it->is_object()) {
                return slots;
            }
            for (const auto& [key, value] : it->items()) {
                auto ref = value.get<FormRef>();
                if (!ref.empty()) {
                    slots[static_cast<std::uint32_t>(std::stoul(key))] = std::move(ref);
                }
            }
            return slots;
        }
    }

    std::string SerializeAssignments(const AssignmentState& state) {
        auto actors = nlohmann::json::array();
        for (const auto& [id, a] : state.actors) {
            nlohmann::json entry;
            entry["id"] = id;
            entry["slots"] = SlotsToJson(a.slots);
            entry["added"] = a.added;
            actors.push_back(std::move(entry));
        }
        nlohmann::json doc;
        doc["legacyImported"] = state.legacyImported;
        doc["actors"] = std::move(actors);
        auto given = nlohmann::json::array();
        for (const auto& [id, pieces] : state.given) {
            if (!pieces.empty()) {
                given.push_back({ { "id", id }, { "pieces", pieces } });
            }
        }
        doc["given"] = std::move(given);
        // Never throw on a plugin name that isn't UTF-8 while the game is saving.
        return doc.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
    }

    bool ParseAssignments(std::string_view text, AssignmentState& state, std::string& error) {
        try {
            const auto doc = nlohmann::json::parse(text);
            AssignmentState out;
            out.legacyImported = doc.value("legacyImported", false);
            for (const auto& entry : doc.at("actors")) {
                Assignment a;
                a.slots = SlotsFromJson(entry);
                a.added = entry.at("added").get<std::vector<FormRef>>();
                out.actors[entry.at("id").get<std::uint32_t>()] = std::move(a);
            }
            // Missing in saves from before 0.4.14.
            if (const auto given = doc.find("given"); given != doc.end()) {
                for (const auto& entry : *given) {
                    out.given[entry.at("id").get<std::uint32_t>()] = entry.at("pieces").get<std::vector<FormRef>>();
                }
            }
            state = std::move(out);
            return true;
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
    }

    void MergeRefs(std::vector<FormRef>& into, const std::vector<FormRef>& refs) {
        std::unordered_set<std::string> seen;
        for (const auto& ref : into) {
            seen.insert(ref.key());
        }
        for (const auto& ref : refs) {
            if (!ref.empty() && seen.insert(ref.key()).second) {
                into.push_back(ref);
            }
        }
    }

    WornDiff DiffWorn(const OutfitMap& want, const OutfitMap& worn) {
        std::unordered_set<std::string> wantKeys;
        std::unordered_set<std::string> wornKeys;
        std::unordered_set<std::string> managedKeys;
        for (const auto& [ck, ref] : want) {
            if (!ref.empty()) {
                wantKeys.insert(ref.key());
            }
        }
        for (const auto& [ck, ref] : worn) {
            if (ref.empty()) {
                continue;  // runtime-created armor; cannot be assigned or stripped by ref
            }
            wornKeys.insert(ref.key());
            if (IsManagedSlot(ck)) {
                managedKeys.insert(ref.key());
            }
        }
        WornDiff diff;
        std::unordered_set<std::string> seen;
        for (const auto& [ck, ref] : worn) {
            if (ref.empty() || wantKeys.contains(ref.key()) || !seen.insert(ref.key()).second) {
                continue;
            }
            (managedKeys.contains(ref.key()) ? diff.extra : diff.unchecked).push_back(ref);
        }
        for (const auto& [ck, ref] : want) {
            if (!ref.empty() && !wornKeys.contains(ref.key()) && seen.insert(ref.key()).second) {
                diff.missing.push_back(ref);
            }
        }
        return diff;
    }

    bool WornMatches(const OutfitMap& want, const OutfitMap& worn) {
        const auto diff = DiffWorn(want, worn);
        return diff.extra.empty() && diff.missing.empty();
    }

    std::unordered_map<std::uint32_t, OutfitMap> ReadLegacyAssignments(const std::filesystem::path& dataDir) {
        std::unordered_map<std::uint32_t, OutfitMap> out;
        std::error_code ec;
        const auto dir = dataDir / "SKSE" / "Plugins" / "OutfitCannon" / "assignments";
        for (std::filesystem::directory_iterator it(dir, ec), end; !ec && it != end; it.increment(ec)) {
            if (it->path().extension() != ".json") {
                continue;
            }
            try {
                const auto stem = it->path().stem().string();
                std::uint32_t id = 0;
                const auto [ptr, err] = std::from_chars(stem.data(), stem.data() + stem.size(), id, 16);
                if (err != std::errc{} || ptr != stem.data() + stem.size() || id == 0 || (id >> 24) == 0xFF) {
                    continue;
                }
                std::ifstream in(it->path());
                auto slots = SlotsFromJson(nlohmann::json::parse(in));
                if (!slots.empty()) {
                    out[id] = std::move(slots);
                }
            } catch (const std::exception&) {
                // One damaged file must not block the rest.
            }
        }
        return out;
    }
}
