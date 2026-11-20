#include "model/FormRef.h"

#include <format>

namespace outfitcannon::model {
    std::string FormRef::key() const { return std::format("{}:{:06X}", plugin, localId & 0xFFFFFFu); }

    void to_json(nlohmann::json& j, const FormRef& r) {
        j = nlohmann::json{ { "plugin", r.plugin }, { "formId", std::format("0x{:06X}", r.localId & 0xFFFFFFu) } };
    }

    void from_json(const nlohmann::json& j, FormRef& r) {
        r.plugin = j.value("plugin", "");
        if (j.contains("formId")) {
            if (j["formId"].is_string()) {
                auto s = j["formId"].get<std::string>();
                r.localId = static_cast<std::uint32_t>(std::stoul(s, nullptr, 0)) & 0xFFFFFFu;
            } else {
                r.localId = j["formId"].get<std::uint32_t>() & 0xFFFFFFu;
            }
        }
    }
}
