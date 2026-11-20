#pragma once

#include "game/Session.h"

namespace outfitcannon::game {
    // In-memory outfit clipboard shared by Vacuum / Cannon / UI copy-paste.
    class Clipboard {
    public:
        static Clipboard& Get();

        bool empty() const { return map_.empty(); }
        const OutfitMap& map() const { return map_; }
        void Set(OutfitMap map) { map_ = std::move(map); }
        void Clear() { map_.clear(); }

    private:
        OutfitMap map_;
    };
}
