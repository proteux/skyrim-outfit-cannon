#pragma once

#include "model/FormRef.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace outfitcannon::game {
    // FormRef key -> how many the player carries.
    using OwnedArmor = std::unordered_map<std::string, int>;

    struct CatalogItem {
        model::FormRef ref;
        std::string name;
        std::string plugin;
        std::uint32_t slotMask = 0;
        bool playable = true;
        std::int8_t raceSex = -1;

        // Enchantment collapse: variants share groupKey (base form key).
        std::string groupKey;       // template armor key, or own key if untemplated
        std::string baseName;       // display name for the collapsed row
        std::string enchantLabel;   // enchantment form name (empty = unenchanted / base)
        std::string enchantDesc;    // resolved effect text ("what it does")
        std::string searchText;     // lowercase blob for Filter (name/plugin/enchant/base)
        bool isBase = true;         // true when this form is the group root
    };

    struct CatalogGroup {
        std::string groupKey;
        std::string label;     // baseName
        std::string plugin;    // from base, else first variant
        std::uint32_t slotMask = 0;
        const CatalogItem* base = nullptr;  // unenchanted root if present
        std::vector<const CatalogItem*> variants;  // base first, then enchants by name
    };

    struct PluginCount {
        std::string plugin;
        std::size_t count = 0;
    };

    class Catalog {
    public:
        static Catalog& Get();

        void RebuildFromGame();
        void Clear();

        const std::vector<CatalogItem>& items() const { return items_; }
        const std::vector<std::string>& plugins() const { return plugins_; }
        // Plugins that have at least one piece for slotBit (0 = any), sorted by name.
        // `owned` (here and below) limits the results to those pieces; null = all.
        std::vector<PluginCount> PluginsForSlot(std::uint32_t slotBit, bool slotSpecific = false,
                                                const OwnedArmor* owned = nullptr) const;
        std::vector<const CatalogItem*> Filter(std::uint32_t slotBit, std::string_view query, bool femaleTarget,
            std::string_view pluginFilter = {}, bool slotSpecific = false, const OwnedArmor* owned = nullptr) const;

        // Filter then collapse enchanted variants that share a template armor.
        std::vector<CatalogGroup> FilterGrouped(std::uint32_t slotBit, std::string_view query, bool femaleTarget,
            std::string_view pluginFilter = {}, bool slotSpecific = false, const OwnedArmor* owned = nullptr) const;

        std::size_t size() const { return items_.size(); }

    private:
        std::vector<CatalogItem> items_;
        std::vector<std::string> plugins_;
        std::string loadOrderHash_;
    };

    // Exposed for tests: collapse an already-filtered list into groups.
    inline std::vector<CatalogGroup> GroupCatalogItems(const std::vector<const CatalogItem*>& items) {
        auto lower = [](std::string_view s) {
            std::string o(s);
            for (char& c : o) {
                c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            }
            return o;
        };

        std::unordered_map<std::string, CatalogGroup> byKey;
        std::vector<std::string> order;

        for (const auto* item : items) {
            if (!item) {
                continue;
            }
            auto it = byKey.find(item->groupKey);
            if (it == byKey.end()) {
                CatalogGroup g;
                g.groupKey = item->groupKey;
                g.label = item->baseName.empty() ? item->name : item->baseName;
                g.plugin = item->plugin;
                g.slotMask = item->slotMask;
                order.push_back(item->groupKey);
                it = byKey.emplace(item->groupKey, std::move(g)).first;
            }
            auto& g = it->second;
            g.variants.push_back(item);
            if (item->isBase) {
                g.base = item;
                g.label = item->baseName.empty() ? item->name : item->baseName;
                g.plugin = item->plugin;
                g.slotMask = item->slotMask;
            }
        }

        std::vector<CatalogGroup> out;
        out.reserve(order.size());
        for (const auto& key : order) {
            auto& g = byKey[key];
            std::sort(g.variants.begin(), g.variants.end(), [&](const CatalogItem* a, const CatalogItem* b) {
                if (a->isBase != b->isBase) {
                    return a->isBase && !b->isBase;
                }
                return lower(a->name) < lower(b->name);
            });
            if (!g.base) {
                for (const auto* v : g.variants) {
                    if (v->enchantLabel.empty()) {
                        g.base = v;
                        break;
                    }
                }
            }
            if (g.base) {
                g.label = g.base->baseName.empty() ? g.base->name : g.base->baseName;
                g.plugin = g.base->plugin;
                g.slotMask = g.base->slotMask;
            } else if (!g.variants.empty()) {
                const auto* v = g.variants.front();
                g.label = v->baseName.empty() ? v->name : v->baseName;
                g.plugin = v->plugin;
                g.slotMask = v->slotMask;
            }
            out.push_back(std::move(g));
        }

        std::sort(out.begin(), out.end(), [&](const CatalogGroup& a, const CatalogGroup& b) {
            return lower(a.label) < lower(b.label);
        });
        return out;
    }
}
