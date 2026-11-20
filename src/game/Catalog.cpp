#include "game/Catalog.h"

#include "model/Slots.h"

#include <algorithm>
#include <cctype>

namespace outfitcannon::game {
    namespace {
        std::string Lower(std::string_view s) {
            std::string o(s);
            for (char& c : o) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return o;
        }
    }

    Catalog& Catalog::Get() {
        static Catalog c;
        return c;
    }

    void Catalog::Clear() {
        items_.clear();
        plugins_.clear();
        loadOrderHash_.clear();
    }

    void Catalog::RebuildFromGame() {
        items_.clear();
        plugins_.clear();
        auto* data = RE::TESDataHandler::GetSingleton();
        if (!data) {
            return;
        }
        for (auto* armor : data->GetFormArray<RE::TESObjectARMO>()) {
            if (!armor) {
                continue;
            }
            if (!armor->GetPlayable()) {
                continue;
            }
            const auto mask = static_cast<std::uint32_t>(armor->GetSlotMask().get());
            if (mask == 0 || !model::MaskTouchesManaged(mask)) {
                continue;
            }
            CatalogItem item;
            if (auto* file = armor->GetFile(0)) {
                item.plugin = file->GetFilename();
                item.ref.plugin = item.plugin;
                item.ref.localId = armor->GetLocalFormID() & 0xFFFFFFu;
            } else {
                continue;
            }
            const char* name = armor->GetName();
            item.name = name && *name ? name : item.ref.key();
            item.slotMask = mask;
            item.playable = true;
            items_.push_back(std::move(item));
        }
        std::sort(items_.begin(), items_.end(), [](const CatalogItem& a, const CatalogItem& b) {
            return Lower(a.name) < Lower(b.name);
        });
        for (const auto& item : items_) {
            if (std::find(plugins_.begin(), plugins_.end(), item.plugin) == plugins_.end()) {
                plugins_.push_back(item.plugin);
            }
        }
        std::sort(plugins_.begin(), plugins_.end(), [](const std::string& a, const std::string& b) {
            return Lower(a) < Lower(b);
        });
    }

    std::vector<const CatalogItem*> Catalog::Filter(std::uint32_t slotBit, std::string_view query, bool /*femaleTarget*/,
        bool /*showAllRaces*/, std::string_view pluginFilter) const {
        std::vector<const CatalogItem*> out;
        const auto q = Lower(query);
        out.reserve(items_.size());
        for (const auto& item : items_) {
            if (slotBit != 0 && (item.slotMask & slotBit) == 0) {
                continue;
            }
            if (!pluginFilter.empty() && item.plugin != pluginFilter) {
                continue;
            }
            if (!q.empty() && Lower(item.name).find(q) == std::string::npos &&
                Lower(item.plugin).find(q) == std::string::npos) {
                continue;
            }
            out.push_back(&item);
        }
        return out;
    }
}
