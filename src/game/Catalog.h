#pragma once

#include "model/FormRef.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace outfitcannon::game {
    struct CatalogItem {
        model::FormRef ref;
        std::string name;
        std::string plugin;
        std::uint32_t slotMask = 0;
        bool playable = true;
        std::int8_t raceSex = -1;
    };

    class Catalog {
    public:
        static Catalog& Get();

        void RebuildFromGame();
        void Clear();

        const std::vector<CatalogItem>& items() const { return items_; }
        const std::vector<std::string>& plugins() const { return plugins_; }
        std::vector<const CatalogItem*> Filter(std::uint32_t slotBit, std::string_view query, bool femaleTarget,
            bool showAllRaces, std::string_view pluginFilter = {}) const;

        std::size_t size() const { return items_.size(); }

    private:
        std::vector<CatalogItem> items_;
        std::vector<std::string> plugins_;
        std::string loadOrderHash_;
    };
}
