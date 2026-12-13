#pragma once

#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

namespace outfitcannon::model {
    struct FormRef {
        std::string plugin;
        std::uint32_t localId = 0;

        bool empty() const { return plugin.empty() || localId == 0; }
        std::string key() const;
        bool operator==(const FormRef&) const = default;
    };

    void to_json(nlohmann::json& j, const FormRef& r);
    void from_json(const nlohmann::json& j, FormRef& r);
}
